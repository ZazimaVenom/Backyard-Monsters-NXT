"""Extract the reachable original Inferno mission graph without executing Flash.

The seven source records with missing prerequisites remain explicitly excluded.
Surface mission data is never rewritten by this tool.
"""
from __future__ import annotations
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
from PIL import Image
from prepare_missions import balanced, literal

RESOURCE_KEYS = ('twigs', 'pebbles', 'putty', 'goo', 'shiny')
EXCLUDED_IDS = {'IS2', 'IS3', 'IS4', 'IS5', 'IUC10', 'IUC11', 'IUC12'}
SOURCE_FILES = (
    'client/scripts/INFERNO_QUESTS.as', 'client/scripts/QUESTS.as',
    'client/scripts/BRESOURCE.as', 'client/scripts/BFOUNDATION.as',
    'client/scripts/BASE.as', 'client/scripts/HOUSING.as',
    'client/scripts/CREATURELOCKER.as',
    'client/scripts/com/monsters/missions/UI_MISSIONMENU.as',
    'client/scripts/com/monsters/missions/MISSIONS_INFO.as',
    'server/public/gamestage/assets/english.json',
)


def read_definitions(source: Path):
    text = (source / SOURCE_FILES[0]).read_text(encoding='utf-8-sig')
    english = json.loads((source / SOURCE_FILES[-1]).read_text(encoding='utf-8-sig'))
    english = english.get('core', english)
    start = text.index('=') + 1
    while text[start].isspace(): start += 1
    raw, _ = balanced(text, start)
    # Only the exact localization call appearing in the supplied literal is allowed.
    raw = re.sub(r'KEYS\.Get\("([^"]+)"\)', lambda m: json.dumps(english[m[1]]), raw)
    rows = literal(raw)
    if len(rows) != 38 or len({r['id'] for r in rows}) != 38:
        raise ValueError('Original Inferno mission identity/count changed')
    all_ids = {r['id'] for r in rows}
    excluded = {r['id'] for r in rows if r.get('prereq') and r['prereq'] not in all_ids}
    while True:
        updated = excluded | {r['id'] for r in rows if r.get('prereq') in excluded}
        if updated == excluded: break
        excluded = updated
    if excluded != EXCLUDED_IDS: raise ValueError('Original missing-prerequisite graph changed')
    return rows, english, text


def build_rules(source: Path) -> dict:
    rows, english, text = read_definitions(source)
    missions = []
    for row in rows:
        if row['id'] in EXCLUDED_IDS: continue
        reward = row['reward']
        if row.get('block') or len(reward) != 5 or any(type(v) is not int or v < 0 for v in reward) or reward[4]:
            raise ValueError('Unsupported Inferno reward or blocked mission')
        rules = row['rules']
        for key, value in rules.items():
            if key == 'UNLOCK':
                if value not in {'IC' + str(i) for i in range(1, 9)}: raise ValueError('Unknown Inferno species')
            elif not re.fullmatch(r'b\d+lvl|singleclickbank', key) or type(value) is not int or value < 1:
                raise ValueError('Unsupported Inferno mission condition')
        localized = {}
        for field in ('name', 'description', 'hint'):
            localized[field] = english[row[field]]
            for key, value in row.get('keyvars', {}).items():
                localized[field] = localized[field].replace('#' + key + '#', str(value))
        location = text.index('"id": "' + row['id'] + '"')
        missions.append({
            'id': row['id'], 'order': row['order'], 'group': row['group'],
            'priority': int(row.get('priority', 0)), 'list': bool(row.get('list', True)),
            'resourceDomain': 'inferno', 'prereq': [row['prereq']] if row.get('prereq') else [],
            'rules': rules, 'rewards': dict(zip(RESOURCE_KEYS, reward)) | {
                'monsterType': row.get('reward_creatureid', ''), 'monsterCount': row.get('monster_reward', 0)},
            **localized, 'questicon': row['questicon'], 'questimage': row['questimage'],
            'creatureId': row.get('reward_creatureid', ''),
            'source': {'file': SOURCE_FILES[0], 'line': text.count('\n', 0, location) + 1,
                       'localizationKeys': {f: row[f] for f in ('name', 'description', 'hint')},
                       'keyvars': row.get('keyvars', {})},
        })
    if len(missions) != 31: raise ValueError('Expected 31 reachable Inferno missions')
    return {'schema': 1, 'resourceDomain': 'inferno', 'missions': missions,
            'resourceNames': ['Bones', 'Coal', 'Sulfur', 'Magma', 'Shiny'],
            'ui': {'noHousing': english['msg_questi_housing'], 'partialHousing': english['inf_msg_housinglimited']},
            'rewardSemantics': {'resourceStorageCapBypassed': True,
                'xpFormula': 'ceil((sum(nominal resource rewards) + nominal monster count * current researched Magma cost) / 50)',
                'partialMonsterClaimRequiresConfirmation': True, 'partialMonsterClaimConsumesEntireReward': True,
                'partialMonsterXpUsesNominalCount': True, 'walletAndXpDomain': 'inferno', 'monsterDomain': 'inferno'},
            'excluded': [{'id': r['id'], 'prereq': r.get('prereq'), 'reason': 'Missing original prerequisite or descendant of one.'}
                         for r in rows if r['id'] in EXCLUDED_IDS]}


def prepare_art(source: Path, plugin: Path, rules: dict) -> dict:
    assets, data = plugin / 'SourceAssets', plugin / 'Content/Data'
    catalog = json.loads((data / 'catalog.json').read_text())
    buildings = {row['id']: row for row in catalog['infernoBuildings']}
    monsters = {row['id']: row for row in catalog['monsters']}
    inputs, rows = {}, []
    # Missing quest art is an explicitly recorded alternative, never described as
    # a recovered original icon. Use already-shipped source-pixel composites for
    # buildings and an unscaled first sprite frame for monsters.
    def register(relative):
        path = assets / relative
        raw = path.read_bytes()
        with Image.open(path) as image: width, height = image.size
        inputs[relative] = {'sha256': hashlib.sha256(raw).hexdigest(), 'width': width, 'height': height}
        return relative
    for mission in rules['missions']:
        requested_image = 'popups/' + mission['questimage']
        requested_icon = 'missionicon/' + mission['questicon']
        image = requested_image
        fallback = not (assets / image).is_file()
        proof = ''
        if fallback:
            monster = mission['rewards']['monsterType']
            if monster and 'UNLOCK' in mission['rules']:
                entry = monsters[monster]; sprite = entry['sprite']; texture = entry['texture']
                frame_width, frame_height = round(sprite['frameWidth']), round(sprite['frameHeight'])
                image = 'derived/inferno/missions/' + monster + '.png'
                dest = assets / image; dest.parent.mkdir(parents=True, exist_ok=True)
                with Image.open(assets / texture) as original:
                    original.crop((0, 0, frame_width, frame_height)).save(dest)
                proof = 'Unscaled first frame from ' + texture
                register(texture)
            else:
                building_rule = next((k for k in mission['rules'] if re.fullmatch(r'b\d+lvl', k)), None)
                if not building_rule: raise ValueError('No audited original-art alternative for ' + mission['id'])
                identity, level = int(building_rule[1:-3]), mission['rules'][building_rule]
                image = buildings[identity]['levels'][level - 1]['texture']
                proof = 'Existing source-pixel building composite; see inferno-art.json'
        icon = requested_icon if (assets / requested_icon).is_file() else image
        register(image); register(icon)
        rows.append({'id': mission['id'], 'iconTexture': icon, 'imageTexture': image,
                     'requestedIcon': requested_icon, 'requestedImage': requested_image,
                     'iconFallback': icon != requested_icon, 'imageFallback': fallback, 'fallbackEvidence': proof})
    report = {'schema': 1, 'resourceDomain': 'inferno', 'missions': rows, 'inputs': inputs,
              'originalPixelsModified': False, 'engineRenderingVerified': False,
              'policy': 'Existing original quest artwork is used when supplied. Missing named art uses explicit original building composites or unscaled monster sprite frames; no generated replacement art.'}
    (data / 'inferno-mission-art.json').write_text(json.dumps(report, indent=2) + '\n')
    return report


def prepare(source: Path, plugin: Path):
    rules = build_rules(source); data = plugin / 'Content/Data'; references = {}
    for relative in SOURCE_FILES:
        src = source / relative; dst = data / 'Original/InfernoMissions' / relative
        dst.parent.mkdir(parents=True, exist_ok=True); shutil.copy2(src, dst)
        references[relative] = {'file': 'Original/InfernoMissions/' + relative,
                               'sha256': hashlib.sha256(src.read_bytes()).hexdigest(), 'bytes': src.stat().st_size}
    (data / 'inferno-missions-rules.json').write_text(json.dumps(rules, indent=2) + '\n')
    provenance = {'schema': 1, 'sources': references, 'originalCount': 38, 'supportedCount': 31,
        'excluded': rules['excluded'], 'preservedOriginalOddities': [
            'IUC5 unlock condition is IC5, while its name and two-monster reward are IC4.',
            'IC16 depends on IC14, not IC15. Completion checks latch before prerequisite collection.',
            'No IS1, IUC9 or IUC13 is invented to make unreachable source records claimable.'],
        'hostAdaptations': ['Host owns all progress, domain, claim token and rewards.',
            'Mission state stays on its owned Inferno yard. Surface, rival and camp progress cannot satisfy it.',
            'Only completed existing building and unlock evidence migrates. Absent historical collector records start at zero.',
            'Host enforces claimed prerequisites and bounded wallet arithmetic in addition to source conditions.']}
    (data / 'inferno-mission-provenance.json').write_text(json.dumps(provenance, indent=2) + '\n')
    art = prepare_art(source, plugin, rules)
    # The editor imports the fixed source tree through the asset manifest. Keep
    # standalone preparation complete without rerunning unrelated conversions.
    manifest_path = data / 'asset-manifest.json'
    if manifest_path.exists():
        from prepare_assets import object_path
        manifest = json.loads(manifest_path.read_text())
        entries = {r['source']: r for r in manifest['assets']}
        for relative in art['inputs']:
            if relative in entries: continue
            image = plugin / 'SourceAssets' / relative
            with Image.open(image) as bitmap:
                entries[relative] = {'source': relative, 'sha256': hashlib.sha256(image.read_bytes()).hexdigest(),
                    'bytes': image.stat().st_size, 'objectPath': object_path(relative), 'importable': True,
                    'width': bitmap.width, 'height': bitmap.height, 'mode': bitmap.mode}
        manifest['assets'] = [entries[k] for k in sorted(entries)]
        manifest_path.write_text(json.dumps(manifest, indent=2))
        report_path = data / 'conversion-report.json'
        if report_path.exists():
            report = json.loads(report_path.read_text())
            report['assetFiles'] = len(entries)
            report['importableAssets'] = sum(r['importable'] for r in entries.values())
            report['sourceBytes'] = sum(r['bytes'] for r in entries.values())
            report_path.write_text(json.dumps(report, indent=2))
    return rules

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--project', type=Path, default=Path(__file__).resolve().parents[1])
    args = parser.parse_args()
    print('Prepared', len(prepare(args.source, args.project / 'Plugins/BackyardMMO')['missions']), 'reachable original Inferno missions')
