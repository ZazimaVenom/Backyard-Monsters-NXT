"""Champion source contracts, complete atlas bounds and reproducible preparation.

These offline tests do not claim to compile or execute Unreal Engine.
"""
from __future__ import annotations

import copy
import hashlib
import json
from pathlib import Path
import shutil
import tempfile
import unittest

from PIL import Image

from prepare_champions import (CAGE, SOURCE_FILES, SWF, fomor_projectile_trace,
    original_guardians, prepare_champions, read_champion_rules, read_champion_lifecycle)

ROOT = Path(__file__).resolve().parents[1]
PLUGIN = ROOT / 'Plugins/BackyardMMO'
DATA = PLUGIN / 'Content/Data'
ASSETS = PLUGIN / 'SourceAssets'
RETAINED = DATA / 'Original/Champions'


class ChampionSourceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rules = json.loads((DATA / 'champions-rules.json').read_text())
        cls.art = json.loads((DATA / 'champions-art.json').read_text())
        cls.champions = {row['id']: row for row in cls.rules['champions']}
        cls.catalog = json.loads((DATA / 'catalog.json').read_text())
        cls.manifest = {row['source']: row for row in json.loads((DATA / 'asset-manifest.json').read_text())['assets']}

    def test_ordinary_champions_and_event_dependencies_are_distinct(self):
        self.assertEqual(set(self.champions), {'G1', 'G2', 'G3', 'G4', 'G5'})
        self.assertEqual([row['id'] for row in self.rules['champions'] if row['trainable']], ['G1', 'G2', 'G3'])
        self.assertEqual([self.champions[c]['maxLevel'] for c in self.champions], [6, 6, 6, 6, 5])
        korath = self.champions['G4']; krallen = self.champions['G5']
        self.assertEqual(korath['initialPowerLevel'], 0)
        self.assertEqual(korath['acquisition']['monsterMadnessScoreGoals'], [42000000, 94500000, 160125000])
        self.assertFalse(korath['acquisition']['wrathOfTheChampionQualifiesInMR3'])
        self.assertFalse(korath['acquisition']['implemented'])
        self.assertFalse(krallen['acquisition']['implemented'])
        self.assertEqual(krallen['classType'], 'special')
        self.assertEqual(krallen['acquisition']['spriteLevelSource'], 'powerLevel')

    def test_active_MR3_diets_are_not_the_larger_legacy_diets(self):
        expected = {
            'G1': [{'C2': 8}, {'C2': 5, 'C6': 3}, {'C6': 20}, {'C6': 5, 'C10': 5}, {'C10': 10}],
            'G2': [{'C1': 15}, {'C1': 10, 'C4': 8}, {'C7': 25}, {'C7': 5, 'C8': 18}, {'C8': 15}],
            'G3': [{'C3': 10}, {'C3': 10, 'C9': 1}, {'C3': 20, 'C9': 3}, {'C3': 15, 'C9': 5}, {'C9': 10}],
        }
        self.assertEqual(self.rules['worldMode'], 'MapRoom3')
        for cid, diets in expected.items():
            champion = self.champions[cid]
            self.assertEqual([row['feeds'] for row in champion['levels'][:5]], diets)
            self.assertNotEqual(champion['nonMR3FeedOverrides']['feeds'], diets)
            self.assertEqual(champion['levels'][5]['feeds'], {})
            self.assertEqual([row['feedCount'] for row in champion['levels']], [3, 6, 9, 12, 15, 0])
        self.assertEqual(self.champions['G1']['nonMR3FeedOverrides']['feeds'][0], {'C2': 15})
        self.assertEqual(self.champions['G2']['nonMR3FeedOverrides']['feeds'][3], {'C7': 10, 'C8': 15})

    def test_core_stats_and_bonus_tiers_match_original_tables(self):
        health = {'G1': [40000, 80000, 120000, 140000, 160000, 200000],
                  'G2': [12000, 20000, 36000, 42000, 52000, 60000],
                  'G3': [15000, 17500, 20000, 22500, 25000, 40000]}
        damage = {'G1': [1000, 1200, 1500, 2000, 2500, 3000],
                  'G2': [3000, 3600, 4200, 5500, 6500, 8000],
                  'G3': [70, 80, 90, 100, 110, 120]}
        raw = original_guardians(RETAINED)
        for cid, champion in self.champions.items():
            self.assertEqual(champion['sourceProps'], raw[cid]['props'])
            for index, row in enumerate(champion['levels']):
                self.assertEqual(row['health'], raw[cid]['props']['health'][index])
                self.assertEqual(row['damage'], raw[cid]['props']['damage'][index])
            if cid in health:
                self.assertEqual([row['health'] for row in champion['levels']], health[cid])
                self.assertEqual([row['damage'] for row in champion['levels']], damage[cid])
                self.assertEqual([row['healSeconds'] for row in champion['levels']], [3600, 7200, 14400, 28800, 57600, 115200])
        self.assertEqual([row['health'] for row in self.champions['G1']['bonusLevels']], [12500, 27500, 50000])
        self.assertEqual([row['damage'] for row in self.champions['G2']['bonusLevels']], [400, 880, 1600])
        self.assertEqual([row['buffs'] for row in self.champions['G3']['bonusLevels']], [.03, .06, .15])

    def test_lifecycle_clock_ownership_and_chamber_contracts(self):
        constants = self.rules['constants']; lifecycle = self.rules['lifecycle']
        self.assertEqual((constants['feedSeconds'], constants['starveSeconds']), (82800, 86400))
        self.assertEqual((constants['maxActiveBasicChampions'], constants['maxOwnedPerType']), (1, 1))
        self.assertEqual(constants['renameLimit'], 12)
        self.assertFalse(lifecycle['healFiveMinuteWaiver'])
        for key in ('freezeRequiresFullHealth', 'freezeRequiresFed', 'freezePausesFeedClock',
                    'thawRequiresFullHealthChamber', 'frozenSurviveChamberDestruction',
                    'evolveRestoresFullHealth', 'defeatedChampionRetreats', 'deployRequiresPositiveHealth'):
            self.assertTrue(lifecycle[key], key)
        self.assertFalse(lifecycle['recycleCageWithChampion'])
        self.assertFalse(lifecycle['recycleChamberWithFrozen'])
        self.assertEqual(lifecycle['statuses']['frozen'], 1)
        self.assertEqual(lifecycle['statuses']['juiced'], 2)
        self.assertEqual(lifecycle['earlyEvolutionCost'], '2 * feedShiny * (feedCount - feeds)')
        self.assertEqual([row['feedShiny'] for row in self.champions['G3']['levels'][:5]], [26, 45, 62, 76, 96])

    def test_source_cage_chamber_costs_prerequisites_and_saved_art_survive(self):
        for original in self.rules['buildings']:
            native = next(row for row in self.catalog['buildings'] if row['id'] == original['id'])
            level = native['levels'][0]
            self.assertEqual(len(native['levels']), 1)
            self.assertEqual(original['cost'], {'twigs': 500000, 'pebbles': 500000, 'putty': 250000, 'goo': 0})
            self.assertEqual(original['buildSeconds'], 86400)
            self.assertEqual(original['requirements'], [[14, 1, 4]] + ([[114, 1, 1]] if original['id'] == 119 else []))
            self.assertEqual(original['requirements'], level['requirements'])
            self.assertEqual(native['quantityByTownHall'], [0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1])
            self.assertEqual(native['championRulesFile'], 'champions-rules.json')
            self.assertEqual(level['hp'], original['health'])
        cage = next(row for row in self.catalog['buildings'] if row['id'] == 114)
        self.assertEqual(cage['levels'][0]['championCageComposites']['closed'], cage['levels'][0]['composite'])
        self.assertTrue(next(row for row in self.rules['buildings'] if row['id'] == 114)['invulnerable'])

    def test_complete_directional_animation_rects_remain_inside_source_atlases(self):
        levels = [row for champion in self.art['champions'] for row in champion['levels']]
        self.assertEqual(len(levels), 27)
        for row in levels:
            sprite = row['sprite']
            with Image.open(ASSETS / row['texture']) as image:
                self.assertEqual(image.size, (sprite['textureWidth'], sprite['textureHeight']))
            self.assertEqual(sprite['textureWidth'], 16 * sprite['frameWidth'])
            self.assertEqual(sprite['textureHeight'], sprite['rows'] * sprite['frameHeight'])
            self.assertEqual(sprite['sourceFacingOffsetDegrees'], -45)
            self.assertEqual(sprite['sourceFrameDivisor'], 8)
            self.assertEqual(sprite['sourceSimulationHz'], 72)
            for animation in sprite['animations'].values():
                self.assertTrue(animation['rows'])
                self.assertTrue(all(0 <= value < sprite['rows'] for value in animation['rows']))
                self.assertEqual(animation['fps'], 9 if len(animation['rows']) > 1 else 0)
        korath = next(row for row in self.art['champions'] if row['id'] == 'G4')['levels'][2]['sprite']
        self.assertEqual(korath['animations']['attack']['sourceRows'][-1], 18)
        self.assertEqual(korath['animations']['attack']['rows'][-2:], [17, 17])

    def test_fomor_has_original_third_projectile_pose_and_nonstacking_aura(self):
        swf = DATA / 'Original/Store' / SWF
        trace = fomor_projectile_trace(swf.read_bytes())
        self.assertEqual(trace, self.art['projectileSymbol'])
        self.assertEqual((trace['frame'], trace['shapeId']), (3, 2549))
        projectile = self.art['effects']['fomorProjectile']
        self.assertEqual(projectile['texture'], 'source_client/shapes/2549.png')
        self.assertEqual(projectile['sourceScale'], 1)
        self.assertEqual(projectile['pivotX'], 4.5)
        self.assertEqual(self.art['effects']['fomorEnrage']['rgb'], 16724735)
        fomor = self.rules['combatRules']['fomor']
        self.assertEqual((fomor['attackDelayTicks'], fomor['steadyAttackTicks']), (8, 9))
        self.assertEqual((fomor['auraRadiusPixels'], fomor['auraCheckTicks']), (250, 30))
        self.assertFalse(fomor['auraStacksWithItself'])
        combat = self.rules['combatRules']
        self.assertEqual(combat['effectiveChampionLootMultiplier'], 2)
        self.assertEqual(combat['fomorProjectileLootMultiplier'], 1)
        self.assertEqual(combat['mr3StorageLootCreditFraction'], .9)
        self.assertEqual(combat['championReceivedHealingProjectileFactor'], .1)
        self.assertEqual([row['movement'] for row in self.champions['G3']['levels']], ['ground', 'ground', 'fly', 'fly', 'fly', 'fly'])
        with self.assertRaises(ValueError):
            fomor_projectile_trace(b'not an SWF')

    def test_every_retained_source_and_media_input_matches_recorded_hash(self):
        self.assertEqual({row['source'] for row in self.rules['sourceFiles']}, set(SOURCE_FILES))
        for row in self.rules['sourceFiles'] + self.art['sharedSourceFiles']:
            content = (DATA / row['retained']).read_bytes()
            self.assertEqual(hashlib.sha256(content).hexdigest(), row['sha256'], row['source'])
            self.assertEqual(len(content), row['bytes'])
        for row in self.art['inputs'] + self.art['derived']:
            content = (ASSETS / row['texture']).read_bytes()
            self.assertEqual(hashlib.sha256(content).hexdigest(), row['sha256'], row['texture'])
            self.assertEqual(self.manifest[row['texture']]['sha256'], row['sha256'])
        self.assertFalse(self.art['originalPixelsModified'])
        self.assertEqual(len(self.art['derived']), 1)

    def test_retained_sources_reproduce_rules_and_additive_media(self):
        expected = copy.deepcopy(self.rules); expected.pop('sourceFiles')
        self.assertEqual(read_champion_rules(RETAINED), expected)
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary); assets = root / 'SourceAssets'; data = root / 'Data'
            assets.mkdir(); data.mkdir()
            for row in self.art['inputs']:
                target = assets / row['texture']; target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(ASSETS / row['texture'], target)
            swf = data / 'Original/Store' / SWF; swf.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(DATA / 'Original/Store' / SWF, swf)
            catalog = copy.deepcopy(self.catalog)
            rules, art = prepare_champions(RETAINED, assets, data, catalog['buildings'])
            self.assertEqual(rules, self.rules); self.assertEqual(art, self.art)
            for row in self.art['inputs'] + self.art['derived']:
                self.assertEqual((assets / row['texture']).read_bytes(), (ASSETS / row['texture']).read_bytes())

    def test_lifecycle_uses_original_travel_sacrifice_and_no_invented_audio(self):
        lifecycle = self.art['lifecycle']
        self.assertEqual(lifecycle, read_champion_lifecycle(RETAINED))
        self.assertEqual(lifecycle['economicCommit'], 'immediate_host_action')
        self.assertTrue(lifecycle['journeysAreCosmetic'])
        self.assertEqual(lifecycle['speedPixelsPerSecondPerSourceSpeed'],
                         {'food': 18, 'championTravel': 27, 'championPen': 9})
        food = lifecycle['food']; release = lifecycle['release']; thaw = lifecycle['thaw']
        self.assertEqual(food['housingSpawnIsoRect'], [-60, 65, 135, 50])
        self.assertEqual(food['sacrifice'], {'scale': .8, 'distance': 100, 'gooDivisor': 400,
                                           'height': 36, 'landingSound': 'splat5'})
        self.assertFalse(food['paidFeedingCreatesFoodWalkers'])
        self.assertTrue(food['preferExistingResident'])
        self.assertEqual(thaw['spawnIsoOffset'], [0, 80])
        self.assertEqual(thaw['flyingLandingSeconds'], 1.2)
        self.assertEqual(thaw['flyingLandingEase'], 'Sine.easeOut')
        self.assertIn('previous house', thaw['sourceThawWaypointQuirk'])
        self.assertEqual((release['flyingTakeoffSeconds'], release['flyingLandingSeconds']), (2, .9))
        self.assertEqual((release['flyingTakeoffEase'], release['flyingLandingEase']), ('Sine.easeIn', 'Sine.easeOut'))
        self.assertEqual(release['resourcePayout'], 0)
        self.assertEqual((release['gibletScale'], release['gibletDistance'], release['cycleSound']), (2, 1000, 'juice'))
        audio = lifecycle['audio']
        for field in ('raiseDirect', 'evolutionDirect', 'feedingDirect', 'freezeDirect', 'thawDirect'):
            self.assertIsNone(audio[field], field)
        self.assertEqual(audio['namingPopup'], 'levelup')
        self.assertEqual(audio['injuredAttackingRetreat'], ['monsterland1', 'monsterland2', 'monsterland3'])

    def test_changed_journey_speed_and_sacrifice_source_are_rejected(self):
        changes = (
            ('client/scripts/com/monsters/monsters/champions/ChampionBase.as',
             '_behaviour == "freeze") {\n                _speed *= 1.5;',
             '_behaviour == "freeze") {\n                _speed *= 2.0;', 'Champion journey multiplier'),
            ('client/scripts/com/monsters/monsters/creeps/CreepBase.as',
             'GIBLETS.Create(_tmpPoint, 0.8, 100, _goo / 400, 36);',
             'DiscardMonster();', 'food sacrifice particles'),
            ('client/scripts/CHAMPIONCHAMBER.as',
             'public function FreezeGuardian():void {',
             'public function FreezeGuardian():void { SOUNDS.Play("made_up");', 'new direct freezing sound'),
        )
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            for name in SOURCE_FILES:
                target = root / name; target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(RETAINED / name, target)
            for name, old, new, reason in changes:
                with self.subTest(reason=reason):
                    path = root / name; original = path.read_text()
                    self.assertIn(old, original)
                    path.write_text(original.replace(old, new, 1))
                    with self.assertRaisesRegex(ValueError, reason):
                        read_champion_lifecycle(root)
                    path.write_text(original)

    def test_changed_source_mode_gate_is_rejected_before_preparation(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            for name in SOURCE_FILES:
                target = root / name; target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(RETAINED / name, target)
            cage = root / CAGE
            cage.write_text(cage.read_text().replace('if (!MapRoomManager.instance.isInMapRoom3)', 'if (true)'))
            with self.assertRaisesRegex(ValueError, 'MR3 diets'):
                read_champion_rules(root)


if __name__ == '__main__':
    unittest.main()
