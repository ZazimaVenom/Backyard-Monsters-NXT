"""Original Chaos prices, retained-source rebuild, atlas bounds and media parity."""
from __future__ import annotations
import copy
import hashlib
import json
from pathlib import Path
import shutil
import tempfile
import unittest
from PIL import Image, ImageOps
from prepare_chaos_rules import (RESOURCE_NAMES, SHARED_SOURCES, SIEGE, original_buildings,
    read_chaos_rules, weapon_properties)
from prepare_chaos_presentation import FX_SPECS, prepare_chaos_presentation, source_ui_trace

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / 'Plugins/BackyardMMO/Content/Data'
ASSETS = ROOT / 'Plugins/BackyardMMO/SourceAssets'
RETAINED = DATA / 'Original/Chaos'


class ChaosSourceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rules = json.loads((DATA / 'chaos-rules.json').read_text())
        cls.art = json.loads((DATA / 'chaos-art.json').read_text())
        cls.catalog = json.loads((DATA / 'catalog.json').read_text())
        cls.raw = original_buildings(RETAINED, DATA)
        cls.manifest = {e['source']: e for e in json.loads((DATA / 'asset-manifest.json').read_text())['assets']}

    def test_original_resource_domain_is_not_silently_substituted(self):
        self.assertEqual(self.rules['resourceDomain'], 'inferno')
        self.assertEqual(self.rules['resourceNames'], ['bones', 'coal', 'sulfur', 'magma'])
        self.assertEqual(self.rules['prerequisite']['sourcePseudoBuildingId'], 999)
        self.assertIsNone(self.rules['prerequisite']['nativeMainYardSubstitution'])
        self.assertEqual(self.rules['prerequisite']['sourceStat'], 'underhalLevel')

    def test_all_building_levels_match_independent_original_catalog(self):
        self.assertEqual([len(self.rules['buildings'][str(i)]['levels']) for i in (133, 134)], [1, 10])
        for identity in (133, 134):
            rule = self.rules['buildings'][str(identity)]; raw = self.raw[identity]
            self.assertEqual(rule['quantityByUnderHall'], raw['quantity'])
            self.assertEqual(rule['collisionFootprints'], [[0, 0, 100, 100]])
            self.assertFalse(rule['isCombatTower'])
            for index, level in enumerate(rule['levels']):
                for resource, name in enumerate(RESOURCE_NAMES, 1):
                    self.assertEqual(level['rawCost'][name], raw['costs'][index][f'r{resource}'])
                self.assertEqual(level['seconds'], raw['costs'][index]['time'])
                self.assertEqual(level['rawRequirements'], raw['costs'][index]['re'])
                constants = {'INFERNOQUAKETOWER.UNDERHALL_ID': 999, 'SiegeLab.ID': 134, 'SiegeFactory.ID': 133}
                expected = [[constants[v['symbol']] if isinstance(v, dict) else v for v in r] for r in raw['costs'][index]['re']]
                self.assertEqual(level['requirements'], expected)
                self.assertEqual(level['hp'], raw['hp'][index])
                self.assertEqual(level['repairSeconds'], raw['repairTime'][index])

    def test_sixty_price_rows_keep_fractional_research_and_integer_debits(self):
        import math
        counts = 0
        for identity, weapon in self.rules['weapons'].items():
            properties = weapon_properties((RETAINED / weapon['sourceClass']).read_text())
            self.assertEqual(weapon['rawProperties'], properties)
            self.assertEqual((weapon['initialLevel'], weapon['initialQuantity'], weapon['maxLevel']), (0, 0, 10))
            for index, level in enumerate(weapon['levels']):
                for native, original in (('research', 'UPGRADE_COSTS'), ('production', 'BUILD_COSTS')):
                    row = properties[original]['values'][index]; counts += 1
                    for resource, name in enumerate(RESOURCE_NAMES, 1):
                        self.assertEqual(level[native]['rawCost'][name], row[f'r{resource}'])
                        self.assertEqual(level[native]['cost'][name], math.floor(row[f'r{resource}']))
                    self.assertEqual(level[native]['seconds'], row['time'])
        self.assertEqual(counts, 60)
        row = self.rules['weapons']['decoy']['levels'][0]['research']
        self.assertEqual(row['rawCost']['bones'], 37599.9587467407)
        self.assertEqual(row['cost']['bones'], 37599)

    def test_original_weapon_stats_and_display_order(self):
        weapons = self.rules['weapons']
        self.assertEqual([weapons[k]['name'] for k in ('decoy', 'jars', 'vacuum')],
            ['Marilyn Monstroe', 'Candy Jars', 'Loot-O-Tron 5000'])
        self.assertEqual([v['damage'] for v in weapons['decoy']['levels']],
            [1000,1500,2500,3500,4500,6500,9000,12500,17000,23500])
        self.assertEqual([v['durability'] for v in weapons['jars']['levels']],
            [2000,3000,4500,7000,11000,13500,16500,20500,25500,31500])
        self.assertTrue(all(v['range'] == 0 for v in weapons['vacuum']['levels']))
        self.assertEqual(weapons['vacuum']['levels'][-1]['lootRate'], 593977)
        self.assertEqual([v['key'] for v in weapons['vacuum']['stats']], ['lootRate', 'durability', 'duration'])

    def test_source_job_rules_are_explicit(self):
        rules = self.rules['jobRules']
        for key in ('oneResearchJob', 'oneProductionJob', 'oneStockedWeaponAcrossAllTypes',
                    'researchAndProductionCanRunTogether', 'pauseJobOnlyWhenDestroyed', 'resumeAtRepairStart'):
            self.assertTrue(rules[key])
        self.assertFalse(rules['workerRequiredForWeaponJob'])
        self.assertFalse(rules['completionAwardsXP'])
        self.assertEqual(rules['openHealthFraction'], .5)
        self.assertEqual(rules['cancelRefundFraction'], 1)
        self.assertEqual(self.rules['shinyRules']['freeRemainingTimeSeconds'], 300)

    def test_source_files_have_exact_hashes_and_can_rebuild_without_external_source(self):
        for relative, ref in self.rules['sourceFiles'].items():
            content = (DATA / ref['file']).read_bytes()
            self.assertEqual(ref['sha256'], hashlib.sha256(content).hexdigest(), relative)
            self.assertEqual(ref['bytes'], len(content), relative)
        rebuilt = read_chaos_rules(RETAINED, DATA)
        self.assertEqual(rebuilt, {k: v for k, v in self.rules.items() if k != 'sourceFiles'})

    def test_independent_building_layers_have_original_dimensions_and_activity_gate(self):
        for identity, expected in ((133, [35]), (134, [60, 60, 60])):
            metadata = self.art['buildings'][str(identity)]['layeredAnimation']
            self.assertEqual([x['frames'] for x in metadata['layers']], expected)
            for layer in metadata['layers']:
                with Image.open(ASSETS / layer['texture']) as image:
                    self.assertEqual(image.size, (layer['frameWidth'] * layer['frames'], layer['frameHeight']))
                self.assertFalse(layer['sourceRandomStart'])
                self.assertEqual(layer['fps'], 40)
                self.assertEqual(layer['mode'], 'activity')
                self.assertEqual(layer['idleFrames'], [0])
            native = next(b for b in self.catalog['buildings'] if b['id'] == identity)
            self.assertTrue(all(l['layeredAnimation'] == metadata for l in native['levels']))

    def test_static_bases_match_unscaled_original_layers_without_any_animation_pixels(self):
        for identity in (133, 134):
            descriptor = self.art['buildings'][str(identity)]['layeredAnimation']['base']
            result = Image.new('RGBA', (descriptor['pixelWidth'], descriptor['pixelHeight']))
            raw = self.raw[identity]; specs = raw['imageData']['1']
            for name in ('shadow', 'top'):
                filename, (x, y) = specs[name]
                with Image.open(ASSETS / (raw['imageData']['baseurl'] + filename)) as picture:
                    layer = picture.convert('RGBA')
                if name == 'shadow':
                    alpha = ImageOps.invert(layer.convert('L'))
                    layer = Image.new('RGBA', layer.size); layer.putalpha(alpha)
                result.alpha_composite(layer, (x + descriptor['pivotX'], y + descriptor['pivotY']))
            with Image.open(ASSETS / descriptor['texture']) as prepared:
                self.assertEqual(result.tobytes(), prepared.tobytes())
        self.assertEqual(len(self.art['derived']), 2)

    def test_every_frame_fits_the_authored_weapon_sheet_without_stretching(self):
        for name, spec in FX_SPECS.items():
            descriptor = self.art['effects'][name]
            with Image.open(ASSETS / spec[0]) as sheet:
                self.assertEqual(sheet.size, (spec[1] * spec[3], spec[2]))
                for frame in range(descriptor['frames']):
                    self.assertEqual(sheet.crop((frame * spec[1], 0, (frame + 1) * spec[1], spec[2])).size, (spec[1], spec[2]))
        self.assertEqual(self.art['effects']['jars']['fps'], 72)
        self.assertEqual(self.art['effects']['decoyWave']['sourceFrameCycle'], list(range(45)) + [0])
        self.assertEqual([self.art['effects']['decoyFuse'][k] for k in ('pivotX', 'pivotY')], [38.5, 5])
        self.assertEqual(self.art['effects']['vacuumEnd']['pivotY'], 52)

    def test_original_ui_trace_and_missing_preview_media_are_honest(self):
        trace = source_ui_trace((DATA / SHARED_SOURCES['client/scripts/_assets/assets.swf']).read_bytes())
        self.assertEqual(trace, self.art['uiSourceTrace'])
        self.assertEqual(trace['symbols']['SIEGEBUILDINGPOPUP_CLIP'], 1599)
        self.assertEqual(trace['previewSize'], [400, 175])
        self.assertEqual(len(self.art['missingOptionalOriginalFiles']), 15)
        self.assertTrue(all(not (ASSETS / p).exists() for p in self.art['missingOptionalOriginalFiles']))
        self.assertFalse(self.art['engineRenderingVerified'])

    def test_original_media_and_audio_stay_byte_identical(self):
        for relative, record in self.art['inputs'].items():
            self.assertEqual(hashlib.sha256((ASSETS / relative).read_bytes()).hexdigest(), record['sha256'])
            self.assertEqual(record['sha256'], self.manifest[relative]['sha256'])
        for entries in self.art['sounds'].values():
            for entry in entries:
                self.assertEqual(hashlib.sha256((ASSETS / entry['original']).read_bytes()).hexdigest(), entry['sha256Original'])
                self.assertEqual(hashlib.sha256((ASSETS / entry['playback']).read_bytes()).hexdigest(), entry['sha256Playback'])
        for entry in self.art['derived']:
            self.assertEqual(self.manifest[entry['texture']]['sha256'], entry['sha256'])
            self.assertTrue(self.manifest[entry['texture']]['importable'])

    def test_preparation_is_repeatable_and_preserves_all_existing_asset_bytes(self):
        with tempfile.TemporaryDirectory(prefix='bym-chaos-art-') as temporary:
            root = Path(temporary); assets, data = root / 'assets', root / 'data'; data.mkdir()
            originals = set(self.art['inputs'])
            for entries in self.art['sounds'].values():
                for entry in entries: originals.update((entry['original'], entry['playback']))
            for relative in originals:
                target = assets / relative; target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(ASSETS / relative, target)
            for name in ('asset-manifest.json',): shutil.copy2(DATA / name, data / name)
            before = {p: (assets / p).read_bytes() for p in originals}
            buildings = copy.deepcopy(self.catalog['buildings'])
            rules, art = prepare_chaos_presentation(RETAINED, assets, data, buildings, DATA)
            first = {p.relative_to(root).as_posix(): p.read_bytes() for p in root.rglob('*') if p.is_file()}
            prepare_chaos_presentation(RETAINED, assets, data, buildings, DATA)
            self.assertEqual(first, {p.relative_to(root).as_posix(): p.read_bytes() for p in root.rglob('*') if p.is_file()})
            self.assertEqual(before, {p: (assets / p).read_bytes() for p in originals})
            self.assertEqual(buildings, self.catalog['buildings'])
            self.assertEqual(rules, self.rules); self.assertEqual(art, self.art)


if __name__ == '__main__': unittest.main()
