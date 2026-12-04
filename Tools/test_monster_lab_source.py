"""Original Lab research table, native presentation metadata and image provenance.

These tests validate preparation, not Unreal rendering or gameplay. Native host
tests separately cover research authority, persistence and the combat powers.
"""
from __future__ import annotations

import hashlib
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from PIL import Image
import prepare_monster_lab as lab


ROOT = Path(__file__).resolve().parents[1]
PLUGIN = ROOT / 'Plugins/BackyardMMO'
DATA, ASSETS = PLUGIN / 'Content/Data', PLUGIN / 'SourceAssets'
SOURCE = Path(os.environ.get('BYM_ORIGINAL_SOURCE', str(ROOT.parents[1] / 'work/original/backyard-monsters-refitted')))


class MonsterLabSourceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rules = json.loads((DATA / 'lab-rules.json').read_text())
        cls.art = json.loads((DATA / 'lab-art.json').read_text())
        cls.by_type = {p['type']: p for p in cls.rules['powers']}
        cls.original = DATA / 'Original/Lab'

    def test_source_ten_power_order_and_three_levels(self):
        self.assertEqual(self.rules['schema'], 1)
        self.assertEqual(self.rules['buildingType'], 116)
        self.assertEqual(self.rules['maxPowerLevel'], 3)
        self.assertEqual([p['type'] for p in self.rules['powers']], list(lab.ORDER))
        self.assertEqual([p['order'] for p in self.rules['powers']], list(range(1, 11)))
        self.assertNotIn('C2', self.by_type)  # Unused Octo-ooze labels are not a power.
        for power in self.rules['powers']:
            self.assertEqual([l['level'] for l in power['levels']], [1, 2, 3])
            self.assertEqual([l['requiredLabLevel'] for l in power['levels']], [1, 2, 3])
            self.assertEqual([l['requiredMonsterLevel'] for l in power['levels']], [2, 3, 4])

    def test_all_original_putty_and_time_costs(self):
        expected = {
            'C3': ([48000, 72000, 108000], [24, 24, 24]),
            'C4': ([96000, 128000, 144000], [30, 30, 30]),
            'C7': ([1000000, 1500000, 2000000], [32, 32, 32]),
            'C8': ([2000000, 3000000, 4500000], [36, 36, 36]),
            'C5': ([3560000, 4120000, 5120000], [48, 54, 60]),
            'C9': ([3000000, 4500000, 6000000], [48, 48, 48]),
            'C11': ([8000000, 12000000, 18000000], [72, 72, 72]),
            'C13': ([10000000, 15000000, 22500000], [96, 96, 96]),
            'C14': ([12000000, 18000000, 27000000], [120, 120, 120]),
            'C12': ([15000000, 22500000, 33750000], [144, 144, 144]),
        }
        for kind, (putty, hours) in expected.items():
            levels = self.by_type[kind]['levels']
            self.assertEqual([l['putty'] for l in levels], putty)
            self.assertEqual([l['seconds'] for l in levels], [h * 3600 for h in hours])

    def test_source_research_refund_and_instant_rules_are_distinct(self):
        rules = self.rules['researchRules']
        self.assertEqual(rules['resource'], 'putty')
        self.assertTrue(rules['singleActiveJob'])
        self.assertTrue(rules['savedAbsoluteDeadline'])
        self.assertFalse(rules['damagePausesResearch'])
        self.assertEqual(rules['refundFraction'], 1)
        self.assertTrue(rules['researchBlocksLabUpgradeAndRecycle'])
        self.assertTrue(rules['instantCostsShinyOnly'])
        self.assertEqual(rules['instantItem'], 'IPU')
        self.assertEqual(rules['activeFinishNowItem'], 'SP4')
        self.assertTrue(rules['activeFinishNowUsesRemainingTime'])
        self.assertEqual(rules['instantPriceFormula'], 'GetTimeCost(fullResearchSeconds, false) + ceil(pow(sqrt(putty / 2), 0.75))')

    def test_existing_lab_catalog_construction_prerequisites(self):
        catalog = json.loads((DATA / 'catalog.json').read_text())
        building = next(b for b in catalog['buildings'] if b['id'] == 116)
        self.assertEqual(building['name'], 'Monster Lab')
        self.assertEqual(building['quantityByTownHall'], [0] * 5 + [1] * 6)
        for level, cost, hours, th, locker, academy in [(1, 100000, 3, 5, 3, 2), (2, 300000, 12, 6, 4, 3), (3, 600000, 24, 7, 4, 4)]:
            entry = building['levels'][level - 1]
            self.assertEqual([entry['twigs'], entry['pebbles'], entry['time']], [cost, cost, hours * 3600])
            self.assertEqual(entry['requirements'], [[14, 1, th], [8, 1, locker], [26, 1, academy]])

    def test_legacy_effect_arrays_are_explicitly_presentation_only(self):
        self.assertEqual(self.by_type['C9']['sourceEffect'], [0, 4, 8])
        self.assertEqual(self.by_type['C7']['sourceEffect'], [1, 1.5, 2])
        self.assertEqual(self.by_type['C11']['sourceEffect'], [1, 2, 3])
        self.assertIn('popup only', self.rules['researchRules']['displayEffectPolicy'])
        self.assertIn('must never use', self.rules['researchRules']['displayEffectPolicy'])
        self.assertNotIn('combatRules', self.rules)

    def test_localization_matches_retained_original(self):
        english = json.loads((self.original / lab.SOURCE_FILES[-1]).read_text())
        english = english.get('core', english)
        for row in self.rules['powers']:
            for name, key in row['sourceLabelKeys'].items(): self.assertEqual(row[name], english[key])
        for name, key in self.rules['sourceLabelKeys'].items(): self.assertEqual(self.rules['ui'][name], english[key])
        self.assertEqual(self.rules['ui']['title'], 'MONSTER LABORATORY')
        self.assertEqual(self.by_type['C3']['name'], 'Teleportation')
        self.assertEqual(self.by_type['C12']['name'], 'Rockets')
        self.assertIn('#v1#', self.rules['ui']['currentlyResearching'])

    def test_thirty_original_portraits_and_bandito_aspect_ratio(self):
        self.assertEqual([p['type'] for p in self.art['powers']], list(lab.ORDER))
        self.assertEqual(len(self.art['powers']), 10)
        for power in self.art['powers']:
            for role, size, extension in [('portrait', 150, 'png'), ('status', 75, 'jpg'), ('icon', 50, 'jpg')]:
                relative = f"popups/{power['type']}-LAB-{size}.{extension}"
                self.assertEqual(power[role], relative)
                original = self.art['inputs'][relative]
                width = 48 if power['type'] == 'C7' and size == 50 else size
                self.assertEqual((original['width'], original['height']), (width, size))

    def test_every_asset_remains_original_and_importable(self):
        manifest = json.loads((DATA / 'asset-manifest.json').read_text())
        entries = manifest['assets'] if isinstance(manifest, dict) else manifest
        imported = {row.get('source', row.get('path')) for row in entries}
        self.assertEqual(len(self.art['inputs']), 43)
        for relative, expected in self.art['inputs'].items():
            raw = (ASSETS / relative).read_bytes()
            self.assertEqual(hashlib.sha256(raw).hexdigest(), expected['sha256'])
            with Image.open(ASSETS / relative) as image: self.assertEqual(image.size, (expected['width'], expected['height']))
            self.assertIn(relative, imported)
            if SOURCE.is_dir(): self.assertEqual(raw, (SOURCE / expected['source']).read_bytes())
        self.assertFalse(self.art['engineRenderingVerified'])

    def test_popup_and_item_shapes_resolve_actual_swf_displaylist(self):
        trace = self.art['sourceTrace']; popup = trace['sprites']['1731']['frames'][0]
        row = trace['sprites']['2527']['frames'][0]
        self.assertEqual(trace['symbols'], {'MONSTERLABITEM_CLIP': 2527, 'MONSTERLABPOPUP_CLIP': 1731})
        self.assertEqual(popup, self.art['ui']['sourcePopupPlacements'])
        self.assertEqual(row, self.art['ui']['sourceRowPlacements'])
        self.assertEqual(popup['37']['name'], 'mcList')
        self.assertEqual(popup['37']['matrix'][4:], [-286, -196])
        self.assertEqual(row['3']['name'], 'tLabel')
        self.assertEqual(row['3']['matrix'][4:], [57.5, 7])
        self.assertEqual(trace['sprites']['2522']['frames'][0]['1']['id'], self.art['ui']['rowBackground']['shape'])
        self.assertEqual(trace['sprites']['1716']['frames'][0]['6']['id'], self.art['ui']['portraitFrame']['shape'])
        self.assertEqual(trace['sprites']['1722']['frames'][0]['6']['id'], self.art['ui']['statusFrame']['shape'])
        self.assertEqual(trace['sprites']['2526']['frames'][0]['6']['id'], self.art['ui']['rowIconFrame']['shape'])
        self.assertEqual(self.art['ui']['sourceRowPitch'], 60)
        self.assertEqual(self.art['ui']['rowBackground']['bounds'], [0, 190, 0, 60])

    def test_deduplicated_original_button_and_font_evidence(self):
        self.assertEqual(self.art['ui']['button']['shape'], 8)
        self.assertEqual(self.art['ui']['button']['texture'], 'source_client/shapes/3032.png')
        self.assertEqual(self.art['ui']['sourceFonts'], self.art['sourceTrace']['text'])
        self.assertEqual(len(self.art['ui']['sourceFonts']), 11)
        self.assertEqual(self.art['sourceTrace']['sprites']['13']['frames'][0]['2']['id'], 8)
        self.assertEqual(len(self.art['sourceTrace']['sprites']['13']['frames']), 5)

    def test_original_files_and_full_swf_provenance(self):
        for relative in lab.SOURCE_FILES:
            ref = self.art['sourceFiles'][relative]; raw = (DATA / ref['file']).read_bytes()
            self.assertEqual(len(raw), ref['bytes'])
            self.assertEqual(hashlib.sha256(raw).hexdigest(), ref['sha256'])
        self.assertEqual(self.art['sourceFiles'][lab.SWF_FILE]['file'], 'Original/Store/client/scripts/_assets/assets.swf')
        swf = DATA / self.art['sourceFiles'][lab.SWF_FILE]['file']
        self.assertEqual(hashlib.sha256(swf.read_bytes()).hexdigest(), self.art['sourceFiles'][lab.SWF_FILE]['sha256'])

    def test_rules_reconstruct_from_retained_original_sources(self):
        self.assertEqual(lab.read_lab_rules(self.original), self.rules)

    def test_swf_reconstructs_from_retained_original_movie(self):
        swf = DATA / 'Original/Store/client/scripts/_assets/assets.swf'
        self.assertEqual(lab.read_lab_swf(swf), self.art['sourceTrace'])

    def test_changed_training_requirement_is_rejected(self):
        read = lab._text
        def changed(source, relative):
            value = read(source, relative)
            return value.replace('level < param2 + 1', 'level < param2') if relative == lab.SOURCE_FILES[0] else value
        with patch.object(lab, '_text', changed), self.assertRaisesRegex(ValueError, 'monster training requirement'):
            lab.read_lab_rules(self.original)

    def test_nonpositive_research_cost_is_rejected(self):
        read = lab._text
        def changed(source, relative):
            value = read(source, relative)
            return value.replace('[[48000,', '[[0,') if relative == lab.SOURCE_FILES[0] else value
        with patch.object(lab, '_text', changed), self.assertRaisesRegex(ValueError, 'cost/time'):
            lab.read_lab_rules(self.original)

    @unittest.skipUnless((SOURCE / lab.SWF_FILE).is_file(), 'Full original tree required for complete preparation')
    def test_deterministic_preparation_without_asset_mutation(self):
        before = {p.relative_to(ASSETS).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest() for p in ASSETS.rglob('*') if p.is_file()}
        with tempfile.TemporaryDirectory(prefix='bym-lab-source-') as directory:
            rules, art = lab.prepare_lab(SOURCE, ASSETS, Path(directory))
            self.assertEqual(rules, self.rules); self.assertEqual(art, self.art)
        after = {p.relative_to(ASSETS).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest() for p in ASSETS.rglob('*') if p.is_file()}
        self.assertEqual(before, after)


if __name__ == '__main__': unittest.main()
