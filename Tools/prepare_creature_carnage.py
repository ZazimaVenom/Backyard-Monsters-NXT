#!/usr/bin/env python3
"""Retain Creature Carnage's ten original yards and original event artwork.

Only restricted literals are parsed. No TypeScript/Flash code is executed and
no existing source image is changed or synthesized.
"""
from __future__ import annotations
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
from PIL import Image

BASES_SOURCE = 'server/src/game-data/tribes/events/creatureCarnage.ts'
DEFAULTS_SOURCE = 'server/src/game-data/tribes/events/eventBaseDefaults.ts'
EVENT_SOURCE = 'client/scripts/com/monsters/replayableEvents/yardCrawl/battletoads/Battletoads.as'
REFERENCES = (
    BASES_SOURCE, DEFAULTS_SOURCE,
    'server/src/game-data/tribes/events/index.ts',
    'server/src/services/events/replayable/eventBases.ts',
    'server/src/services/events/replayable/eventScore.ts',
    'server/src/config/EventCalendarConfig.ts',
    'server/src/services/events/calendar/eventCalendar.ts',
    EVENT_SOURCE,
    'client/scripts/com/monsters/replayableEvents/yardCrawl/YardCrawl.as',
    'client/scripts/com/monsters/replayableEvents/ReplayableEvent.as',
    'client/scripts/com/monsters/rewarding/rewards/vorg/UnlockVorgReward.as',
    'client/scripts/com/monsters/rewarding/rewards/vorg/UnblockVorgReward.as',
    'client/scripts/com/monsters/rewarding/rewards/UnblockUnlockMonsterAward.as',
    'client/scripts/com/monsters/rewarding/rewards/UnblockMonsterAward.as',
    'client/scripts/com/monsters/frontPage/messages/events/battletoads/BattletoadsRewardMessage.as',
    'client/scripts/com/monsters/frontPage/messages/events/battletoads/BattletoadsStartMessage.as',
    'client/scripts/com/monsters/frontPage/messages/events/battletoads/BattletoadsEndMessage.as',
    'client/scripts/com/monsters/frontPage/messages/events/battletoads/BattletoadsPromoMessage1.as',
    'client/scripts/com/monsters/frontPage/messages/events/battletoads/BattletoadsPromoMessage2.as',
    'client/scripts/com/monsters/frontPage/messages/events/battletoads/BattletoadsPromoMessage3.as',
)
ART_FILES = {
    'title': 'events/creatureCarnage/creatureCarnage_logo.v3.png',
    'illustration': 'events/creatureCarnage/creatureCarnage_event.v3.png',
    'reward': 'popups/front_page/fp_event1reward.v2.jpg',
    'rewardPortrait': 'popups/monster16.v2.png',
    'start': 'popups/front_page/fp_event1start.v2.jpg',
    'end': 'popups/front_page/fp_event1end.v2.jpg',
    'promo1': 'popups/front_page/fp_event1pop1.v2.jpg',
    'promo2': 'popups/front_page/fp_event1pop2.v2.jpg',
    'promo3': 'popups/front_page/fp_event1pop3.v2.jpg',
}


def _literal(text: str):
    from prepare_assets import LiteralParser
    # TypeScript numeric separators occur only in literal number tokens. Protect
    # quoted strings/comments before stripping them; identifiers remain invalid
    # when the resulting data is validated below.
    pattern = r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|//[^\n]*|/\*[\s\S]*?\*/|\b\d[\d_]*(?:\.\d[\d_]*)?\b'
    normalized = re.sub(pattern, lambda m: m[0].replace('_', '') if m[0][0].isdigit() else m[0], text)
    parser = LiteralParser(normalized)
    result = parser.value()
    if parser.tokens[parser.i:] not in ([], [';']):
        raise ValueError('Unexpected expression after original event literal')
    return result


def extract(source: Path) -> dict:
    read = lambda name: (source / name).read_text(encoding='utf-8-sig')
    defaults_text = read(DEFAULTS_SOURCE).split('export const baseDefaults =', 1)[1]
    defaults = _literal(defaults_text)
    text = read(BASES_SOURCE).split('export const creatureCarnageBases: SaveData[] =', 1)[1]
    if text.count('...baseDefaults,') != 10:
        raise ValueError('Expected ten literal source base-default spreads')
    rows = _literal(text.replace('...baseDefaults,', ''))
    event = read(EVENT_SOURCE)
    duration = int(re.search(r'_duration\s*=\s*(\d+)', event)[1])
    event_id = int(re.search(r'ID:uint\s*=\s*(\d+)', event)[1])
    count = int(re.search(r'_yardsToDestroy\s*=\s*(\d+)', event)[1])
    if count != 10 or len(rows) != count or event_id != 1 or duration != 518400:
        raise ValueError('Original Creature Carnage identity/count/duration changed')
    if '[GameEvent.CREATURE_CARNAGE]: creatureCarnageBases' not in read(REFERENCES[2]):
        raise ValueError('Original event-to-layout registration changed')
    source_gate = re.search(r'townHallLevel >= (\d+) && townHallLevel <= (\d+)', event)
    source_fallback = re.search(r'townHall\._lvl\.Get\(\) >= (\d+) && !startDate', event)
    repair = int(re.search(r'BASE_REPAIR_TIME\s*=\s*(\d+)', read(REFERENCES[3]))[1])
    if not source_gate or not source_fallback:
        raise ValueError('Original event eligibility changed')
    templates = []
    for stage, row in enumerate(rows, 1):
        if set(row) != {'baseid', 'wmid', 'level', 'resources', 'buildingdata'}:
            raise ValueError('Unexpected original Carnage template fields')
        buildings = []
        for key, value in sorted(row['buildingdata'].items(), key=lambda item: int(item[0])):
            if not key.isdigit() or value['id'] != int(key):
                raise ValueError('Original event building identity mismatch')
            for field in ('id', 't', 'X', 'Y'):
                if type(value[field]) is not int:
                    raise ValueError('Original event building has nonliteral geometry/identity')
            level = value.get('l', 1)
            if type(level) is not int or not 1 <= level <= 20:
                raise ValueError('Invalid source building level')
            buildings.append({'id': key, 'type': value['t'], 'level': level,
                'sourceX': value['X'], 'sourceY': value['Y'], 'source': value})
        if sum(building['type'] == 14 for building in buildings) != 1:
            raise ValueError('Each original event yard must have exactly one Town Hall')
        if set(row['resources']) != {f'r{i}{suffix}' for i in range(1, 5) for suffix in ('', 'max')}:
            raise ValueError('Original event resource fields changed')
        for index in range(1, 5):
            amount, maximum = row['resources'][f'r{index}'], row['resources'][f'r{index}max']
            if type(amount) is not int or type(maximum) is not int or not 0 <= amount <= maximum <= 1000000000:
                raise ValueError('Invalid source event wallet')
        templates.append({'baseId': int(row['baseid']), 'stage': stage, 'level': row['level'],
            'name': defaults['name'], 'seed': defaults['seed'], 'buildings': buildings,
            'resources': row['resources'], 'monsters': {}, 'champion': defaults['champion'],
            'sourceDefaults': defaults, 'sourceFields': row,
            'source': BASES_SOURCE})
    if [template['baseId'] for template in templates] != list(range(906, 916)):
        raise ValueError('Original ten event yards/order changed')
    return {'schema': 1, 'eventId': event_id, 'code': 'creatureCarnage', 'name': 'Creature Carnage',
        'durationSeconds': duration, 'minimumTownHall': int(source_gate[1]),
        'maximumTownHall': int(source_gate[2]), 'autoUnblockTownHall': int(source_fallback[1]),
        'objectiveBuildingType': 14, 'objective': 'destroy_town_hall', 'sequential': True,
        'repairSeconds': repair, 'repairClock': 'first_attack', 'rewardMonster': 'C16',
        'reward': 'unblock_and_unlock', 'autoReward': 'unblock_only_if_never_started',
        'requiredBuildings': [11, 5, 15], 'requiresReadyArmy': True,
        'templates': templates}


def prepare_art(source: Path, plugin: Path) -> dict:
    assets = plugin / 'SourceAssets'
    records = {}
    for role, relative in ART_FILES.items():
        original = source / 'server/public/assets' / relative
        prepared = assets / relative
        if not original.is_file() or not prepared.is_file():
            raise ValueError('Missing original event art: ' + relative)
        raw = original.read_bytes()
        if prepared.read_bytes() != raw:
            raise ValueError('Original event artwork was changed: ' + relative)
        with Image.open(prepared) as picture:
            width, height = picture.size
        records[role] = {'texture': relative, 'pixelWidth': width, 'pixelHeight': height,
            'sha256': hashlib.sha256(raw).hexdigest(), 'bytes': len(raw),
            'source': 'server/public/assets/' + relative}
    return {'schema': 1, 'code': 'creatureCarnage', **records,
        'sourceImageCount': len(records), 'derivedImages': [], 'originalPixelsModified': False,
        'engineRenderingVerified': False,
        'nativeShell': {'frame': 'Existing original bone-frame composition from BYMHUD::BoneFrame',
            'buttonTextures': ['ui/stone1.png', 'ui/stone2.png', 'ui/stone3.png']},
        'policy': 'Original authored event logo, illustrations, reward card and portrait, copied unchanged by the existing import pipeline. Native controls reuse the existing original frame/buttons.'}


def prepare(source: Path, plugin: Path):
    rules = extract(source)
    art = prepare_art(source, plugin)
    data = plugin / 'Content/Data'
    retained = data / 'Original/CreatureCarnage'
    sources = {}
    for relative in REFERENCES:
        original, destination = source / relative, retained / relative
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(original, destination)
        raw = original.read_bytes()
        sources[relative] = {'file': 'Original/CreatureCarnage/' + relative,
            'sha256': hashlib.sha256(raw).hexdigest(), 'bytes': len(raw)}
    # Retain the original event pictures next to their behavior proof so narrow
    # preparation can be reproduced without the external source checkout.
    for role in ART_FILES:
        relative = art[role]['source']
        destination = retained / relative
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source / relative, destination)
        sources[relative] = {'file': 'Original/CreatureCarnage/' + relative,
            'sha256': art[role]['sha256'], 'bytes': art[role]['bytes']}
    provenance = {'schema': 1, 'sources': sources, 'sourceTemplateCount': 10,
        'sourceBuildingCount': sum(len(row['buildings']) for row in rules['templates']),
        'preservedOriginalDetails': [
            'All ten authored layouts retain source building IDs, coordinates, levels, resources and optional collector fields.',
            'The supplied templates do not define resident monsters, Bunkers or champions. No defensive army is invented.',
            'Each source yard uses seed zero. The established source-pixel grass composition remains unchanged.',
            'Missing building level means original level one; it never means an unfinished native construction.',
            'Progress is based on Town Hall destruction; failed attacks retain damage for 24 hours from their first attack.',
            'The original Town Hall 2–4 qualification and level-5 unblock-only fallback are retained.'],
        'hostAdaptations': [
            'NXT owns raids, progress and rewards on the host rather than trusting client-provided score.',
            'Calendar scheduling uses the host PC date/time rather than the supplied service UTC calendar.',
            'Event raids use the existing NXT source-pixel yard renderer and combat; the global Map Room mode is not temporarily rewritten by a client.'],
        'originalPixelsModified': False, 'nativeRenderingVerified': False}
    for name, value in [('creature-carnage-rules.json', rules), ('creature-carnage-art.json', art), ('creature-carnage-provenance.json', provenance)]:
        (data / name).write_text(json.dumps(value, indent=2) + '\n', encoding='utf-8')
    return rules, art, provenance


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--plugin', type=Path, default=Path(__file__).resolve().parents[1] / 'Plugins/BackyardMMO')
    args = parser.parse_args()
    rules, art, proof = prepare(args.source, args.plugin)
    print(f"Prepared {len(rules['templates'])} original Carnage yards, {proof['sourceBuildingCount']} buildings and {art['sourceImageCount']} existing original images.")
