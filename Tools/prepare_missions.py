#!/usr/bin/env python3
"""Extract original home-yard missions without executing ActionScript.

Only the 58 missions backed by implemented native actions are published. The
literal main list and twelve explicit unlock records are read from QUESTS.as;
blocked tutorial/platform/siege/Inferno records are not repurposed.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import shutil
from pathlib import Path


RESOURCE_IDS = frozenset('C51 U1 T1 CR3 C18 C17 CR2 S1 M1 CR1 C3 C13 T2 T3 C9 C10 C11 C12 S2 C4 M4 C5 C6 C7 C14 S3 S4 S5 M2 M5 M6 M3 BK1 BK2 BK3 BK4'.split())
TOWN_MONSTER_IDS = frozenset(('C15', 'C16'))
JUICER_IDS = frozenset(('BL1', 'BL2', 'BL3', 'BL4'))
UNLOCK_IDS = frozenset(f'UC{index}' for index in range(2, 14))
TRIBE_IDS = frozenset(f'WM{index}' for index in range(1, 5))
MISSION_IDS = RESOURCE_IDS | TOWN_MONSTER_IDS | JUICER_IDS | UNLOCK_IDS | TRIBE_IDS
RESOURCE_NAMES = ('twigs', 'pebbles', 'putty', 'goo', 'shiny')
SOURCE_FILES = (
    'client/scripts/QUESTS.as', 'client/scripts/KEYS.as',
    'client/scripts/com/monsters/ai/WMBASE.as',
    'client/scripts/com/monsters/ai/TRIBES.as',
    'server/src/controllers/base/save/baseSave.ts',
    'server/src/controllers/maproom/v3/getCells.ts',
    'server/src/config/MapRoom3Config.ts',
    'client/scripts/BASE.as', 'client/scripts/HOUSING.as',
    'client/scripts/CREATURES.as', 'client/scripts/CREATURELOCKER.as',
    'client/scripts/MUSHROOMS.as', 'client/scripts/BUILDING9.as',
    'client/scripts/com/monsters/monsters/creeps/CreepBase.as',
    'client/scripts/BRESOURCE.as', 'client/scripts/BFOUNDATION.as',
    'client/scripts/QUESTSPOPUP.as', 'client/scripts/QUESTSPOPUP_CLIP.as',
    'client/scripts/com/monsters/missions/UI_MISSIONMENU.as',
    'client/scripts/UI_MISSIONMENU_CLIP.as',
    'client/scripts/UI_MISSIONS_ITEM_CLIP.as', 'client/scripts/MISSIONS_INFO_CLIP.as',
    'client/scripts/com/monsters/missions/MISSIONS_ITEM.as',
    'client/scripts/com/monsters/missions/MISSIONS_INFO.as',
    'client/scripts/com/monsters/ui/UI_BOTTOM.as',
    'server/public/gamestage/assets/english.json',
)


def literal(text: str):
    # Lazy import avoids a cycle when the full asset pipeline calls this module.
    from prepare_assets import LiteralParser
    parser = LiteralParser(text)
    value = parser.value()
    if parser.i != len(parser.tokens):
        raise ValueError('Unexpected executable or trailing mission expression')
    def check(node):
        if isinstance(node, dict):
            if {'symbol', 'expression', 'constructor'} & node.keys():
                raise ValueError('Nonliteral mission data is not supported')
            for child in node.values(): check(child)
        elif isinstance(node, list):
            for child in node: check(child)
        elif node is not None and not isinstance(node, (str, bool, int, float)):
            raise ValueError('Unsupported mission literal type')
    check(value)
    return value


def balanced(text: str, start: int) -> tuple[str, int]:
    """Read one balanced []/{} expression, honoring quoted strings/comments."""
    if text[start] not in '[{': raise ValueError('Expected a mission array/object')
    stack, quote, escape = [], '', False
    index = start
    while index < len(text):
        char = text[index]
        if quote:
            if escape: escape = False
            elif char == '\\': escape = True
            elif char == quote: quote = ''
        elif text.startswith('//', index):
            end = text.find('\n', index + 2)
            index = len(text) if end < 0 else end
            continue
        elif text.startswith('/*', index):
            end = text.find('*/', index + 2)
            if end < 0: raise ValueError('Unterminated mission comment')
            index = end + 2
            continue
        elif char in '\"\'': quote = char
        elif char in '[{': stack.append(']' if char == '[' else '}')
        elif char in ']}':
            if not stack or char != stack.pop(): raise ValueError('Unbalanced mission literal')
            if not stack: return text[start:index + 1], index + 1
        index += 1
    raise ValueError('Unterminated mission literal')


def assignment(text: str, marker: str):
    start = text.index(marker) + len(marker)
    while text[start].isspace(): start += 1
    raw, _ = balanced(text, start)
    return literal(raw)


def resolve_unlock_object(raw: str, species: int, names: dict[str, str], counts: list[int]) -> dict:
    """Resolve only the source's three explicitly recognized data expressions."""
    if not 2 <= species <= 13: raise ValueError('Unsupported unlock mission species')
    raw = raw.replace('KEYS.Get(_loc2_.name)', json.dumps(names[f'C{species}']))
    def count(match):
        index = int(match[1])
        if index != species or index >= len(counts):
            raise ValueError('Unlock mission reward does not match its source species')
        return str(counts[index])
    raw = re.sub(r'_loc1_\[(\d+)\]', count, raw)
    # ActionScript concatenates strings and decimal integer literals here.
    string = r'"(?:\\.|[^"\\])*"'
    concat = re.compile(rf'({string})\s*\+\s*({string}|\d+)')
    def join(match):
        left = json.loads(match[1])
        right = json.loads(match[2]) if match[2].startswith('"') else int(match[2])
        return json.dumps(left + str(right))
    while concat.search(raw): raw = concat.sub(join, raw)
    value = literal(raw)
    if value.get('id') != f'UC{species}' or value.get('rules') != {'UNLOCK': f'C{species}'}:
        raise ValueError('Unlock mission source identity changed')
    return value


def read_definitions(source: Path) -> tuple[list[dict], dict, dict]:
    quests = (source / SOURCE_FILES[0]).read_text(encoding='utf-8-sig')
    english = json.loads((source / 'server/public/gamestage/assets/english.json').read_text(encoding='utf-8-sig'))
    english = english.get('core', english)
    creatures_text = (source / 'client/scripts/CREATURELOCKER.as').read_text(encoding='utf-8-sig')
    # Creature records also contain class identifiers. The existing parser
    # represents those as data; only their literal localization keys are used.
    from prepare_assets import LiteralParser
    creature_start = creatures_text.index('_mainCreatures =') + len('_mainCreatures =')
    creatures = LiteralParser(creatures_text[creature_start:]).value()
    if any(not isinstance(value.get('name'), str) for value in creatures.values()):
        raise ValueError('Creature localization keys must be literal strings')
    names = {key: english[value['name']] for key, value in creatures.items()}
    main = assignment(quests, '_mainQuests =')
    if len(main) != 59: raise ValueError('Original main mission list changed')
    selected = [row for row in main if row['id'] in MISSION_IDS]
    counts = assignment(quests, 'var _loc1_:Array =')
    setup = quests[quests.index('var _loc1_:Array ='):quests.index('public static function setupInfernoQuests')]
    pattern = re.compile(r'_loc2_\s*=\s*CREATURELOCKER\._creatures\["C"\s*\+\s*(\d+)\];\s*_quests\.push\(\s*')
    for match in pattern.finditer(setup):
        species = int(match[1]); raw, _ = balanced(setup, match.end())
        if 2 <= species <= 13: selected.append(resolve_unlock_object(raw, species, names, counts))
    if len(selected) != 58 or {row['id'] for row in selected} != MISSION_IDS:
        raise ValueError('Expected the exact 58 supported original mission identities')
    return selected, english, {'text': quests, 'names': names, 'main': main, 'rewardCounts': counts}


def build_rules(source: Path) -> dict:
    rows, english, original = read_definitions(source)
    missions = []
    for row in rows:
        identity = row['id']
        if row.get('block') or row.get('group') == 99:
            raise ValueError('Blocked mission included in supported set')
        rewards = row['reward']
        if len(rewards) != 5 or any(type(value) is not int or value < 0 for value in rewards) or rewards[4]:
            raise ValueError('Unexpected normal mission resource rewards')
        localized = {}
        for field in ('name', 'description', 'hint'):
            localized[field] = english[row[field]]
            for key, value in row.get('keyvars', {}).items():
                localized[field] = localized[field].replace(f'#{key}#', str(value))
        location = re.search(r'"id"\s*:\s*"' + re.escape(identity) + r'"', original['text'])
        if not location: raise ValueError(f'Mission source location missing: {identity}')
        monster = row.get('reward_creatureid', '')
        count = row.get('monster_reward', 0)
        if bool(monster) != bool(count) or type(count) is not int or count < 0:
            raise ValueError('Invalid monster reward')
        rule = row['rules']
        for key, value in rule.items():
            if key == 'UNLOCK':
                if value not in original['names']: raise ValueError('Unknown unlock species')
            elif not re.fullmatch(r'(?:b\d+lvl|blvl|mushroomspicked|goldmushroomspicked|singleclickbank|monstersblended|destroy_tribe[1-4])', key) or type(value) is not int or value <= 0:
                raise ValueError(f'Unsupported mission rule: {key}')
        missions.append({
            'id': identity, 'order': row['order'], 'group': row['group'],
            **({'tribeIndex': int(identity[2:]) - 1} if identity in TRIBE_IDS else {}),
            'priority': int(row.get('priority', 0)), 'list': bool(row.get('list', True)),
            'prereq': [row['prereq']] if row.get('prereq') else [],
            'rules': rule, 'rewards': {**dict(zip(RESOURCE_NAMES, rewards)),
                                     'monsterType': monster, 'monsterCount': count},
            **localized, 'questicon': row['questicon'], 'questimage': row['questimage'],
            'creatureId': row.get('creatureid', monster),
            'source': {'file': 'client/scripts/QUESTS.as',
                       'line': original['text'].count('\n', 0, location.start()) + 1,
                       'localizationKeys': {field: row[field] for field in ('name', 'description', 'hint')},
                       'keyvars': row.get('keyvars', {})},
        })
    missions.sort(key=lambda row: (row['order'], row['id']))
    for mission in missions:
        if any(identity not in MISSION_IDS for identity in mission['prereq']):
            raise ValueError('Mission depends on an unavailable original system')
    return {
        'schema': 1, 'missions': missions,
        'groups': [{'id': index, 'name': english[key], 'localizationKey': key}
                   for index, key in enumerate(('q_construction', 'q_monsters', 'q_attacking', 'q_good', 'q_evil'))],
        'ui': {'title': english['quests_title'], 'visibleSlots': 4, 'pendingLimit': 10,
               'pinnedLimit': 1, 'rowHeight': 32, 'rowPadding': 2, 'width': 380, 'height': 208,
               'completed': english['q_ui_completed'], 'hint': english['q_ui_hint'],
               'collect': english['btn_collect'], 'reward': english['popup_label_reward'],
               'noHousing': english['msg_quest_housing'], 'partialHousing': english['msg_housinglimited']},
        'rewardSemantics': {'resourceStorageCapBypassed': True,
                            'xpFormula': 'ceil((sum(nominal resource rewards) + nominal monster count * current researched Goo cost) / 50)',
                            'partialMonsterClaimRequiresConfirmation': True,
                            'partialMonsterClaimConsumesEntireReward': True,
                            'partialMonsterXpUsesNominalCount': True},
    }


def prepare_missions(source: Path, data: Path) -> dict:
    rules = build_rules(source)
    references = {}
    for relative in SOURCE_FILES:
        path = source / relative
        destination = data / 'Original/Missions' / relative
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(path, destination)
        references[relative] = {'file': 'Original/Missions/' + relative,
                                'bytes': path.stat().st_size,
                                'sha256': hashlib.sha256(path.read_bytes()).hexdigest()}
    _, _, original = read_definitions(source)
    provenance = {
        'schema': 1, 'sources': references, 'originalPixelsModified': False,
        'missionCount': len(rules['missions']),
        'subsetCounts': {'resource': 36, 'townHallMonsterReward': 2, 'unlockMonsterReward': 12, 'juicer': 4, 'tribeTownHall': 4},
        'blockedOriginalIds': [row['id'] for row in original['main'] if row.get('block')],
        'omittedMainIds': [row['id'] for row in original['main'] if row['id'] not in MISSION_IDS],
        'unlockRewardVector': original['rewardCounts'],
        'parser': 'Restricted literals and exact known unlock string/index expressions; no ActionScript execution.',
        'hostAdaptations': [
            'The host enforces the same claimed-prerequisite visibility contract on reward collection.',
            'Clients never submit counters or accepted reward amounts; limited Housing collection requires a current host quote.',
            'Persist native single-collector, Juicer, and tribe Town Hall counters; do not invent absent historical values during migration.',
            'Bridge the original WM1-WM4 Town Hall objectives into shared MR3 tribe camps: only a contested attack that began with a living Town Hall and ended with it destroyed records that tribe once.',
            'The original 90 percent MR3 outpost destruction and three-day regeneration remain separate from Town Hall quest completion; generic territory captures and player backyards never count.',
        ],
        'art': 'Original requested filenames are retained per mission. mission-art.json separately records resolved original textures and explicit fallback provenance.',
    }
    data.mkdir(parents=True, exist_ok=True)
    (data / 'missions-rules.json').write_text(json.dumps(rules, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    (data / 'mission-provenance.json').write_text(json.dumps(provenance, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    return provenance


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--plugin', type=Path, default=Path(__file__).resolve().parents[1] / 'Plugins/BackyardMMO')
    args = parser.parse_args()
    result = prepare_missions(args.source, args.plugin / 'Content/Data')
    print(f'Prepared {result["missionCount"]} original missions; retained {len(result["sources"])} source references.')


if __name__ == '__main__': main()
