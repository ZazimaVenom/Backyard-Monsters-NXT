#!/usr/bin/env python3
"""Prepare the Lab's independent original layers; never rewrite original assets.

The three research strips have independent 32/5/5 counters. Composing a
32-frame loop would visibly reset the two smaller strips at the wrong time.
Only the static shadow/top base and the original venom bitmap's transparent
descriptor padding are derived; all moving cells are read from intact sheets.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import re
from pathlib import Path
from PIL import Image, ImageOps


def _object_path(relative: str) -> str:
    def safe(value: str) -> str:
        value = re.sub(r'[^A-Za-z0-9_]', '_', value)
        return 'T_' + value if value[:1].isdigit() else value or 'Asset'
    path = Path(relative)
    parts = [safe(p) for p in path.parts[:-1]] + [safe(path.stem)]
    return '/BackyardMMO/Art/' + '/'.join(parts) + '.' + parts[-1]


def prepare(root: Path) -> dict:
    plugin = root / 'Plugins/BackyardMMO'
    assets, data = plugin / 'SourceAssets', plugin / 'Content/Data'
    catalog_path = data / 'catalog.json'
    catalog = json.loads(catalog_path.read_text(encoding='utf-8'))
    building = next(b for b in catalog['buildings'] if b['id'] == 116)
    levels = building['levels']
    assert len(levels) == 3 and all(l['imageLayers'] == levels[0]['imageLayers'] for l in levels)
    specs = levels[0]['imageLayers']
    base_parts = []
    sources = []
    for name in ('shadow', 'top'):
        spec = specs[name]
        relative = building['imageBaseURL'] + spec[0]
        path = assets / relative
        with Image.open(path) as original:
            image = original.convert('RGBA')
        if name == 'shadow':
            alpha = ImageOps.invert(image.convert('L'))
            image = Image.new('RGBA', image.size, (0, 0, 0, 0))
            image.putalpha(alpha)
        x, y = spec[1]
        base_parts.append((image, x, y))
        sources.append({'texture': relative, 'sha256': hashlib.sha256(path.read_bytes()).hexdigest()})
    left = min(p[1] for p in base_parts)
    top = min(p[2] for p in base_parts)
    right = max(p[1] + p[0].width for p in base_parts)
    bottom = max(p[2] + p[0].height for p in base_parts)
    base = Image.new('RGBA', (right - left, bottom - top), (0, 0, 0, 0))
    for image, x, y in base_parts:
        base.alpha_composite(image, (x - left, y - top))
    base_relative = 'derived/buildings/lab/116_base.png'
    (assets / base_relative).parent.mkdir(parents=True, exist_ok=True)
    base.save(assets / base_relative)
    layers = []
    for name in ('anim', 'anim2', 'anim3'):
        spec = specs[name]
        relative = building['imageBaseURL'] + spec[0]
        path = assets / relative
        with Image.open(path) as original:
            image_width, image_height = original.size
        x, y, width, height = spec[1]
        count = spec[2]
        assert image_width == width * count and image_height == height
        layers.append({'key': name, 'texture': relative,
            'textureWidth': image_width, 'textureHeight': image_height,
            'frameWidth': width, 'frameHeight': height, 'pixelWidth': width, 'pixelHeight': height,
            'columns': count, 'rows': 1, 'frames': count, 'directions': 1,
            'pivotX': -x, 'pivotY': -y,
            'layout': 'linear_frame_index_in_row_major_atlas',
            'mode': 'activity', 'activityGate': 'labResearch', 'fps': 40, 'loop': True,
            'sourceFrameCycle': list(range(count)), 'idleFrames': [0],
            'sourceDisplayHz': 40, 'fastTickDivisor': 3, 'slowTickDivisor': 10,
            'sourceRandomStart': True, 'sourceRandomStartFrames': count - 2,
            'sourceDisplayPhaseCount': 1, 'pausedFrameBehavior': 'hold',
            'source': 'client/scripts/MONSTERLAB.as:TickFast; BFOUNDATION.as:AnimFrame/ImageLoaded',
            'sha256': hashlib.sha256(path.read_bytes()).hexdigest()})
        sources.append({'texture': relative, 'sha256': hashlib.sha256(path.read_bytes()).hexdigest()})
    metadata = {'base': {'texture': base_relative, 'pixelWidth': base.width, 'pixelHeight': base.height,
        'pivotX': -left, 'pivotY': -top}, 'layers': layers,
        'source': 'client/scripts/YARD_PROPS.as:116; MONSTERLAB.as:TickFast; BFOUNDATION.as:AnimFrame',
        'damagedPolicy': 'Use original static damaged/destroyed composite; no intact animation overlays.',
        'clockPolicy': 'Independent source counter and random starting pose for each original layer; hold when idle.'}
    for level in levels:
        level['layeredAnimation'] = metadata

    # SpriteData declares 16x26 but the supplied image is 14x22. Flash copies
    # the existing pixels into a transparent16x26 destination; do not stretch.
    venom_source = 'effects/venom_icon.v2.png'
    with Image.open(assets / venom_source) as original:
        venom = Image.new('RGBA', (16, 26), (0, 0, 0, 0))
        assert original.size == (14, 22)
        venom.paste(original.convert('RGBA'), (0, 0))
    venom_relative = 'derived/effects/lab/venom.png'
    (assets / venom_relative).parent.mkdir(parents=True, exist_ok=True)
    venom.save(assets / venom_relative)
    catalog['effects']['labVenom'] = {'texture': venom_relative, 'textureWidth': 16, 'textureHeight': 26,
        'frameWidth': 16, 'frameHeight': 26, 'pixelWidth': 16, 'pixelHeight': 26,
        'columns': 1, 'rows': 1, 'frames': 1, 'directions': 1, 'fps': 0, 'loop': False,
        'pivotX': 8, 'pivotY': 13,
        'source': 'SPRITES.as:venom; DOTEffect.as:SpriteSheetAnimation(descriptor,1); CStatusEffect.as:updatePosition',
        'sourceTexture': venom_source,
        'sourceSha256': hashlib.sha256((assets / venom_source).read_bytes()).hexdigest(),
        'padding': 'Original 14x22 pixels copied unchanged at0,0 into the source16x26 bitmap.'}
    rocket = dict(catalog['effects']['rocket'])
    rocket.update(mode='directional', pivotX=8, pivotY=8,
        source='client/scripts/FIREBALL.as:Setup/Render; SPRITES.as:rocket',
        sourceScale=1,
        origin='FIREBALL centers its16x16 Bitmap at(-8,-8); SpriteData26,36 is not used by this projectile.')
    catalog['effects']['labRocket'] = rocket
    catalog_path.write_text(json.dumps(catalog, indent=2) + '\n', encoding='utf-8')
    derived = [base_relative, venom_relative]
    manifest_path = data / 'asset-manifest.json'
    manifest = json.loads(manifest_path.read_text(encoding='utf-8')) if manifest_path.exists() else {'schema': 1, 'root': 'SourceAssets', 'assets': []}
    records = {entry['source']: entry for entry in manifest['assets']}
    for relative in derived:
        path = assets / relative
        with Image.open(path) as image:
            records[relative] = {'source': relative, 'sha256': hashlib.sha256(path.read_bytes()).hexdigest(),
                'bytes': path.stat().st_size, 'objectPath': _object_path(relative), 'importable': True,
                'width': image.width, 'height': image.height, 'mode': image.mode}
    manifest['assets'] = [records[key] for key in sorted(records)]
    manifest_path.write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
    report = {'schema': 1, 'building': 116, 'sourceLayers': sources,
        'independentCycles': [32, 5, 5], 'derived': derived,
        'originalsRewritten': False, 'pixelMethod': 'Unscaled original RGBA layers; grayscale multiply shadow encoded as alpha.'}
    (data / 'lab-presentation-provenance.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    return report


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path, default=Path(__file__).resolve().parents[1])
    print(json.dumps(prepare(parser.parse_args().root), indent=2))
