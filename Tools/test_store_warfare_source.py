"""Original Store protection/warfare/Sharper Tools extraction regression tests."""
from __future__ import annotations

import hashlib
import json
from pathlib import Path
import unittest
from unittest.mock import patch
import zlib

import prepare_store_products as products
import prepare_store_warfare as warfare


class StoreWarfareSourceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.plugin = Path(__file__).resolve().parents[1] / 'Plugins/BackyardMMO'
        cls.data = cls.plugin / 'Content/Data'
        cls.source = cls.data / 'Original/Store'
        cls.assets = cls.plugin / 'SourceAssets'
        cls.rules = json.loads((cls.data / 'store-rules.json').read_text())
        cls.rows = {row['code']: row for row in cls.rules['products']}

    def test_products_use_original_prices_durations_active_names_and_categories(self):
        expected = {
            'PRO1': ('protection', 'Daily Protection', 32, 86400, 0),
            'PRO2': ('protection', 'Weekly Protection', 250, 604800, 1),
            'PRO3': ('protection', 'Ultimate Protection', 1100, 2419200, 2),
            'MOD': ('combat', 'Monster Dust', 500, 84600, 3),
            'MDOD': ('combat', 'Beast Mode', 500, 86400, 4),
            'MSOD': ('combat', 'Hyper Speed', 500, 86400, 5),
            'TOD': ('combat', 'Tower Overdrive', 600, 86400, 6),
            'BST': ('tools', 'Sharper Tools', 225, 604800, 1),
        }
        for code, values in expected.items():
            with self.subTest(code=code):
                row = self.rows[code]
                self.assertEqual(tuple(row[key] for key in ('kind', 'name', 'price', 'durationSeconds', 'order')), values)
                self.assertEqual(row['categoryIndex'], 0 if code == 'BST' else 3)
                self.assertEqual(row['category'], 'Construction' if code == 'BST' else 'Combat')
                self.assertEqual(row['sourceIncrementing'], 0)
                self.assertNotIn('#v', row['description'])
        self.assertNotIn('CLOD', self.rows)
        self.assertNotIn('EXH', self.rows)
        self.assertEqual(self.rows['TODI']['yardDomain'], 'inferno')

    def test_monster_dust_honestly_reports_actual_timer_and_retains_both_conflicting_texts(self):
        row = self.rows['MOD']
        self.assertEqual(row['durationSeconds'], 23 * 3600 + 30 * 60)
        self.assertIn('23 hours 30 minutes', row['description'])
        self.assertIn('24 hours', row['sourceDescription'])
        self.assertIn('1 hour', row['sourceCatalogDescription'])
        self.assertIn('84600', row['durationTextCorrection'])

    def test_combat_values_and_stacking_follow_original_modifiers(self):
        for code, effect, multiplier in (('MOD', 'monsterDamage', 1.25), ('MDOD', 'monsterDefense', .7),
                                         ('MSOD', 'monsterSpeed', 1.5), ('TOD', 'towerDamage', 1.25)):
            self.assertEqual((self.rows[code]['effectType'], self.rows[code]['multiplier']), (effect, multiplier))
        rules = self.rules['combatBoostRules']
        self.assertEqual(rules['monsterDamageTakenMultiplier'], .7)
        self.assertEqual(rules['monsterAttackDelayDivisor'], 1.5)
        self.assertEqual(rules['sourceInfoExcludedBuildingTypes'], [22])  # Bunker, not the Laser Tower.
        self.assertTrue(rules['distinctMonsterEffectsCombine'])
        self.assertFalse(rules['sameActiveCodeRebuy'])
        self.assertEqual([self.rows[code]['sourceGlowColor'] for code in ('MOD', 'MDOD', 'MSOD')],
                         [13421568, 255, 16711680])
        self.assertEqual(rules['sourceGlowColorCombination'], 'bitwise OR')

    def test_protection_preserves_stack_and_separate_product_timer(self):
        rules = self.rules['protectionRules']
        self.assertEqual(rules['stackFormula'], 'max(currentProtectionExpiry, now) + purchasedDuration')
        self.assertEqual(rules['productExpiryFormula'], 'now + purchasedDuration')
        self.assertTrue(rules['differentCodesStackProtection'])
        self.assertFalse(rules['sameActiveCodeRebuy'])
        self.assertTrue(rules['removedOnHostileAction'])
        self.assertTrue(rules['sourceProductExpiryCleanupMissing'])
        self.assertEqual(rules['serverMaximumStackSeconds'], 31536000)
        for code in ('PRO1', 'PRO2', 'PRO3'):
            self.assertIn('Removed if you attack anyone', self.rows[code]['description'])

    def test_sharper_tools_targets_new_construction_upgrade_and_fortification(self):
        row = self.rows['BST']
        self.assertEqual((row['effectType'], row['multiplier'], row['durationMultiplier']), ('builderBoost', .8, .8))
        rules = self.rules['builderBoostRules']
        self.assertTrue(rules['newJobsOnly'])
        self.assertEqual(rules['appliesTo'], ['construction', 'upgrade', 'fortification'])
        self.assertIn('repair', rules['doesNotApplyTo'])
        self.assertIn('research', rules['doesNotApplyTo'])
        self.assertIn('existing jobs', rules['doesNotApplyTo'])
        self.assertFalse(rules['sameActiveCodeRebuy'])

    def test_yellow_hats_use_original_sheet_row_and_hud_frame_bytes(self):
        worker = self.rules['builderBoostRules']['workerArt']
        self.assertEqual((worker['textureWidth'], worker['textureHeight'], worker['directions']), (810, 54, 30))
        self.assertEqual((worker['normalRow'], worker['boostedRow']), (0, 1))
        self.assertFalse(worker['temporalAnimation'])
        self.assertEqual((worker['sourceHudSymbolId'], worker['sourceHudNormalFrame'], worker['sourceHudBoostedFrame']), (133, 1, 2))
        self.assertEqual(worker['hudNormalTexture'], 'source_client/shapes/130.png')
        self.assertEqual(worker['hudBoostedTexture'], 'source_client/shapes/132.png')
        self.assertEqual(warfare.worker_hud_art(self.source, self.assets),
                         {key: worker[key] for key in warfare.worker_hud_art(self.source, self.assets)})
        for relative, meta in {worker['texture']: worker, **worker['hudInputs']}.items():
            image = (self.assets / relative).read_bytes()
            self.assertEqual(image, (self.source / meta['source']).read_bytes())
            self.assertEqual(hashlib.sha256(image).hexdigest(), meta['sha256'])
        catalog = json.loads((self.data / 'catalog.json').read_text())
        self.assertEqual(catalog['sprites']['worker']['animations']['boosted']['rows'], [1])

    def test_source_rule_drift_is_rejected(self):
        original_text = products.source_text
        changes = (
            ('client/scripts/STORE.as', '_storeItems = storeItems;', '_storeItems = modifiedItems;'),
            ('client/scripts/STORE.as', 'GLOBAL._buildTime -= 0.2;', 'GLOBAL._buildTime -= 0.3;'),
            ('client/scripts/BFOUNDATION.as', 'tmpBuildTime -= tmpBuildTime * 0.2;', 'tmpBuildTime -= tmpBuildTime * 0.1;'),
            ('client/scripts/BFOUNDATION.as', 'tmpUpgradeTime = int(this._buildingProps.costs[this._lvl.Get()].time.Get() * GLOBAL._buildTime);',
             'tmpUpgradeTime = int(this._buildingProps.costs[this._lvl.Get()].time.Get());'),
            ('client/scripts/BFOUNDATION.as', 'fortify_costs[this._fortification.Get()].time.Get() * GLOBAL._buildTime', 'fortify_costs[this._fortification.Get()].time.Get()'),
            ('server/src/controllers/base/save/handlers/purchaseHandler.ts', 'save.protected = baseTime + storeItem.du * quantity;', 'save.protected = currentTime + storeItem.du;'),
            (warfare.MODIFIER_ROOT + 'ArmorPropertyModifier.as', 'return 1 - (1 - param1) * (1 - multiple);', 'return param1 * multiple;'),
            (warfare.MODIFIER_ROOT + 'HyperSpeed.as', 'new DivisionModifier(k_value)', 'new MultiplicationPropertyModifier(k_value)'),
            (warfare.MODIFIER_ROOT + 'MonsterDust.as', 'k_value:Number = 1.25;', 'k_value:Number = 1.5;'),
            ('client/scripts/SPRITES.as', 'GetFrame(param1, _sprites.worker, param4 / 12, 1);', 'GetFrame(param1, _sprites.worker, param4 / 12, 0);'),
            ('client/scripts/BUILDINGINFO.as', '_building._type != 22', '_building._type != 21'),
        )
        for relative, before, after in changes:
            with self.subTest(path=relative, expression=before):
                original = original_text(self.source, relative)
                self.assertIn(before, original)
                changed = original.replace(before, after)
                with patch.object(products, 'source_text', side_effect=lambda root, path: changed if path == relative else original_text(root, path)):
                    with self.assertRaisesRegex(ValueError, '(Source store rule changed|Original combat modifier constants changed)'):
                        products.build_store_products(self.source, self.assets)

    def test_inactive_products_cannot_be_silently_added_to_active_group(self):
        original_text = products.source_text
        path = 'client/scripts/STORE.as'
        original = original_text(self.source, path)
        before = 'isInMapRoom3 ? ["PRO1", "PRO2", "PRO3", "MOD", "MDOD", "MSOD", "TOD"]'
        self.assertIn(before, original)
        changed = original.replace(before, before[:-1] + ', "EXH"]')
        with patch.object(products, 'source_text', side_effect=lambda root, relative: changed if relative == path else original_text(root, relative)):
            with self.assertRaisesRegex(ValueError, 'active Map Room 3 Protection store order changed'):
                products.build_store_products(self.source, self.assets)

    def test_every_new_icon_label_is_verified_in_the_original_timeline(self):
        raw = (self.source / products.SWF_SOURCE).read_bytes()
        raw = b'FWS' + raw[3:8] + zlib.decompress(raw[8:]) if raw[:3] == b'CWS' else raw
        for code in warfare.EXTRA_PRODUCT_CODES:
            with self.subTest(code=code):
                label = code.encode() + b'\0'
                self.assertIn(label, raw)
                with self.assertRaisesRegex(ValueError, 'icon label missing: ' + code):
                    products.original_store_icons(raw.replace(label, b'Z' * len(code) + b'\0'))

    def test_contextual_research_speedups_retain_original_deadlines_and_priority(self):
        rules = self.rules['speedupRules']
        research = rules['researchJobs']
        self.assertEqual((research['lockerBuildingType'], research['academyBuildingType']), (8, 26))
        self.assertEqual(research['researchDeadlineSecondsRounding'], 'floor')
        self.assertEqual((research['lockerFinishDeadlineOffsetSeconds'], research['academyFinishDeadlineOffsetSeconds']), (0, 1))
        self.assertTrue(research['continuesDuringBuildingDamageOrWork'])
        self.assertFalse(research['speedupGrantsXp'])
        self.assertFalse(research['inventoryCouponsImplemented'])
        self.assertEqual(rules['sourcePriority'][:6],
                         ['repair', 'construction', 'upgrade', 'fortification', 'locker unlock', 'academy research'])
        self.assertEqual((rules['SP2']['price'], rules['SP2']['seconds']), (20, 3600))
        self.assertEqual((rules['SP3']['price'], rules['SP3']['seconds']), (40, 7200))
        for name in ('ACADEMY', 'CREATURELOCKER', 'BUILDING8', 'BUILDING26'):
            self.assertTrue((self.source / f'client/scripts/{name}.as').is_file())

    def test_retained_warfare_inputs_are_byte_verified(self):
        report = json.loads((self.source / 'provenance.json').read_text())
        self.assertTrue(report)
        # The shared provenance tests cover the complete report; this ensures
        # this update's effect code and images were all included in retention.
        for relative in warfare.WARFARE_SOURCES:
            raw = (self.source / relative).read_bytes()
            self.assertEqual(len(raw), report['sources'][relative]['bytes'])
            self.assertEqual(hashlib.sha256(raw).hexdigest(), report['sources'][relative]['sha256'])


if __name__ == '__main__':
    unittest.main()
