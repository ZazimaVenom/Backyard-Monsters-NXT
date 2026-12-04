#!/usr/bin/env python3
"""Extract original Chaos data without executing ActionScript.

The original Inferno resource domain and Under Hall gate are recorded explicitly.
This extractor never silently substitutes the normal backyard's economy.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import math
from pathlib import Path
import re

RESOURCE_NAMES = ('bones', 'coal', 'sulfur', 'magma')
WEAPON_CLASSES = {'decoy': 'Decoy', 'jars': 'Jars', 'vacuum': 'Vacuum'}
SIEGE = 'client/scripts/com/monsters/siege/'
ENGLISH = 'server/public/gamestage/assets/english.json'
YARD = 'client/scripts/YARD_PROPS.as'
SOURCE_FILES = tuple(SIEGE + name + '.as' for name in
    ('SiegeBuilding', 'SiegeFactory', 'SiegeLab', 'SiegeBuildingPopup', 'SiegeWeaponProperty', 'SiegeWeapons')) + tuple(
    SIEGE + 'weapons/' + name + '.as' for name in
    ('SiegeWeapon', 'Decoy', 'Jars', 'Vacuum', 'VacuumHose', 'IDurable')) + tuple(
    'client/scripts/' + name + '.as' for name in
    ('SIEGEWEAPONPOPUP', 'ParticleVacuumLoot', 'INFERNOQUAKETOWER', 'BUILDING14', 'BUILDING13',
     'BUILDINGOPTIONSPOPUP', 'DROPZONE')) + (
    'client/scripts/com/monsters/display/SpriteSheetAnimation.as',
    'client/scripts/com/monsters/display/SpriteData.as',)
SHARED_SOURCES = {
    YARD: 'Original/MapRoom3/' + YARD,
    ENGLISH: 'Original/Store/' + ENGLISH,
    'asconfig.json': 'Original/Combat/asconfig.json',
    'client/scripts/GLOBAL.as': 'Original/Combat/GLOBAL.as',
    'client/scripts/BFOUNDATION.as': 'Original/MapRoom3/client/scripts/BFOUNDATION.as',
    'client/scripts/BTOWER.as': 'Original/MapRoom3/client/scripts/BTOWER.as',
    'client/scripts/BASE.as': 'Original/MapRoom3/client/scripts/BASE.as',
    'client/scripts/STORE.as': 'Original/MapRoom3/client/scripts/STORE.as',
    'client/scripts/SPRITES.as': 'Original/Store/client/scripts/SPRITES.as',
    'client/scripts/_assets/assets.swf': 'Original/Store/client/scripts/_assets/assets.swf',
}


def source_path(source: Path, relative: str, shared_data: Path | None = None) -> Path:
    path = source / relative
    if not path.is_file() and relative in SHARED_SOURCES and shared_data is not None:
        path = shared_data / SHARED_SOURCES[relative]
    return path


def original_buildings(source: Path, shared_data: Path | None = None) -> dict:
    from prepare_assets import LiteralParser
    text = source_path(source, YARD, shared_data).read_text(encoding='utf-8-sig')
    start = re.search(r'_[A-Za-z_]+\s*:\s*Array\s*=\s*', text)
    if not start:
        raise ValueError('Original building catalog literal is missing')
    return {b['id']: b for b in LiteralParser(text[start.end():]).value() if b['id'] in (133, 134)}


def weapon_properties(text: str) -> dict:
    from prepare_assets import LiteralParser
    result = {}
    pattern = r'addProperty\(\s*(\w+)\s*,\s*new SiegeWeaponProperty\(\s*'
    for match in re.finditer(pattern, text):
        parser = LiteralParser(text[match.end():])
        values = parser.value()
        order = 0
        if parser.peek() == ',':
            parser.take(','); order = parser.value()
        parser.take(')'); parser.take(')')
        if not isinstance(values, list) or len(values) not in (0, 10):
            raise ValueError('Original Chaos property must have zero or ten levels')
        if match[1] in result:
            raise ValueError('Duplicate original Chaos property')
        result[match[1]] = {'values': values, 'order': order}
    return result


def source_cost(value: dict) -> dict:
    raw = {name: value[f'r{i}'] for i, name in enumerate(RESOURCE_NAMES, 1)}
    if any(not isinstance(n, (int, float)) or not math.isfinite(n) or n < 0 for n in raw.values()):
        raise ValueError('Invalid original Chaos resource price')
    seconds = value['time']
    if not isinstance(seconds, int) or seconds <= 0:
        raise ValueError('Invalid original Chaos job duration')
    return {'rawCost': raw, 'cost': {k: math.floor(v) for k, v in raw.items()}, 'seconds': seconds}


def read_chaos_rules(source: Path, shared_data: Path | None = None) -> dict:
    def text(relative):
        return source_path(source, relative, shared_data).read_text(encoding='utf-8-sig')
    def require(relative, fragment):
        if fragment not in text(relative):
            raise ValueError('Original Chaos source contract changed: ' + relative + ': ' + fragment)
    checks = (
        (SIEGE + 'SiegeBuilding.as', '_footprint = [new Rectangle(0, 0, 100, 100)]'),
        (SIEGE + 'SiegeBuilding.as', 'if (!_destroyed)'),
        (SIEGE + 'SiegeBuilding.as', '_animRandomStart = false;'),
        (SIEGE + 'SiegeFactory.as', 'SiegeWeapons.getWeapon(param1).quantity = 1;'),
        (SIEGE + 'SiegeLab.as', '++SiegeWeapons.getWeapon(param1).level;'),
        (SIEGE + 'SiegeFactory.as', 'BASE.Charge(1, _loc2_.r1, false, true);'),
        (SIEGE + 'SiegeLab.as', 'BASE.Fund(1, _loc2_.r1, false, null, true);'),
        (SIEGE + 'weapons/SiegeWeapon.as', 'public static const MAX_LEVEL:int = 10;'),
        ('client/scripts/INFERNOQUAKETOWER.as', 'UNDERHALL_ID:int = 999;'),
        ('client/scripts/BUILDING14.as', 'UNDERHALL_LEVEL:String = "underhalLevel";'),
        ('client/scripts/GLOBAL.as', 'SIM_STEPS_PER_MS:Number = 0.072'),
    )
    for relative, fragment in checks:
        require(relative, fragment)
    display_hz = json.loads(text('asconfig.json'))['compilerOptions']['default-frame-rate']
    if display_hz != 40:
        raise ValueError('Original Chaos display clock changed')
    english = json.loads(text(ENGLISH)); english = english.get('core', english)
    original = original_buildings(source, shared_data)
    def source_requirement(value):
        if isinstance(value, list): return [source_requirement(item) for item in value]
        if isinstance(value, dict):
            symbol = value.get('symbol')
            constants = {'INFERNOQUAKETOWER.UNDERHALL_ID': 999, 'SiegeLab.ID': 134, 'SiegeFactory.ID': 133}
            if symbol not in constants: raise ValueError('Unresolved original Chaos requirement constant: ' + str(symbol))
            return constants[symbol]
        return value
    buildings = {}
    for identity, count in ((133, 1), (134, 10)):
        building = original[identity]
        if len(building['costs']) != count or building['type'] != 'special' or building['size'] != 90:
            raise ValueError('Original Chaos building identity changed')
        if building['quantity'] != [0] + [1] * 10:
            raise ValueError('Original Chaos Under Hall quantity changed')
        levels = []
        for index, cost in enumerate(building['costs']):
            levels.append({'level': index + 1, **source_cost(cost),
                'requirements': source_requirement(cost['re']), 'rawRequirements': cost['re'], 'hp': building['hp'][index],
                'repairSeconds': building['repairTime'][index]})
        buildings[str(identity)] = {'id': identity, 'name': english[building['name']],
            'description': english[building['description']], 'sourceNominalSize': 90,
            'collisionFootprints': [[0, 0, 100, 100]], 'placementPixels': 100, 'placementCells': 5,
            'quantityByUnderHall': building['quantity'], 'levels': levels,
            'isCombatTower': False}
    property_names = {'RANGE': 'range', 'DURATION': 'duration', 'DURABILITY': 'durability',
        'DAMAGE': 'damage', 'LOOT_BONUS': 'lootRate'}
    weapons = {}
    for identity, class_name in WEAPON_CLASSES.items():
        properties = weapon_properties(text(SIEGE + 'weapons/' + class_name + '.as'))
        if any(key not in properties for key in ('UPGRADE_COSTS', 'BUILD_COSTS', 'RANGE', 'DURATION')):
            raise ValueError('Original Chaos weapon is missing required properties')
        levels = []
        for index in range(10):
            values = {property_names[k]: p['values'][index] if p['values'] else 0
                for k, p in properties.items() if k in property_names}
            levels.append({'level': index + 1, **values,
                'research': source_cost(properties['UPGRADE_COSTS']['values'][index]),
                'production': source_cost(properties['BUILD_COSTS']['values'][index])})
        stats = [{'key': property_names[k], 'sourceProperty': k, 'order': p['order'],
                  'label': english['label_' + identity + '_stat' + str(p['order'])],
                  'description': english[identity + '_stat' + str(p['order'])]}
                 for k, p in properties.items() if p['order']]
        weapons[identity] = {'id': identity, 'name': english['#w_' + identity + '#'],
            'description': english['w_' + identity + 'desc'],
            'tooltip': english['w_' + identity + '_tooltip'],
            'sourceClass': SIEGE + 'weapons/' + class_name + '.as',
            'initialLevel': 0, 'initialQuantity': 0, 'maxLevel': 10,
            'levels': levels, 'stats': sorted(stats, key=lambda value: value['order']),
            'rawProperties': properties}
    return {'schema': 1, 'sourceDisplayHz': 40, 'sourceSimulationHz': 72,
        'sourcePixelsPerNativeCell': 20, 'resourceDomain': 'inferno',
        'resourceNames': list(RESOURCE_NAMES), 'buildings': buildings, 'weapons': weapons,
        'prerequisite': {'type': 'underHall', 'sourcePseudoBuildingId': 999,
            'sourceStat': 'underhalLevel', 'minimumLevel': 1,
            'sourceDescentRequired': True, 'nativeMainYardSubstitution': None},
        'jobRules': {'oneResearchJob': True, 'oneProductionJob': True,
            'researchAndProductionCanRunTogether': True, 'oneStockedWeaponAcrossAllTypes': True,
            'labLevelMustReachTargetWeaponLevel': True, 'factoryLevelRequired': 1,
            'openHealthFraction': .5, 'openDuringBuildingUpgrade': False,
            'pauseJobOnlyWhenDestroyed': True, 'resumeAtRepairStart': True,
            'workerRequiredForWeaponJob': False, 'workerSpeedBoostApplies': False,
            'weaponLevelsSurviveLabRecycling': True, 'sourceStockLevel': 'current researched level at launch',
            'cancelRefundFraction': 1, 'cancelRefundCappedAtStorage': True,
            'nativeRefundPolicy': 'Refund the recorded paid integer amount; do not copy the source concurrent-research refund exploit.',
            'sourceSaveRemainingSeconds': 'unlockingWeapons2',
            'sourceLegacyAbsoluteSeconds': 'unlockingWeapons', 'completionAwardsXP': False},
        'shinyRules': {'freeRemainingTimeSeconds': 300,
            'timeCost': '0 when seconds<=300; otherwise min(ceil(seconds*20/3600),floor(sqrt(seconds*.8)))',
            'resourceCost': 'ceil(pow(sqrt(sum(raw resource costs)/2),.75))',
            'idleInstant': 'full raw resource Shiny plus full time Shiny; no resource debit',
            'finishActive': 'remaining time Shiny only',
            'buyMissing': 'missing raw resource Shiny only, then normal timer; validate capacity first',
            'integerDebit': 'floor each resource individually', 'rawResearchCostsPreserved': True},
        'sourceScope': 'Chaos buildings stand in the normal yard but require Under Hall progression and spend Inferno resources. Native adaptations must be separate and explicitly labeled.'}


def retain_sources(source: Path, data: Path, shared_data: Path | None = None) -> dict:
    refs = {}
    for relative in SOURCE_FILES:
        content = source_path(source, relative, shared_data).read_bytes()
        retained = 'Original/Chaos/' + relative
        destination = data / retained; destination.parent.mkdir(parents=True, exist_ok=True)
        destination.write_bytes(content)
        refs[relative] = {'file': retained, 'sha256': hashlib.sha256(content).hexdigest(), 'bytes': len(content)}
    for relative, retained in SHARED_SOURCES.items():
        content = source_path(source, relative, shared_data).read_bytes()
        path = (shared_data or data) / retained
        if path.read_bytes() != content:
            raise ValueError('Shared original Chaos evidence differs: ' + relative)
        refs[relative] = {'file': retained, 'sha256': hashlib.sha256(content).hexdigest(),
            'bytes': len(content), 'shared': True}
    return refs


def prepare_chaos_rules(source: Path, data: Path, shared_data: Path | None = None) -> dict:
    result = read_chaos_rules(source, shared_data)
    result['sourceFiles'] = retain_sources(source, data, shared_data)
    data.mkdir(parents=True, exist_ok=True)
    (data / 'chaos-rules.json').write_text(json.dumps(result, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', required=True, type=Path)
    parser.add_argument('--project', type=Path, default=Path(__file__).resolve().parents[1])
    args = parser.parse_args()
    result = prepare_chaos_rules(args.source, args.project / 'Plugins/BackyardMMO/Content/Data')
    print('Prepared original Chaos rules: 11 building levels, 30 weapon levels and 60 price rows.')
