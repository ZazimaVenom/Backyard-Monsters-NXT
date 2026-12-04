"""Original Chaos quest graph, rewards, localization and artwork regressions."""
import hashlib
import json
from pathlib import Path
import unittest
from PIL import Image
from prepare_chaos_missions import build_rules, source_rows, SOURCE_FILES


class ChaosMissionSourceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.plugin = Path(__file__).resolve().parents[1] / 'Plugins/BackyardMMO'
        cls.data = cls.plugin / 'Content/Data'
        cls.source = cls.data / 'Original/ChaosMissions'
        cls.rules = json.loads((cls.data / 'chaos-missions-rules.json').read_text())
        cls.rows = {row['id']: row for row in cls.rules['missions']}
        cls.art = json.loads((cls.data / 'chaos-mission-art.json').read_text())
        cls.original_rows, cls.english = source_rows(cls.source)

    def test_rebuild_from_exact_shipped_source(self):
        self.assertEqual(build_rules(self.source), self.rules)
        proof = json.loads((self.data / 'chaos-mission-provenance.json').read_text())
        self.assertEqual(set(proof['sources']), set(SOURCE_FILES))
        for relative, entry in proof['sources'].items():
            data = (self.source / relative).read_bytes()
            self.assertEqual(len(data), entry['bytes'])
            self.assertEqual(hashlib.sha256(data).hexdigest(), entry['sha256'])

    def test_nine_original_milestones_and_prerequisite_graph(self):
        expected = {
            'SW4': ('decoy', 1, 'C16', 59), 'SW5': ('vacuum', 1, 'C16', 60), 'SW6': ('jars', 1, 'C16', 61),
            'SW7': ('decoy', 5, 'SW4', 62), 'SW8': ('vacuum', 5, 'SW5', 63), 'SW9': ('jars', 5, 'SW6', 64),
            'SW10': ('decoy', 10, 'SW7', 65), 'SW11': ('vacuum', 10, 'SW8', 66), 'SW12': ('jars', 10, 'SW9', 67),
        }
        self.assertEqual(set(self.rows), set(expected))
        for identity, (weapon, level, parent, order) in expected.items():
            row = self.rows[identity]
            self.assertEqual(row['rules'], {'siege_' + weapon + '_level': level})
            self.assertEqual(row['prereq'], [parent]); self.assertEqual(row['order'], order)
            self.assertEqual(row['resourceDomain'], 'surface')
            self.assertEqual(row['rewards']['weaponType'], weapon)
            self.assertEqual(row['rewards']['weaponCount'], 1)
            self.assertEqual(sum(row['rewards'][key] for key in ('twigs', 'pebbles', 'putty', 'goo', 'shiny', 'monsterCount')), 0)
        self.assertEqual(len(json.loads((self.data / 'missions-rules.json').read_text())['missions']), 58)
        self.assertEqual(len(json.loads((self.data / 'inferno-missions-rules.json').read_text())['missions']), 31)

    def test_source_localization_and_exact_reward_fields(self):
        for original, _ in self.original_rows:
            row = self.rows[original['id']]
            for key in ('name', 'description', 'hint'):
                expected = self.english[original[key]]
                for name, value in original['keyvars'].items(): expected = expected.replace('#' + name + '#', str(value))
                self.assertEqual(row[key], expected)
                self.assertNotIn('#v', row[key])
            self.assertEqual(row['rewards']['weaponType'], original['siegeweapon_reward'])
            self.assertEqual(row['rewards']['weaponCount'], original['siegeweapon_rewardcount'])
        self.assertEqual(self.rows['SW4']['name'], 'Unlock Marilyn Monstroe')
        self.assertEqual(self.rows['SW5']['name'], 'Unlock Loot-O-Tron 5000')
        self.assertEqual(self.rows['SW6']['name'], 'Unlock Candy Jars')

    def test_original_factory_room_rule_and_no_invented_xp(self):
        source = (self.source / 'client/scripts/QUESTS.as').read_text(encoding='utf-8-sig')
        self.assertIn('Boolean(GLOBAL._bSiegeFactory) && !GLOBAL._bSiegeFactory.upgradingWeapon && !GLOBAL._bSiegeFactory.hasBuiltWeapon', source)
        self.assertIn('GLOBAL._bSiegeFactory.CompleteUpgradingWeapon(q.siegeweapon_reward, false)', source)
        self.assertIn('BASE.PointsAdd(Math.ceil(value / 50))', source)
        semantics = self.rules['rewardSemantics']
        self.assertEqual(semantics['xp'], 0)
        self.assertFalse(semantics['independentLabResearchBlocks'])
        self.assertFalse(semantics['damagedCompletedFactoryBlocks'])
        self.assertFalse(semantics['partialWeaponClaims'])

    def test_original_art_unchanged_importable_and_explicit_fallback(self):
        self.assertEqual({row['id'] for row in self.art['missions']}, set(self.rows))
        manifest = {row['source']: row for row in json.loads((self.data / 'asset-manifest.json').read_text())['assets']}
        self.assertEqual(len(self.art['inputs']), 6)
        for relative, proof in self.art['inputs'].items():
            path = self.plugin / 'SourceAssets' / relative
            self.assertEqual(hashlib.sha256(path.read_bytes()).hexdigest(), proof['sha256'])
            self.assertEqual(proof['sha256'], manifest[relative]['sha256'])
            self.assertTrue(manifest[relative]['importable'])
            with Image.open(path) as image: self.assertEqual(image.size, (proof['width'], proof['height']))
        for row in self.art['missions']:
            self.assertFalse(row['iconFallback']); self.assertTrue(row['imageFallback'])
            self.assertTrue(row['imageTexture'].startswith('popups/siege_icon_'))
            self.assertGreaterEqual(self.art['inputs'][row['imageTexture']]['width'], 120)
            self.assertIn('absent', row['fallbackEvidence'])


if __name__ == '__main__': unittest.main()
