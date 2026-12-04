"""Independent checks for original Inferno quest identities, graph, rewards and artwork."""
import hashlib
import json
from pathlib import Path
import re
import unittest
from PIL import Image
from prepare_inferno_missions import build_rules, EXCLUDED_IDS, SOURCE_FILES

class InfernoMissionSourceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.plugin = Path(__file__).resolve().parents[1] / 'Plugins/BackyardMMO'
        cls.data = cls.plugin / 'Content/Data'
        cls.source = cls.data / 'Original/InfernoMissions'
        cls.rules = json.loads((cls.data / 'inferno-missions-rules.json').read_text())
        cls.rows = {r['id']: r for r in cls.rules['missions']}
        cls.art = json.loads((cls.data / 'inferno-mission-art.json').read_text())
        cls.original = (cls.source / SOURCE_FILES[0]).read_text(encoding='utf-8-sig')
        cls.english = json.loads((cls.source / SOURCE_FILES[-1]).read_text(encoding='utf-8-sig'))
        # Independently decode the literal after replacing localization calls only.
        raw = cls.original.split('=', 1)[1].lstrip()
        raw = re.sub(r'KEYS\.Get\("([^"]+)"\)', lambda m: json.dumps(cls.english[m[1]]), raw)
        records, _ = json.JSONDecoder().raw_decode(raw)
        cls.authored = {r['id']: r for r in records}

    def test_rebuild_from_shipped_original(self):
        self.assertEqual(build_rules(self.source), self.rules)
        provenance = json.loads((self.data / 'inferno-mission-provenance.json').read_text())
        self.assertEqual(set(provenance['sources']), set(SOURCE_FILES))
        for key, proof in provenance['sources'].items():
            raw = (self.source / key).read_bytes()
            self.assertEqual(len(raw), proof['bytes'])
            self.assertEqual(hashlib.sha256(raw).hexdigest(), proof['sha256'])

    def test_exact_reachable_graph_not_invented_missing_objectives(self):
        self.assertEqual(len(self.authored), 38)
        self.assertEqual(len(self.rows), 31)
        missing = {r['prereq'] for r in self.authored.values() if r.get('prereq') not in self.authored and r.get('prereq')}
        self.assertEqual(missing, {'IS1', 'IUC9', 'IUC13'})
        closed = set()
        for _ in self.authored:
            closed |= {k for k, r in self.authored.items() if not r.get('prereq') or r['prereq'] in closed}
        self.assertEqual(set(self.rows), closed)
        self.assertEqual(set(self.authored) - closed, EXCLUDED_IDS)
        self.assertEqual(self.rows['IC16']['prereq'], ['IC14'])

    def test_exact_rules_rewards_and_original_order(self):
        for identity, row in self.rows.items():
            source = self.authored[identity]
            with self.subTest(mission=identity):
                for key in ('order', 'group', 'rules', 'questimage', 'questicon'):
                    self.assertEqual(row[key], source[key])
                self.assertEqual(row['prereq'], [source['prereq']] if source.get('prereq') else [])
                self.assertEqual([row['rewards'][r] for r in ('twigs','pebbles','putty','goo','shiny')], source['reward'])
                self.assertEqual(row['rewards']['monsterType'], source.get('reward_creatureid', ''))
                self.assertEqual(row['rewards']['monsterCount'], source.get('monster_reward', 0))
                self.assertEqual(row['resourceDomain'], 'inferno')
        self.assertEqual(self.rows['IUC5']['rules'], {'UNLOCK': 'IC5'})
        self.assertEqual(self.rows['IUC5']['rewards']['monsterType'], 'IC4')
        self.assertEqual(self.rows['IUC5']['rewards']['monsterCount'], 2)

    def test_localization_resolves_original_inferno_keyvars(self):
        for identity, row in self.rows.items():
            source = self.authored[identity]
            for key in ('name','description','hint'):
                text = self.english[source[key]]
                for name, value in source.get('keyvars', {}).items(): text = text.replace('#' + name + '#', str(value))
                self.assertEqual(row[key], text)
                self.assertNotRegex(row[key], r'#(?:v[123]|bi_|mi_)')
        self.assertEqual(self.rows['IT1']['name'], 'Build Sharpshooter')
        self.assertEqual(self.rows['ICR3']['name'], 'Build Compound')
        self.assertEqual(self.rules['ui']['noHousing'], self.english['msg_questi_housing'])

    def test_source_cap_xp_and_partial_reward_semantics(self):
        quests = (self.source / 'client/scripts/QUESTS.as').read_text(encoding='utf-8-sig')
        self.assertIn('BASE.Fund(r + 1, reward[r], true)', quests)
        self.assertIn('BASE.PointsAdd(Math.ceil(value / 50))', quests)
        self.assertIn('value += CREATURES.GetProperty(q.reward_creatureid, "cResource")', quests)
        self.assertIn('BASE.isInfernoMainYardOrOutpost ? "inf_msg_housinglimited"', quests)
        base = (self.source / 'client/scripts/BASE.as').read_text(encoding='utf-8-sig')
        fund = base.split('public static function Fund(', 1)[1].split('public static function', 1)[0]
        self.assertRegex(fund, r'\|\|\s*param3')
        self.assertTrue(self.rules['rewardSemantics']['resourceStorageCapBypassed'])
        self.assertTrue(self.rules['rewardSemantics']['partialMonsterXpUsesNominalCount'])
        self.assertTrue(all(r['rewards']['shiny'] == 0 for r in self.rows.values()))

    def test_art_is_complete_importable_and_hash_verified(self):
        self.assertEqual({r['id'] for r in self.art['missions']}, set(self.rows))
        manifest = {r['source']: r for r in json.loads((self.data / 'asset-manifest.json').read_text())['assets']}
        for relative, proof in self.art['inputs'].items():
            path = self.plugin / 'SourceAssets' / relative
            self.assertEqual(hashlib.sha256(path.read_bytes()).hexdigest(), proof['sha256'])
            self.assertIn(relative, manifest)
            self.assertTrue(manifest[relative]['importable'])
            with Image.open(path) as image: self.assertEqual(image.size, (proof['width'], proof['height']))
        self.assertTrue(all((self.plugin / 'SourceAssets' / r['imageTexture']).is_file() for r in self.art['missions']))

    def test_monster_alternatives_are_exact_unscaled_source_frames(self):
        catalog = json.loads((self.data / 'catalog.json').read_text())
        monsters = {r['id']: r for r in catalog['monsters']}
        for identity in ('IC2', 'IC3', 'IC4', 'IC6'):
            record = monsters[identity]; sprite = record['sprite']
            with Image.open(self.plugin / 'SourceAssets' / record['texture']) as source:
                expected = source.crop((0, 0, round(sprite['frameWidth']), round(sprite['frameHeight'])))
                with Image.open(self.plugin / 'SourceAssets/derived/inferno/missions' / (identity + '.png')) as actual:
                    self.assertEqual(expected.mode, actual.mode)
                    self.assertEqual(expected.tobytes(), actual.tobytes())

if __name__ == '__main__': unittest.main()
