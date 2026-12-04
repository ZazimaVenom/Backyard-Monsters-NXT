#!/usr/bin/env python3
"""Extract the original old Yard Planner's geometry, labels and existing art.

Reads ActionScript literals and SWF display records without executing Flash.
Every texture already exists in SourceAssets; this tool never creates images.
"""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import re
import zlib

from PIL import Image
from prepare_mission_art import _Reader, _tags


SOURCE_FILES = (
    'client/scripts/PLANNER.as', 'client/scripts/PLANNERPOPUP.as',
    'client/scripts/PLANNERPOPUP_CLIP.as', 'client/scripts/plannerBuilding.as',
    'client/scripts/plannerBuilding_CLIP.as', 'client/scripts/plannerBuildingSquare.as',
    'client/scripts/plannerRange.as', 'client/scripts/BUILDING10.as',
    'server/public/gamestage/assets/english.json',
)
SWF_FILE = 'client/scripts/_assets/assets.swf'
SPRITES = {2, 13, 2000, 2001, 2002, 2003, 2004, 2005, 2007, 2009, 2012,
           2597, 2599, 2626, 2628, 2629, 2852}
SHAPES = {1, 8, 1998, 1999, 2006, 2008, 2010, 2851, *range(2595, 2626), 2627} - {2597, 2599}
TEXTS = {1997, 2011}
LABELS = {'title': 'planner_title', 'zoomIn': 'planner_zoomin_btn',
          'zoomOut': 'planner_zoomout_btn', 'showRanges': 'planner_showranges_btn',
          'hideRanges': 'planner_hideranges_btn', 'expand': 'planner_expand_btn',
          'building': 'planner_bdgbuilding', 'upgrading': 'planner_bdgupgrading',
          'fortifying': 'planner_bdgfortifying', 'buildingLevel': 'planner_bdglevel',
          'mushroom': 'planner_mushroom', 'continue': 'btn_continue'}


def read_planner_swf(swf: Path) -> dict:
    data = Path(swf).read_bytes()
    if data[:3] == b'CWS':
        data = data[:8] + zlib.decompress(data[8:])
    elif data[:3] != b'FWS':
        raise ValueError('Unsupported source SWF compression')
    cursor = _Reader(data, 8)
    cursor.rect()
    cursor.position += 4
    result = {'shapes': {}, 'sprites': {}, 'text': {}}

    def parse(chunk, start=0, owner=0):
        display, frames, labels = {}, [], {}
        for code, body in _tags(chunk, start):
            reader = _Reader(body)
            if code in (2, 22, 32, 83):
                ident = reader.u16()
                if ident in SHAPES:
                    result['shapes'][str(ident)] = {'bounds': reader.rect()}
            elif code == 39:
                ident = reader.u16()
                declared = reader.u16()
                parse(body, reader.position, ident)
                if ident in SPRITES and len(result['sprites'][str(ident)]['frames']) != declared:
                    raise ValueError('Planner SWF frame count mismatch')
            elif code in (26, 70) and owner in SPRITES:
                flags = reader.u8()
                flags2 = reader.u8() if code == 70 else 0
                depth = reader.u16()
                value = display.get(depth, {}).copy()
                if flags2 & 8: value['class'] = reader.string()
                if flags & 2: value['id'] = reader.u16()
                if flags & 4: value['matrix'] = reader.matrix()
                if flags & 8: value['colorTransform'] = reader.color_transform()
                if flags & 16: value['ratio'] = reader.u16()
                if flags & 32: value['name'] = reader.string()
                if flags & 64: value['clipDepth'] = reader.u16()
                display[depth] = value
            elif code == 28 and owner in SPRITES:
                display.pop(reader.u16(), None)
            elif code == 1 and owner in SPRITES:
                frames.append({str(depth): value.copy() for depth, value in display.items()})
            elif code == 43 and owner in SPRITES:
                labels[str(len(frames) + 1)] = reader.string()
            elif code == 37:
                ident = reader.u16()
                if ident not in TEXTS: continue
                entry = {'bounds': reader.rect()}
                names = ('HasText', 'WordWrap', 'Multiline', 'Password', 'ReadOnly', 'HasTextColor',
                         'HasMaxLength', 'HasFont', 'HasFontClass', 'AutoSize', 'HasLayout',
                         'NoSelect', 'Border', 'WasStatic', 'HTML', 'UseOutlines')
                flags = {name: bool(reader.bits(1)) for name in names}
                entry['flags'] = flags
                if flags['HasFont']: entry['fontId'] = reader.u16()
                if flags['HasFontClass']: entry['fontClass'] = reader.string()
                if flags['HasFont']: entry['fontPixels'] = reader.u16() / 20
                if flags['HasTextColor']: entry['colorRGBA'] = [reader.u8() for _ in range(4)]
                if flags['HasMaxLength']: entry['maxLength'] = reader.u16()
                if flags['HasLayout']:
                    entry['align'] = reader.u8()
                    entry['marginsIndentLeadingTwips'] = [reader.u16() for _ in range(4)]
                entry['variableName'] = reader.string()
                if flags['HasText']: entry['authoredText'] = reader.string()
                result['text'][str(ident)] = entry
        if owner in SPRITES:
            result['sprites'][str(owner)] = {'frames': frames, 'labels': labels}

    parse(data, cursor.position)
    for key, required in [('shapes', SHAPES), ('sprites', SPRITES), ('text', TEXTS)]:
        if set(map(int, result[key])) != required:
            raise ValueError(f'Expected original planner {key} were not found')
    return result


def read_planner_rules(source: Path) -> dict:
    scripts = source / 'client/scripts'
    text = (scripts / 'PLANNERPOPUP.as').read_text(encoding='utf-8-sig')
    geometry = re.search(r'_windowRect\s*=\s*new Rectangle\((\d+),\s*(\d+),\s*(\d+),\s*(\d+)\)', text)
    if not geometry: raise ValueError('Original planner viewport is missing')
    window = dict(zip(('x', 'y', 'width', 'height'), map(int, geometry.groups())))
    zooms = sorted({float(value) for value in re.findall(r'this\._zoom\s*=\s*(\d+(?:\.\d+)?)\s*;', text)})
    if window != {'x': 35, 'y': 65, 'width': 565, 'height': 425} or zooms != [.3, .75, 1.2]:
        raise ValueError('Original planner coordinate/zoom contract changed')
    selected = (scripts / 'PLANNER.as').read_text(encoding='utf-8-sig')
    if '_useOldPlanner:Boolean = true' not in selected or 'TYPE:uint = 10' not in selected:
        raise ValueError('Original old-planner selection or building ID changed')
    english = json.loads((source / SOURCE_FILES[-1]).read_text(encoding='utf-8-sig'))
    english = english.get('core', english)
    ui = {name: english[key] for name, key in LABELS.items()}
    ui.update({'zoomSteps': zooms, 'defaultZoom': .3, 'sourceWindow': window,
               'tutorial': [english[f'planner_tut_{n}'] for n in range(1, 6)]})
    return {'schema': 1, 'buildingType': 10, 'variant': 'original-old-planner', 'ui': ui,
            'sourceLabelKeys': LABELS, 'sourceMoveSnapPixels': 5, 'sourcePanSnapPixels': 10,
            'sourcePixelsPerGridCell': 20,
            'sourceRangeDiameter': 'building._range * 2',
            'sourceBuildingFrame': 'type == 17 ? 200 + level : type',
            'sourceSelection': 'PLANNER._useOldPlanner defaults true; yp_version 1 selects this planner; version 2 is a different later planner.',
            'runtimeAuthority': 'Prepared presentation metadata only. The host independently validates building access, movement and expansion.'}


def prepare_planner(source: Path, assets: Path, data: Path, buildings: list[dict] | None = None) -> tuple[dict, dict]:
    source, assets, data = Path(source), Path(assets), Path(data)
    if buildings is None:
        buildings = json.loads((data / 'catalog.json').read_text())['buildings']
    rules = read_planner_rules(source)
    trace = read_planner_swf(source / SWF_FILE)
    inputs = {}

    def original(shape: int) -> dict:
        # The asset preparation deduplicated shape8 to byte-identical shape3032.
        # Keep its actual planner SWF ID while using the existing imported file.
        retained_shape = 3032 if shape == 8 else shape
        relative = f'source_client/shapes/{retained_shape}.png'
        path, authored = assets / relative, source / f'client/shapes/{shape}.png'
        raw = path.read_bytes()
        if raw != authored.read_bytes(): raise ValueError(f'Planner artwork differs from its original bytes: {relative}')
        with Image.open(path) as image:
            width, height = image.size
        inputs[relative] = {'source': f'client/shapes/{shape}.png', 'sha256': hashlib.sha256(raw).hexdigest(), 'width': width, 'height': height}
        return {'texture': relative, 'shape': shape, **trace['shapes'][str(shape)], 'pixelWidth': width, 'pixelHeight': height}

    frames = trace['sprites']['2626']['frames']
    if len(frames) != 205: raise ValueError('Original planner building timeline changed')
    glyphs = []
    for building in sorted(buildings, key=lambda row: row['id']):
        kind = building['id']
        levels = range(1, 6) if kind == 17 else [0]
        for level in levels:
            frame = 200 + level if kind == 17 else kind
            if not 1 <= frame <= len(frames): raise ValueError('Building lies outside original planner timeline')
            placement = frames[frame - 1].get('1')
            glyph = {'type': kind, 'level': level, 'frame': frame, 'sourceSprite': 2626,
                     'sourceFrameEmpty': placement is None}
            if placement:
                glyph.update(original(placement['id']))
            glyphs.append(glyph)

    ui = {'glyphs': glyphs, 'sourceDesignSize': [760, 520],
          'frame': original(1), 'button': original(8), 'blocked': original(2596),
          'hover': original(2598), 'lock': original(2627), 'range': original(2851),
          'mapBase': original(1998), 'yardBoundary': original(1999),
          'mapCenter': original(2006), 'nameBackground': original(2008), 'mapBorder': original(2010),
          'sourcePlacements': trace['sprites']['2012']['frames'][0],
          'sourceExpansionPlacements': trace['sprites']['2007']['frames'][0],
          'sourceFonts': trace['text'], 'glyphStretch': 'Stretch each original 50px symbol over the source collision footprint; do not replace it with the isometric building image.',
          'rangeDiameter': 'source tower range times two', 'nextExpansionAlpha': .5}
    refs = {}
    for relative in SOURCE_FILES:
        raw = (source / relative).read_bytes()
        destination = data / 'Original/Planner' / relative
        destination.parent.mkdir(parents=True, exist_ok=True)
        destination.write_bytes(raw)
        refs[relative] = {'file': 'Original/Planner/' + relative, 'sha256': hashlib.sha256(raw).hexdigest(), 'bytes': len(raw)}
    swf = (source / SWF_FILE).read_bytes()
    refs[SWF_FILE] = {'sha256': hashlib.sha256(swf).hexdigest(), 'bytes': len(swf), 'retained': 'Relevant decoded sourceTrace records; full SWF remains in the supplied original source.'}
    art = {'schema': 1, 'ui': ui, 'sourceTrace': trace, 'sourceFiles': refs, 'inputs': inputs,
           'policy': 'All textures are existing byte-identical original SWF shape exports. No images are generated or substituted. Blank source frame27 is retained explicitly. Native rendering and clipping remain subject to Unreal validation.',
           'engineRenderingVerified': False}
    data.mkdir(parents=True, exist_ok=True)
    for name, value in [('planner-rules.json', rules), ('planner-art.json', art)]:
        (data / name).write_text(json.dumps(value, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    return rules, art


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--project', type=Path, default=Path(__file__).resolve().parents[1])
    args = parser.parse_args()
    plugin = args.project / 'Plugins/BackyardMMO'
    rules, art = prepare_planner(args.source, plugin / 'SourceAssets', plugin / 'Content/Data')
    print(f"Prepared original Yard Planner: {len(art['ui']['glyphs'])} building/level symbols, {len(art['inputs'])} unchanged original images")
