"""Verify original trap rules, geometry, source evidence and unchanged media."""
from __future__ import annotations
import copy
import hashlib
import json
import os
from pathlib import Path
import shutil
import tempfile
import unittest
import wave
from PIL import Image
from prepare_traps import (ENGLISH_FILE, SHARED_SOURCES, SOURCE_FILES, TYPES,
                           correct_trap_catalog, prepare_traps, read_trap_rules)

ROOT = Path(__file__).resolve().parents[1]
PLUGIN = ROOT / 'Plugins/BackyardMMO'; DATA = PLUGIN / 'Content/Data'; ASSETS = PLUGIN / 'SourceAssets'
SOURCE = Path(os.environ.get('BYM_ORIGINAL_SOURCE', str(ROOT.parents[1] / 'work/original/backyard-monsters-refitted')))


class TrapSourceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rules = json.loads((DATA / 'traps-rules.json').read_text())
        cls.art = json.loads((DATA / 'traps-art.json').read_text())
        cls.traps = {row['buildingType']: row for row in cls.rules['traps']}
        cls.catalog = json.loads((DATA / 'catalog.json').read_text())
        cls.buildings = {row['id']: row for row in cls.catalog['buildings']}
        cls.raw_yard = {row['id']: row for row in json.loads((DATA / 'Original/YARD_PROPS.json').read_text())}
        cls.retained = DATA / 'Original/Traps'

    def test_only_two_source_overworld_traps_are_selected(self):
        self.assertEqual(tuple(self.traps), TYPES)
        self.assertEqual([self.traps[t]['name'] for t in TYPES], ['Booby Trap', 'Heavy Trap'])
        self.assertEqual([self.traps[t]['damage'] for t in TYPES], [1000, 10000])
        self.assertEqual([self.traps[t]['blastRadius'] for t in TYPES], [50, 90])
        self.assertEqual([self.traps[t]['triggerRadius'] for t in TYPES], [20, 20])

    def test_costs_requirements_and_limits_match_independent_raw_catalog(self):
        for identity, trap in self.traps.items():
            raw = self.raw_yard[identity]; cost = raw['costs'][0]
            self.assertEqual(trap['damage'], raw['damage'][0])
            self.assertEqual(trap['blastRadius'], raw['size'])
            self.assertEqual(trap['quantityByTownHall'], raw['quantity'])
            self.assertEqual(trap['requirements'], cost['re'])
            self.assertEqual(trap['buildSeconds'], cost['time'])
            self.assertEqual(list(trap['cost'].values()), [cost[f'r{i}'] for i in range(1, 5)])
        self.assertEqual(self.traps[24]['cost'], dict(twigs=1000, pebbles=1000, putty=1000, goo=0))
        self.assertEqual(self.traps[117]['cost'], dict(twigs=50000, pebbles=50000, putty=50000, goo=0))
        self.assertEqual(self.traps[24]['quantityByTownHall'], [0,0,8,15,20,28,35,42,50,60,75])
        self.assertEqual(self.traps[117]['quantityByTownHall'], [0,0,0,0,4,6,8,10,12,15,18])

    def test_catalog_uses_physical_footprint_not_blast_radius(self):
        for identity, trap in self.traps.items():
            building = self.buildings[identity]
            self.assertEqual(building['size'], 20)
            self.assertEqual(building['sourceNominalSize'], trap['blastRadius'])
            self.assertEqual(building['levels'][0]['damage'], trap['damage'])
            self.assertEqual(building['collisionFootprints'], [[0,0,20,20]])
            self.assertEqual(trap['placementCells'], 1)
            self.assertIn('Rectangle(0,0,20,20)', building['placementSizeSource'])
            original = (self.retained / f'client/scripts/BUILDING{identity}.as').read_text()
            self.assertIn('new Rectangle(0, 0, 20, 20)', original)
            self.assertNotIn('_gridCost =', original)

    def test_manual_recycling_uses_half_source_cost_and_storage_cap(self):
        for identity, trap in self.traps.items():
            source_cost = self.raw_yard[identity]['costs'][0]
            expected = {name: source_cost[f'r{i}'] // 2 for i, name in enumerate(('twigs','pebbles','putty','goo'), 1)}
            self.assertEqual(trap['recycleRefundFraction'], .5)
            self.assertEqual(trap['recycleRefund'], expected)
        self.assertEqual(self.traps[24]['recycleRefund'], dict(twigs=500,pebbles=500,putty=500,goo=0))
        self.assertEqual(self.traps[117]['recycleRefund'], dict(twigs=25000,pebbles=25000,putty=25000,goo=0))
        behavior = self.rules['combatRules']
        self.assertEqual(behavior['unfinishedConstructionRefundFraction'], 1)
        self.assertTrue(behavior['recycleRefundClampedToStorage'])
        self.assertFalse(behavior['spentTrapRecycleRefund'])
        foundation = (DATA / SHARED_SOURCES['client/scripts/BFOUNDATION.as']).read_text()
        for i in range(1, 5): self.assertIn(f'int(_loc1_.r{i}.Get() * 0.5)', foundation)

    def test_catalog_correction_is_idempotent_and_changes_only_trap_records(self):
        candidate = copy.deepcopy(self.catalog['buildings']); before = copy.deepcopy(candidate)
        for row in candidate:
            if row['id'] in TYPES: row['size'] = 999; row['levels'][0]['damage'] = 0
        correct_trap_catalog(candidate, self.rules)
        self.assertEqual(candidate, before)
        correct_trap_catalog(candidate, self.rules)
        self.assertEqual(candidate, before)

    def test_rules_rebuild_from_only_the_shipped_original_references(self):
        self.assertEqual(read_trap_rules(self.retained, DATA), self.rules)

    def test_retarget_and_fire_timing_use_original_72hz_clock(self):
        self.assertEqual(self.rules['sourceSimulationHz'], 72)
        self.assertEqual(self.rules['retargetTicks'], 20)
        self.assertEqual(self.rules['detonationDelayTicks'], 1)
        self.assertTrue(self.rules['combatRules']['initialScanIsImmediate'])
        self.assertEqual(self.rules['sourcePixelsPerNativeCell'], 20)
        self.assertIn('global movement/contact is not upgraded to 72Hz physics', self.rules['combatRules']['nativeScheduler'])

    def test_heavy_trigger_filter_is_distinct_from_splash_admission(self):
        self.assertEqual(self.traps[24]['triggerTypes'], [])
        self.assertEqual(self.traps[117]['triggerTypes'], ['C10','C11','C12'])
        self.assertEqual(self.traps[117]['sourceInfernoTriggerTypes'], ['IC7','IC8'])
        self.assertEqual(self.traps[24]['airDamageMultiplier'], 0)
        self.assertEqual(self.traps[117]['airDamageMultiplier'], .5)
        for row in self.traps.values(): self.assertEqual(row['groundDamageMultiplier'], 1)
        self.assertTrue(self.rules['combatRules']['heavyTriggerRestrictionDoesNotRestrictSplashVictims'])
        self.assertTrue(self.rules['combatRules']['defendingMonstersAreExcluded'])

    def test_target_flags_do_not_confuse_invisibility_and_untargetability(self):
        behavior = self.rules['combatRules']
        self.assertTrue(behavior['groundTargetsIncludeInvisible'])
        self.assertTrue(behavior['allTargetsMustBeAliveAndTargetable'])
        self.assertTrue(behavior['burrowAndGroundCloakAreEligible'])
        self.assertTrue(behavior['blinkUntargetableIsImmune'])
        self.assertFalse(behavior['heavyAirSplashIncludesInvisible'])
        target = (DATA / SHARED_SOURCES['client/scripts/Targeting.as']).read_text()
        self.assertIn('_loc14_.health > 0 && _loc14_.isTargetable', target)
        self.assertIn('_loc2_ |= k_TARGETS_GROUND | k_TARGETS_INVISIBLE;', target)

    def test_stronghold_tower_buff_does_not_change_trap_damage(self):
        self.assertTrue(self.traps[24]['usesModifiableDamageProperty'])
        self.assertFalse(self.traps[117]['usesModifiableDamageProperty'])
        for row in self.traps.values(): self.assertFalse(row['receivesStrongholdTowerDamageBonus'])
        tower = (DATA / SHARED_SOURCES['client/scripts/com/monsters/baseBuffs/buffs/TowerDamageBuff.as']).read_text()
        self.assertIn('InstanceManager.getInstancesByClass(BTOWER)', tower)
        self.assertNotIn('BTRAP', tower)
        alliance = (self.retained / 'client/scripts/com/monsters/baseBuffs/buffs/AllianceArmamentBuff.as').read_text()
        self.assertIn('k_DamageMultiplier:Number = 1.25;', alliance)
        self.assertIn('InstanceManager.getInstancesByClass(BTRAP)', alliance)

    def test_consumption_privacy_pathing_and_catapult_invariants(self):
        behavior = self.rules['combatRules']
        for key in ['hiddenOutsideOwnerBuildView','replacementRequiresPaidConstruction','placementBlocksOverlap']:
            self.assertTrue(behavior[key])
        for key in ['spentTrapExportedAsBuilding','spentTrapAutomaticallyRepaired','catapultCanDamageTrap',
                    'blocksMonsterPathing','contributesToMainBuildingVictoryCount']:
            self.assertFalse(behavior[key])
        self.assertIn('one-way consumption', behavior['sourceNoVictimEdgeCase'])

    def test_all_retained_source_hashes_and_original_bytes_match(self):
        self.assertEqual(set(self.art['sourceFiles']), set(SOURCE_FILES) | set(SHARED_SOURCES))
        for relative, record in self.art['sourceFiles'].items():
            raw = (DATA / record['file']).read_bytes()
            self.assertEqual(hashlib.sha256(raw).hexdigest(), record['sha256'])
            self.assertEqual(len(raw), record['bytes'])
            if SOURCE.is_dir(): self.assertEqual(raw, (SOURCE / relative).read_bytes())
        self.assertFalse(self.art['originalPixelsModified'])
        self.assertFalse(self.art['engineRenderingVerified'])

    def test_selected_original_art_is_unchanged_and_importable(self):
        manifest = json.loads((DATA / 'asset-manifest.json').read_text())['assets']
        entries = {row['source']: row for row in manifest}
        self.assertEqual(len(self.art['inputs']), 10)
        for relative, record in self.art['inputs'].items():
            raw = (ASSETS / relative).read_bytes()
            self.assertEqual(hashlib.sha256(raw).hexdigest(), record['sha256'])
            self.assertEqual(entries[relative]['sha256'], record['sha256'])
            self.assertTrue(entries[relative]['importable'])
            with Image.open(ASSETS / relative) as image:
                self.assertEqual(image.size, (record['width'], record['height']))
            if SOURCE.is_dir(): self.assertEqual(raw, (SOURCE / record['source']).read_bytes())
        self.assertEqual(self.art['scorch']['sourceClass'], 'ParticleScorch1')
        self.assertIn('1820_ParticleScorch1', self.art['scorch']['texture'])

    def test_original_audio_and_existing_pcm_playback_are_preserved(self):
        sound = self.art['sound']
        for key, digest in [('original','sha256Original'),('playback','sha256Playback')]:
            self.assertEqual(hashlib.sha256((ASSETS / sound[key]).read_bytes()).hexdigest(), sound[digest])
        with wave.open(str(ASSETS / sound['playback']), 'rb') as audio:
            self.assertEqual(audio.getsampwidth(), 2)
            self.assertEqual(audio.getnchannels(), sound['channels'])
            self.assertEqual(audio.getnframes(), sound['frames'])
        self.assertEqual(sound['sourceId'], 'trap')

    def test_source_behavior_mutations_fail_extraction(self):
        with tempfile.TemporaryDirectory() as temporary:
            retained = Path(temporary)
            for relative in SOURCE_FILES:
                destination = retained / relative; destination.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(self.retained / relative, destination)
            path = retained / 'client/scripts/BTRAP.as'; original = path.read_text()
            for fragment in ['_range = 20;', 'this._retarget = 20;', 'setHealth(0);',
                             'damage / _buildingProps.size * (_buildingProps.size - _loc4_ * 0.5)']:
                with self.subTest(fragment=fragment):
                    path.write_text(original.replace(fragment, 'changed_source_behavior'))
                    with self.assertRaises(ValueError): read_trap_rules(retained, DATA)
            path.write_text(original)
            self.assertEqual(read_trap_rules(retained, DATA), self.rules)

    def test_changed_recycle_refund_or_storage_cap_fails_extraction(self):
        with tempfile.TemporaryDirectory() as temporary:
            retained = Path(temporary)
            for relative in SOURCE_FILES:
                destination = retained / relative; destination.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(self.retained / relative, destination)
            for relative, old, new in [
                ('client/scripts/BFOUNDATION.as','int(_loc1_.r3.Get() * 0.5)','int(_loc1_.r3.Get() * 1)'),
                ('client/scripts/BASE.as','_loc12_ = _loc7_[_loc11_] - _loc7_[_loc10_].Get();','_loc12_ = param2;')]:
                with self.subTest(source=relative):
                    destination = retained / relative; destination.parent.mkdir(parents=True, exist_ok=True)
                    text = (DATA / SHARED_SOURCES[relative]).read_text(); self.assertIn(old, text)
                    destination.write_text(text.replace(old, new))
                    with self.assertRaises(ValueError): read_trap_rules(retained, DATA)
                    destination.unlink()

    @unittest.skipUnless(SOURCE.is_dir(), 'External original source is optional; retained-source tests always run')
    def test_complete_preparation_reproduces_committed_data_without_asset_writes(self):
        before = {relative: (ASSETS / relative).read_bytes() for relative in self.art['inputs']}
        with tempfile.TemporaryDirectory() as temporary:
            data = Path(temporary)
            for relative in SHARED_SOURCES.values():
                destination = data / relative; destination.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(DATA / relative, destination)
            rules, art = prepare_traps(SOURCE, ASSETS, data, copy.deepcopy(self.catalog['buildings']))
            self.assertEqual(rules, self.rules); self.assertEqual(art, self.art)
            self.assertEqual((data / 'traps-rules.json').read_bytes(), (DATA / 'traps-rules.json').read_bytes())
            self.assertEqual((data / 'traps-art.json').read_bytes(), (DATA / 'traps-art.json').read_bytes())
        for relative, raw in before.items(): self.assertEqual((ASSETS / relative).read_bytes(), raw)


if __name__ == '__main__': unittest.main()
