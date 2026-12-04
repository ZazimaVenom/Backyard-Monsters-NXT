#!/usr/bin/env python3
"""Extract the original Catapult rules and unchanged art, without running Flash.

The shipped source has a Putty atlas row-stride error (81 rather than 52) and
stale armor tooltip percentages. Both original values and the corrections are
recorded; original image/audio bytes are never changed by this preparation.
"""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import re
import wave
import zlib

from PIL import Image
from prepare_mission_art import _Reader, _tags
from prepare_missions import assignment


ORDER = ('tw0', 'tw1', 'tw2', 'pb0', 'pb1', 'pb2', 'pb3', 'pu0', 'pu1', 'pu2', 'pu3')
SWF_FILE = 'client/scripts/_assets/assets.swf'
ENGLISH_FILE = 'server/public/gamestage/assets/english.json'
BOMBS_FILE = 'client/scripts/com/monsters/effects/ResourceBombs.as'
SOURCE_FILES = (
    BOMBS_FILE, 'client/scripts/com/monsters/effects/ResourceBomb.as',
    'client/scripts/com/monsters/effects/ResourceBombParticle.as',
    'client/scripts/com/monsters/monsters/components/abilities/Enrage.as',
    'client/scripts/com/monsters/monsters/components/abilities/TemporaryComponent.as',
    'client/scripts/com/monsters/monsters/components/modifiers/ArmorPropertyModifier.as',
    'client/scripts/BUILDING51.as', 'client/scripts/CATAPULTPOPUP.as',
    'client/scripts/CATAPULTPOPUP_view.as', 'client/scripts/CATAPULTITEM.as',
    'client/scripts/CATAPULTITEM_view.as', 'client/scripts/popup_catapult_mc.as',
    'client/scripts/changeCatapultBtn.as',
)
SHARED_SOURCES = {
    SWF_FILE: 'Original/Store/' + SWF_FILE,
    ENGLISH_FILE: 'Original/Missions/' + ENGLISH_FILE,
    **{relative: 'Original/MapRoom3/' + relative for relative in (
        'client/scripts/YARD_PROPS.as', 'client/scripts/BFOUNDATION.as',
        'client/scripts/ResourceOutpost.as')},
}
LABELS = {
    'twigs': 'bomb_tw_name', 'pebbles': 'bomb_pb_name', 'putty': 'bomb_pu_name',
    'twigsHeading': 'bomb_tw_name_pl', 'pebblesHeading': 'bomb_pb_name_pl',
    'puttyHeading': 'bomb_pu_name', 'fire': 'bomb_fire_btn',
    'millionShort': 'bomb_million_short', 'millionLong': 'bomb_million_long',
    'targetBuildings': 'bomb_target_buildings', 'targetMonsters': 'bomb_target_monsters',
    'requiredLevel': 'bomb_catapult_level', 'insufficientResources': 'bomb_need_resources',
    'cost': 'bomb_cost_resources', 'puttyDescription': 'bomb_pu_description',
}
UI_SHAPES = {'selectionFrame': 1733, 'popupBackground': 1736, 'popupOutline': 1738,
             'itemFrame': 1739, 'itemLabelBackground': 1740, 'imagePlaceholder': 59}
SPRITES = {60, 1735, 1737, 1742, 1743, 1747, 1748}
TEXTS = {1734, 1741, 1744, 1745, 1746}
SYMBOLS = {'CATAPULTITEM_view': 1743, 'popup_catapult_mc': 1747, 'CATAPULTPOPUP_view': 1748}


def _text(source: Path, relative: str) -> str:
    return (source / relative).read_text(encoding='utf-8-sig')


def _require(fragment: str, text: str, description: str) -> None:
    if fragment not in text:
        raise ValueError('Original Catapult source changed: ' + description)


def read_catapult_rules(source: Path, english_source: Path | None = None,
                        outpost_source: Path | None = None) -> dict:
    raw = _text(source, BOMBS_FILE)
    # Resolve only this exact localization expression to its literal key.
    # assignment rejects remaining calls, identifiers or executable expressions.
    literal_source = re.sub(r'KEYS\.Get\("(bomb_[a-z0-9_]+)"\)', r'"\1"', raw)
    props = assignment(literal_source, '_bombs =')
    if tuple(props) != ORDER:
        raise ValueError('Original eleven-bomb Catapult order changed')
    english = json.loads(_text(english_source or source, ENGLISH_FILE))
    english = english.get('core', english)
    expected = (
        (1, 10000, 1, 200, 2200), (1, 100000, 1, 200, 7000), (1, 5000000, 1, 200, 50000),
        (2, 10000, 2, 200, 2400), (2, 100000, 2, 300, 9000),
        (2, 2000000, 2, 350, 30000), (2, 10000000, 2, 400, 75000),
        (3, 10000, 3, 150, 0), (3, 100000, 3, 150, 0),
        (3, 5000000, 3, 300, 0), (3, 10000000, 3, 500, 0),
    )
    bombs = []
    for index, identity in enumerate(ORDER):
        original = props[identity]
        stats = tuple(original[key] for key in ('resource', 'cost', 'catapultLevel', 'radius', 'damage'))
        if stats != expected[index]:
            raise ValueError('Original Catapult ammunition statistics changed: ' + identity)
        name_key, description_key = original['name'], original['description']
        bombs.append({'id': identity, **original, 'name': english[name_key],
                      'description': english[description_key] if description_key else '',
                      'sourceLabelKeys': {'name': name_key, 'description': description_key}})
    for fragment, description in (
        ('if (_loc4_.resource == _loc2_.resource)', 'one ammunition family per invasion'),
        ('_loc4_.used = true;', 'spent family marking'),
        ('GLOBAL._resources["r" + _loc2_.resource].Add(-_loc2_.cost)', 'actual resource deduction'),
        ('Trigger(MAP._BUILDINGBASES, new Point(MAP._GROUND.mouseX, MAP._GROUND.mouseY), _loc2_, 2)', 'source salvo spread interval'),
    ): _require(fragment, raw, description)
    popup = _text(source, 'client/scripts/CATAPULTPOPUP.as')
    _require('waitTime = GLOBAL.Timestamp() + 1', popup, 'one second arm delay')
    damage = _text(source, 'client/scripts/com/monsters/effects/ResourceBomb.as')
    for fragment in ('this.dpp = param3.damage / this.particleCount', '_loc4_ *= 0.06',
                     '_loc4_ *= 0.9', '_loc6_._type == 114',
                     'new Enrage(this.bomb.speed, this.bomb.damageMult)'):
        _require(fragment, damage, 'active damage and Putty behavior')
    outposts = outpost_source or source
    yard_props = _text(outposts, 'client/scripts/YARD_PROPS.as')
    resource_outpost = re.search(r'"id":\s*139,([\s\S]*?)"id":\s*140,', yard_props)
    if not resource_outpost or not re.search(r'"isUntargetable":\s*true', resource_outpost[1]):
        raise ValueError('Original ResourceOutpost untargetability changed')
    _require('k_TYPE:int = 139', _text(outposts, 'client/scripts/ResourceOutpost.as'), 'ResourceOutpost identity')
    foundation = _text(outposts, 'client/scripts/BFOUNDATION.as')
    _require('if (this._buildingProps.isUntargetable)', foundation, 'untargetable building property')
    _require('targetableStatus = 1;', foundation, 'untargetable building state')
    if not re.search(r'if \(!isTargetable\)\s*\{[^}]*return 0;', foundation):
        raise ValueError('Original BFOUNDATION no-damage untargetable guard changed')
    return {
        'schema': 1, 'buildingType': 51, 'bombs': bombs,
        'ui': {**{name: english[key] for name, key in LABELS.items()},
               'title': 'Catapult', 'cancel': 'Cancel'},
        'sourceLabelKeys': LABELS,
        'combatRules': {
            'maxUsesPerResourceFamilyPerInvasion': 1, 'armDelaySeconds': 1,
            'resources': {'1': 'twigs', '2': 'pebbles', '3': 'putty'},
            'sourceRadiusFieldIsDiameter': True, 'sourcePixelsPerNativeCell': 20,
            'particleCountDamageDivisionTruncatesToInteger': True,
            'wallDamageMultiplier': 0.06, 'towerDamageMultiplier': 0.9,
            'siloDamageMultipliedByLevel': True, 'immuneBuildingTypes': [114, 139],
            'untargetableBuildingsRejectDamage': True,
            'immuneBuildingClasses': ['trap', 'decoration', 'enemy', 'immovable'],
            'puttyMovementMultiplier': 'speed', 'puttyAttackIntervalDivisor': 'speed',
            'puttyIncomingDamageReduction': 'damageMult', 'puttyDurationSeconds': 'speedlength',
            'puttyDoesNotStackOrRefreshExistingPutty': True,
            'buildingLevel4UsesStage3ArtAndUnlocks': True,
            'sourceUIArmorCorrection': 'The source tooltip displays 1-damageMult, but the active ArmorPropertyModifier adds damageMult as damage reduction. Native tooltips display the executable 20/40/70/90 percent reductions.',
            'sourceFalloffNote': 'ResourceBomb.dist is never assigned, so original per-building falloff is constant 1. Preserve per-particle integer truncation and building-class modifiers.',
        },
    }


def read_catapult_swf(path: Path) -> dict:
    data = path.read_bytes()
    if data[:3] == b'CWS': data = data[:8] + zlib.decompress(data[8:])
    elif data[:3] != b'FWS': raise ValueError('Unsupported source SWF compression')
    reader = _Reader(data, 8); reader.rect(); reader.position += 4
    result = {'symbols': {}, 'sprites': {}, 'shapes': {}, 'text': {}}
    shapes = set(UI_SHAPES.values())

    def parse(chunk: bytes, start: int = 0, owner: int = 0):
        display, frames, labels = {}, [], {}
        for code, body in _tags(chunk, start):
            r = _Reader(body)
            if code == 76:
                for _ in range(r.u16()):
                    identity, name = r.u16(), r.string()
                    if name in SYMBOLS: result['symbols'][name] = identity
            elif code in (2, 22, 32, 83):
                identity = r.u16()
                if identity in shapes: result['shapes'][str(identity)] = {'bounds': r.rect()}
            elif code == 39:
                identity, declared = r.u16(), r.u16()
                parse(body, r.position, identity)
                if identity in SPRITES and len(result['sprites'][str(identity)]['frames']) != declared:
                    raise ValueError('Catapult SWF frame count mismatch')
            elif code in (26, 70) and owner in SPRITES:
                flags = r.u8(); flags2 = r.u8() if code == 70 else 0
                depth = r.u16(); value = display.get(depth, {}).copy()
                if flags2 & 8: value['class'] = r.string()
                if flags & 2: value['id'] = r.u16()
                if flags & 4: value['matrix'] = r.matrix()
                if flags & 8: value['colorTransform'] = r.color_transform()
                if flags & 16: value['ratio'] = r.u16()
                if flags & 32: value['name'] = r.string()
                if flags & 64: value['clipDepth'] = r.u16()
                display[depth] = value
            elif code == 28 and owner in SPRITES: display.pop(r.u16(), None)
            elif code == 1 and owner in SPRITES:
                frames.append({str(depth): value.copy() for depth, value in display.items()})
            elif code == 43 and owner in SPRITES: labels[str(len(frames) + 1)] = r.string()
            elif code == 37:
                identity = r.u16()
                if identity not in TEXTS: continue
                entry = {'bounds': r.rect()}
                names = ('HasText', 'WordWrap', 'Multiline', 'Password', 'ReadOnly', 'HasTextColor',
                         'HasMaxLength', 'HasFont', 'HasFontClass', 'AutoSize', 'HasLayout',
                         'NoSelect', 'Border', 'WasStatic', 'HTML', 'UseOutlines')
                flags = {name: bool(r.bits(1)) for name in names}; entry['flags'] = flags
                if flags['HasFont']: entry['fontId'] = r.u16()
                if flags['HasFontClass']: entry['fontClass'] = r.string()
                if flags['HasFont']: entry['fontPixels'] = r.u16() / 20
                if flags['HasTextColor']: entry['colorRGBA'] = [r.u8() for _ in range(4)]
                if flags['HasMaxLength']: entry['maxLength'] = r.u16()
                if flags['HasLayout']:
                    entry['align'] = r.u8(); entry['marginsIndentLeadingTwips'] = [r.u16() for _ in range(4)]
                entry['variableName'] = r.string()
                if flags['HasText']: entry['authoredText'] = r.string()
                result['text'][str(identity)] = entry
        if owner in SPRITES: result['sprites'][str(owner)] = {'frames': frames, 'labels': labels}

    parse(data, reader.position)
    if result['symbols'] != SYMBOLS: raise ValueError('Original Catapult SWF symbols changed')
    for key, expected in [('shapes', shapes), ('sprites', SPRITES), ('text', TEXTS)]:
        if set(map(int, result[key])) != expected: raise ValueError('Missing Catapult SWF ' + key)
    return result


def prepare_catapult(source: Path, assets: Path, data: Path) -> tuple[dict, dict]:
    source, assets, data = Path(source), Path(assets), Path(data)
    rules, trace = read_catapult_rules(source), read_catapult_swf(source / SWF_FILE)
    inputs = {}

    def original(relative: str) -> dict:
        authored = ('client/' + relative.removeprefix('source_client/')) if relative.startswith('source_client/') else 'server/public/assets/' + relative
        raw = (assets / relative).read_bytes()
        if raw != (source / authored).read_bytes(): raise ValueError('Original Catapult image mismatch: ' + relative)
        with Image.open(assets / relative) as image: width, height = image.size
        inputs[relative] = {'source': authored, 'sha256': hashlib.sha256(raw).hexdigest(), 'width': width, 'height': height}
        return {'texture': relative, 'pixelWidth': width, 'pixelHeight': height}

    ui = {name: {**original(f'source_client/shapes/{identity}.png'), 'shape': identity,
                 **trace['shapes'][str(identity)]} for name, identity in UI_SHAPES.items()}
    popup = trace['sprites']['1747']['frames'][0]
    item = trace['sprites']['1743']['frames'][0]
    positions = {row['name']: row['matrix'][4:] for row in popup.values() if row.get('name') in ORDER}
    ui.update({'sourcePopupPlacements': popup, 'sourceItemPlacements': item,
               'sourcePopupWrapperPlacements': trace['sprites']['1748']['frames'][0],
               'sourceFonts': trace['text'], 'sourcePortraitSize': [60, 60],
               'sourceBombPositions': positions, 'sourceOrderDirection': 'right to left',
               'sourceDisabledOpacity': 0.5, 'sourceTooltipOffset': [44, 29]})
    bombs = []
    for row in rules['bombs']:
        original(row['image'])
        bombs.append({'id': row['id'], 'portrait': row['image'], 'sourcePosition': positions[row['id']]})
    effects = {}
    definitions = (
        ('twigs', 24, 30, 10, 2, 5, 1, [-12, -15]),
        ('pebble', 27, 17, 18, 1, 18, 1, [-40, -42]),
        ('pebblehit', 80, 85, 20, 4, 4, 20, [-40, -50]),
        ('putty', 81, 52, 15, 4, 4, 14, [-40, -26]),
    )
    for name, width, height, cols, rows, variants, frames, offset in definitions:
        texture = original('effects/' + name + '.png')
        if (texture['pixelWidth'], texture['pixelHeight']) != (width * cols, height * rows):
            raise ValueError('Original Catapult effect sheet dimensions changed: ' + name)
        effects[name] = {**texture, 'frameWidth': width, 'frameHeight': height,
                         'columns': cols, 'rows': rows, 'variants': variants,
                         'animationFrames': frames, 'rowStride': height, 'sourceOffset': offset}
    effects['twigs'].update({'flightRow': 0, 'impactRow': 1,
                             'note': 'The original sheet has ten columns, but active code chooses only variants 0 through 4.'})
    effects['putty'].update({'sourceRowStride': 81, 'correctedRowStride': 52,
                            'correction': 'Original ResourceBombParticle.Hit/Anim multiplies row by 81, but the unchanged 1215x208 image has four 52-pixel rows. Native playback uses 52 to avoid crossing sprites and reading outside the sheet. The source animates 14 of 15 columns.'})
    sounds = {}
    for family, suffix in [('twigs', 'twigbomb'), ('pebbles', 'pebblebomb'), ('putty', 'puttybomb')]:
        relative = f'sounds/attacksounds/sound_{suffix}.mp3'
        raw = (assets / relative).read_bytes()
        if raw != (source / 'server/public/assets' / relative).read_bytes():
            raise ValueError('Original Catapult sound mismatch: ' + relative)
        wav = relative[:-4] + '.wav'; playback = (assets / wav).read_bytes()
        with wave.open(str(assets / wav), 'rb') as stream:
            audio = {'channels': stream.getnchannels(), 'sampleRate': stream.getframerate(),
                     'sampleWidth': stream.getsampwidth(), 'frames': stream.getnframes()}
        sounds[family] = {'sourceId': suffix, 'original': relative, 'playback': wav,
                          'sha256Original': hashlib.sha256(raw).hexdigest(),
                          'sha256Playback': hashlib.sha256(playback).hexdigest(), **audio,
                          'policy': 'Retained original MP3 plus existing PCM WAV conversion; no audio bytes written by Catapult preparation.'}
    references = {}
    for relative in SOURCE_FILES:
        raw = (source / relative).read_bytes(); retained = 'Original/Catapult/' + relative
        destination = data / retained; destination.parent.mkdir(parents=True, exist_ok=True)
        destination.write_bytes(raw)
        references[relative] = {'file': retained, 'sha256': hashlib.sha256(raw).hexdigest(), 'bytes': len(raw)}
    for relative, retained in SHARED_SOURCES.items():
        raw = (source / relative).read_bytes()
        references[relative] = {'file': retained, 'sha256': hashlib.sha256(raw).hexdigest(), 'bytes': len(raw),
                                'retained': 'Existing shared original reference; not duplicated under Original/Catapult.'}
    art = {'schema': 1, 'buildingType': 51, 'bombs': bombs, 'ui': ui,
           'effects': effects, 'sounds': sounds, 'sourceTrace': trace,
           'sourceFiles': references, 'inputs': inputs,
           'policy': 'Every image and MP3 is an unchanged supplied original asset. Existing WAV files are playback conversions. SWF shapes, placements and text are extracted evidence; no placeholder art is invented.',
           'originalPixelsModified': False, 'engineRenderingVerified': False}
    data.mkdir(parents=True, exist_ok=True)
    for name, value in [('catapult-rules.json', rules), ('catapult-art.json', art)]:
        (data / name).write_text(json.dumps(value, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    return rules, art


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--project', type=Path, default=Path(__file__).resolve().parents[1])
    args = parser.parse_args(); plugin = args.project / 'Plugins/BackyardMMO'
    rules, art = prepare_catapult(args.source, plugin / 'SourceAssets', plugin / 'Content/Data')
    print(f"Prepared Catapult: {len(rules['bombs'])} ammunition types, {len(art['inputs'])} unchanged images, 3 original sounds")
