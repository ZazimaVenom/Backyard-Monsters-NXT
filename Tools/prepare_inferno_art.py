#!/usr/bin/env python3
"""Prepare the independent original Inferno building palette, terrain and HUD.

ID1 in Inferno is the Bones Harvester, not the main yard's Twig Snapper. The
alternate catalog never replaces the existing overworld definitions or media.
"""
from __future__ import annotations
import argparse
import copy
import hashlib
import json
from pathlib import Path
import re
from PIL import Image, ImageChops, ImageOps
from prepare_lab_presentation import _object_path
from prepare_terrain import TerrainNoise, TILE_SIZE, SWATCH_SIZE

LAVA_SOURCES = (
    'source_client/images/2169_inferno_lava1_inferno_lava1.jpg',
    'source_client/images/2171_inferno_lava2_inferno_lava2.jpg',
    'source_client/images/2170_inferno_lava3_inferno_lava3.jpg',
    'source_client/images/2165_inferno_lava4_inferno_lava4.jpg',
)
# The supplied catalog contains these naming errors. Each replacement is an
# existing, authored file for that exact structure/state, never repainted art.
SOURCE_FILENAME_ALIASES = {
    'buildings/iboneharvester/top.2.damaged.png': 'buildings/iboneharvester/Bone_Cruncher_2_Damaged.png',
    'buildings/iboneharvester/top.2.destroyed.png': 'buildings/iboneharvester/Bone_Cruncher_2_Destroyed.png',
    'buildings/icoalproducer/shadow.2.destroyed.jpg': 'buildings/icoalproducer/shadow.2.destroyed.v2.jpg',
    'buildings/iportal/shadow.v2.4.jpg': 'buildings/iportal/shadow.4.v2.jpg',
}
RESOURCE_ART = {
    'bones': (683, 682, (-9.75, -10.05)), 'coal': (686, 685, (-10.9, -5)),
    'sulfur': (689, 688, (-8, -2)), 'magma': (692, 691, (-9, 0)),
}
SOURCE_FILES = ('client/scripts/INFERNOYARDPROPS.as', 'client/scripts/MAPBG.as',
    'client/scripts/MAP.as', 'client/scripts/UI_TOP.as', 'client/scripts/BUILDING14.as',
    'client/scripts/INFERNOPORTAL.as', 'client/scripts/INFERNOQUAKETOWER.as',
    'client/scripts/INFERNO_CANNON_TOWER.as', 'client/scripts/INFERNO_MAGMA_TOWER.as',
    'client/scripts/QuakeGraphic.as', 'client/scripts/SOUNDS.as', 'asconfig.json') + tuple(
        f'client/scripts/BUILDING{i}.as' for i in (1, 2, 3, 4, 6))


def read_inferno_rows(source: Path) -> list:
    from prepare_assets import LiteralParser
    text = (source / 'client/scripts/INFERNOYARDPROPS.as').read_text(encoding='utf-8-sig')
    match = re.search(r'_[A-Za-z_]+\s*:\s*Array\s*=\s*', text)
    if not match: raise ValueError('Missing original Inferno building literal')
    rows = LiteralParser(text[match.end():]).value()
    if len(rows) != 135 or {row['id'] for row in rows} != set(range(1, 136)):
        raise ValueError('Original Inferno building catalog changed identity')
    return rows


def build_lava_tile(assets: Path, seed: int = 0) -> Image.Image:
    """Same source MAPBG.MakeTile recipe as grass, with its four lava embeds."""
    result = None
    for index, relative in enumerate(LAVA_SOURCES, 1):
        with Image.open(assets / relative) as source:
            if source.size != SWATCH_SIZE: raise ValueError('Original lava sample dimensions changed')
            swatch = source.convert('RGBA')
        layer = Image.new('RGBA', TILE_SIZE)
        for y in range(0, TILE_SIZE[1], SWATCH_SIZE[1]):
            for x in range(0, TILE_SIZE[0], SWATCH_SIZE[0]): layer.paste(swatch, (x, y))
        if result is None: result = layer
        else:
            mask = TerrainNoise(seed + 1 + index, 50 * index, 25 * index).alpha_mask()
            layer.putalpha(ImageChops.multiply(layer.getchannel('A'), mask)); result.alpha_composite(layer)
    if result is None or result.getchannel('A').getextrema() != (255, 255):
        raise ValueError('Original lava base must cover the whole terrain')
    return result


def prepare_inferno_art(source: Path, assets: Path, data: Path, catalog: dict,
                       shared_data: Path | None = None) -> dict:
    from prepare_assets import LiteralParser
    rows = read_inferno_rows(source)
    shared = shared_data or data
    english = json.loads((shared / 'english.json').read_text()); english = english.get('core', english)
    overworld = {row['id']: row for row in catalog['buildings']}
    media, derived, missing, used_aliases = {}, {}, set(), {}
    def localized(key): return english.get(key, key)
    def image(relative):
        original = relative
        if not (assets / relative).is_file() and relative in SOURCE_FILENAME_ALIASES:
            relative = SOURCE_FILENAME_ALIASES[relative]; used_aliases[original] = relative
        path = assets / relative
        if not path.is_file(): missing.add(relative); return None
        raw = path.read_bytes()
        authored = 'client/' + relative.removeprefix('source_client/') if relative.startswith('source_client/') else 'server/public/assets/' + relative
        original_path = source / authored
        if original_path.is_file() and raw != original_path.read_bytes(): raise ValueError('Original Inferno media changed: ' + relative)
        with Image.open(path) as picture: width, height = picture.size
        media[relative] = {'source': authored, 'sha256': hashlib.sha256(raw).hexdigest(),
            'bytes': len(raw), 'width': width, 'height': height}
        return {'texture': relative, 'pixelWidth': width, 'pixelHeight': height}
    def save_image(relative, picture, metadata):
        target = assets / relative; target.parent.mkdir(parents=True, exist_ok=True); picture.save(target)
        derived[relative] = {'texture': relative, 'sha256': hashlib.sha256(target.read_bytes()).hexdigest(),
            'bytes': target.stat().st_size, **metadata}
    def pick(values, index, default=0):
        return values[min(index, len(values) - 1)] if isinstance(values, list) and values else default
    def resolve(value):
        if isinstance(value, list): return [resolve(x) for x in value]
        if isinstance(value, dict):
            symbol = value.get('symbol')
            if symbol in ('INFERNOQUAKETOWER.UNDERHALL_ID', 'SiegeLab.ID', 'SiegeFactory.ID'):
                return {'INFERNOQUAKETOWER.UNDERHALL_ID': 999, 'SiegeLab.ID': 134, 'SiegeFactory.ID': 133}[symbol]
            return {k: resolve(v) for k, v in value.items()}
        return value
    composite_cache = {}
    def compose(row, spec, art_level, state='', static_base=False):
        cache_key = (row['id'], art_level, state, static_base)
        if cache_key in composite_cache: return composite_cache[cache_key]
        parts, sources = [], []
        for kind in ('shadow', 'top', 'anim', 'anim2', 'anim3'):
            if static_base and kind.startswith('anim'): continue
            key = kind + state
            if key not in spec: continue
            filename, rect = spec[key][:2]
            descriptor = image(row['imageData']['baseurl'] + filename)
            if descriptor is None: continue
            with Image.open(assets / descriptor['texture']) as picture: part = picture.convert('RGBA')
            if kind.startswith('anim'): part = part.crop((0, 0, int(rect[2]), int(rect[3])))
            if kind == 'shadow':
                alpha = ImageOps.invert(part.convert('L')); part = Image.new('RGBA', part.size); part.putalpha(alpha)
            x, y = round(rect[0]), round(rect[1]); parts.append((part, x, y))
            sources.append({'texture': descriptor['texture'], 'sourceOffset': rect[:2],
                'rasterOffset': [x, y], 'sha256': media[descriptor['texture']]['sha256']})
        if not parts: return None
        left, top = min(x for _, x, _ in parts), min(y for _, _, y in parts)
        right, bottom = max(x + p.width for p, x, _ in parts), max(y + p.height for p, _, y in parts)
        result = Image.new('RGBA', (right - left, bottom - top))
        for part, x, y in parts: result.alpha_composite(part, (x - left, y - top))
        relative = f'derived/inferno/buildings/{row["id"]}_art{art_level}_{(state + "_base" if state else "base") if static_base else state or "normal"}.png'
        save_image(relative, result, {'sourceLayers': sources,
            'pixelMethod': 'Original source scale and offsets; shadow multiply converted to alpha; ' + ('animation omitted.' if static_base else 'first animation pose for construction preview.')})
        descriptor = {'texture': relative, 'pixelWidth': result.width, 'pixelHeight': result.height,
            'pivotX': -left, 'pivotY': -top, 'method': 'Original source layers, unscaled.'}
        composite_cache[cache_key] = descriptor
        return descriptor
    buildings = []
    for row in rows:
        identity = row['id']; levels = []; definitions = row.get('imageData', {})
        source_levels = sorted(int(k) for k in definitions if k.isdigit())
        for index, cost in enumerate(row.get('costs', [])):
            if not isinstance(cost, dict): continue
            level = index + 1; stat = pick(row.get('stats', []), index, {})
            if not isinstance(stat, dict): stat = {}
            numeric_cost = [cost.get(f'r{i}', 0) for i in range(1, 5)]
            entry = {'level': level, **dict(zip(('twigs', 'pebbles', 'putty', 'goo'), numeric_cost)),
                **dict(zip(('bones', 'coal', 'sulfur', 'magma'), numeric_cost)),
                'rawCost': dict(zip(('bones', 'coal', 'sulfur', 'magma'), numeric_cost)),
                'time': cost.get('time', 0), 'hp': pick(row.get('hp', []), index),
                'production': pick(row.get('produce', []), index),
                'productionCycleSeconds': pick(row.get('cycleTime', []), index, 10),
                'capacity': pick(row.get('capacity', []), index),
                'damage': stat.get('damage', 0), 'range': stat.get('range', 0),
                'projectileSpeed': stat.get('speed', 0), 'attackRateTicks': stat.get('rate', 0),
                'attackRateFrames': stat.get('rate', 0), 'splash': stat.get('splash', 0),
                'repairTime': pick(row.get('repairTime', []), index),
                'requirements': resolve(cost.get('re', [])), 'texture': ''}
            valid = [n for n in source_levels if n <= level]
            if valid:
                art_level = max(valid); spec = definitions[str(art_level)]
                entry['imageLayers'] = copy.deepcopy(spec)
                same = next((v for v in overworld.get(identity, {}).get('levels', [])
                    if v.get('imageLayers') == spec and overworld[identity].get('imageBaseURL') == definitions.get('baseurl')), None)
                for suffix, key in (('', 'composite'), ('damaged', 'damagedComposite'), ('destroyed', 'destroyedComposite')):
                    descriptor = copy.deepcopy(same.get(key)) if same else None
                    if descriptor is None: descriptor = compose(row, spec, art_level, suffix)
                    if descriptor is not None: entry[key] = descriptor
                if 'composite' in entry:
                    entry['texture'] = entry['compositeTexture'] = entry['composite']['texture']
                if identity in (1, 2, 3, 4):
                    animation_layers = []
                    for key in ('anim', 'anim2', 'anim3'):
                        if key not in spec: continue
                        filename, rect, frames = spec[key]
                        descriptor = image(definitions['baseurl'] + filename)
                        if descriptor is None: continue
                        x, y, width, height = rect
                        columns = descriptor['pixelWidth'] // width
                        if descriptor['pixelWidth'] != columns * width or descriptor['pixelHeight'] != height or frames > columns:
                            raise ValueError('Invalid Inferno producer atlas: ' + descriptor['texture'])
                        animation_layers.append({'texture': descriptor['texture'], 'textureWidth': descriptor['pixelWidth'],
                            'textureHeight': descriptor['pixelHeight'], 'frameWidth': width, 'frameHeight': height,
                            'pixelWidth': width, 'pixelHeight': height, 'columns': columns, 'rows': 1,
                            'frames': frames, 'directions': 1, 'pivotX': -x, 'pivotY': -y,
                            'layout': 'linear_frame_index_in_row_major_atlas', 'key': key,
                            'mode': 'activity', 'activityGate': 'resourceProduction', 'fps': 40, 'loop': True,
                            'sourceFrameCycle': list(range(frames)), 'idleFrames': [0], 'sourceDisplayHz': 40,
                            'fastTickDivisor': 10, 'slowTickDivisor': 10, 'sourceDisplayPhaseCount': 5,
                            'sourceRandomStart': True, 'sourceRandomStartFrames': frames - 2,
                            'pausedFrameBehavior': 'hold', 'source': f'BUILDING{identity}.as:TickFast; BFOUNDATION.as:AnimFrame',
                            'clockNote': 'IBUILD/IHELP/IVIEW are outside the source overworld fast branch, so Inferno uses the10-display-tick branch.'})
                    if animation_layers:
                        entry['layeredAnimation'] = {'base': compose(row, spec, art_level, static_base=True),
                            'layers': animation_layers, 'damagedPolicy': 'Original static damaged/destroyed artwork only.'}
                if identity in (129, 130, 132):
                    variants = {}
                    for state, variant in (('', 'normal'), ('damaged', 'damaged')):
                        parts = []
                        for layer_key in ('anim', 'anim2'):
                            key = layer_key + state if not (layer_key == 'anim2' and state) else 'animdamaged2'
                            if key not in spec: continue
                            filename, rect, authored_frames = spec[key]
                            descriptor = image(definitions['baseurl'] + filename)
                            if descriptor is None: continue
                            x, y, width, height = rect
                            columns = descriptor['pixelWidth'] // width
                            if descriptor['pixelWidth'] != columns * width or descriptor['pixelHeight'] != height:
                                raise ValueError('Invalid original Inferno tower atlas: ' + descriptor['texture'])
                            parts.append({'texture': descriptor['texture'], 'textureWidth': descriptor['pixelWidth'],
                                'textureHeight': descriptor['pixelHeight'], 'frameWidth': width, 'frameHeight': height,
                                'pixelWidth': width, 'pixelHeight': height, 'columns': columns, 'rows': 1,
                                'frames': min(authored_frames, columns), 'directions': 1, 'pivotX': -x, 'pivotY': -y,
                                'layout': 'linear_frame_index_in_row_major_atlas', 'key': key, 'mode': 'host_tower_frame',
                                'fps': 0, 'loop': False, 'sourceAuthoredFrameCount': authored_frames,
                                'source': 'INFERNOQUAKETOWER.TickAttack' if identity == 129 else 'BTOWER.Rotate;BFOUNDATION.AnimFrame',
                                'sourceDirections': 0 if identity == 129 else 32, 'sourceDegreesPerDirection': 11.25,
                                'unavailableDirectionPolicy': 'Hold nearest authored frame; never sample outside the original sheet.'})
                        if parts:
                            variants[variant] = {'base': compose(row, spec, art_level, state, static_base=True), 'layers': parts}
                    if variants: entry['infernoTowerLayers'] = variants
            levels.append(entry)
        native = {'id': identity, 'name': localized(row.get('name', 'Unknown')),
            'description': localized(row.get('description', '')), 'type': row.get('type', 'special'),
            'size': row.get('size', 100), 'sourceNominalSize': row.get('size', 100),
            'levels': levels, 'texture': levels[0]['texture'] if levels else '',
            'quantityByTownHall': row.get('quantity', []), 'quantityByUnderHall': row.get('quantity', []),
            'buildStatus': row.get('buildStatus', 0), 'group': row.get('group', 0),
            'attackgroup': row.get('attackgroup', 0), 'resourceDomain': 'inferno',
            'source': 'client/scripts/INFERNOYARDPROPS.as', 'imageBaseURL': definitions.get('baseurl', '')}
        for key in ('collisionFootprints', 'collisionFootprintWidth', 'collisionFootprintHeight', 'classSource'):
            if key in overworld.get(identity, {}): native[key] = copy.deepcopy(overworld[identity][key])
        if identity == 14: native.update(collisionFootprints=[[0, 0, 160, 160]], collisionFootprintWidth=160, collisionFootprintHeight=160)
        if identity == 127: native.update(collisionFootprints=[[0, 0, 190, 160]], collisionFootprintWidth=190, collisionFootprintHeight=160)
        menu = row.get('buildingbuttons', [str(identity)])[0]
        for relative in (f'buildingbuttons/{menu}.jpg', f'buildingbuttons/{identity}.1.jpg'):
            if (assets / relative).is_file(): native['menuTexture'] = image(relative)['texture']; break
        if 'menuTexture' not in native and overworld.get(identity, {}).get('menuTexture'):
            native['menuTexture'] = overworld[identity]['menuTexture']
        buildings.append(native)
    for relative in LAVA_SOURCES: image(relative)
    terrain_relative = 'derived/inferno/terrain/lava_blended_tile.png'
    terrain = build_lava_tile(assets)
    save_image(terrain_relative, terrain, {'sourceLayers': list(LAVA_SOURCES),
        'pixelMethod': 'MAPBG.MakeTile lava recipe: four original embedded swatches, stitched two-octave alpha masks, seed0.'})
    terrain_descriptor = {'texture': terrain_relative, 'pixelWidth': 1000, 'pixelHeight': 500,
        'source': 'client/scripts/MAPBG.as:MakeTile', 'sourceSamples': list(LAVA_SOURCES),
        'seed': 0, 'sampleWidth': 200, 'sampleHeight': 100, 'octaves': 2, 'stitch': True,
        'fractalNoise': False, 'maskSeed': 'seed+1+layer', 'alphaGradientChannelIndex': 1,
        'pixelMatchStatus': 'Original source recipe port; not pixel-verified against Flash Player.',
        'borderPolicy': 'Repeat the same original terrain through the outer map border; retain camera bounds.'}
    resource_art = {}
    background = image('source_client/shapes/680.png')
    with Image.open(assets / background['texture']) as picture: resource_background = picture.convert('RGBA')
    for name, (symbol, icon, offset) in RESOURCE_ART.items():
        icon_descriptor = image(f'source_client/shapes/{icon}.png')
        with Image.open(assets / icon_descriptor['texture']) as picture: resource_icon = picture.convert('RGBA')
        result = Image.new('RGBA', (148, 56)); origin = (11, 11)
        result.alpha_composite(resource_background, origin)
        result.alpha_composite(resource_icon, (origin[0] + round(offset[0]), origin[1] + round(offset[1])))
        relative = f'derived/inferno/ui/resource_{name}.png'
        save_image(relative, result, {'sourceLayers': [background['texture'], icon_descriptor['texture']],
            'pixelMethod': 'Original Inferno HUD background680 plus source icon at its authored local offset, rounded to raster pixels.'})
        resource_art[name] = {'texture': relative, 'pixelWidth': result.width, 'pixelHeight': result.height,
            'symbol': symbol, 'icon': icon_descriptor, 'background': background,
            'sourceIconOffset': list(offset), 'registrationOffset': list(origin), 'valuePosition': [40, 23],
            'sourceTrace': 'UI_TOP_CLIP709 frame7 ibuild -> mc701 -> mcR1..4 -> symbols683/686/689/692'}
    source_refs = {}
    for relative in SOURCE_FILES:
        raw = (source / relative).read_bytes(); target = data / 'Original/InfernoArt' / relative
        target.parent.mkdir(parents=True, exist_ok=True); target.write_bytes(raw)
        source_refs[relative] = {'file': target.relative_to(data).as_posix(),
            'sha256': hashlib.sha256(raw).hexdigest(), 'bytes': len(raw)}
    catalog['infernoBuildings'] = buildings
    catalog['terrain']['infernoField'] = terrain_relative
    # Projectile speed was present in the original tower stats but omitted by
    # the earlier generic extractor; Vacuum targets use those exact values.
    original_yard = json.loads((shared / 'Original/YARD_PROPS.json').read_text())
    original_lookup = {b['id']: b for b in original_yard}
    for building in catalog['buildings']:
        original = original_lookup.get(building['id'], {})
        for index, level in enumerate(building['levels']):
            stat = pick(original.get('stats', []), index, {})
            level['projectileSpeed'] = stat.get('speed', 0) if isinstance(stat, dict) else 0
    manifest_path = data / 'asset-manifest.json'; manifest = json.loads(manifest_path.read_text())
    entries = {entry['source']: entry for entry in manifest['assets']}
    for relative, entry in derived.items():
        with Image.open(assets / relative) as picture:
            entries[relative] = {'source': relative, 'sha256': entry['sha256'], 'bytes': entry['bytes'],
                'objectPath': _object_path(relative), 'importable': True,
                'width': picture.width, 'height': picture.height, 'mode': picture.mode}
    manifest['assets'] = [entries[key] for key in sorted(entries)]
    manifest_path.write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
    report = {'schema': 1, 'catalogKey': 'infernoBuildings', 'originalBuildingCount': len(rows),
        'sourceDefinitionCount': len(buildings), 'terrain': terrain_descriptor, 'resources': resource_art,
        'inputs': media, 'sourceFiles': source_refs, 'derived': list(derived.values()),
        'sourceFilenameAliases': used_aliases, 'missingOriginalFiles': sorted(missing),
        'originalPixelsModified': False, 'engineRenderingVerified': False,
        'nativePresentation': {'quake': {'sourceDisplay': '33 frames sampled from host sourceTick and animationFrame; copy-before-increment preserved.',
            'sourceRipple': 'QuakeGraphic: three ellipses, core#6666CC .3px alpha.5, width4*range height2*range over1s Quad.easeOut.',
            'glow': 'Native translucent20px #3390CA underlay approximates the source Flash GlowFilter; not pixel verified.',
            'maximumLocalRipples': 4},
            'turrets': 'Original independent strips, up to32 source directions; unavailable final direction cells hold nearest authored frame.',
            'damagedMagma': 'Missing authored damaged strips use the supplied static damaged composite; no intact overlay or fabricated texture.',
            'compound': 'Original128 has no door animation; dispatched defenders use their original monster frames.'},
        'nativeInternalResourceKeys': {'twigs': 'bones', 'pebbles': 'coal', 'putty': 'sulfur', 'goo': 'magma'},
        'scope': 'Separate original Inferno visual definitions. Presence here does not activate unsupported building mechanics; the host runtime owns the playable allowlist.'}
    (data / 'inferno-art.json').write_text(json.dumps(report, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    conversion_path = data / 'conversion-report.json'
    if conversion_path.exists():
        conversion = json.loads(conversion_path.read_text())
        conversion.update(assetFiles=len(entries), importableAssets=sum(bool(v.get('importable')) for v in entries.values()),
            sourceBytes=sum(v['bytes'] for v in entries.values()))
        conversion_path.write_text(json.dumps(conversion, indent=2), encoding='utf-8')
    return report


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__); parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--project', type=Path, default=Path(__file__).resolve().parents[1]); args = parser.parse_args()
    plugin = args.project / 'Plugins/BackyardMMO'; data = plugin / 'Content/Data'
    catalog_path = data / 'catalog.json'; catalog = json.loads(catalog_path.read_text())
    result = prepare_inferno_art(args.source, plugin / 'SourceAssets', data, catalog)
    catalog_path.write_text(json.dumps(catalog, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    print(f"Prepared {result['sourceDefinitionCount']} separate Inferno visual definitions, {len(result['derived'])} derived images and original lava terrain.")
