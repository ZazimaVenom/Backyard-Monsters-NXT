"""Retain and audit original timed protection, combat and worker Store products.

Only active ordinary overworld Map Room 3 products are exposed. No artwork is
rendered or edited here: product cards and worker hats are original image bytes.
"""
from __future__ import annotations

import hashlib
import json
from pathlib import Path
import re
import struct

WARFARE_CODES = ('PRO1', 'PRO2', 'PRO3', 'MOD', 'MDOD', 'MSOD', 'TOD')
TOOL_CODES = ('BST',)
EXTRA_PRODUCT_CODES = WARFARE_CODES + TOOL_CODES
MODIFIER_ROOT = 'client/scripts/com/monsters/monsters/components/modifiers/'
WORKER_SOURCE = 'server/public/assets/monsters/worker.png'
WARFARE_SOURCES = (
    'client/scripts/SPRITES.as', 'client/scripts/UI_WORKERS.as',
    'client/scripts/icon_worker.as', 'client/scripts/SWC_ALL_fla/workerIcon_433.as',
    'client/shapes/130.png', 'client/shapes/132.png',
    'client/scripts/BUILDINGINFO.as', 'client/scripts/com/monsters/monsters/MonsterBase.as',
    'server/src/controllers/base/save/handlers/purchaseHandler.ts',
    'server/src/services/base/updateMonsters.ts', WORKER_SOURCE,
) + tuple('client/scripts/' + name + '.as' for name in
          ('BUILDING20', 'BUILDING21', 'BUILDING23', 'BUILDING25', 'BUILDING115', 'BUILDING118',
           'INFERNOQUAKETOWER', 'INFERNO_CANNON_TOWER', 'INFERNO_MAGMA_TOWER', 'SpurtzCannon')) \
  + tuple(MODIFIER_ROOT + name + '.as' for name in
          ('MonsterDust', 'BeastMode', 'HyperSpeed', 'ArmorPropertyModifier', 'MultiplicationPropertyModifier', 'DivisionModifier')) \
  + tuple(f'client/shapes/{shape}.png' for shape in (411, 413, 415, 427, 435, 433, 425))


def build_store_warfare(source: Path, assets: Path, metadata) -> dict:
    # Local import shares the bounded source reader / literal validators without
    # introducing a module-import cycle with the parent product extractor.
    from prepare_store_products import source_text, require, item_literal

    read = lambda relative: source_text(source, relative)
    store, foundation = read('client/scripts/STORE.as'), read('client/scripts/BFOUNDATION.as')
    literals = read('server/src/game-data/store/storeItems.ts')
    english = json.loads(read('server/public/gamestage/assets/english.json'))
    english = english.get('core', english)
    monster = read('client/scripts/com/monsters/monsters/MonsterBase.as')
    purchase = read('server/src/controllers/base/save/handlers/purchaseHandler.ts')
    sprites = read('client/scripts/SPRITES.as')
    worker_ui = read('client/scripts/UI_WORKERS.as')

    for expression in (
        '_storeItems = storeItems;',
        '_storeData[param1].e = GLOBAL.Timestamp() + _loc3_.du;',
        'if (Boolean(_storeData.BST) && _storeData.BST.e < GLOBAL.Timestamp())',
        'GLOBAL._buildTime = 1;', 'GLOBAL._buildTime -= 0.2;',
    ):
        require(expression, store, 'timed purchase / Sharper Tools activation')
    for expression in (
        'storeData[item].e = currentTime + storeItem.du;',
        'const baseTime = save.protected > currentTime ? save.protected : currentTime;',
        'save.protected = baseTime + storeItem.du * quantity;',
    ):
        require(expression, purchase, 'server protection stacking and purchase expiry')
    for expression in (
        'tmpBuildTime -= tmpBuildTime * 0.2;',
        'tmpUpgradeTime = int(this._buildingProps.costs[this._lvl.Get()].time.Get() * GLOBAL._buildTime);',
        '_loc3_ = int(this._buildingProps.fortify_costs[this._fortification.Get()].time.Get() * GLOBAL._buildTime);',
    ):
        require(expression, foundation, 'Sharper Tools applies to newly started building work')
    for expression in ('new SpriteData("monsters/worker.png", 27, 27, 9, 19)',
                       'GetFrame(param1, _sprites.worker, param4 / 12, 1);',
                       'GetFrame(param1, _sprites.worker, param4 / 12, 0);'):
        require(expression, sprites, 'original worker hats atlas rows')
    require('if (STORE._storeData.BST) {\n                        _loc2_.mc.mcIcon.gotoAndStop(2);',
            worker_ui, 'original boosted worker HUD icon frame')

    modifiers = {}
    for name in ('MonsterDust', 'BeastMode', 'HyperSpeed'):
        raw = read(MODIFIER_ROOT + name + '.as')
        value = re.search(r'k_value:Number = ([0-9.]+);', raw)
        color = re.search(r'k_color:uint = (\d+);', raw)
        if not value or not color:
            raise ValueError(f'Original combat modifier constants missing: {name}')
        modifiers[name] = {'value': float(value.group(1)), 'color': int(color.group(1))}
    require('new MultiplicationPropertyModifier(k_value)', read(MODIFIER_ROOT + 'MonsterDust.as'), 'Monster Dust damage multiplier')
    require('new ArmorPropertyModifier(k_value)', read(MODIFIER_ROOT + 'BeastMode.as'), 'Beast Mode armor component')
    require('return 1 - (1 - param1) * (1 - multiple);', read(MODIFIER_ROOT + 'ArmorPropertyModifier.as'),
            'Beast Mode compounds remaining damage with existing armor')
    for expression in ('new DivisionModifier(k_value)', 'new MultiplicationPropertyModifier(k_value)'):
        require(expression, read(MODIFIER_ROOT + 'HyperSpeed.as'), 'Hyper Speed movement and attack delay')
    for expression in ('this.damageProperty.addModifier(MonsterDust.k_damageModifier);',
                       'armorProperty.addModifier(BeastMode.k_armorModifier);',
                       'moveSpeedProperty.addModifier(HyperSpeed.k_moveSpeedModifier);',
                       'this.attackDelayProperty.addModifier(HyperSpeed.k_attackSpeedModifier);',
                       'GLOBAL._attackerMonsterOverdrive.Get() >= GLOBAL.Timestamp()',
                       'new GlowFilter(_loc1_, 1, 7, 7, 6, 1)'):
        require(expression, monster, 'combat buffs / original presentation')
    tower = read('client/scripts/BUILDING20.as')
    tower_power = re.search(r'GLOBAL\._towerOverdrive\.Get\(\) >= GLOBAL\.Timestamp\(\)\)\s*\{\s*_loc3_ = ([0-9.]+);', tower)
    if not tower_power:
        raise ValueError('Original Tower Overdrive multiplier missing')
    tower_multiplier = float(tower_power.group(1))
    require('_building._type != 22', read('client/scripts/BUILDINGINFO.as'), 'Tower Overdrive excludes the monster bunker')

    effect_types = {'MOD': 'monsterDamage', 'MDOD': 'monsterDefense', 'MSOD': 'monsterSpeed',
                    'TOD': 'towerDamage', 'BST': 'builderBoost'}
    multipliers = {'MOD': modifiers['MonsterDust']['value'], 'MDOD': 1 - modifiers['BeastMode']['value'],
                   'MSOD': modifiers['HyperSpeed']['value'], 'TOD': tower_multiplier, 'BST': 0.8}
    expected_modifiers = {'MonsterDust': (1.25, 13421568), 'BeastMode': (0.3, 255), 'HyperSpeed': (1.5, 16711680)}
    if any((modifiers[key]['value'], modifiers[key]['color']) != value for key, value in expected_modifiers.items()):
        raise ValueError('Original combat modifier constants changed; re-audit before publishing')
    if tower_multiplier != 1.25:
        raise ValueError('Original Tower Overdrive multiplier changed; re-audit before publishing')
    rows = []
    for code in EXTRA_PRODUCT_CODES:
        literal = item_literal(literals, code)
        suffix = '2' if code.startswith('PRO') or code == 'BST' else ''
        title_key, desc_key = f'str_code_{code.lower()}_title{suffix}', f'str_code_{code.lower()}_body{suffix}'
        require(f'storeItemObject.t = KEYS.Get("{title_key}");', store, f'{code} original title')
        require(f'storeItemObject.d = KEYS.Get("{desc_key}");', store, f'{code} original description')
        description = english[desc_key].strip()
        entry = metadata(code, 0 if code == 'BST' else 3)
        entry.update({'kind': 'protection' if code.startswith('PRO') else 'tools' if code == 'BST' else 'combat',
                      'name': english[title_key], 'description': description,
                      'price': literal['price'], 'durationSeconds': literal['du'],
                      'sourceTitleKey': title_key, 'sourceDescriptionKey': desc_key,
                      'sourceDescription': english[desc_key], 'sourceCatalogTitle': literal['t'],
                      'sourceCatalogDescription': literal['d'],
                      'sourceIncrementing': literal['i'], 'sourceAnalytics': literal['a']})
        if code in multipliers:
            entry.update({'effectType': effect_types[code], 'multiplier': multipliers[code]})
        if code == 'MOD':
            # Keep the timer actually used by both client and server. Neither
            # the stale TS "1h" nor the active translation's "24h" equals it.
            if literal['du'] != 84600 or '24 hours' not in description:
                raise ValueError('Monster Dust duration/text discrepancy changed; re-audit before publishing')
            entry['description'] = description.replace('24 hours', '23 hours 30 minutes')
            entry['durationTextCorrection'] = 'Actual server storeItems.du is 84600 seconds; active localization says 24 hours and obsolete catalog description says 1h.'
        elif code == 'MDOD':
            entry['damageTakenMultiplier'] = multipliers[code]
        elif code == 'BST':
            entry['durationMultiplier'] = multipliers[code]
        if code in ('MOD', 'MDOD', 'MSOD'):
            entry['sourceGlowColor'] = modifiers[{'MOD': 'MonsterDust', 'MDOD': 'BeastMode', 'MSOD': 'HyperSpeed'}[code]]['color']
        rows.append(entry)

    worker_bytes = (assets / 'monsters/worker.png').read_bytes()
    if worker_bytes != (source / WORKER_SOURCE).read_bytes() or worker_bytes[:8] != b'\x89PNG\r\n\x1a\n':
        raise ValueError('Retained worker artwork differs from original PNG')
    if struct.unpack_from('>II', worker_bytes, 16) != (810, 54):
        raise ValueError('Original worker atlas dimensions changed')
    hud_art = worker_hud_art(source, assets)
    return {
        'products': rows,
        'protectionRules': {
            'codes': ['PRO1', 'PRO2', 'PRO3'], 'homeYardOnly': True,
            'stackFormula': 'max(currentProtectionExpiry, now) + purchasedDuration',
            'productExpiryFormula': 'now + purchasedDuration', 'sameActiveCodeRebuy': False,
            'differentCodesStackProtection': True, 'removedOnHostileAction': True,
            'sourceProductExpiryCleanupMissing': True,
            'serverBoundaryAdaptation': 'NXT removes expired purchase records at equality and clears protection purchases when the player breaks protection.',
            'serverMaximumStackSeconds': 31536000,
        },
        'combatBoostRules': {
            'codes': ['MOD', 'MDOD', 'MSOD', 'TOD'], 'homeYardOnlyPurchase': True,
            'sameActiveCodeRebuy': False, 'distinctMonsterEffectsCombine': True,
            'monsterDamageMultiplier': multipliers['MOD'], 'monsterDamageTakenMultiplier': multipliers['MDOD'],
            'monsterMoveSpeedMultiplier': multipliers['MSOD'], 'monsterAttackDelayDivisor': multipliers['MSOD'],
            'towerDamageMultiplier': tower_multiplier, 'sourceInfoExcludedBuildingTypes': [22],
            'supportedTowerBuildingTypes': [20, 21, 23, 25, 115, 118, 129, 130, 132, 136, 137],
            'nativeExcludedBuildingTypes': [22, 24, 117, 128, 138, 139, 140],
            'monsterDefenseFormula': 'damageTakenAfterExistingArmor * 0.7',
            'monsterScope': ['home defenders', 'deployed attacking monsters'],
            'sourceTowerEffectActivation': 'expiresAt >= currentTime', 'serverActiveCondition': 'expiresAt > currentTime',
            'sourceGlowColorCombination': 'bitwise OR', 'sourceGlowBlurPixels': [7, 7],
            'sourceGlowStrength': 6, 'sourceGlowQuality': 1,
        },
        'builderBoostRules': {
            'code': 'BST', 'durationMultiplier': 0.8, 'headStartFraction': 0.2,
            'newJobsOnly': True, 'appliesTo': ['construction', 'upgrade', 'fortification'],
            'doesNotApplyTo': ['existing jobs', 'repair', 'research', 'monster training', 'mushroom clearing'],
            'sameActiveCodeRebuy': False, 'sourceDurationRounding': 'truncate positive duration * 0.8 to integer seconds',
            'workerArt': {'texture': 'monsters/worker.png', 'source': WORKER_SOURCE,
                          'sha256': hashlib.sha256(worker_bytes).hexdigest(), 'bytes': len(worker_bytes),
                          'textureWidth': 810, 'textureHeight': 54, 'frameWidth': 27, 'frameHeight': 27,
                          'directions': 30, 'normalRow': 0, 'boostedRow': 1, 'temporalAnimation': False,
                          'sourceHudNormalFrame': 1, 'sourceHudBoostedFrame': 2, **hud_art},
        },
    }


def worker_hud_art(source: Path, assets: Path) -> dict:
    """Resolve the original two worker-icon frames rather than guess a tint."""
    from prepare_store_products import SWF_SOURCE, swf_tags
    import zlib
    raw = (source / SWF_SOURCE).read_bytes()
    if len(raw) < 12 or raw[:3] not in (b'FWS', b'CWS'):
        raise ValueError('Unsupported or truncated original worker icon SWF')
    data = raw if raw[:3] == b'FWS' else raw[:8] + zlib.decompress(raw[8:])
    if len(data) != struct.unpack_from('<I', data, 4)[0]:
        raise ValueError('Original worker icon SWF length mismatch')
    start = 8 + (5 + 4 * (data[8] >> 3) + 7) // 8 + 4
    symbols, sprites = {}, {}
    for tag, body in swf_tags(data, start):
        if tag == 39:
            sprites[struct.unpack_from('<H', body)[0]] = body[4:]
        elif tag == 76:
            count, = struct.unpack_from('<H', body)
            offset = 2
            for _ in range(count):
                identity, = struct.unpack_from('<H', body, offset)
                end = body.index(b'\0', offset + 2)
                symbols[body[offset + 2:end].decode('utf-8')] = identity
                offset = end + 1
    name = 'SWC_ALL_fla.workerIcon_433'
    identity = symbols.get(name)
    if identity not in sprites:
        raise ValueError('Original worker icon symbol missing')
    display, frames = {}, []
    for tag, body in swf_tags(sprites[identity]):
        if tag == 26:
            flags, depth = struct.unpack_from('<BH', body)
            if flags & 2:
                display[depth] = struct.unpack_from('<H', body, 3)[0]
        elif tag == 28:
            display.pop(struct.unpack_from('<H', body)[0], None)
        elif tag == 1:
            frames.append(display.copy())
        elif tag in (4, 5, 70, 94):
            raise ValueError('Original worker icon placement encoding changed')
    if identity != 133 or frames != [{1: 130}, {1: 132}]:
        raise ValueError('Original normal/yellow worker icon frames changed')
    inputs = {}
    for frame, shape in enumerate((130, 132), 1):
        relative = f'source_client/shapes/{shape}.png'
        original = f'client/shapes/{shape}.png'
        contents = (assets / relative).read_bytes()
        if contents != (source / original).read_bytes() or contents[:8] != b'\x89PNG\r\n\x1a\n':
            raise ValueError('Retained worker HUD icon differs from the original PNG')
        inputs[relative] = {'source': original, 'frame': frame, 'depth': 1, 'shape': shape,
                            'sha256': hashlib.sha256(contents).hexdigest(), 'bytes': len(contents),
                            'width': struct.unpack_from('>I', contents, 16)[0],
                            'height': struct.unpack_from('>I', contents, 20)[0]}
    return {'sourceHudSymbol': name, 'sourceHudSymbolId': identity,
            'hudNormalTexture': 'source_client/shapes/130.png',
            'hudBoostedTexture': 'source_client/shapes/132.png', 'hudInputs': inputs}
