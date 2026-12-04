#!/usr/bin/env python3
"""Prepare original Monster Lab research data and unchanged native UI artwork.

Reads restricted ActionScript literals and SWF display records, never executes
Flash. All image references use existing byte-identical SourceAssets files.
Combat behavior is intentionally not inferred from the old UI effect arrays.
"""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import zlib

from PIL import Image
from prepare_mission_art import _Reader, _tags


ORDER = ('C3', 'C4', 'C7', 'C8', 'C5', 'C9', 'C11', 'C13', 'C14', 'C12')
SWF_FILE = 'client/scripts/_assets/assets.swf'
SOURCE_FILES = (
    'client/scripts/MONSTERLAB.as', 'client/scripts/MONSTERLABPOPUP.as',
    'client/scripts/MONSTERLABPOPUP_CLIP.as', 'client/scripts/MONSTERLABITEM_CLIP.as',
    'server/public/gamestage/assets/english.json',
)
LABELS = {
    'title': 'monsterlab_title', 'idle': 'lab_selectability',
    'currentlyResearching': 'monsterlab_currentlyresearching', 'level': 'lab_level',
    'ability': 'lab_ability', 'requiredLab': 'monsterlab_requiredlevel',
    'requiredMonster': 'monsterlab_requiredlevel2', 'locked': 'lab_locked',
    'instantDescription': 'lab_upgradeinstant', 'cancelPrompt': 'lab_confirmcancel',
    'cancelResearch': 'lab_confirmcancel_btn', 'complete': 'lab_powerup_complete',
    'cancel': 'btn_cancel', 'speedup': 'btn_speedup', 'start': 'btn_startunlocking',
    'useShiny': 'btn_useshiny', 'maxed': 'acad_err_fullytrained',
}
UI_SHAPES = {
    'frame': 1, 'button': 8, 'detailPanel': 1710, 'listOutline': 1718,
    'rowBackground': 2521, 'rowOutline': 2524, 'rowIconFrame': 2525,
    'portraitFrame': 241, 'statusFrame': 1721, 'levelBadge': 2143,
    'progressTrack': 1346, 'progressFill': 1577, 'progressNext': 1433,
}
SPRITES = {2, 13, 1580, 1579, 1711, 1715, 1716, 1719, 1722, 1731,
           2145, 2522, 2526, 2527}
TEXTS = {1720, 1723, 1724, 1725, 1726, 1727, 1728, 1729, 1730, 2523, 2144}


def _text(source: Path, relative: str) -> str:
    return (source / relative).read_text(encoding='utf-8-sig')


def _require(fragment: str, source: str, description: str) -> None:
    if fragment not in source:
        raise ValueError('Original Monster Lab rule changed: ' + description)


def read_lab_rules(source: Path) -> dict:
    # Lazy import permits prepare_assets to call this optional preparation step.
    from prepare_assets import LiteralParser
    raw = _text(source, SOURCE_FILES[0])
    marker = '_powerupProps = '
    props = LiteralParser(raw[raw.index(marker) + len(marker):]).value()
    ordered = sorted(props, key=lambda key: props[key]['order'])
    if tuple(ordered) != ORDER or [props[key]['order'] for key in ordered] != list(range(1, 11)):
        raise ValueError('Original ten-power Monster Lab order changed')
    guards = {
        '_type = 116;': 'building identity',
        'param2 > _lvl.Get()': 'Lab level requirement',
        'GLOBAL.player.m_upgrades[param1].level < param2 + 1': 'monster training requirement',
        'CREATURELOCKER._lockerData[param1].t < 2': 'completed unlock requirement',
        'GetPuttyCost(_upgrading, this._upgradeLevel) * -1': 'full cancel refund',
        'GLOBAL.Timestamp() + GetTimeCost(param1, param2)': 'absolute completion deadline',
        'STORE.GetTimeCost(GetTimeCost(param1, param2), false)': 'instant time price',
        'Math.ceil(Math.pow(Math.sqrt(GetPuttyCost(param1, param2) / 2), 0.75))': 'instant resource price',
        'BASE.Purchase("IPU", instantCost, "monsterlab")': 'instant Shiny purchase',
    }
    for fragment, name in guards.items(): _require(fragment, raw, name)
    english = json.loads(_text(source, SOURCE_FILES[-1]))
    english = english.get('core', english)
    powers = []
    for kind in ordered:
        entry = props[kind]
        if len(entry['costs']) != 3 or len(entry['effect']) != 3:
            raise ValueError('Every original Lab power must have three levels')
        levels = []
        for level, (putty, seconds) in enumerate(entry['costs'], 1):
            if not all(type(value) is int and value > 0 for value in (putty, seconds)):
                raise ValueError('Invalid literal Lab research cost/time')
            levels.append({'level': level, 'putty': putty, 'seconds': seconds,
                           'requiredMonsterLevel': level + 1, 'requiredLabLevel': level})
        powers.append({'type': kind, 'order': entry['order'], 'name': english[entry['name']],
                       'description': english[entry['description']],
                       'upgradeDescription': english[entry['upgrade_description']],
                       'abilityLabel': entry['ability'], 'sourceEffect': entry['effect'],
                       'levels': levels,
                       'sourceLabelKeys': {name: entry[key] for name, key in (
                           ('name', 'name'), ('description', 'description'),
                           ('upgradeDescription', 'upgrade_description'))}})
    popup = _text(source, SOURCE_FILES[1])
    _require('this._abilityUpgradesList.sortOn(["order"], Array.NUMERIC)', popup, 'source list order')
    _require('offset += 60;', popup, 'source list spacing')
    _require('STORE.SpeedUp("SP4")', popup, 'active job Finish Now route')
    return {
        'schema': 1, 'buildingType': 116, 'maxPowerLevel': 3, 'powers': powers,
        'ui': {name: english[key] for name, key in LABELS.items()}, 'sourceLabelKeys': LABELS,
        'researchRules': {
            'resource': 'putty', 'singleActiveJob': True, 'refundFraction': 1,
            'requiredMonsterLevel': 'targetPowerLevel + 1',
            'requiredLabLevel': 'targetPowerLevel', 'completedLockerUnlockRequired': True,
            'savedAbsoluteDeadline': True, 'damagePausesResearch': False,
            'researchBlocksLabUpgradeAndRecycle': True,
            'instantItem': 'IPU', 'instantCostsShinyOnly': True,
            'instantPriceFormula': 'GetTimeCost(fullResearchSeconds, false) + ceil(pow(sqrt(putty / 2), 0.75))',
            'activeFinishNowItem': 'SP4', 'activeFinishNowUsesRemainingTime': True,
            'displayEffectPolicy': 'sourceEffect and abilityLabel reproduce the original popup only. Active monster classes define executable combat behavior; the host must never use these UI arrays as a combat implementation.',
        },
        'sourceBranch': 'Supplied active overworld Monster Lab; excludes Inferno Lab and inactive/rebalance creep classes.',
    }


def read_lab_swf(path: Path) -> dict:
    data = path.read_bytes()
    if data[:3] == b'CWS': data = data[:8] + zlib.decompress(data[8:])
    elif data[:3] != b'FWS': raise ValueError('Unsupported source SWF compression')
    if len(data) < 8: raise ValueError('Truncated source SWF header')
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
                    if name in ('MONSTERLABPOPUP_CLIP', 'MONSTERLABITEM_CLIP'):
                        result['symbols'][name] = identity
            elif code in (2, 22, 32, 83):
                identity = r.u16()
                if identity in shapes: result['shapes'][str(identity)] = {'bounds': r.rect()}
            elif code == 39:
                identity, declared = r.u16(), r.u16()
                parse(body, r.position, identity)
                if identity in SPRITES and len(result['sprites'][str(identity)]['frames']) != declared:
                    raise ValueError('Monster Lab SWF frame count mismatch')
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
    if result['symbols'] != {'MONSTERLABITEM_CLIP': 2527, 'MONSTERLABPOPUP_CLIP': 1731}:
        raise ValueError('Original Monster Lab SWF symbols changed')
    for key, required in [('shapes', shapes), ('sprites', SPRITES), ('text', TEXTS)]:
        if set(map(int, result[key])) != required: raise ValueError('Missing Monster Lab SWF ' + key)
    return result


def prepare_lab(source: Path, assets: Path, data: Path) -> tuple[dict, dict]:
    source, assets, data = Path(source), Path(assets), Path(data)
    rules, trace = read_lab_rules(source), read_lab_swf(source / SWF_FILE)
    inputs = {}

    def original(relative: str, authored: str) -> dict:
        raw = (assets / relative).read_bytes()
        if raw != (source / authored).read_bytes(): raise ValueError('Original Lab asset mismatch: ' + relative)
        with Image.open(assets / relative) as image: width, height = image.size
        inputs[relative] = {'source': authored, 'sha256': hashlib.sha256(raw).hexdigest(), 'width': width, 'height': height}
        return {'texture': relative, 'pixelWidth': width, 'pixelHeight': height}

    ui = {}
    for name, shape in UI_SHAPES.items():
        retained = 3032 if shape == 8 else shape
        ui[name] = {**original(f'source_client/shapes/{retained}.png', f'client/shapes/{shape}.png'),
                    'shape': shape, **trace['shapes'][str(shape)]}
    popup = trace['sprites']['1731']['frames'][0]
    item = trace['sprites']['2527']['frames'][0]
    ui.update({'sourceRowPitch': 60, 'sourcePopupPlacements': popup,
               'sourceRowPlacements': item, 'sourceFonts': trace['text'],
               'sourceListScrollStep': 20, 'sourceListScrollbarX': 190})
    powers = []
    for kind in ORDER:
        row = {'type': kind}
        for role, size, extension in [('portrait', 150, 'png'), ('status', 75, 'jpg'), ('icon', 50, 'jpg')]:
            relative = f'popups/{kind}-LAB-{size}.{extension}'
            original(relative, 'server/public/assets/' + relative)
            row[role] = relative
        powers.append(row)
    refs = {}
    for relative in SOURCE_FILES:
        raw = (source / relative).read_bytes(); destination = data / 'Original/Lab' / relative
        destination.parent.mkdir(parents=True, exist_ok=True); destination.write_bytes(raw)
        refs[relative] = {'file': 'Original/Lab/' + relative, 'sha256': hashlib.sha256(raw).hexdigest(), 'bytes': len(raw)}
    swf = (source / SWF_FILE).read_bytes()
    refs[SWF_FILE] = {'file': 'Original/Store/client/scripts/_assets/assets.swf',
                     'sha256': hashlib.sha256(swf).hexdigest(), 'bytes': len(swf),
                     'retained': 'Relevant decoded sourceTrace records; full SWF is retained under Original/Store/client/scripts/_assets/assets.swf.'}
    art = {'schema': 1, 'buildingType': 116, 'powers': powers, 'ui': ui,
           'sourceTrace': trace, 'sourceFiles': refs, 'inputs': inputs,
           'policy': 'Every referenced image is an unchanged original asset. Source display placements and fonts are evidence for native layout; Unreal rendering remains unverified.',
           'engineRenderingVerified': False}
    data.mkdir(parents=True, exist_ok=True)
    for name, value in [('lab-rules.json', rules), ('lab-art.json', art)]:
        (data / name).write_text(json.dumps(value, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    return rules, art


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--project', type=Path, default=Path(__file__).resolve().parents[1])
    args = parser.parse_args(); plugin = args.project / 'Plugins/BackyardMMO'
    rules, art = prepare_lab(args.source, plugin / 'SourceAssets', plugin / 'Content/Data')
    print(f"Prepared Monster Lab: {len(rules['powers'])} powers / 30 research levels, 30 portraits, {len(art['inputs'])} unchanged original UI images")
