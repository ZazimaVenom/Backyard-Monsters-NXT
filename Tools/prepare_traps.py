#!/usr/bin/env python3
"""Extract the two original overworld traps and retain byte-identical evidence.

No Flash is executed. Every selected image and sound already exists in the
source asset bundle; preparation only writes data and original source copies.
"""
from __future__ import annotations
import argparse
import hashlib
import json
from pathlib import Path
import re
import wave
from PIL import Image

TYPES = (24, 117)
YARD_FILE = 'client/scripts/YARD_PROPS.as'
ENGLISH_FILE = 'server/public/gamestage/assets/english.json'
SOURCE_FILES = (
    'client/scripts/BTRAP.as', 'client/scripts/BHEAVYTRAP.as',
    'client/scripts/BUILDING24.as', 'client/scripts/BUILDING117.as',
    'client/scripts/ParticleScorch1.as',
    'client/scripts/com/monsters/monsters/components/abilities/BlinkOnAttack.as',
    'client/scripts/com/monsters/baseBuffs/buffs/AllianceArmamentBuff.as',
)
SHARED_SOURCES = {
    YARD_FILE: 'Original/MapRoom3/' + YARD_FILE,
    ENGLISH_FILE: 'Original/Missions/' + ENGLISH_FILE,
    'client/scripts/BFOUNDATION.as': 'Original/MapRoom3/client/scripts/BFOUNDATION.as',
    'client/scripts/BASE.as': 'Original/MapRoom3/client/scripts/BASE.as',
    'client/scripts/Targeting.as': 'Original/MapRoom3/client/scripts/Targeting.as',
    'client/scripts/GLOBAL.as': 'Original/Combat/GLOBAL.as',
    'client/scripts/GRID.as': 'Original/MapRoom3/client/scripts/GRID.as',
    'client/scripts/EFFECTS.as': 'Original/Combat/EFFECTS.as',
    'client/scripts/com/monsters/pathing/PATHING.as': 'Original/MapRoom3/client/scripts/com/monsters/pathing/PATHING.as',
    'client/scripts/com/monsters/monsters/MonsterBase.as': 'Original/Combat/com/monsters/monsters/MonsterBase.as',
    'client/scripts/com/monsters/GameObject.as': 'Original/LabCombat/client/scripts/com/monsters/GameObject.as',
    'client/scripts/com/monsters/monsters/components/abilities/Invisibility.as': 'Original/LabCombat/client/scripts/com/monsters/monsters/components/abilities/Invisibility.as',
    'client/scripts/com/monsters/monsters/components/abilities/Blink.as': 'Original/LabCombat/client/scripts/com/monsters/monsters/components/abilities/Blink.as',
    'client/scripts/com/monsters/effects/ResourceBomb.as': 'Original/Catapult/client/scripts/com/monsters/effects/ResourceBomb.as',
    'client/scripts/com/monsters/baseBuffs/buffs/TowerDamageBuff.as': 'Original/MapRoom3/client/scripts/com/monsters/baseBuffs/buffs/TowerDamageBuff.as',
}


def read_trap_rules(source: Path, shared_data: Path | None = None) -> dict:
    def text(relative: str) -> str:
        path = source / relative
        if not path.is_file() and shared_data is not None and relative in SHARED_SOURCES:
            path = shared_data / SHARED_SOURCES[relative]
        return path.read_text(encoding='utf-8-sig')
    def require(relative: str, fragment: str, meaning: str) -> None:
        if fragment not in text(relative): raise ValueError('Original trap source changed: ' + meaning)

    from prepare_assets import LiteralParser
    raw = text(YARD_FILE)
    marker = re.search(r'_[A-Za-z_]+\s*:\s*Array\s*=\s*', raw)
    if not marker: raise ValueError('Original yard literal is missing')
    yard = {row['id']: row for row in LiteralParser(raw[marker.end():]).value()}
    english = json.loads(text(ENGLISH_FILE)); english = english.get('core', english)
    basic, heavy = 'client/scripts/BTRAP.as', 'client/scripts/BHEAVYTRAP.as'
    for relative, fragment, meaning in (
        (basic, '_range = 20;', 'twenty pixel trigger range'),
        (basic, 'this._retarget = 20;', 'twenty simulation ticks between scans'),
        (basic, 'if (_countdownBuild.Get() == 0 && !_fired)', 'constructed/unspent gate'),
        (basic, 'if (!this._hasTargets)', 'scan then detonate on the following tick'),
        (basic, 'Targeting.getOldStyleTargets(-1)', 'ground plus invisible attacker flags'),
        (basic, 'damage / _buildingProps.size * (_buildingProps.size - _loc4_ * 0.5)', 'source radial damage falloff'),
        (basic, 'class BTRAP extends BFOUNDATION', 'traps are not BTOWER instances'),
        ('client/scripts/BFOUNDATION.as', 'return this.damageProperty.value;', 'modifiable basic trap damage getter'),
        ('client/scripts/com/monsters/baseBuffs/buffs/TowerDamageBuff.as', 'InstanceManager.getInstancesByClass(BTOWER)', 'Stronghold tower damage excludes traps'),
        ('client/scripts/com/monsters/baseBuffs/buffs/AllianceArmamentBuff.as', 'k_DamageMultiplier:Number = 1.25;', 'separate out-of-scope Alliance trap damage buff'),
        ('client/scripts/com/monsters/baseBuffs/buffs/AllianceArmamentBuff.as', 'InstanceManager.getInstancesByClass(BTRAP)', 'Alliance buff targets the modifiable trap damage property'),
        (basic, '_mc.visible = false;', 'concealment outside build mode'),
        (basic, 'setHealth(0);', 'spent trap health'),
        (basic, 'SOUNDS.Play("trap")', 'original trap sound'),
        (basic, 'EFFECTS.Scorch(new Point(_mc.x, _mc.y + 5))', 'original scorch effect'),
        (heavy, '(_loc9_ < 10 || _loc9_ > 12)', 'heavy overworld trigger classes'),
        (heavy, '(_loc9_ < 7 || _loc9_ > 8)', 'source Inferno trigger classes'),
        (heavy, '_buildingProps.damage[0] * 0.5 / _buildingProps.size', 'half damage to nearby flying attackers'),
        (heavy, '_buildingProps.damage[0] / _buildingProps.size', 'heavy trap uses raw damage instead of property modifiers'),
        ('client/scripts/GLOBAL.as', 'SIM_STEPS_PER_MS:Number = 0.072', 'seventy-two simulation steps per second'),
        ('client/scripts/Targeting.as', '_loc14_.health > 0 && _loc14_.isTargetable', 'alive and targetable admission'),
        ('client/scripts/Targeting.as', 'int(GLOBAL.QuickDistanceSquared(param2, _loc16_))) < _loc9_', 'integer squared distance strict radius'),
        ('client/scripts/Targeting.as', '_loc2_ |= k_TARGETS_GROUND | k_TARGETS_INVISIBLE;', 'invisibility-compatible ground mask'),
        ('client/scripts/Targeting.as', 'return _loc2_ | k_TARGETS_ATTACKERS;', 'only attackers enter trap queries'),
        ('client/scripts/com/monsters/GameObject.as', 'return this.targetableStatus == 0;', 'separate targetability counter'),
        ('client/scripts/com/monsters/monsters/MonsterBase.as', 'this.invisible = true;', 'burrow visibility flag'),
        ('client/scripts/com/monsters/monsters/components/abilities/Invisibility.as', 'this.m_isInvisible = owner.invisible = true;', 'cloak visibility flag'),
        ('client/scripts/com/monsters/monsters/components/abilities/Blink.as', '++owner.targetableStatus;', 'blink targetability exclusion'),
        ('client/scripts/com/monsters/monsters/components/abilities/BlinkOnAttack.as', '++owner.targetableStatus;', 'attack blink targetability exclusion'),
        ('client/scripts/com/monsters/pathing/PATHING.as', 'Boolean(building._gridCost)', 'only explicit grid cost regions block pathing'),
        ('client/scripts/BFOUNDATION.as', 'buildingData is BTRAP && buildingData._fired', 'spent traps omitted from persistent building export'),
        ('client/scripts/BFOUNDATION.as', 'this._class != "wall" && this._class != "trap"', 'trap exclusion from ordinary building accounting'),
        ('client/scripts/BFOUNDATION.as', 'int(_loc1_.r1.Get() * 0.5)', 'completed-building recycle refund'),
        ('client/scripts/BFOUNDATION.as', 'int(_loc1_.r2.Get() * 0.5)', 'completed-building Pebbles recycle refund'),
        ('client/scripts/BFOUNDATION.as', 'int(_loc1_.r3.Get() * 0.5)', 'completed-building Putty recycle refund'),
        ('client/scripts/BFOUNDATION.as', 'int(_loc1_.r4.Get() * 0.5)', 'completed-building Goo recycle refund'),
        ('client/scripts/BFOUNDATION.as', 'if (this._lvl.Get() == 0)', 'unfinished construction full refund branch'),
        ('client/scripts/BFOUNDATION.as', 'BASE.Fund(1, int(_loc2_.r1.Get()), false, null, _loc3_)', 'recycle refund obeys storage capacity'),
        ('client/scripts/BASE.as', '_loc12_ = _loc7_[_loc11_] - _loc7_[_loc10_].Get();', 'funding clips refund to available storage'),
        ('client/scripts/com/monsters/effects/ResourceBomb.as', '_loc8_._class == "trap"', 'Catapult excludes traps'),
    ): require(relative, fragment, meaning)
    rows = []
    for identity, damage, radius, price, town_hall in ((24, 1000, 50, 1000, 2), (117, 10000, 90, 50000, 4)):
        row = yard[identity]; building_file = f'client/scripts/BUILDING{identity}.as'
        require(building_file, '_footprint = [new Rectangle(0, 0, 20, 20)]', 'one-cell original trap footprint')
        if '_gridCost =' in text(building_file): raise ValueError('Original trap unexpectedly blocks movement')
        cost = row['costs'][0]
        if (row['type'], row['damage'], row['size'], len(row['costs']), cost['time'], cost['re']) != ('trap', [damage], radius, 1, 5, [[14, 1, town_hall]]):
            raise ValueError('Original trap identity, damage, radius or prerequisites changed')
        if [cost['r1'], cost['r2'], cost['r3'], cost['r4']] != [price, price, price, 0]:
            raise ValueError('Original trap costs changed')
        name_key = row['name']; description_key = row['description']
        rows.append({'buildingType': identity, 'name': english[name_key], 'description': english[description_key],
                     'damage': row['damage'][0], 'triggerRadius': 20, 'blastRadius': row['size'],
                     'groundDamageMultiplier': 1, 'airDamageMultiplier': .5 if identity == 117 else 0,
                     'usesModifiableDamageProperty': identity == 24,
                     'receivesStrongholdTowerDamageBonus': False,
                     'triggerTypes': ['C10', 'C11', 'C12'] if identity == 117 else [],
                     'sourceInfernoTriggerTypes': ['IC7', 'IC8'] if identity == 117 else [],
                     'cost': {'twigs': cost['r1'], 'pebbles': cost['r2'], 'putty': cost['r3'], 'goo': cost['r4']},
                     'recycleRefundFraction': .5,
                     'recycleRefund': {name: int(cost[f'r{i}'] * .5) for i, name in enumerate(('twigs', 'pebbles', 'putty', 'goo'), 1)},
                     'buildSeconds': cost['time'], 'requirements': cost['re'],
                     'quantityByTownHall': row['quantity'], 'sourceNominalSize': row['size'],
                     'placementPixels': 20, 'placementCells': 1, 'sourceLabelKeys': {'name': name_key, 'description': description_key}})
    return {'schema': 1, 'sourceSimulationHz': 72, 'retargetTicks': 20, 'detonationDelayTicks': 1,
            'sourcePixelsPerNativeCell': 20, 'traps': rows,
            'combatRules': {
                'initialScanIsImmediate': True, 'rangeUsesStrictIntegerSquaredDistance': True,
                'falloffFormula': 'damage / blastRadius * (blastRadius - sqrt(int(distanceSquared)) * 0.5)',
                'queryOrigin': 'Original building art anchor, transformed from ISO into Cartesian pixels; not placement footprint center.',
                'groundTargetsIncludeInvisible': True, 'allTargetsMustBeAliveAndTargetable': True,
                'blinkUntargetableIsImmune': True, 'burrowAndGroundCloakAreEligible': True,
                'heavyAirSplashIncludesInvisible': False, 'defendingMonstersAreExcluded': True,
                'heavyTriggerRestrictionDoesNotRestrictSplashVictims': True,
                'hiddenOutsideOwnerBuildView': True, 'spentTrapExportedAsBuilding': False,
                'spentTrapAutomaticallyRepaired': False, 'replacementRequiresPaidConstruction': True,
                'catapultCanDamageTrap': False, 'blocksMonsterPathing': False,
                'placementBlocksOverlap': True, 'contributesToMainBuildingVictoryCount': False,
                'spentTrapRecycleRefund': False, 'recycleRefundClampedToStorage': True,
                'unfinishedConstructionRefundFraction': 1,
                'nativeScheduler': 'A trap-specific 72Hz fractional accumulator runs inside the existing bounded host combat step. Trap scan/detonation substeps sample current step positions; global movement/contact is not upgraded to 72Hz physics. Private scan and pending detonation phases persist through saves.',
                'sourceNoVictimEdgeCase': 'Explode always reveals and sets health to zero, but the source only sets _fired when a victim is hit. Loading any zero-health building sets _fired. The native host uses one-way consumption for any completed detonation to prevent a free repeat blast after restart.',
                'sourceModifierScope': 'Booby Trap reads damageProperty through the damage getter; Heavy Trap uses raw source damage. TowerDamageBuff enumerates BTOWER, excluding both traps. Alliance Armament modifies BTRAP damageProperty by 1.25, effective only for Booby Trap; alliance systems are not added in this update.',
                'scope': 'Overworld Booby Trap and Heavy Trap. Source Inferno trigger IDs are retained evidence, not a new Inferno mode.',
            }}


def correct_trap_catalog(buildings: list[dict], rules: dict) -> None:
    by_id = {row['id']: row for row in buildings}
    for trap in rules['traps']:
        row = by_id[trap['buildingType']]
        if len(row['levels']) != 1: raise ValueError('Trap catalog unexpectedly has upgrade levels')
        row['levels'][0]['damage'] = trap['damage']
        row['sourceNominalSize'] = trap['blastRadius']; row['size'] = trap['placementPixels']
        row['placementSizeSource'] = f"client/scripts/BUILDING{row['id']}.as: _footprint Rectangle(0,0,20,20)"


def prepare_traps(source: Path, assets: Path, data: Path, buildings: list[dict] | None = None) -> tuple[dict, dict]:
    rules = read_trap_rules(source)
    inputs = {}
    def image(relative: str) -> dict:
        authored = 'client/' + relative.removeprefix('source_client/') if relative.startswith('source_client/') else 'server/public/assets/' + relative
        raw = (assets / relative).read_bytes()
        if raw != (source / authored).read_bytes(): raise ValueError('Original trap image mismatch: ' + relative)
        with Image.open(assets / relative) as picture: width, height = picture.size
        inputs[relative] = {'source': authored, 'sha256': hashlib.sha256(raw).hexdigest(), 'bytes': len(raw), 'width': width, 'height': height}
        return {'texture': relative, 'pixelWidth': width, 'pixelHeight': height}
    art_rows = []
    for identity, directory in ((24, 'boobytrap'), (117, 'heavytrap')):
        entry = {'buildingType': identity, 'intact': image(f'buildings/{directory}/top.1.png'),
                 'spent': image(f'buildings/{directory}/top.1.destroyed.png'),
                 'shadow': image(f'buildings/{directory}/shadow.1.jpg'),
                 'menu': image(f'buildingbuttons/{identity}.jpg')}
        if identity == 24: entry['thumbnail'] = image('buildingthumbs/24.png')
        art_rows.append(entry)
    scorch = image('source_client/images/1820_ParticleScorch1_ParticleScorch1.png')
    scorch.update({'sourceClass': 'ParticleScorch1', 'sourceAnchorOffset': [0, 5], 'sourceDefaultDimensions': [200, 100],
                   'policy': 'Retained original scorch bitmap; native renderer may use a bounded local decal/plane. No invented explosion atlas.'})
    original = 'sounds/attacksounds/sound_trap.mp3'; playback = 'sounds/attacksounds/sound_trap.wav'
    raw = (assets / original).read_bytes(); wav = (assets / playback).read_bytes()
    if raw != (source / 'server/public/assets' / original).read_bytes(): raise ValueError('Original trap audio mismatch')
    with wave.open(str(assets / playback), 'rb') as stream:
        audio = {'channels': stream.getnchannels(), 'sampleRate': stream.getframerate(), 'sampleWidth': stream.getsampwidth(), 'frames': stream.getnframes()}
    sound = {'sourceId': 'trap', 'original': original, 'playback': playback,
             'sha256Original': hashlib.sha256(raw).hexdigest(), 'sha256Playback': hashlib.sha256(wav).hexdigest(), **audio}
    references = {}
    for relative in SOURCE_FILES:
        raw = (source / relative).read_bytes(); retained = 'Original/Traps/' + relative
        destination = data / retained; destination.parent.mkdir(parents=True, exist_ok=True); destination.write_bytes(raw)
        references[relative] = {'file': retained, 'sha256': hashlib.sha256(raw).hexdigest(), 'bytes': len(raw)}
    for relative, retained in SHARED_SOURCES.items():
        raw = (source / relative).read_bytes()
        if (data / retained).read_bytes() != raw: raise ValueError('Shared trap reference differs from supplied original: ' + relative)
        references[relative] = {'file': retained, 'sha256': hashlib.sha256(raw).hexdigest(), 'bytes': len(raw), 'shared': True}
    art = {'schema': 1, 'traps': art_rows, 'scorch': scorch, 'sound': sound,
           'inputs': inputs, 'sourceFiles': references, 'originalPixelsModified': False,
           'engineRenderingVerified': False, 'policy': 'Original image/MP3 bytes retained unchanged. PCM WAV is the existing source playback conversion; no media is generated by this tool.'}
    if buildings is not None: correct_trap_catalog(buildings, rules)
    data.mkdir(parents=True, exist_ok=True)
    for name, value in [('traps-rules.json', rules), ('traps-art.json', art)]:
        (data / name).write_text(json.dumps(value, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    return rules, art


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--project', type=Path, default=Path(__file__).resolve().parents[1])
    args = parser.parse_args(); plugin = args.project / 'Plugins/BackyardMMO'; data = plugin / 'Content/Data'
    catalog = json.loads((data / 'catalog.json').read_text(encoding='utf-8'))
    rules, art = prepare_traps(args.source, plugin / 'SourceAssets', data, catalog['buildings'])
    (data / 'catalog.json').write_text(json.dumps(catalog, ensure_ascii=False, indent=2), encoding='utf-8')
    print(f"Prepared {len(rules['traps'])} original trap types, {len(art['inputs'])} unchanged images and one retained sound")
