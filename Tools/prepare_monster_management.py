"""Prepare original Juicer cells and retain source evidence for monster management.

This tool composes original pixels only. The supplied Juicer strip has 51 cells,
although BUILDING9's runtime counter reaches 52; the missing final cell holds
the last complete frame rather than sampling outside the image.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import shutil
from pathlib import Path

from PIL import Image
from prepare_combat import _building_atlas


SOURCE_FILES = (
    'YARD_PROPS.as', 'HATCHERYCC.as', 'HATCHERYCCPOPUP.as',
    'HATCHERYCCPOPUP_CLIP.as', 'BUILDING16.as', 'BUILDING9.as',
    'HOUSINGPOPUP.as', 'HOUSINGPOPUP_CLIP.as', 'BUILDING13.as',
    'HatcheryBase.as', 'HATCHERY.as', 'BUILDINGINFO.as', 'STORE.as',
    'BASE.as', 'MONSTERBUNKERPOPUP.as', 'CREATURELOCKER.as', 'FIREBALLS.as',
    'GIBLET_CLIP.as', 'GIBLET.as', 'GIBLETS.as',
    'FIREBALL.as', 'CREATURES.as', 'com/monsters/monsters/MonsterBase.as',
    'com/monsters/pathing/PATHING.as',
    'com/monsters/monsters/creeps/CreepBase.as',
    'com/monsters/monsters/creeps/Zafreeti.as',
    'com/monsters/monsters/creeps/Vorg.as',
)


def prepare_monster_management(source: Path, assets: Path, data: Path,
                               buildings: list, monsters: list, effects: dict) -> dict:
    juicer = next(building for building in buildings if building['id'] == 9)
    cache = {}
    for level in juicer['levels']:
        animation = _building_atlas(assets, juicer, level, '', cache)
        if not animation or animation['frames'] != 51:
            raise ValueError('Expected 51 complete cells in the supplied original Juicer strip')
        animation.update(
            mode='juicer', fps=20, loop=False, directions=1,
            sourceDisplayHz=40, sourceTickDivisor=2,
            sourceDeclaredFrames=51, sourcePlaybackFrames=52,
            sourceFrameCycle=[min(frame, 50) for frame in range(52)],
            idleFrame=0, idleFrames=[0], sourceInitialTick=2,
            soundFrame=0, gibletFrame=14,
            source='client/scripts/BUILDING9.as:TickFast/AnimFrame/Setup',
            endpointPolicy='Runtime cell51 is absent in the 3060px strip; hold complete cell50. After wrap the counter resets to0 and playback stops until another arrival.',
        )
        level['animation'] = animation
    juicer['juicerPresentation'] = {
        'source': 'client/scripts/BUILDING9.as:Blend/TickFast/AnimFrame',
        'sound': 'juice', 'spoutPoint': [0, 12], 'spoutHeight': 28,
        'damagedPolicy': 'Use the original static damaged/destroyed composite; no damaged animation strip exists.',
    }
    original_creatures = json.loads((data / 'Original/CREATURELOCKER.json').read_text())
    for monster in monsters:
        monster['antiHeal'] = bool(original_creatures.get(monster['id'], {}).get('antiHeal', False))
        if monster['id'] not in ('C15', 'C16'):
            continue
        name = 'Zafreeti' if monster['id'] == 'C15' else 'Vorg'
        monster['projectileSource'] = (
            f'client/scripts/com/monsters/monsters/creeps/{name}.as:rangedAttack; '
            'client/scripts/FIREBALLS.as:Spawn2 nonpositive damage selects frame2')
        monster['presentation']['attackSource'] = (
            'client/scripts/com/monsters/monsters/creeps/CreepBase.as:tickBAttackHeal')
        monster['presentation']['hover']['baseOffsetPixels'] = -144
        monster['presentation']['hover']['baseOffsetSource'] = (
            'CreepBase.as: maxAltitude108; graphicY=-altitude-36+sin(frame/50)*5')

    giblet_path = 'source_client/shapes/1707.png'
    with Image.open(assets / giblet_path) as image:
        width, height = image.size
    effects['juicerGiblet'] = {
        'texture': giblet_path, 'textureWidth': width, 'textureHeight': height,
        'frameWidth': width, 'frameHeight': height, 'pixelWidth': width, 'pixelHeight': height,
        'columns': 1, 'rows': 1, 'frames': 1, 'directions': 1, 'fps': 0, 'loop': False,
        'pivotX': 2.55, 'pivotY': 2.8, 'sourceShape': 1707, 'sourceScale': 0.8,
        'source': 'client/scripts/_assets/assets.swf: GIBLET_CLIP symbol1709 -> mcDot sprite1708 -> shape1707',
        'sourcePlacement': {'sprite': 1708, 'translateX': -2.55, 'translateY': -2.8},
        'animationMode': 'source_particle_arc',
    }

    original = data / 'Original' / 'MonsterManagement'
    sources = {}
    for relative in SOURCE_FILES:
        path = source / 'client/scripts' / relative
        destination = original / relative
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(path, destination)
        sources['client/scripts/' + relative] = {
            'file': relative, 'bytes': path.stat().st_size,
            'sha256': hashlib.sha256(path.read_bytes()).hexdigest(),
        }
    report = {
        'schema': 1, 'sources': sources, 'originalPixelsModified': False,
        'juicer': {
            'uniqueAtlases': len(cache), 'buildingLevels': len(juicer['levels']),
            'animation': juicer['levels'][0]['animation'],
            'conversionRates': [0.6, 0.8, 1.0],
            'sourceHealthGate': 'strictly greater than half HP, built, not upgrading',
        },
        'hcc': {'queueGroups': 7, 'groupLimit': 20, 'dispatchHealthAbove': 10,
                'constructionWaitingRefund': 1.0, 'destructionWaitingRefund': 0.75,
                'source': 'BUILDING16.as; HATCHERYCC.as; HATCHERYCCPOPUP.as'},
        'healers': {'activeClass': 'Zafreeti', 'sourceBlockedClass': 'Vorg',
                    'rangePixels': 150, 'searchGroundPixels': 600,
                    'projectileSource': 'FIREBALLS.as:Spawn2 frame2',
                    'antiHeal': True},
        'giblet': effects['juicerGiblet'],
    }
    (data / 'monster-management-provenance.json').write_text(
        json.dumps(report, indent=2) + '\n', encoding='utf-8')
    return report


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--plugin', type=Path,
                        default=Path(__file__).resolve().parents[1] / 'Plugins/BackyardMMO')
    args = parser.parse_args()
    assets, data = args.plugin / 'SourceAssets', args.plugin / 'Content/Data'
    catalog_path = data / 'catalog.json'
    catalog = json.loads(catalog_path.read_text(encoding='utf-8'))
    report = prepare_monster_management(args.source, assets, data,
                                       catalog['buildings'], catalog['monsters'], catalog['effects'])
    catalog_path.write_text(json.dumps(catalog, ensure_ascii=False, indent=2), encoding='utf-8')
    # Refresh the same fixed importer manifest used by the full asset pipeline.
    from prepare_assets import object_path
    manifest = []
    destinations = set()
    for path in sorted(assets.rglob('*')):
        if not path.is_file():
            continue
        relative = path.relative_to(assets).as_posix()
        entry = {'source': relative, 'sha256': hashlib.sha256(path.read_bytes()).hexdigest(),
                 'bytes': path.stat().st_size, 'objectPath': object_path(relative),
                 'importable': path.suffix.lower() in ('.png', '.jpg', '.jpeg', '.wav')}
        if entry['importable']:
            key = entry['objectPath'].lower()
            if key in destinations:
                raise ValueError('Duplicate Unreal asset path: ' + relative)
            destinations.add(key)
        if path.suffix.lower() in ('.png', '.jpg', '.jpeg'):
            with Image.open(path) as image:
                entry.update(width=image.width, height=image.height, mode=image.mode)
        manifest.append(entry)
    (data / 'asset-manifest.json').write_text(
        json.dumps({'schema': 1, 'root': 'SourceAssets', 'assets': manifest}, indent=2), encoding='utf-8')
    conversion_path = data / 'conversion-report.json'
    conversion = json.loads(conversion_path.read_text())
    conversion.update(assetFiles=len(manifest), importableAssets=sum(x['importable'] for x in manifest),
                      sourceBytes=sum(x['bytes'] for x in manifest))
    conversion_path.write_text(json.dumps(conversion, indent=2), encoding='utf-8')
    print(json.dumps({'juicerAtlases': report['juicer']['uniqueAtlases'],
                      'sourceFiles': len(report['sources']), 'assetFiles': len(manifest)}))


if __name__ == '__main__':
    main()
