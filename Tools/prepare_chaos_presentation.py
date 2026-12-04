#!/usr/bin/env python3
"""Prepare source-authored Chaos art descriptors and two additive static bases.

Every original image and sound stays unchanged. Building animation layers are
kept independent, so a moving machine cannot leave a baked frame-zero ghost.
"""
from __future__ import annotations
import argparse
import hashlib
import json
from pathlib import Path
import struct
import wave
import zlib
from PIL import Image, ImageOps
from prepare_chaos_rules import (SHARED_SOURCES, SIEGE, original_buildings,
    prepare_chaos_rules, source_path)
from prepare_lab_presentation import _object_path

SWF = 'client/scripts/_assets/assets.swf'
FX_SPECS = {
    'jars': ('siegeimages/jar_anim.v2.png', 163, 150, 23, 72, False, 81.5, 75),
    'decoyWave': ('siegeimages/decoy_wave_anim.png', 61, 70, 45, 40, True, 30.5, 35),
    'decoyFuse': ('siegeimages/decoy_fuse_anim.png', 44, 49, 21, 40, False, 38.5, 5),
    'decoyExplosion': ('siegeimages/decoy_explosion_anim.png', 184, 195, 33, 40, False, 92, 97.5),
    'vacuumEnd': ('siegeimages/vacuum-end.png', 52, 52, 15, 40, True, 26, 52),
    'vacuumPipe': ('siegeimages/vacuum-pipe.png', 26, 97, 15, 40, True, 13, 97),
}
SOUNDS = {
    'jarLand': ['jar_land_2'],
    'jarCrack': ['glass_cracking_' + str(i) for i in range(1, 5)],
    'jarBreak': ['glass_explode_1', 'glass_explode_2'],
    'decoyLand': ['decoyLandSound'], 'decoyLoop': ['decoyLoopingSound'],
    'decoyExplosion': ['decoyExplosionSound'],
    'vacuumStart': ['vacuumstart'], 'vacuumLoop': ['vacuumloop'],
    'vacuumStop': ['vacuumloopoff'], 'vacuumBroken': ['vacuumbroken'],
}


class _Bits:
    def __init__(self, data: bytes, pos: int = 0):
        self.data = data; self.pos = pos; self.bit = 0
    def u(self, count):
        value = 0
        for _ in range(count):
            if self.pos >= len(self.data): raise ValueError('Truncated original Chaos SWF')
            value = (value << 1) | ((self.data[self.pos] >> (7 - self.bit)) & 1)
            self.bit += 1
            if self.bit == 8: self.pos += 1; self.bit = 0
        return value
    def s(self, count):
        value = self.u(count)
        return value - (1 << count) if count and value & (1 << (count - 1)) else value
    def align(self):
        if self.bit: self.pos += 1; self.bit = 0
    def byte(self):
        self.align(); return self.u(8)
    def short(self):
        self.align()
        if self.pos + 2 > len(self.data): raise ValueError('Truncated SWF short')
        value = struct.unpack_from('<H', self.data, self.pos)[0]; self.pos += 2; return value
    def string(self):
        self.align(); end = self.data.find(b'\0', self.pos)
        if end < 0: raise ValueError('Truncated SWF string')
        value = self.data[self.pos:end].decode('utf-8'); self.pos = end + 1; return value
    def rect(self):
        count = self.u(5); values = [self.s(count) / 20 for _ in range(4)]; self.align(); return values
    def matrix(self):
        sx = sy = 1.; r0 = r1 = 0.
        if self.u(1):
            count = self.u(5); sx = self.s(count) / 65536; sy = self.s(count) / 65536
        if self.u(1):
            count = self.u(5); r0 = self.s(count) / 65536; r1 = self.s(count) / 65536
        count = self.u(5); x = self.s(count) / 20; y = self.s(count) / 20
        self.align(); return [sx, r0, r1, sy, x, y]
    def skip_color_transform(self):
        add = self.u(1); multiply = self.u(1); count = self.u(4)
        for _ in range(4 * (add + multiply)): self.s(count)
        self.align()


def _tags(data: bytes, pos=0):
    while pos + 2 <= len(data):
        header = struct.unpack_from('<H', data, pos)[0]; pos += 2
        kind, size = header >> 6, header & 63
        if size == 63:
            if pos + 4 > len(data): raise ValueError('Truncated SWF tag size')
            size = struct.unpack_from('<I', data, pos)[0]; pos += 4
        if pos + size > len(data): raise ValueError('Truncated SWF tag')
        payload = data[pos:pos + size]; pos += size
        yield kind, payload
        if kind == 0: return
    raise ValueError('Missing SWF end tag')


def source_ui_trace(raw: bytes) -> dict:
    """Read symbol IDs, actual matrices and shape bounds; execute no Flash."""
    if raw[:3] not in (b'FWS', b'CWS'): raise ValueError('Unsupported original SWF')
    body = zlib.decompress(raw[8:]) if raw[:3] == b'CWS' else raw[8:]
    if len(body) + 8 != struct.unpack_from('<I', raw, 4)[0]: raise ValueError('Invalid SWF size')
    reader = _Bits(body); reader.rect(); start = reader.pos + 4
    symbols, sprites, bounds = {}, {}, {}
    for kind, payload in _tags(body, start):
        reader = _Bits(payload)
        if kind == 76:
            for _ in range(reader.short()):
                identity = reader.short(); symbols[reader.string()] = identity
        elif kind == 39:
            identity = reader.short(); reader.short(); sprites[identity] = payload[reader.pos:]
        elif kind in (2, 22, 32, 83):
            identity = reader.short(); bounds[identity] = reader.rect()
    expected = {'SIEGEBUILDINGPOPUP_CLIP': 1599, 'SiegeBuildingPopup_ListItem_CLIP': 2416,
        'SIEGEWEAPONPOPUP_view': 2124, 'frame3_CLIP': 226, 'ResourcePackage_CLIP': 1812}
    if any(symbols.get(k) != value for k, value in expected.items()):
        raise ValueError('Original Chaos UI symbol identities changed')
    selected = tuple(expected.values()) + (491, 1591, 1597, 2106, 2107, 2413, 1811)
    traces = {}
    for identity in selected:
        placements = []
        for kind, payload in _tags(sprites[identity]):
            if kind == 1: break
            if kind not in (26, 70): continue
            reader = _Bits(payload); flags = reader.byte(); flags2 = reader.byte() if kind == 70 else 0
            entry = {'depth': reader.short()}
            if kind == 70 and flags2 & 8: entry['class'] = reader.string()
            if flags & 2: entry['symbol'] = reader.short()
            if flags & 4: entry['matrix'] = reader.matrix()
            if flags & 8: reader.skip_color_transform()
            if flags & 16: reader.short()
            if flags & 32: entry['name'] = reader.string()
            if flags & 64: entry['clipDepth'] = reader.short()
            placements.append(entry)
        traces[str(identity)] = placements
    shape_ids = (225, 486, 1590, 1596, 1733, 2103, 2411, 2412, 1803, 1804, 1805, 1806)
    if any(identity not in bounds for identity in shape_ids): raise ValueError('Missing original Chaos UI shape')
    return {'source': SWF, 'sha256': hashlib.sha256(raw).hexdigest(), 'symbols': expected,
        'firstFramePlacements': traces, 'shapeBoundsPixels': {str(i): bounds[i] for i in shape_ids},
        'popupLogicalSize': [720, 500], 'weaponListSize': [210, 390], 'weaponRowSize': [210, 60],
        'weaponPortraitSize': [50, 50], 'previewSize': [400, 175],
        'note': 'Coordinates are original Flash local pixels. Native text and interactions are supplied separately.'}


def prepare_chaos_presentation(source: Path, assets: Path, data: Path,
        buildings: list[dict] | None = None, shared_data: Path | None = None) -> tuple[dict, dict]:
    rules = prepare_chaos_rules(source, data, shared_data)
    original = original_buildings(source, shared_data)
    media, derived = {}, []
    def image(relative):
        path = assets / relative; content = path.read_bytes()
        authored = 'client/' + relative.removeprefix('source_client/') if relative.startswith('source_client/') else 'server/public/assets/' + relative
        original_path = source / authored
        if original_path.is_file() and original_path.read_bytes() != content:
            raise ValueError('Original Chaos pixels differ: ' + relative)
        with Image.open(path) as picture: width, height = picture.size
        media[relative] = {'source': authored, 'sha256': hashlib.sha256(content).hexdigest(),
            'bytes': len(content), 'width': width, 'height': height}
        return {'texture': relative, 'pixelWidth': width, 'pixelHeight': height}
    def atlas(relative, width, height, count, hz, loop, pivot_x, pivot_y):
        dims = image(relative)
        if (dims['pixelWidth'], dims['pixelHeight']) != (width * count, height):
            raise ValueError('Original Chaos atlas dimensions disagree: ' + relative)
        return {'texture': relative, 'textureWidth': width * count, 'textureHeight': height,
            'frameWidth': width, 'frameHeight': height, 'pixelWidth': width, 'pixelHeight': height,
            'columns': count, 'rows': 1, 'frames': count, 'directions': 1,
            'pivotX': pivot_x, 'pivotY': pivot_y, 'fps': hz, 'loop': loop,
            'layout': 'linear_frame_index_in_row_major_atlas',
            'sourceFrameCycle': list(range(count)), 'sha256': media[relative]['sha256']}
    building_art = {}
    for identity in (133, 134):
        row = original[identity]; definitions = row['imageData']; specs = definitions['1']
        for key, value in definitions.items():
            if key != 'baseurl' and value != specs:
                raise ValueError('Chaos levels no longer share original art')
        parts, layers, source_layers = [], [], []
        for name in ('shadow', 'top'):
            spec = specs[name]; relative = definitions['baseurl'] + spec[0]; image(relative)
            with Image.open(assets / relative) as picture: part = picture.convert('RGBA')
            if name == 'shadow':
                alpha = ImageOps.invert(part.convert('L'))
                part = Image.new('RGBA', part.size, (0, 0, 0, 0)); part.putalpha(alpha)
            x, y = spec[1]; parts.append((part, x, y))
            source_layers.append({'texture': relative, 'offset': [x, y], 'sha256': media[relative]['sha256']})
        left = min(x for _, x, _ in parts); top = min(y for _, _, y in parts)
        right = max(x + p.width for p, x, _ in parts); bottom = max(y + p.height for p, _, y in parts)
        base = Image.new('RGBA', (right - left, bottom - top), (0, 0, 0, 0))
        for part, x, y in parts: base.alpha_composite(part, (x - left, y - top))
        relative = f'derived/buildings/chaos/{identity}_base.png'
        target = assets / relative; target.parent.mkdir(parents=True, exist_ok=True); base.save(target)
        base_descriptor = {'texture': relative, 'pixelWidth': base.width, 'pixelHeight': base.height,
            'pivotX': -left, 'pivotY': -top}
        derived.append({'texture': relative, 'sha256': hashlib.sha256(target.read_bytes()).hexdigest(),
            'bytes': target.stat().st_size, 'sourceLayers': source_layers,
            'pixelMethod': 'Unscaled original shadow/top only; grayscale multiply shadow encoded as alpha. Animated layers are excluded.'})
        for name in ('anim', 'anim2', 'anim3'):
            if name not in specs: continue
            spec = specs[name]; x, y, width, height = spec[1]; count = spec[2]
            layer = atlas(definitions['baseurl'] + spec[0], width, height, count, 40, True, -x, -y)
            layer.update(key=name, mode='activity', activityGate='chaosProduction' if identity == 133 else 'chaosResearch',
                idleFrames=[0], sourceDisplayHz=40, fastTickDivisor=1, slowTickDivisor=1,
                sourceRandomStart=False, sourceRandomStartFrames=0, sourceDisplayPhaseCount=1,
                pausedFrameBehavior='hold', sourceInitialFrame=0,
                jobStopBehavior='reset_primary_to_zero' if name == 'anim' else 'hold_secondary_counter',
                source=SIEGE + 'SiegeBuilding.as:TickFast; BFOUNDATION.as:AnimFrame/ImageLoaded')
            layers.append(layer)
        metadata = {'base': base_descriptor, 'layers': layers,
            'source': 'YARD_PROPS.as:' + str(identity) + '; SiegeBuilding.as:TickFast',
            'damagedPolicy': 'Use unchanged original damaged/destroyed composites; no intact overlays.',
            'clockPolicy': 'Start at0; advance40Hz only during the building weapon job. Primary counter resets at cancel/finish; secondary Lab counters hold.'}
        for name in ('topdamaged', 'topdestroyed', 'shadowdamaged', 'shadowdestroyed'):
            image(definitions['baseurl'] + specs[name][0])
        building_art[str(identity)] = {'layeredAnimation': metadata, 'menu': image(row['image']) if 'image' in row else None}
        # The authored construction card is separately named in the source row.
        menu = 'buildingbuttons/seige_factory.jpg' if identity == 133 else 'buildingbuttons/siege_lab.jpg'
        building_art[str(identity)]['menu'] = image(menu)
        if buildings is not None:
            native = next(b for b in buildings if b['id'] == identity)
            if len(native['levels']) != len(rules['buildings'][str(identity)]['levels']):
                raise ValueError('Native Chaos level count differs')
            native['collisionFootprints'] = [[0, 0, 100, 100]]
            native['collisionFootprintWidth'] = native['collisionFootprintHeight'] = 100
            native['classSource'] = SIEGE + 'SiegeBuilding.as'
            native['chaosSourceEconomy'] = {'resourceDomain': 'inferno', 'quantityIndex': 'underHall', 'pseudoRequirementId': 999}
            for level in native['levels']: level['layeredAnimation'] = metadata
    effects = {}
    for key, spec in FX_SPECS.items():
        effects[key] = atlas(*spec)
        effects[key]['mode'] = 'source_effect'
        effects[key]['source'] = 'SPRITES.as; ' + SIEGE + 'weapons/' + ('Jars.as; BTOWER.as' if key == 'jars' else 'Decoy.as' if key.startswith('decoy') else 'VacuumHose.as')
    # SpriteSheetAnimation wraps at >totalFrames, not >=totalFrames. Its
    # repeating wave therefore shows frame0 twice at the loop boundary.
    effects['decoyWave']['sourceFrameCycle'].append(0)
    effects['jars'].update(idleFrames=[0, 1, 2], healthThresholds=[.6, .3],
        breakStartsAtCurrentFrame=True, removeAtFrame=23, sourceSimulationHz=72,
        anchor='Tower display origin plus half its _middle in screenX; centered163x150 bitmap.',
        dropDistancePixels=300, dropSeconds=.6, rasterRendererDropSeconds=1., dropEase='Expo.easeIn')
    effects['decoyWave'].update(dropDistancePixels=300, dropSeconds=.6, dropEase='Expo.easeIn',
        animationStartsAfterLanding=True, loopSoundGain=.8)
    effects['decoyFuse'].update(startSecondsBeforeEnd=.5, offsetFromWaveTopLeft=[-8, 30])
    effects['decoyExplosion'].update(removeAtFrame=33)
    for key in ('vacuumEnd', 'vacuumPipe'):
        effects[key].update(arrivalSeconds=2, removalSeconds=2, ease='Expo.easeOut',
            arrivalStartY=-400, settledYRelativeToSpout=-50, firstTickFrame=1,
            framePauseWhenLootCapped=True, staleUnusedSourceUrls=['siegeimages/anim1.bottom.png', 'siegeimages/anim1.top.png'])
    effects['vacuumPipe'].update(segmentHeightPixels=97, initialEndHeightPixels=52,
        sourceExtent='-GLOBAL._mapHeight', nativePolicy='Bound and pool local segments to the visible terrain; never replicate individual pipes.')
    loot = {}
    for resource, identity in zip(('twigs', 'pebbles', 'putty', 'goo'), range(1803, 1807)):
        descriptor = image(f'source_client/shapes/{identity}.png')
        if (descriptor['pixelWidth'], descriptor['pixelHeight']) != (12, 12): raise ValueError('Source loot dot dimensions changed')
        descriptor.update(textureWidth=12, textureHeight=12, frameWidth=12, frameHeight=12,
            columns=1, rows=1, frames=1, directions=1, pivotX=5.5, pivotY=5.5, fps=0, loop=False)
        loot[resource] = descriptor
    sound_entries = {}
    for role, names in SOUNDS.items():
        sound_entries[role] = []
        for name in names:
            relative = 'sounds/othersounds/' + name + '.mp3'; playback = relative[:-4] + '.wav'
            raw, wav = (assets / relative).read_bytes(), (assets / playback).read_bytes()
            original_path = source / 'server/public/assets' / relative
            if original_path.is_file() and raw != original_path.read_bytes(): raise ValueError('Source Chaos sound changed: ' + name)
            with wave.open(str(assets / playback), 'rb') as stream:
                info = {'channels': stream.getnchannels(), 'sampleRate': stream.getframerate(),
                    'sampleWidth': stream.getsampwidth(), 'frames': stream.getnframes()}
            sound_entries[role].append({'sourceId': 'othersounds/' + name + '.mp3',
                'original': relative, 'playback': playback, 'sha256Original': hashlib.sha256(raw).hexdigest(),
                'sha256Playback': hashlib.sha256(wav).hexdigest(), **info})
    ui_trace = source_ui_trace(source_path(source, SWF, shared_data).read_bytes())
    ui = {}
    for key, identity in (('frame', 225), ('tab', 486), ('previewBorder', 1590), ('listBorder', 1596),
            ('battleIconBackground', 1733), ('battleBar', 2103), ('starOn', 2411), ('starOff', 2412)):
        ui[key] = image(f'source_client/shapes/{identity}.png')
    cards = {}
    for weapon in ('decoy', 'jars', 'vacuum'):
        cards[weapon] = {'button': image('siegebuttons/' + weapon + '.png'),
            'portrait': image('popups/siege_icon_' + weapon + '.png'),
            'missionIcon': image('missionicon/icon_siegeweapon_' + weapon + '.v2.png')}
    missing = []
    for weapon in ('decoy', 'jars', 'vacuum'):
        for relative in ('videos/' + weapon + '400x175.flv', 'videos/' + weapon + '_preview.png',
                'siegebuild_' + weapon + '.png', 'quests/siege_' + weapon + '_stream.png',
                'siegebuttons/' + weapon + '_tiny.png'):
            if not (assets / relative).exists(): missing.append(relative)
    art = {'schema': 1, 'buildings': building_art, 'effects': effects, 'sounds': sound_entries,
        'weaponCards': cards, 'ui': ui, 'uiSourceTrace': ui_trace,
        'vacuumLoot': {'resources': loot, 'sourceClass': 'ParticleVacuumLoot.as', 'durationSeconds': 1,
            'randomHorizontalPixels': 10, 'riseRelativeToTownHallSpout': -200, 'ease': 'Sine.easeIn',
            'sourceShadowVisible': False, 'storageSpout': [-28, -58], 'townHallSpout': [1, -67]},
        'inputs': media, 'sourceFiles': rules['sourceFiles'], 'derived': derived,
        'originalPixelsModified': False, 'engineRenderingVerified': False,
        'missingOptionalOriginalFiles': missing,
        'previewPolicy': 'Original FLV/poster files are absent. Native previews may animate the verified original weapon sheets; never claim missing source videos were recreated.',
        'policy': 'All old SourceAssets remain byte-identical. Only two separately named static bases are added, without any baked animation frames.'}
    manifest_path = data / 'asset-manifest.json'
    manifest = json.loads(manifest_path.read_text()) if manifest_path.exists() else {'schema': 1, 'root': 'SourceAssets', 'assets': []}
    entries = {entry['source']: entry for entry in manifest['assets']}
    for entry in derived:
        relative = entry['texture']
        with Image.open(assets / relative) as picture:
            entries[relative] = {'source': relative, 'sha256': entry['sha256'], 'bytes': entry['bytes'],
                'objectPath': _object_path(relative), 'importable': True,
                'width': picture.width, 'height': picture.height, 'mode': picture.mode}
    manifest['assets'] = [entries[key] for key in sorted(entries)]
    manifest_path.write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
    (data / 'chaos-art.json').write_text(json.dumps(art, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    report_path = data / 'conversion-report.json'
    if report_path.exists():
        report = json.loads(report_path.read_text())
        report.update(assetFiles=len(entries), importableAssets=sum(bool(e.get('importable')) for e in entries.values()),
            sourceBytes=sum(e['bytes'] for e in entries.values()))
        report_path.write_text(json.dumps(report, indent=2), encoding='utf-8')
    return rules, art


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--project', type=Path, default=Path(__file__).resolve().parents[1])
    args = parser.parse_args(); plugin = args.project / 'Plugins/BackyardMMO'; data = plugin / 'Content/Data'
    catalog_path = data / 'catalog.json'; catalog = json.loads(catalog_path.read_text())
    rules, art = prepare_chaos_presentation(args.source, plugin / 'SourceAssets', data, catalog['buildings'])
    catalog_path.write_text(json.dumps(catalog, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    print(f"Prepared {len(art['derived'])} static bases, {len(art['effects'])} original weapon effects and {len(rules['weapons'])} Chaos weapons.")
