"""Read original surface and Inferno store products and their already retained Flash art.

This module reads literals and SWF frame labels; it does not execute Flash,
render replacement art, or modify SourceAssets. Runtime prices remain subject
to the authoritative server's current resource capacity and purchase revision.
"""
from __future__ import annotations

import hashlib
import json
from pathlib import Path
import re
import struct
import zlib

from prepare_store_warfare import EXTRA_PRODUCT_CODES, WARFARE_CODES, WARFARE_SOURCES, build_store_warfare


RESOURCE_CODES = tuple(f'BR{resource}{size}' for resource in range(1, 5) for size in range(1, 4))
OVERDRIVE_CODES = ('HOD', 'HOD2', 'HOD3')
PRODUCTION_REPAIR_CODES = ('POD', 'FIX')
OVERWORLD_PRODUCT_CODES = RESOURCE_CODES + OVERDRIVE_CODES + PRODUCTION_REPAIR_CODES + EXTRA_PRODUCT_CODES
INFERNO_RESOURCE_CODES = tuple(code + 'I' for code in RESOURCE_CODES)
INFERNO_OVERDRIVE_CODES = ('HODI', 'HOD2I', 'HOD3I')
INFERNO_PRODUCT_CODES = INFERNO_RESOURCE_CODES + INFERNO_OVERDRIVE_CODES + ('TODI', 'ENLI', 'BIP')
PRODUCT_CODES = OVERWORLD_PRODUCT_CODES + INFERNO_PRODUCT_CODES
SWF_SOURCE = 'client/scripts/_assets/assets.swf'
PRODUCT_SOURCES = (
    'client/scripts/BUILDING13.as', 'client/scripts/STOREPOPUP.as',
    'client/scripts/STOREITEM.as', 'client/scripts/store_icon_CLIP.as',
    'client/scripts/BRESOURCE.as', SWF_SOURCE,
) + tuple(f'client/shapes/{shape}.png' for shape in range(381, 410, 2)) + ('client/shapes/366.png',) + WARFARE_SOURCES + tuple(f'client/shapes/{shape}.png' for shape in tuple(range(437, 466, 2)) + (471, 379, 364))


def source_text(source: Path, relative: str) -> str:
    return (source / relative).read_text(encoding='utf-8-sig')


def require(expression: str, source: str, description: str) -> None:
    if expression not in source:
        raise ValueError(f'Source store rule changed: {description}')


def swf_tags(data: bytes, start: int = 0):
    """Yield bounded SWF records, rejecting truncated data rather than guessing."""
    offset = start
    while offset < len(data):
        if offset + 2 > len(data):
            raise ValueError('Truncated SWF tag header')
        header, = struct.unpack_from('<H', data, offset)
        offset += 2
        tag, length = header >> 6, header & 63
        if length == 63:
            if offset + 4 > len(data):
                raise ValueError('Truncated SWF long tag header')
            length, = struct.unpack_from('<I', data, offset)
            offset += 4
        if offset + length > len(data):
            raise ValueError('Truncated SWF tag payload')
        yield tag, data[offset:offset + length]
        offset += length
        if tag == 0:
            return


def original_store_icons(raw: bytes) -> dict:
    """Resolve product frame labels to their actual middle-layer shape IDs."""
    if len(raw) < 12 or raw[:3] not in (b'FWS', b'CWS'):
        raise ValueError('Unsupported or truncated original SWF')
    data = raw if raw[:3] == b'FWS' else raw[:8] + zlib.decompress(raw[8:])
    declared_length, = struct.unpack_from('<I', data, 4)
    if len(data) != declared_length:
        raise ValueError('Original SWF length mismatch')
    rect_bits = data[8] >> 3
    header_end = 8 + (5 + 4 * rect_bits + 7) // 8 + 4
    symbols, sprites, shapes = {}, {}, set()
    for tag, body in swf_tags(data, header_end):
        if tag in (2, 22, 32, 83):
            shapes.add(struct.unpack_from('<H', body)[0])
        elif tag == 39:
            identity, = struct.unpack_from('<H', body)
            sprites[identity] = body[4:]
        elif tag == 76:
            count, = struct.unpack_from('<H', body)
            offset = 2
            for _ in range(count):
                identity, = struct.unpack_from('<H', body, offset)
                end = body.index(b'\0', offset + 2)
                symbols[body[offset + 2:end].decode('utf-8')] = identity
                offset = end + 1
    symbol = symbols.get('store_icon_CLIP')
    if symbol not in sprites:
        raise ValueError('Original store_icon_CLIP symbol missing')
    display, labels, frames = {}, {}, []
    for tag, body in swf_tags(sprites[symbol]):
        if tag == 26:  # PlaceObject2: only depth and optional character are needed.
            flags, depth = struct.unpack_from('<BH', body)
            if flags & 2:
                display[depth] = struct.unpack_from('<H', body, 3)[0]
        elif tag == 28:
            display.pop(struct.unpack_from('<H', body)[0], None)
        elif tag == 43:
            labels[body.split(b'\0', 1)[0].decode('utf-8')] = len(frames)
        elif tag == 1:
            frames.append(display.copy())
        elif tag in (4, 5, 70, 94):
            raise ValueError('Original store icon placement encoding changed')
    result = {}
    for code in PRODUCT_CODES:
        frame_index = labels.get(code)
        if frame_index is None or frame_index >= len(frames):
            raise ValueError(f'Original store icon label missing: {code}')
        shape = frames[frame_index].get(2)
        if shape not in shapes:
            raise ValueError(f'Original store icon middle layer is not a shape: {code}')
        result[code] = {'symbol': symbol, 'frame': frame_index + 1, 'shape': shape, 'depth': 2}
    return result


def item_literal(raw: str, code: str) -> dict:
    match = re.search(r'^\s{2}' + re.escape(code) + r':\s*\{([^{}]+)\}', raw, re.M)
    if not match:
        raise ValueError(f'Original store item missing: {code}')
    body, result = match.group(1), {}
    for name in ('t', 'd'):
        match = re.search(r'\b' + name + r':\s*("(?:\\.|[^"\\])*")', body)
        if not match:
            raise ValueError(f'Unsupported store string literal: {code}.{name}')
        result[name] = json.loads(match.group(1))
    for name in ('du', 'i', 'a'):
        match = re.search(r'\b' + name + r':\s*(\d+)\s*[,}]', body + '}')
        if not match:
            raise ValueError(f'Unsupported store integer literal: {code}.{name}')
        result[name] = int(match.group(1))
    match = re.search(r'\bc:\s*\[\s*(\d+)\s*\]', body)
    if not match:
        raise ValueError(f'Expected single original store price: {code}')
    result['price'] = int(match.group(1))
    return result


def build_store_products(source: Path, assets: Path) -> dict:
    store = source_text(source, 'client/scripts/STORE.as')
    hatchery = source_text(source, 'client/scripts/BUILDING13.as')
    collector = source_text(source, 'client/scripts/BRESOURCE.as')
    foundation = source_text(source, 'client/scripts/BFOUNDATION.as')
    base = source_text(source, 'client/scripts/BASE.as')
    global_source = source_text(source, 'client/scripts/GLOBAL.as')
    english = json.loads(source_text(source, 'server/public/gamestage/assets/english.json'))
    english = english.get('core', english)
    literals = source_text(source, 'server/src/game-data/store/storeItems.ts')
    swf = (source / SWF_SOURCE).read_bytes()
    icons = original_store_icons(swf)
    for expression, description in (
        ('Math.ceil(Math.pow(Math.sqrt(reourceMax / 2), 0.75))', 'resource price'),
        ('BASE.Fund(int(param1.substr(2, 1)), Math.ceil(_loc6_));', 'resource grant ceiling'),
        ('BASE.PointsAdd(Math.ceil(_loc6_ * 0.3));', 'resource XP on raw quantity'),
        ('item.substr(0, 3) == "HOD" && !GLOBAL._bHatchery', 'Hatchery prerequisite'),
        ('_loc23_.mcIcon.gotoAndStop(item);', 'store icon frame selection'),
    ):
        require(expression, store, description)
    require('_countdownProduce.Add(-GLOBAL._hatcheryOverdrivePower.Get() * param1);', hatchery,
            'overdrive applies to Hatchery production work')
    group_line = next((line for line in store.splitlines()
                       if '_grouping = [[["BEW"' in line and '"BR11I"' not in line), '')
    if not group_line:
        raise ValueError('Original ordinary overworld store grouping missing')
    groups = re.findall(r'\[\[((?:"[A-Z0-9]+",?\s*)+)\]\]', group_line)
    groups = [re.findall(r'"([A-Z0-9]+)"', group) for group in groups]
    if len(groups) != 3 or tuple(groups[1][:12]) != RESOURCE_CODES:
        raise ValueError('Original resource store order changed')
    warfare = re.search(r'isInMapRoom3 \? \[((?:"[A-Z0-9]+",?\s*)+)\]', group_line)
    if not warfare or tuple(re.findall(r'"([A-Z0-9]+)"', warfare.group(1))) != WARFARE_CODES:
        raise ValueError('Original active Map Room 3 Protection store order changed')
    groups.append(list(WARFARE_CODES))
    category_keys = ('str_construction', 'str_resources', 'str_speedups', 'str_protection')
    resource_keys = re.search(r'_resourceNames = \[(.*?)\];', global_source)
    if not resource_keys:
        raise ValueError('Original resource localization keys missing')
    resource_keys = json.loads('[' + resource_keys.group(1) + ']')[:4]
    products, art_inputs = [], {}

    def metadata(code: str, category: int, source_groups=None) -> dict:
        icon = icons[code]
        texture = f"source_client/shapes/{icon['shape']}.png"
        contents = (assets / texture).read_bytes()
        original = (source / f"client/shapes/{icon['shape']}.png").read_bytes()
        if original != contents:
            raise ValueError(f'Retained store artwork differs from the original: {texture}')
        if contents[:8] != b'\x89PNG\r\n\x1a\n':
            raise ValueError(f'Original store icon is not PNG: {texture}')
        width, height = struct.unpack_from('>II', contents, 16)
        if (width, height) != (71, 71):
            raise ValueError(f'Original 70-pixel Flash store icon bounds changed: {texture}')
        art_inputs[texture] = {'sha256': hashlib.sha256(contents).hexdigest(),
                               'bytes': len(contents), 'width': width, 'height': height,
                               'source': f"client/shapes/{icon['shape']}.png"}
        return {'code': code, 'texture': texture, 'categoryIndex': category,
                'category': english[category_keys[category]],
                'order': (groups if source_groups is None else source_groups)[category].index(code), 'sourceIcon': icon}

    for index, key in enumerate(resource_keys):
        resource = english[key]
        for size, fraction in ((1, 0.1), (2, 0.5), (3, None)):
            code = f'BR{index + 1}{size}'
            # Server item names/prices are placeholders; STORE.Setup calculates
            # the localized quote from the current capacity and stored amount.
            item_literal(literals, code)
            entry = metadata(code, 1)
            if fraction is not None:
                require('reourceMax = BASE._resources["r" + resourceIndex + "max"] * ' + str(fraction) + ';',
                        store, f'{code} raw capacity fraction')
                gate = ('BASE._resources["r" + resourceIndex].Get() + BASE._resources["r" + '
                        f'resourceIndex + "max"] * {fraction} < BASE._resources["r" + resourceIndex + "max"]')
                require(gate, store, f'{code} strict capacity gate')
                name = english['str_top_extra'].replace('#v1#', '{quantity}').replace('#v2#', resource)
                desc_key = 'str_top_10pct' if size == 1 else 'str_top_50pct'
                desc = english[desc_key].replace('#v1#', resource).replace('#v2#', resource).replace('#v3#', '{total}')
                no_room = english[desc_key + '_noroom'].replace('#v1#', resource)
                fallback_name = name.replace('{quantity}', f'{int(fraction * 100)}%')
                fallback_desc = desc.replace('{total}', 'the updated amount')
            else:
                require('BASE._resources["r" + resourceIndex + "max"] > BASE._resources["r" + resourceIndex].Get()', store,
                        'fill capacity gate')
                require('reourceMax = BASE._resources["r" + resourceIndex + "max"] - BASE._resources["r" + resourceIndex].Get();',
                        store, 'fill raw quantity')
                name = english['str_top_fill_label'].replace('#v1#', resource)
                desc = english['str_top_fill'].replace('#v1#', '{quantity}').replace('#v2#', resource)
                no_room = english['str_resourcesfull'].replace('#v1#', resource)
                fallback_name, fallback_desc = name, desc.replace('{quantity}', 'enough')
            entry.update({'kind': 'resource', 'name': fallback_name, 'description': fallback_desc,
                          'nameTemplate': name, 'descriptionTemplate': desc, 'noRoomDescription': no_room,
                          'resource': index, 'resourceName': resource, 'resourceNameKey': key,
                          'mode': 'fill' if fraction is None else 'fraction', 'fraction': fraction})
            products.append(entry)
    for code in OVERDRIVE_CODES:
        literal = item_literal(literals, code)
        power = re.search(r'if \(_storeData\.' + code + r'\)\s*\{[^}]*?_hatcheryOverdrivePower.Set\((\d+)\)', store)
        if not power:
            raise ValueError(f'Original overdrive multiplier missing: {code}')
        title_key, desc_key = f'str_code_{code.lower()}_title2', f'str_code_{code.lower()}_body2'
        require(f'storeItemObject.t = KEYS.Get("{title_key}");', store, f'{code} title localization')
        require(f'storeItemObject.d = KEYS.Get("{desc_key}");', store, f'{code} description localization')
        entry = metadata(code, 2)
        entry.update({'kind': 'overdrive', 'name': english[title_key], 'description': english[desc_key],
                      'price': literal['price'], 'durationSeconds': literal['du'], 'multiplier': int(power.group(1)),
                      'sourceTitleKey': title_key, 'sourceDescriptionKey': desc_key,
                      'sourceIncrementing': literal['i'], 'sourceAnalytics': literal['a']})
        products.append(entry)
    # These two original labels deliberately resolve to the same hammer/pick
    # artwork in the shipped Flash timeline. Never substitute a guessed icon.
    pod = item_literal(literals, 'POD')
    pod_power = re.search(r'if \(Boolean\(_storeData\.POD\) && _storeData\.POD\.e > GLOBAL\.Timestamp\(\)\)\s*\{[^}]*?_harvesterOverdrivePower.Set\((\d+)\)', store)
    if not pod_power:
        raise ValueError('Original production overdrive multiplier/expiry gate missing')
    multiplier = int(pod_power.group(1))
    require('_storeItems.POD.t = KEYS.Get("store_pod_title");', store, 'Production Overdrive title')
    require('_storeItems.POD.d = KEYS.Get("store_pod_desc");', store, 'Production Overdrive description')
    require('_stored.Set(Math.min(_stored.Get() + (this.productionValue * totalIterations), this.productionCapacity));', collector,
            'production overdrive funds completed collector batches within capacity')
    production_value = collector.split('public function get productionValue():int {', 1)[1].split('return this.productionRateProperty.value;', 1)[0]
    require('_loc1_ *= GLOBAL._harvesterOverdrivePower.Get();', production_value,
            'production overdrive multiplies batch value rather than countdown')
    require('this._animTick += GLOBAL._harvesterOverdrivePower.Get();', foundation,
            'production overdrive animation cadence')
    empire = base.split('public static function getEmpireResources(param1:int):Number {', 1)[1].split('\n        }', 1)[0]
    require('_loc2_ = GLOBAL._harvesterOverdrivePower.Get();', empire, 'production overdrive applies to empire income')
    require('return _GIP["r" + param1].Get() * 360 * _loc2_;', empire, 'production overdrive empire income formula')
    for resource in range(1, 5):
        require(f'_resources.r{resource}Rate *= GLOBAL._harvesterOverdrivePower.Get();', base,
                'production overdrive displayed resource rate')
    entry = metadata('POD', 2)
    entry.update({'kind': 'production', 'name': english['store_pod_title'], 'description': english['store_pod_desc'],
                  'price': pod['price'], 'durationSeconds': pod['du'], 'multiplier': multiplier,
                  'sourceTitleKey': 'store_pod_title', 'sourceDescriptionKey': 'store_pod_desc',
                  'sourceIncrementing': pod['i'], 'sourceAnalytics': pod['a']})
    products.append(entry)

    repair = item_literal(literals, 'FIX')
    require('if (_loc7_._repairing) {', store, 'Repair All counts repairing buildings')
    require('if (_loc7_._repairTime > 300) {', store, 'Repair All free five-minute threshold')
    require('_loc4_ += _loc7_._repairTime;', store, 'Repair All sums long repair times')
    require('_storeItems.FIX.c = [GetTimeCost(_loc4_) + _loc5_ * 10];', store, 'Repair All time quote and per-building surcharge')
    require('_storeItems.FIX.d = KEYS.Get("desc_repairbdgs", {"v1": _repairCount});', store, 'Repair All dynamic count description')
    require('_storeItems.FIX.t = KEYS.Get("str_repairbdgs");', store, 'Repair All title')
    repair_purchase = store.rsplit('if (param1 == "FIX") {', 1)[1].split('if (param1 == "HAMS")', 1)[0]
    for expression in ('InstanceManager.getInstancesByClass(BFOUNDATION)', 'if (_loc21_.health < _loc21_.maxHealth)',
                       '_loc21_.setHealth(_loc21_.maxHealth);', '_loc21_.Repaired();'):
        require(expression, repair_purchase, 'Repair All purchase applies original health/repair completion')
    entry = metadata('FIX', 2)
    entry.update({'kind': 'repair', 'name': english['str_repairbdgs'],
                  'description': english['desc_repairbdgs'].replace('#v1# ', ''),
                  'descriptionTemplate': english['desc_repairbdgs'].replace('#v1#', '{count}'),
                  'sourceTitleKey': 'str_repairbdgs', 'sourceDescriptionKey': 'desc_repairbdgs',
                  'sourceIncrementing': repair['i'], 'sourceAnalytics': repair['a']})
    products.append(entry)
    warfare = build_store_warfare(source, assets, metadata)
    products.extend(warfare.pop('products'))
    # Inferno uses the original separate catalog, resource names, and SWF labels.
    # Shared codes already have metadata above. Keep all surface entries byte-for-byte
    # equivalent so adding the Inferno shop cannot change an established card.
    require('if (Boolean(GLOBAL._bStore) || !BASE.isMainYard)', store, 'Inferno store bypasses surface building gate')
    require('if (!BASE.isMainYard || GLOBAL._bStore._canFunction || param4)', store, 'Inferno store bypasses surface damage gate')
    inferno_line = next((line for line in store.splitlines() if '_grouping = [[["ENLI"' in line), '')
    inferno_groups = [re.findall(r'"([A-Z0-9]+)"', group) for group in
                      re.findall(r'\[\[((?:"[A-Z0-9]+",?\s*)+)\]\]', inferno_line)]
    inferno_warfare = re.search(r'isInMapRoom3 \? \[((?:"[A-Z0-9]+",?\s*)+)\]', inferno_line)
    if len(inferno_groups) != 3 or not inferno_warfare:
        raise ValueError('Original Inferno store grouping missing')
    inferno_groups.append(re.findall(r'"([A-Z0-9]+)"', inferno_warfare.group(1)))
    if tuple(inferno_groups[1][:12]) != INFERNO_RESOURCE_CODES or inferno_groups[3] != ['PRO1', 'PRO2', 'PRO3', 'TODI']:
        raise ValueError('Original Inferno active Map Room 3 product order changed')
    match = re.search(r'iresourceNames:Array = \[(.*?)\];', global_source)
    if not match:
        raise ValueError('Original Inferno resource localization keys missing')
    inferno_keys = json.loads('[' + match.group(1) + ']')[:4]
    for index, key in enumerate(inferno_keys):
        resource = english[key]
        for size, fraction in ((1, 0.1), (2, 0.5), (3, None)):
            code = f'BR{index + 1}{size}I'
            item_literal(literals, code)
            entry = metadata(code, 1, inferno_groups)
            if fraction is not None:
                require('iResourceMax = BASE._iresources["r" + resourceIndex + "max"] * ' + str(fraction) + ';', store, f'{code} Inferno fraction')
                require('BASE._iresources["r" + resourceIndex].Get() + BASE._iresources["r" + resourceIndex + "max"] * ' + str(fraction) + ' < BASE._iresources["r" + resourceIndex + "max"]', store, f'{code} Inferno strict capacity gate')
                name = english['str_top_extra'].replace('#v1#', '{quantity}').replace('#v2#', resource)
                desc_key = 'str_top_10pct' if size == 1 else 'str_top_50pct'
                desc = english[desc_key].replace('#v1#', resource).replace('#v2#', resource).replace('#v3#', '{total}')
                no_room = english[desc_key + '_noroom'].replace('#v1#', resource)
                fallback_name = name.replace('{quantity}', f'{int(fraction * 100)}%')
                fallback_desc = desc.replace('{total}', 'the updated amount')
            else:
                require('iResourceMax = BASE._iresources["r" + resourceIndex + "max"] - BASE._iresources["r" + resourceIndex].Get();', store, 'Inferno fill quantity')
                name = english['str_top_fill_label'].replace('#v1#', resource)
                desc = english['str_top_fill'].replace('#v1#', '{quantity}').replace('#v2#', resource)
                no_room = english['str_resourcesfull'].replace('#v1#', resource)
                fallback_name, fallback_desc = name, desc.replace('{quantity}', 'enough')
            entry.update({'kind': 'resource', 'name': fallback_name, 'description': fallback_desc,
                          'nameTemplate': name, 'descriptionTemplate': desc, 'noRoomDescription': no_room,
                          'resource': index, 'resourceName': resource, 'resourceNameKey': key,
                          'mode': 'fill' if fraction is None else 'fraction', 'fraction': fraction,
                          'resourceDomain': 'inferno', 'requiresInfernoUnlock': True})
            products.append(entry)
    for code in INFERNO_OVERDRIVE_CODES:
        literal = item_literal(literals, code)
        power = re.search(r'if \(_storeData\.' + code + r'\)\s*\{[^}]*?_hatcheryOverdrivePower.Set\((\d+)\)', store)
        if not power:
            raise ValueError(f'Original Inferno overdrive multiplier missing: {code}')
        title_key, desc_key = f'str_code_{code.lower()}_title2', f'str_code_{code.lower()}_body2'
        require(f'storeItemObject.t = KEYS.Get("{title_key}");', store, f'{code} title localization')
        require(f'storeItemObject.d = KEYS.Get("{desc_key}");', store, f'{code} description localization')
        entry = metadata(code, 2, inferno_groups)
        entry.update({'kind': 'overdrive', 'name': english[title_key], 'description': english[desc_key],
                      'price': literal['price'], 'durationSeconds': literal['du'], 'multiplier': int(power.group(1)),
                      'sourceTitleKey': title_key, 'sourceDescriptionKey': desc_key,
                      'sourceIncrementing': literal['i'], 'sourceAnalytics': literal['a'], 'yardDomain': 'inferno'})
        products.append(entry)
    tower = item_literal(literals, 'TODI')
    require('storeItemObject.d = KEYS.Get("todi_body");', store, 'Inferno Tower Overdrive description')
    entry = metadata('TODI', 3, inferno_groups)
    entry.update({'kind': 'combat', 'name': english['str_code_tod_title'], 'description': english['todi_body'],
                  'price': tower['price'], 'durationSeconds': tower['du'], 'multiplier': warfare['combatBoostRules']['towerDamageMultiplier'],
                  'effectType': 'towerDamage', 'yardDomain': 'inferno',
                  'sourceTitleKey': 'str_code_tod_title', 'sourceDescriptionKey': 'todi_body',
                  'sourceIncrementing': tower['i'], 'sourceAnalytics': tower['a']})
    products.append(entry)
    for code, category, kind, title_key, desc_key in (
        ('ENLI', 0, 'expansion', 'str_code_enl_title2', 'str_code_enl_body2'),
        ('BIP', 1, 'packing', 'str_code_bip_title', 'str_code_bip_body2'),
    ):
        literal = re.search(r'^\s{2}' + code + r':\s*\{([^{}]+)\}', literals, re.M)
        prices = re.search(r'\bc:\s*\[([^\]]+)\]', literal.group(1)) if literal else None
        if not prices:
            raise ValueError(f'Original store tier prices missing: {code}')
        costs = [int(value.strip()) for value in prices.group(1).split(',') if value.strip()]
        entry = metadata(code, category, inferno_groups)
        entry.update({'kind': kind, 'name': english[title_key], 'description': english[desc_key],
                      'prices': costs, 'sourceTitleKey': title_key, 'sourceDescriptionKey': desc_key})
        if code == 'ENLI':
            entry['yardDomain'] = 'inferno'
        else:
            require('KEYS.Get(BASE.isInfernoMainYardOrOutpost ? "str_code_bipi_body2" : "str_code_bip_body2")', store, 'Inferno Packing description')
            entry['infernoDescription'] = english['str_code_bipi_body2']
            entry['sourceInfernoDescriptionKey'] = 'str_code_bipi_body2'
        products.append(entry)
    return {
        **warfare,
        'products': products,
        'infernoStoreRules': {'grouping': inferno_groups, 'resourceCodes': list(INFERNO_RESOURCE_CODES),
                             'overdriveCodes': list(INFERNO_OVERDRIVE_CODES), 'resourceNames': [english[key] for key in inferno_keys],
                             'packingScope': 'current owned yard', 'expansionMaximum': 5,
                             'resourceBundlesAccessibleFromSurfaceAfterUnlock': True,
                             'excludedMapRoom3Codes': ['EXHI']},
        'resourceBundleRules': {'codes': list(RESOURCE_CODES), 'resources': [english[key] for key in resource_keys],
                                'fractions': [0.1, 0.5], 'fractionAvailability': 'current + capacity * fraction < capacity',
                                'fillAvailability': 'capacity > current', 'fillQuantity': 'capacity - current',
                                'priceFormula': 'ceil(pow(sqrt(rawQuantity / 2), 0.75))',
                                'grantFormula': 'ceil(rawQuantity)', 'xpFormula': 'ceil(rawQuantity * 0.3)',
                                'priceAndXpUseUnroundedQuantity': True, 'homeYardOnly': True},
        'hatcheryOverdriveRules': {'codes': list(OVERDRIVE_CODES), 'priority': ['HOD3', 'HOD2', 'HOD'],
                                  'requiresHatchery': True, 'homeYardOnly': True, 'stacksMultipliers': False,
                                  'sameTierRebuyWhileActive': False, 'scope': 'all Hatcheries',
                                  'sourceExpiredRecordCondition': 'expiresAt < currentTime',
                                  'sourceEffectCondition': 'expiresAt - currentTime != 0',
                                  'serverActiveCondition': 'expiresAt > currentTime',
                                  'boundaryAdaptation': 'NXT removes an expired record at equality, where the source effect is already zero'},
        'productionOverdriveRules': {'code': 'POD', 'price': pod['price'], 'durationSeconds': pod['du'],
                                    'multiplier': multiplier, 'sameActiveRebuy': False,
                                    'collectorEffect': 'multiply completed batch value; retain production countdown',
                                    'collectorCapacityStillApplies': True, 'animationMultiplier': multiplier,
                                    'empireIncomeMultiplier': multiplier, 'displayedRateMultiplier': multiplier,
                                    'sourceEffectActivation': 'expiresAt > currentTime'},
        'instantRepairRules': {'code': 'FIX', 'quoteTargets': 'currently repairing buildings',
                               'freeThresholdSeconds': 300, 'paidBuildingSurcharge': 10,
                               'priceFormula': 'GetTimeCost(sum(repairTime where repairTime > 300)) + paidRepairCount * 10',
                               'purchaseTargets': 'every damaged BFOUNDATION',
                               'purchaseEffect': 'setHealth(maxHealth); Repaired()',
                               'requiresRepairingBuilding': True, 'placeholderPriceIgnored': True},
        'storeProductArt': {'source': SWF_SOURCE, 'sha256': hashlib.sha256(swf).hexdigest(),
                            'symbol': 'store_icon_CLIP', 'method': 'Unmodified original exported middle-layer store shapes; native UI supplies its surrounding card.',
                            'inputs': art_inputs},
    }
