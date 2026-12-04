"""Resolve mission presentation to supplied original art and retain SWF evidence.

No images are painted or modified. Missing named mission bitmaps use explicitly
recorded original popup/building/monster illustrations; they are not described
as the missing exact image. The game reads prepared JSON and native textures,
never the Flash movie or this optional Python preparation tool.
"""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import zlib

from PIL import Image


ICON_FALLBACKS = {
    # Exact QUESTS icon filenames are absent, including its original misspellings.
    # These supplied tribe portraits remain byte-identical and explicitly marked.
    'icon_tribe_legonnaire.png': 'monsters/tribe_legionnaire_50.jpg',
    'icon_tribe_kozu.png': 'monsters/tribe_kozu_50.jpg',
    'icon_tribe_abunakki.png': 'monsters/tribe_abunakki_50.jpg',
    'icon_tribe_deadnaut.png': 'monsters/tribe_dreadnaut_50.jpg',
    # QUESTS requests an absent icon; retain the original Catapult thumbnail.
    'icon_catapult.png': 'buildingthumbs/51.1.png',
    'icon_hatchery.png': 'buildingthumbs/13.1.png',
    'icon_storage.png': 'buildingthumbs/6.png',
    'icon_mushroomsoup.png': 'popups/mushroomsoup.png',
    'icon_monsterlocker.png': 'buildingthumbs/8.1.png',
    'icon_nextlevel.png': 'popups/nextlevel2.v2.png',
    'icon_cannon.png': 'buildingthumbs/20.png',
    'icon_tesla.png': 'buildingthumbs/25.png',
    'icon_mushroombooty.png': 'popups/goldmushroom.png',
    'icon_mushroompizza.png': 'popups/mushroomsoup.png',
    'icon_mushroombling.png': 'popups/mushroombling.png',
    'icon_slotmachine.png': 'popups/slotmachine.png',
    'icon_burger.png': 'popups/burger.png',
    'icon_gatherer.png': 'popups/gatherer.v2.png',
    'icon_trenchcoat.png': 'popups/trenchcoat.v2.png',
    'icon_wallstreet.png': 'popups/wallstreet.v2.png',
    'icon_smoothie.png': 'popups/smoothie.v2.png',
    'icon_monstershake.png': 'popups/monstershake.v2.png',
    # The supplied QUESTS source spells this filename "magarita".
    'icon_magarita.png': 'popups/margarita.png',
    **{f'icon_TH-L{n}.png': f'buildingthumbs/14.{n}.png' for n in range(2, 6)},
    **{f'icon_B{n}-L3.png': f'buildingthumbs/{n}.3.png' for n in range(1, 5)},
    **{f'icon_C{n}.png': f'monsters/C{n}-portrait.jpg' for n in range(2, 14)},
}
IMAGE_FALLBACKS = {
    'building-sniper.png': 'buildingthumbs/21.png',
    'building-cannon.v2.png': 'popups/building-cannon.png',
    'building-tesla.png': 'buildingthumbs/25.png',
    'building-twig-L3.png': 'buildingthumbs/1.3.png',
    'building-pebbles-L3.v2.png': 'buildingthumbs/2.3.png',
    'building-putty-L3.v2.png': 'buildingthumbs/3.3.png',
    'building-putty-L3.png': 'buildingthumbs/3.3.png',
    'building-goo-L3.v2.png': 'buildingthumbs/4.3.png',
    'building-goo-L3.png': 'buildingthumbs/4.3.png',
    'building-townhall-L3.v4.png': 'popups/building-townhall-L3.v2.png',
    'mushroombooty.png': 'popups/goldmushroom.png',
    'mushroompizza.png': 'popups/mushroomsoup.png',
}
SHAPES = {
    'detailFrame': 1, 'check': 134, 'rowOn': 1911, 'canvas': 1912,
    'canvasGlare': 1914, 'canvasOutline': 1916, 'border': 1919,
    'header': 1926, 'arrowUp': 1930, 'arrowDisabled': 1931,
    'toggleEnabled': 1935, 'toggleClosed': 1936, 'toggleWaiting': 1937,
    'toggleDown': 1938, 'footer': 1945, 'rowOff': 2567,
    'rowCollect': 2568, 'rowPriority': 2569, 'readyIconCover': 2574,
    'disabledOverlay': 2575, 'rowOutline': 2576,
    'rewardTwigs': 2026, 'rewardPebbles': 2029, 'rewardPutty': 2030,
    'rewardGoo': 2031, 'rewardShiny': 2032,
}
SPRITES = (2, 135, 1913, 1915, 1917, 1922, 1929, 1934, 1941, 1943,
           1947, 1948, 2039, 2571, 2577, 2850)
TEXTS = (1942, 2024, 2027, 2028, 2033, 2572, 2573, 2848, 2849)
SOURCE_FILES = (
    'client/scripts/_assets/assets.swf',
    'client/scripts/UI_MISSIONMENU_CLIP.as',
    'client/scripts/UI_MISSIONS_ITEM_CLIP.as',
    'client/scripts/MISSIONS_INFO_CLIP.as',
    'client/scripts/com/monsters/missions/UI_MISSIONMENU.as',
    'client/scripts/com/monsters/missions/MISSIONS_ITEM.as',
    'client/scripts/com/monsters/missions/MISSIONS_INFO.as',
    'client/scripts/com/monsters/ui/UI_BOTTOM.as',
)


class _Reader:
    def __init__(self, data: bytes, position: int = 0):
        self.data, self.position, self.bit = data, position, 0

    def bits(self, count: int) -> int:
        value = 0
        for _ in range(count):
            value = value * 2 + ((self.data[self.position] >> (7 - self.bit)) & 1)
            self.bit += 1
            if self.bit == 8:
                self.position += 1
                self.bit = 0
        return value

    def signed(self, count: int) -> int:
        value = self.bits(count)
        return value - (1 << count) if count and value & (1 << (count - 1)) else value

    def align(self):
        if self.bit:
            self.position += 1
            self.bit = 0

    def u8(self):
        self.align()
        result = self.data[self.position]
        self.position += 1
        return result

    def u16(self):
        self.align()
        result = struct.unpack_from('<H', self.data, self.position)[0]
        self.position += 2
        return result

    def string(self):
        self.align()
        end = self.data.index(b'\0', self.position)
        result = self.data[self.position:end].decode('utf-8')
        self.position = end + 1
        return result

    def rect(self):
        count = self.bits(5)
        result = [self.signed(count) / 20 for _ in range(4)]
        self.align()
        return result

    def matrix(self):
        sx = sy = 1.0
        r0 = r1 = 0.0
        if self.bits(1):
            count = self.bits(5)
            sx, sy = self.signed(count) / 65536, self.signed(count) / 65536
        if self.bits(1):
            count = self.bits(5)
            r0, r1 = self.signed(count) / 65536, self.signed(count) / 65536
        count = self.bits(5)
        tx, ty = self.signed(count) / 20, self.signed(count) / 20
        self.align()
        return [sx, r0, r1, sy, tx, ty]

    def color_transform(self):
        add, multiply, count = self.bits(1), self.bits(1), self.bits(4)
        mult = [self.signed(count) / 256 for _ in range(4)] if multiply else [1] * 4
        offsets = [self.signed(count) for _ in range(4)] if add else [0] * 4
        self.align()
        return [mult, offsets]


def _tags(data: bytes, position: int):
    while position < len(data):
        raw = struct.unpack_from('<H', data, position)[0]
        position += 2
        code, length = raw >> 6, raw & 63
        if length == 63:
            length = struct.unpack_from('<I', data, position)[0]
            position += 4
        if position + length > len(data):
            raise ValueError('Truncated source SWF tag')
        yield code, data[position:position + length]
        position += length
        if code == 0:
            break


def read_source_ui(swf: Path) -> dict:
    """Read relevant placement, shape and text data; never execute Flash code."""
    data = swf.read_bytes()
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
                if ident in SHAPES.values():
                    result['shapes'][str(ident)] = {'bounds': reader.rect()}
            elif code == 39:
                ident, declared = reader.u16(), reader.u16()
                parse(body, reader.position, ident)
            elif code in (26, 70) and owner in SPRITES:
                flags = reader.u8()
                flags2 = reader.u8() if code == 70 else 0
                depth = reader.u16()
                value = display.get(depth, {}).copy()
                if flags2 & 8:
                    value['class'] = reader.string()
                if flags & 2:
                    value['id'] = reader.u16()
                if flags & 4:
                    value['matrix'] = reader.matrix()
                if flags & 8:
                    value['colorTransform'] = reader.color_transform()
                if flags & 16:
                    value['ratio'] = reader.u16()
                if flags & 32:
                    value['name'] = reader.string()
                if flags & 64:
                    value['clipDepth'] = reader.u16()
                display[depth] = value
            elif code == 28 and owner in SPRITES:
                display.pop(reader.u16(), None)
            elif code == 1 and owner in SPRITES:
                frames.append({str(depth): value.copy() for depth, value in display.items()})
            elif code == 43 and owner in SPRITES:
                labels[str(len(frames) + 1)] = reader.string()
            elif code == 37:
                ident = reader.u16()
                if ident not in TEXTS:
                    continue
                entry = {'bounds': reader.rect()}
                names = ('HasText', 'WordWrap', 'Multiline', 'Password', 'ReadOnly', 'HasTextColor',
                         'HasMaxLength', 'HasFont', 'HasFontClass', 'AutoSize', 'HasLayout',
                         'NoSelect', 'Border', 'WasStatic', 'HTML', 'UseOutlines')
                flags = {name: bool(reader.bits(1)) for name in names}
                entry['flags'] = flags
                if flags['HasFont']:
                    entry['fontId'] = reader.u16()
                if flags['HasFontClass']:
                    entry['fontClass'] = reader.string()
                if flags['HasFont']:
                    entry['fontPixels'] = reader.u16() / 20
                if flags['HasTextColor']:
                    entry['colorRGBA'] = [reader.u8() for _ in range(4)]
                if flags['HasMaxLength']:
                    entry['maxLength'] = reader.u16()
                if flags['HasLayout']:
                    entry['align'] = reader.u8()
                    entry['marginsIndentLeadingTwips'] = [reader.u16() for _ in range(4)]
                entry['variableName'] = reader.string()
                if flags['HasText']:
                    entry['authoredText'] = reader.string()
                result['text'][str(ident)] = entry
        if owner in SPRITES:
            result['sprites'][str(owner)] = {'frames': frames, 'labels': labels}

    parse(data, cursor.position)
    if set(map(int, result['shapes'])) != set(SHAPES.values()):
        raise ValueError('Expected original mission UI shapes were not found')
    if set(map(int, result['sprites'])) != set(SPRITES):
        raise ValueError('Expected original mission UI sprites were not found')
    if set(map(int, result['text'])) != set(TEXTS):
        raise ValueError('Expected original mission UI text records were not found')
    return result


def prepare_mission_art(source_root: Path, assets_dir: Path, data_dir: Path, missions: list[dict]) -> dict:
    source_root, assets_dir, data_dir = Path(source_root), Path(assets_dir), Path(data_dir)
    inputs = {}

    def original(relative: str) -> str:
        path = assets_dir / relative
        authored = (source_root / 'client' / relative.removeprefix('source_client/')) if relative.startswith('source_client/') else source_root / 'server/public/assets' / relative
        raw = path.read_bytes()
        if raw != authored.read_bytes():
            raise ValueError(f'Mission artwork differs from its original bytes: {relative}')
        with Image.open(path) as bitmap:
            width, height = bitmap.size
        inputs[relative] = {'sha256': hashlib.sha256(raw).hexdigest(), 'width': width,
                            'height': height, 'source': authored.relative_to(source_root).as_posix()}
        return relative

    def resolve(name: str, directory: str, alternatives: dict) -> tuple[str, bool]:
        if not name or Path(name).name != name or '\\' in name:
            raise ValueError(f'Expected one original mission filename: {name!r}')
        requested = directory + '/' + name
        if (assets_dir / requested).is_file():
            return original(requested), False
        if name not in alternatives:
            raise ValueError(f'No audited fallback for absent mission artwork: {requested}')
        return original(alternatives[name]), True

    rows = []
    for mission in missions:
        icon, icon_fallback = resolve(mission['questicon'], 'missionicon', ICON_FALLBACKS)
        image, image_fallback = resolve(mission['questimage'], 'popups', IMAGE_FALLBACKS)
        rows.append({'id': mission['id'], 'iconTexture': icon, 'imageTexture': image,
                     'requestedIcon': 'missionicon/' + mission['questicon'],
                     'requestedImage': 'popups/' + mission['questimage'],
                     'iconFallback': icon_fallback, 'imageFallback': image_fallback})
    if len({row['id'] for row in rows}) != len(rows):
        raise ValueError('Duplicate mission art IDs')

    trace = read_source_ui(source_root / SOURCE_FILES[0])
    ui = {}
    for name, ident in SHAPES.items():
        relative = original(f'source_client/shapes/{ident}.png')
        ui[name] = {'texture': relative, 'shape': ident, **trace['shapes'][str(ident)],
                    'pixelWidth': inputs[relative]['width'], 'pixelHeight': inputs[relative]['height']}
    report = {
        'schema': 1, 'missions': rows, 'ui': ui,
        'layout': {'width': 380, 'height': 208, 'rowWidthProperty': 340, 'rowArtWidth': 350,
                   'rowHeight': 32, 'rowPadding': 2, 'defaultSlots': 4, 'slotsWithoutPriority': 5,
                   'pendingRows': 10, 'priorityRows': 1, 'screenAnchor': 'right bottom - 30 pixels',
                   'headerHeight': 30, 'rowNamePosition': [42, 2], 'rowDescriptionPosition': [42, 15.5],
                   'sourceDetailFrameSize': [340, 410], 'toggleSeconds': 0.5},
        'sourceTrace': trace,
        'sourceFiles': {name: {'sha256': hashlib.sha256((source_root / name).read_bytes()).hexdigest(),
                             'bytes': (source_root / name).stat().st_size} for name in SOURCE_FILES},
        'inputs': inputs,
        'policy': 'Every image references existing byte-identical original artwork. Missing exact quest bitmaps have explicitly marked alternatives; no missing original is fabricated. Native UI supplies live text and interactions.',
        'fallbackCount': {'icons': sum(row['iconFallback'] for row in rows),
                          'illustrations': sum(row['imageFallback'] for row in rows)},
        'engineRenderingVerified': False,
    }
    data_dir.mkdir(parents=True, exist_ok=True)
    (data_dir / 'mission-art.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    return report


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--project', type=Path, default=Path(__file__).resolve().parents[1])
    args = parser.parse_args()
    plugin = args.project / 'Plugins/BackyardMMO'
    rules = json.loads((plugin / 'Content/Data/missions-rules.json').read_text())
    report = prepare_mission_art(args.source, plugin / 'SourceAssets', plugin / 'Content/Data', rules['missions'])
    print(f"Resolved {len(report['missions'])} missions using {len(report['inputs'])} original images; fallbacks: {report['fallbackCount']}")
