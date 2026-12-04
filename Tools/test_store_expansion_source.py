"""Verify source-driven store quotes, localization, and unchanged original icons.

This is preparation/provenance validation. Native runtime tests separately cover
Shiny debits, atomic server purchases, boost timing, replication, and saves.
"""
from __future__ import annotations

import hashlib
import json
from pathlib import Path
import struct
import unittest
from unittest.mock import patch
import zlib

import prepare_store_products as products


class StoreExpansionSourceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.plugin = Path(__file__).resolve().parents[1] / 'Plugins/BackyardMMO'
        cls.data = cls.plugin / 'Content/Data'
        cls.retained = cls.data / 'Original/Store'
        cls.assets = cls.plugin / 'SourceAssets'
        cls.rules = json.loads((cls.data / 'store-rules.json').read_text())
        cls.by_code = {row['code']: row for row in cls.rules['products']}
        cls.original_swf = (cls.retained / products.SWF_SOURCE).read_bytes()

    def test_extraction_reproduces_from_retained_sources(self):
        rebuilt = products.build_store_products(self.retained, self.assets)
        self.assertEqual(rebuilt, {key: self.rules[key] for key in rebuilt})

    def test_surface_and_inferno_products_retain_each_original_category_order(self):
        self.assertEqual(list(self.by_code), list(products.PRODUCT_CODES))
        resource_rows = [row for row in self.by_code.values() if row['kind'] == 'resource' and row['code'] in products.RESOURCE_CODES]
        self.assertEqual([row['order'] for row in resource_rows], list(range(12)))
        self.assertEqual({row['category'] for row in resource_rows}, {'Resources'})
        self.assertEqual([self.by_code[code]['order'] for code in products.OVERDRIVE_CODES], [6, 7, 8])
        self.assertEqual({self.by_code[code]['category'] for code in products.OVERDRIVE_CODES}, {'Speed-Ups'})
        self.assertEqual([self.by_code[code]['order'] for code in products.PRODUCTION_REPAIR_CODES], [4, 5])
        self.assertEqual({self.by_code[code]['category'] for code in products.PRODUCTION_REPAIR_CODES}, {'Speed-Ups'})
        self.assertEqual([self.by_code[code]['order'] for code in products.INFERNO_RESOURCE_CODES], list(range(12)))
        self.assertEqual([self.by_code[code]['order'] for code in products.INFERNO_OVERDRIVE_CODES], [5, 6, 7])
        self.assertEqual(self.by_code['TODI']['order'], 3)

    def test_dynamic_quotes_keep_source_formula_and_strict_capacity_gate(self):
        rules = self.rules['resourceBundleRules']
        self.assertEqual(rules['fractionAvailability'], 'current + capacity * fraction < capacity')
        self.assertEqual(rules['fillAvailability'], 'capacity > current')
        self.assertEqual(rules['priceFormula'], 'ceil(pow(sqrt(rawQuantity / 2), 0.75))')
        self.assertEqual(rules['xpFormula'], 'ceil(rawQuantity * 0.3)')
        self.assertEqual(rules['grantFormula'], 'ceil(rawQuantity)')
        self.assertTrue(rules['priceAndXpUseUnroundedQuantity'])
        for resource, name in enumerate(('Twigs', 'Pebbles', 'Putty', 'Goo')):
            for tier, fraction in ((1, 0.1), (2, 0.5), (3, None)):
                row = self.by_code[f'BR{resource + 1}{tier}']
                self.assertEqual((row['resource'], row['resourceName']), (resource, name))
                self.assertEqual(row['fraction'], fraction)
                self.assertNotIn('price', row)  # Never expose the obsolete TS placeholder price.
                self.assertIn(name, row['nameTemplate'])
                self.assertIn('{quantity}', row['descriptionTemplate'] if tier == 3 else row['nameTemplate'])
                self.assertIn('Silos', row['noRoomDescription'])
                self.assertNotIn('#v', str(row))

    def test_overdrives_use_source_prices_durations_power_and_localization(self):
        expected = [('HOD', 30, 4), ('HOD2', 50, 6), ('HOD3', 100, 10)]
        for tier, (code, price, multiplier) in enumerate(expected, 1):
            row = self.by_code[code]
            self.assertEqual((row['price'], row['multiplier'], row['durationSeconds']), (price, multiplier, 3600))
            self.assertEqual(row['name'], f'Hatchery Overdrive Stage {tier}')
            self.assertIn(f'{multiplier}x', row['description'])
            self.assertEqual(row['sourceIncrementing'], 0)
        rules = self.rules['hatcheryOverdriveRules']
        self.assertEqual(rules['priority'], ['HOD3', 'HOD2', 'HOD'])
        self.assertFalse(rules['stacksMultipliers'])
        self.assertFalse(rules['sameTierRebuyWhileActive'])
        self.assertEqual(rules['serverActiveCondition'], 'expiresAt > currentTime')

    def test_every_icon_is_original_store_frame_and_original_asset_bytes(self):
        icons = products.original_store_icons(self.original_swf)
        asset_manifest = json.loads((self.data / 'asset-manifest.json').read_text())
        imported = {row['source']: row for row in asset_manifest['assets']}
        provenance = self.rules['storeProductArt']
        self.assertEqual(hashlib.sha256(self.original_swf).hexdigest(), provenance['sha256'])
        expected_frames = list(range(10, 22)) + [23, 24, 25, 40, 2, 26, 27, 28, 34, 38, 37, 33, 1]
        expected_shapes = list(range(381, 410, 2)) + [366, 366, 411, 413, 415, 427, 435, 433, 425, 366]
        expected_frames += list(range(49, 61)) + [62, 63, 64, 72, 48, 8]
        expected_shapes += list(range(437, 460, 2)) + [461, 463, 465, 471, 379, 364]
        self.assertEqual(len(self.by_code), len(expected_frames))
        for (code, row), frame, shape in zip(self.by_code.items(), expected_frames, expected_shapes):
            with self.subTest(code=code):
                self.assertEqual(icons[code], {'symbol': 476, 'frame': frame, 'shape': shape, 'depth': 2})
                self.assertEqual(row['sourceIcon'], icons[code])
                path = row['texture']
                meta = provenance['inputs'][path]
                data = (self.assets / path).read_bytes()
                self.assertEqual(data, (self.retained / meta['source']).read_bytes())
                self.assertEqual(hashlib.sha256(data).hexdigest(), meta['sha256'])
                self.assertEqual(imported[path]['sha256'], meta['sha256'])
                self.assertTrue(imported[path]['importable'])
                self.assertEqual(struct.unpack_from('>II', data, 16), (71, 71))

    def test_production_overdrive_uses_original_price_duration_and_batch_effect(self):
        row = self.by_code['POD']
        self.assertEqual((row['kind'], row['price'], row['multiplier'], row['durationSeconds']),
                         ('production', 200, 2, 43200))
        self.assertEqual(row['name'], 'Production Overdrive')
        self.assertEqual(row['description'], 'Double the production rate of all your harvesters for 12 hours.')
        self.assertEqual(row['sourceIncrementing'], 0)
        rules = self.rules['productionOverdriveRules']
        self.assertEqual(rules['collectorEffect'], 'multiply completed batch value; retain production countdown')
        self.assertTrue(rules['collectorCapacityStillApplies'])
        self.assertEqual((rules['animationMultiplier'], rules['empireIncomeMultiplier'], rules['displayedRateMultiplier']), (2, 2, 2))
        self.assertFalse(rules['sameActiveRebuy'])
        self.assertEqual(rules['sourceEffectActivation'], 'expiresAt > currentTime')

    def test_repair_quote_is_dynamic_and_retains_source_scope(self):
        row = self.by_code['FIX']
        self.assertEqual(row['kind'], 'repair')
        self.assertNotIn('price', row)  # The original TS [1] is a placeholder, not the repair price.
        self.assertEqual(row['name'], 'Repair All Buildings')
        self.assertEqual(row['descriptionTemplate'],
                         'Instantly repair the {count} damaged buildings in this yard now (buildings under 5 minutes are still free).')
        self.assertNotIn('#v', str(row))
        self.assertEqual(row['sourceIncrementing'], 1)
        rules = self.rules['instantRepairRules']
        self.assertEqual((rules['freeThresholdSeconds'], rules['paidBuildingSurcharge']), (300, 10))
        self.assertEqual(rules['quoteTargets'], 'currently repairing buildings')
        self.assertEqual(rules['purchaseTargets'], 'every damaged BFOUNDATION')
        self.assertTrue(rules['placeholderPriceIgnored'])
        self.assertTrue(rules['requiresRepairingBuilding'])

    def test_production_and_repair_source_drift_is_rejected(self):
        original_text = products.source_text
        changes = (
            ('client/scripts/STORE.as', '_storeData.POD.e > GLOBAL.Timestamp()', '_storeData.POD.e >= GLOBAL.Timestamp()'),
            ('client/scripts/BRESOURCE.as', '_loc1_ *= GLOBAL._harvesterOverdrivePower.Get();', '_loc1_ += GLOBAL._harvesterOverdrivePower.Get();'),
            ('client/scripts/BRESOURCE.as', 'this.productionValue * totalIterations', 'this.productionValue * 1'),
            ('client/scripts/BFOUNDATION.as', 'this._animTick += GLOBAL._harvesterOverdrivePower.Get();', 'this._animTick += 1;'),
            ('client/scripts/BASE.as', '_GIP["r" + param1].Get() * 360 * _loc2_', '_GIP["r" + param1].Get() * 360'),
            ('client/scripts/BASE.as', '_resources.r4Rate *= GLOBAL._harvesterOverdrivePower.Get();', '_resources.r4Rate *= 1;'),
            ('client/scripts/STORE.as', '_loc7_._repairTime > 300', '_loc7_._repairTime >= 300'),
            ('client/scripts/STORE.as', 'GetTimeCost(_loc4_) + _loc5_ * 10', 'GetTimeCost(_loc4_) + _loc5_ * 5'),
            ('client/scripts/STORE.as', '_loc21_.Repaired();', '_loc21_.Constructed();'),
        )
        for relative, before, after in changes:
            with self.subTest(path=relative, expression=before):
                original = original_text(self.retained, relative)
                self.assertIn(before, original)
                changed = original.replace(before, after)
                with patch.object(products, 'source_text', side_effect=lambda root, path: changed if path == relative else original_text(root, path)):
                    with self.assertRaisesRegex(ValueError, '(Source store rule changed|production overdrive multiplier/expiry gate missing)'):
                        products.build_store_products(self.retained, self.assets)

    def test_production_and_repair_share_the_actual_source_icon(self):
        self.assertEqual(self.by_code['POD']['texture'], self.by_code['FIX']['texture'])
        self.assertEqual(self.by_code['POD']['texture'], 'source_client/shapes/366.png')
        self.assertEqual(len(self.rules['storeProductArt']['inputs']), 41)  # 43 products, 41 original images; BST/POD/FIX share original art.
        raw = self.original_swf
        decoded = b'FWS' + raw[3:8] + zlib.decompress(raw[8:]) if raw[:3] == b'CWS' else raw
        for code in ('POD', 'FIX'):
            with self.subTest(code=code):
                label = code.encode() + b'\0'
                self.assertIn(label, decoded)
                with self.assertRaisesRegex(ValueError, 'icon label missing: ' + code):
                    products.original_store_icons(decoded.replace(label, b'XYZ\0'))

    def test_inferno_rules_use_original_names_prices_and_separate_wallet(self):
        for resource, name in enumerate(('Bone', 'Coal', 'Sulfur', 'Magma'), 1):
            for size in range(1, 4):
                row = self.by_code[f'BR{resource}{size}I']
                self.assertEqual(row['resourceName'], name)
                self.assertEqual(row['resourceDomain'], 'inferno')
                self.assertTrue(row['requiresInfernoUnlock'])
                self.assertNotIn('price', row)
                self.assertNotIn('#v', str(row))
        for code, price, multiplier in (('HODI', 30, 4), ('HOD2I', 50, 6), ('HOD3I', 100, 10)):
            row = self.by_code[code]
            self.assertEqual((row['price'], row['multiplier'], row['durationSeconds']), (price, multiplier, 3600))
            self.assertEqual(row['yardDomain'], 'inferno')
            self.assertIn('Incubator', row['name'])
        self.assertEqual(self.by_code['ENLI']['prices'], [50, 100, 150, 200, 250])
        self.assertEqual(self.by_code['BIP']['prices'], [50, 100, 150, 200, 250, 300, 350, 400, 450, 500])
        self.assertIn('Inferno', self.by_code['BIP']['infernoDescription'])
        tower = self.by_code['TODI']
        self.assertEqual((tower['price'], tower['durationSeconds'], tower['multiplier']), (600, 86400, 1.25))
        self.assertEqual(self.rules['infernoStoreRules']['grouping'][3], ['PRO1', 'PRO2', 'PRO3', 'TODI'])
        self.assertNotIn('EXHI', self.by_code)
        self.assertEqual(self.rules['infernoStoreRules']['packingScope'], 'current owned yard')

    def test_inferno_source_drift_is_rejected(self):
        original_text = products.source_text
        store_path = 'client/scripts/STORE.as'
        store = original_text(self.retained, store_path)
        for before, after in (
            ('BASE._iresources["r" + resourceIndex + "max"] * 0.1 <', 'BASE._iresources["r" + resourceIndex + "max"] * 0.1 <='),
            ('["PRO1", "PRO2", "PRO3", "TODI"]', '["PRO1", "PRO2", "PRO3", "EXHI", "TODI"]'),
        ):
            with self.subTest(expression=before):
                self.assertIn(before, store)
                changed = store.replace(before, after)
                with patch.object(products, 'source_text', side_effect=lambda root, path: changed if path == store_path else original_text(root, path)):
                    with self.assertRaises(ValueError):
                        products.build_store_products(self.retained, self.assets)

    def test_source_expression_drift_is_rejected(self):
        original_text = products.source_text
        store_path = 'client/scripts/STORE.as'
        original_store = original_text(self.retained, store_path)
        changes = (
            ('Math.sqrt(reourceMax / 2), 0.75', 'Math.sqrt(reourceMax / 2), 0.5'),
            ('* 0.1 < BASE._resources', '* 0.1 <= BASE._resources'),
            ('Math.ceil(_loc6_ * 0.3)', 'Math.ceil(Math.ceil(_loc6_) * 0.3)'),
            ('item.substr(0, 3) == "HOD" && !GLOBAL._bHatchery', 'item == "HOD" && !GLOBAL._bHatchery'),
        )
        for before, after in changes:
            with self.subTest(change=before):
                self.assertIn(before, original_store)
                changed = original_store.replace(before, after)
                with patch.object(products, 'source_text', side_effect=lambda root, path: changed if path == store_path else original_text(root, path)):
                    with self.assertRaisesRegex(ValueError, 'Source store rule changed'):
                        products.build_store_products(self.retained, self.assets)

    def test_missing_icon_label_is_rejected(self):
        raw = self.original_swf
        decoded = b'FWS' + raw[3:8] + zlib.decompress(raw[8:]) if raw[:3] == b'CWS' else raw
        self.assertIn(b'BR11\0', decoded)
        with self.assertRaisesRegex(ValueError, 'icon label missing: BR11'):
            products.original_store_icons(decoded.replace(b'BR11\0', b'ZZ11\0'))

    def test_truncated_swf_and_invalid_price_literals_are_rejected(self):
        for raw in (b'FWS', self.original_swf[:20]):
            with self.assertRaises((ValueError, zlib.error)):
                products.original_store_icons(raw)
        literal = '  HOD: {t: "Hatchery", d: "Description", du: 3600, c: [30,50], i: 0, a: 0}'
        with self.assertRaisesRegex(ValueError, 'single original store price'):
            products.item_literal(literal, 'HOD')
        with self.assertRaisesRegex(ValueError, 'store item missing'):
            products.item_literal('', 'HOD')


if __name__ == '__main__':
    unittest.main()
