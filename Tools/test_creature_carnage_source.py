"""Source fidelity and import coverage for the original Creature Carnage event."""
import hashlib
import json
from pathlib import Path
import tempfile
import unittest
from PIL import Image
from prepare_creature_carnage import ART_FILES, REFERENCES, _literal, extract, prepare_art

ROOT = Path(__file__).resolve().parents[1]
PLUGIN = ROOT / 'Plugins/BackyardMMO'
DATA = PLUGIN / 'Content/Data'
SOURCE = DATA / 'Original/CreatureCarnage'


class CreatureCarnageSourceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rules = json.loads((DATA / 'creature-carnage-rules.json').read_text())
        cls.art = json.loads((DATA / 'creature-carnage-art.json').read_text())
        cls.proof = json.loads((DATA / 'creature-carnage-provenance.json').read_text())
        cls.catalog = json.loads((DATA / 'catalog.json').read_text())

    def test_reextracts_every_rule_and_template_from_retained_source(self):
        self.assertEqual(extract(SOURCE), self.rules)
        self.assertEqual(prepare_art(SOURCE, PLUGIN), self.art)

    def test_all_original_behavior_and_art_bytes_are_preserved(self):
        expected = set(REFERENCES) | {'server/public/assets/' + path for path in ART_FILES.values()}
        self.assertEqual(set(self.proof['sources']), expected)
        for original, record in self.proof['sources'].items():
            raw = (SOURCE / original).read_bytes()
            self.assertEqual(len(raw), record['bytes'], original)
            self.assertEqual(hashlib.sha256(raw).hexdigest(), record['sha256'], original)
            self.assertEqual(record['file'], 'Original/CreatureCarnage/' + original)

    def test_source_event_identity_duration_qualification_and_reward(self):
        r = self.rules
        self.assertEqual((r['eventId'], r['name'], r['durationSeconds']), (1, 'Creature Carnage', 518400))
        self.assertEqual((r['minimumTownHall'], r['maximumTownHall'], r['autoUnblockTownHall']), (2, 4, 5))
        self.assertEqual((r['objectiveBuildingType'], r['objective']), (14, 'destroy_town_hall'))
        self.assertEqual((r['repairSeconds'], r['repairClock']), (86400, 'first_attack'))
        self.assertTrue(r['sequential'])
        self.assertEqual((r['rewardMonster'], r['reward'], r['autoReward']), ('C16', 'unblock_and_unlock', 'unblock_only_if_never_started'))
        buildings = {row['id']: row for row in self.catalog['buildings']}
        self.assertEqual([buildings[k]['name'] for k in r['requiredBuildings']], ['Map Room', 'Flinger', 'Housing'])
        self.assertTrue(r['requiresReadyArmy'])

    def test_all_ten_source_layouts_are_unabridged_and_in_authored_order(self):
        rows = self.rules['templates']
        self.assertEqual([r['baseId'] for r in rows], list(range(906, 916)))
        self.assertEqual([r['stage'] for r in rows], list(range(1, 11)))
        self.assertEqual([len(r['buildings']) for r in rows], [12, 15, 27, 37, 16, 27, 79, 21, 43, 89])
        self.assertEqual(self.proof['sourceBuildingCount'], 366)
        for row in rows:
            self.assertEqual(row['sourceFields']['baseid'], str(row['baseId']))
            self.assertEqual(row['sourceFields']['wmid'], row['baseId'])
            self.assertEqual(len(row['sourceFields']['buildingdata']), len(row['buildings']))
            self.assertEqual(sum(b['type'] == 14 for b in row['buildings']), 1)
            for building in row['buildings']:
                original = row['sourceFields']['buildingdata'][building['id']]
                self.assertEqual(building['source'], original)
                self.assertEqual((building['sourceX'], building['sourceY']), (original['X'], original['Y']))
                self.assertEqual(building['type'], original['t'])
                self.assertEqual(building['level'], original.get('l', 1))

    def test_source_building_levels_exist_and_negative_coordinates_remain(self):
        catalog = {b['id']: b for b in self.catalog['buildings']}
        all_buildings = [b for row in self.rules['templates'] for b in row['buildings']]
        for b in all_buildings:
            self.assertIn(b['type'], catalog)
            self.assertGreaterEqual(b['level'], 1)
            self.assertLessEqual(b['level'], len(catalog[b['type']]['levels']))
        self.assertEqual((min(b['sourceX'] for b in all_buildings), max(b['sourceX'] for b in all_buildings)), (-535, 415))
        self.assertEqual((min(b['sourceY'] for b in all_buildings), max(b['sourceY'] for b in all_buildings)), (-520, 195))
        self.assertEqual({b['type'] for b in all_buildings}, {1, 2, 3, 4, 5, 6, 11, 13, 14, 15, 17, 20, 21})

    def test_original_seed_and_absent_defenders_are_not_invented(self):
        for row in self.rules['templates']:
            self.assertEqual(row['seed'], 0)
            self.assertEqual(row['sourceDefaults']['seed'], 0)
            self.assertEqual(row['sourceDefaults']['champion'], [])
            self.assertEqual(row['champion'], [])
            self.assertEqual(row['monsters'], {})
            self.assertNotIn('monsters', row['sourceFields'])
            self.assertNotIn(23, [building['type'] for building in row['buildings']])

    def test_original_resources_and_optional_collector_state_are_not_rebalanced(self):
        rows = self.rules['templates']
        self.assertEqual([rows[0]['resources']['r' + str(i)] for i in range(1, 5)], [15800, 11200, 14000, 10200])
        self.assertEqual([rows[-1]['resources']['r' + str(i)] for i in range(1, 5)], [96900, 71700, 87500, 87500])
        self.assertTrue(any('pr' in b['source'] for row in rows for b in row['buildings']))
        self.assertTrue(any('st' in b['source'] for row in rows for b in row['buildings']))
        for row in rows:
            self.assertEqual(row['resources'], row['sourceFields']['resources'])
            for i in range(1, 5):
                self.assertLessEqual(row['resources'][f'r{i}'], row['resources'][f'r{i}max'])

    def test_all_nine_event_images_have_exact_source_bytes_and_import_paths(self):
        manifest = json.loads((DATA / 'asset-manifest.json').read_text())
        imported = {r['source']: r for r in manifest['assets']}
        for role, relative in ART_FILES.items():
            record = self.art[role]
            original = (SOURCE / record['source']).read_bytes()
            prepared = PLUGIN / 'SourceAssets' / relative
            self.assertEqual(prepared.read_bytes(), original, role)
            self.assertEqual(hashlib.sha256(original).hexdigest(), imported[relative]['sha256'])
            self.assertEqual(record['sha256'], imported[relative]['sha256'])
            self.assertTrue(imported[relative]['importable'])
            with Image.open(prepared) as image:
                self.assertEqual((record['pixelWidth'], record['pixelHeight']), image.size)
        self.assertEqual(self.art['sourceImageCount'], 9)
        self.assertEqual(self.art['derivedImages'], [])
        self.assertFalse(self.art['originalPixelsModified'])
        self.assertFalse(self.art['engineRenderingVerified'])

    def test_original_reward_is_an_existing_animated_healer_not_placeholder(self):
        vorg = next(m for m in self.catalog['monsters'] if m['id'] == 'C16')
        self.assertEqual(vorg['texture'], 'monsters/vorg_anim.png')
        self.assertEqual((vorg['sprite']['columns'], vorg['sprite']['rows']), (32, 3))
        self.assertTrue(vorg['flying'])
        self.assertLess(vorg['damage'], 0)
        self.assertTrue((PLUGIN / 'SourceAssets' / self.art['rewardPortrait']['texture']).is_file())

    def test_preparation_pipeline_registers_event_after_catalog(self):
        pipeline = (ROOT / 'Tools/prepare_assets.py').read_text()
        self.assertIn('from prepare_creature_carnage import prepare as prepare_creature_carnage', pipeline)
        self.assertIn('prepare_creature_carnage(source,plugin)', pipeline)
        self.assertLess(pipeline.index("(data/'catalog.json').write_text"), pipeline.index('prepare_creature_carnage(source,plugin)'))

    def test_literal_reader_preserves_strings_and_refuses_executable_suffixes(self):
        self.assertEqual(_literal('{amount: 15_800, text: "15_800"};'), {'amount': 15800, 'text': '15_800'})
        with self.assertRaises(ValueError):
            _literal('[1]; evil();')


if __name__ == '__main__':
    unittest.main()
