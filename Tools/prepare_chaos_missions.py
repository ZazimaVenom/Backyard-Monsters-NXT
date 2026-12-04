"""Extract the nine original Chaos weapon milestone quests and existing art."""
from __future__ import annotations
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
from PIL import Image
from prepare_missions import balanced, literal

SOURCE_FILES = (
    'client/scripts/QUESTS.as',
    'client/scripts/com/monsters/siege/SiegeFactory.as',
    'client/scripts/com/monsters/siege/SiegeBuilding.as',
    'client/scripts/com/monsters/siege/weapons/SiegeWeapon.as',
    'server/public/gamestage/assets/english.json',
)
IDS = tuple('SW' + str(i) for i in range(4, 13))
TYPES = ('decoy', 'vacuum', 'jars')


def source_rows(source: Path):
    text = (source / SOURCE_FILES[0]).read_text(encoding='utf-8-sig')
    english = json.loads((source / SOURCE_FILES[-1]).read_text(encoding='utf-8-sig'))
    english = english.get('core', english)
    rows = []
    for identity in IDS:
        position = text.index('"id": "' + identity + '"')
        start = text.rfind('_quests.push(', 0, position) + len('_quests.push(')
        while text[start].isspace(): start += 1
        expression, _ = balanced(text, start)
        for source_type, weapon_type in zip(('Decoy', 'Vacuum', 'Jars'), TYPES):
            expression = expression.replace('SiegeWeapons.getWeapon(' + source_type + '.ID).name', json.dumps(english['#w_' + weapon_type + '#']))
        row = literal(expression)
        if row['id'] != identity: raise ValueError('Chaos quest extraction identity changed')
        rows.append((row, text.count('\n', 0, position) + 1))
    return rows, english


def build_rules(source: Path):
    rows, english = source_rows(source)
    result = []
    for index, (row, line) in enumerate(rows):
        weapon = TYPES[index % 3]; level = (1, 5, 10)[index // 3]
        if row['rules'] != {'siege_' + weapon + '_level': level} or row['reward'] != [0] * 5:
            raise ValueError('Original Chaos milestone or resource reward changed')
        if row['siegeweapon_reward'] != weapon or row['siegeweapon_rewardcount'] != 1:
            raise ValueError('Original Chaos weapon grant changed')
        expected_parent = 'C16' if index < 3 else IDS[index - 3]
        if row['prereq'] != expected_parent: raise ValueError('Original Chaos prerequisite changed')
        localized = {}
        for field in ('name', 'description', 'hint'):
            localized[field] = english[row[field]]
            for key, value in row['keyvars'].items():
                localized[field] = localized[field].replace('#' + key + '#', str(value))
        result.append({
            'id': row['id'], 'order': row['order'], 'group': row['group'], 'list': row['list'],
            'priority': 0, 'resourceDomain': 'surface', 'prereq': [row['prereq']], 'rules': row['rules'],
            'rewards': dict.fromkeys(('twigs', 'pebbles', 'putty', 'goo', 'shiny'), 0) | {
                'monsterType': '', 'monsterCount': 0, 'weaponType': weapon, 'weaponCount': 1},
            **localized, 'questicon': row['questicon'], 'questimage': row['questimage'], 'creatureId': '',
            'source': {'file': SOURCE_FILES[0], 'line': line,
                'localizationKeys': {field: row[field] for field in ('name', 'description', 'hint')},
                'keyvars': row['keyvars']},
        })
    return {'schema': 1, 'resourceDomain': 'surface', 'missions': result,
        'ui': {'noWeaponRoom': english['msg_quest_noroomsiegeweapon']},
        'rewardSemantics': {'weaponCount': 1, 'weaponLevel': 'current researched level',
            'resourceCost': 0, 'shinyCost': 0, 'xp': 0, 'requiresEmptyFactory': True,
            'activeProductionBlocks': True, 'independentLabResearchBlocks': False,
            'damagedCompletedFactoryBlocks': False, 'partialWeaponClaims': False}}


def prepare(source: Path, plugin: Path):
    data = plugin / 'Content/Data'; assets = plugin / 'SourceAssets'
    rules = build_rules(source); inputs, references, art_rows = {}, {}, []
    for relative in SOURCE_FILES:
        src = source / relative; dst = data / 'Original/ChaosMissions' / relative
        dst.parent.mkdir(parents=True, exist_ok=True); shutil.copy2(src, dst)
        references[relative] = {'file': 'Original/ChaosMissions/' + relative,
            'sha256': hashlib.sha256(src.read_bytes()).hexdigest(), 'bytes': src.stat().st_size}
    for row in rules['missions']:
        weapon = row['rewards']['weaponType']; icon = 'missionicon/' + row['questicon']
        requested_image = 'popups/' + row['questimage']
        image = requested_image if (assets / requested_image).is_file() else 'popups/siege_icon_' + weapon + '.png'
        for relative in (icon, image):
            path = assets / relative
            with Image.open(path) as bitmap:
                inputs[relative] = {'sha256': hashlib.sha256(path.read_bytes()).hexdigest(), 'width': bitmap.width, 'height': bitmap.height}
        art_rows.append({'id': row['id'], 'iconTexture': icon, 'imageTexture': image,
            'requestedIcon': icon, 'requestedImage': requested_image, 'iconFallback': False,
            'imageFallback': image != requested_image,
            'fallbackEvidence': 'Original full-size siege_icon weapon portrait; named quest JPG absent from supplied original source.' if image != requested_image else ''})
    art = {'schema': 1, 'resourceDomain': 'surface', 'missions': art_rows, 'inputs': inputs,
        'originalPixelsModified': False, 'engineRenderingVerified': False}
    provenance = {'schema': 1, 'sources': references, 'supportedCount': 9,
        'hostAdaptations': ['Host owns research progress, claim token, once-only completion and Factory stock.',
            'Host validates current researched level, Factory identity and Chaos revision before granting.',
            'A completed Factory is required to preserve the existing saved-stock invariant; no health gate is added.',
            'Claims are unavailable during any account battle and to permanent beginner rivals.',
            'Research retained from an earlier version qualifies; no prior purchase or combat history is fabricated.'],
        'sourceBehavior': ['One weapon at current researched level; zero resource/Shiny cost and zero XP.',
            'No weapon is overwritten, partially granted or silently discarded.',
            'Active Factory production blocks collection, unrelated Lab research does not.']}
    for filename, content in (('chaos-missions-rules.json', rules), ('chaos-mission-art.json', art), ('chaos-mission-provenance.json', provenance)):
        (data / filename).write_text(json.dumps(content, indent=2) + '\n')
    return rules


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--project', type=Path, default=Path(__file__).resolve().parents[1])
    args = parser.parse_args()
    print('Prepared', len(prepare(args.source, args.project / 'Plugins/BackyardMMO')['missions']), 'original Chaos weapon quests')
