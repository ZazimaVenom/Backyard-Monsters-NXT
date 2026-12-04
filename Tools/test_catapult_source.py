"""Verify Catapult extraction, original media and corrected atlas bounds offline."""
from __future__ import annotations

import hashlib
import json
import os
from pathlib import Path
import re
import tempfile
import unittest

from PIL import Image
from prepare_catapult import (BOMBS_FILE, ENGLISH_FILE, LABELS, ORDER, SHARED_SOURCES, SOURCE_FILES,
                              SWF_FILE, SYMBOLS, UI_SHAPES, prepare_catapult,
                              read_catapult_rules, read_catapult_swf)


ROOT = Path(__file__).resolve().parents[1]
PLUGIN = ROOT / 'Plugins/BackyardMMO'
DATA = PLUGIN / 'Content/Data'
ASSETS = PLUGIN / 'SourceAssets'
SOURCE = Path(os.environ.get('BYM_ORIGINAL_SOURCE', str(ROOT.parents[1] / 'work/original/backyard-monsters-refitted')))


class CatapultSourceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rules = json.loads((DATA / 'catapult-rules.json').read_text())
        cls.art = json.loads((DATA / 'catapult-art.json').read_text())
        cls.bombs = {row['id']: row for row in cls.rules['bombs']}
        cls.retained = DATA / 'Original/Catapult'
        cls.source_text = (cls.retained / BOMBS_FILE).read_text(encoding='utf-8-sig')
        cls.english = json.loads((DATA / 'Original/Missions' / ENGLISH_FILE).read_text(encoding='utf-8-sig'))
        cls.english = cls.english.get('core', cls.english)

    def test_exact_eleven_original_records_with_independent_json_reader(self):
        # JSON decoding is separate from the preparation literal parser.
        raw = re.sub(r'KEYS\.Get\("(bomb_[a-z0-9_]+)"\)', r'"\1"', self.source_text)
        records, _ = json.JSONDecoder().raw_decode(raw.split('_bombs =', 1)[1].lstrip())
        self.assertEqual(tuple(records), ORDER)
        self.assertEqual(tuple(self.bombs), ORDER)
        for identity, original in records.items():
            row = self.bombs[identity]
            for key, value in original.items():
                with self.subTest(ammo=identity, field=key):
                    expected = self.english[value] if key in ('name', 'description') and value else value
                    self.assertEqual(row[key], expected)
        self.assertEqual([self.bombs[key]['cost'] for key in ORDER],
                         [10000, 100000, 5000000, 10000, 100000, 2000000, 10000000,
                          10000, 100000, 5000000, 10000000])
        self.assertEqual([self.bombs[key]['catapultLevel'] for key in ORDER], [1]*3 + [2]*4 + [3]*4)
        self.assertEqual([self.bombs[key]['damage'] for key in ORDER[:7]], [2200,7000,50000,2400,9000,30000,75000])
        self.assertEqual([self.bombs[key]['radius'] for key in ORDER], [200,200,200,200,300,350,400,150,150,300,500])
        self.assertEqual([self.bombs[key]['particles'] for key in ORDER], [200]*7+[25,37,43,50])
        self.assertEqual([self.bombs[key]['speed'] for key in ORDER[7:]], [1.2,1.4,1.8,2])
        self.assertEqual([self.bombs[key]['speedlength'] for key in ORDER[7:]], [10,15,30,40])
        self.assertEqual([self.bombs[key]['damageMult'] for key in ORDER[7:]], [.2,.4,.7,.9])

    def test_rebuild_rules_using_only_shared_shipped_references(self):
        self.assertEqual(read_catapult_rules(self.retained, DATA / 'Original/Missions', DATA / 'Original/MapRoom3'), self.rules)

    def test_original_localizations_and_documented_active_behavior(self):
        for name, key in LABELS.items(): self.assertEqual(self.rules['ui'][name], self.english[key])
        self.assertEqual(self.rules['ui']['title'], 'Catapult')
        self.assertEqual(self.rules['combatRules']['maxUsesPerResourceFamilyPerInvasion'], 1)
        self.assertEqual(self.rules['combatRules']['armDelaySeconds'], 1)
        self.assertEqual(self.rules['combatRules']['puttyIncomingDamageReduction'], 'damageMult')
        self.assertEqual(self.rules['combatRules']['immuneBuildingTypes'], [114, 139])
        self.assertTrue(self.rules['combatRules']['untargetableBuildingsRejectDamage'])
        self.assertIn('1-damageMult', self.rules['combatRules']['sourceUIArmorCorrection'])
        armor = (self.retained / 'client/scripts/com/monsters/monsters/components/modifiers/ArmorPropertyModifier.as').read_text()
        self.assertIn('return 1 - (1 - param1) * (1 - multiple)', armor)
        particle = (self.retained / 'client/scripts/com/monsters/effects/ResourceBombParticle.as').read_text()
        self.assertIn('81 * this.variation, 81, 52', particle)
        self.assertIn('this.animframe == 14', particle)

    def test_retained_sources_and_shared_swf_are_byte_identical(self):
        self.assertEqual(set(self.art['sourceFiles']), set(SOURCE_FILES) | set(SHARED_SOURCES))
        for relative, reference in self.art['sourceFiles'].items():
            raw = (DATA / reference['file']).read_bytes()
            self.assertEqual(hashlib.sha256(raw).hexdigest(), reference['sha256'])
            self.assertEqual(len(raw), reference['bytes'])
            if SOURCE.is_dir(): self.assertEqual(raw, (SOURCE / relative).read_bytes())
        self.assertFalse((self.retained / SWF_FILE).exists())
        self.assertEqual(self.art['sourceFiles'][SWF_FILE]['file'], 'Original/Store/' + SWF_FILE)

    def test_original_popup_geometry_and_right_to_left_ammunition(self):
        ui, trace = self.art['ui'], self.art['sourceTrace']
        self.assertEqual(trace['symbols'], SYMBOLS)
        self.assertEqual(ui['sourcePortraitSize'], [60, 60])
        self.assertEqual(ui['sourceDisabledOpacity'], .5)
        self.assertEqual(ui['sourceBombPositions']['tw0'], [359.6, 42.65])
        self.assertEqual(ui['sourceBombPositions']['tw2'], [210.8, 42.65])
        self.assertEqual(ui['sourceBombPositions']['pb3'], [134.6, 140.15])
        self.assertEqual(ui['sourceBombPositions']['pu3'], [134.6, 236.15])
        self.assertEqual(set(ui['sourceBombPositions']), set(ORDER))
        for name, identity in UI_SHAPES.items():
            self.assertEqual(ui[name]['texture'], f'source_client/shapes/{identity}.png')
            self.assertEqual(ui[name]['bounds'], trace['shapes'][str(identity)]['bounds'])
        self.assertEqual(trace['sprites']['1743']['frames'][0]['2']['matrix'][4:], [0,35])
        text = trace['text']['1741']
        self.assertEqual((text['fontId'], text['fontPixels'], text['align']), (36,9,2))
        self.assertEqual(text['colorRGBA'], [39,49,55,255])

    def test_every_chosen_original_image_and_audio_is_retained_and_importable(self):
        manifest = json.loads((DATA / 'asset-manifest.json').read_text())
        entries = manifest.get('assets', manifest) if isinstance(manifest, dict) else manifest
        imported = {row['source']: row for row in entries}
        for relative, reference in self.art['inputs'].items():
            raw = (ASSETS / relative).read_bytes()
            self.assertEqual(hashlib.sha256(raw).hexdigest(), reference['sha256'])
            with Image.open(ASSETS / relative) as image:
                self.assertEqual(image.size, (reference['width'], reference['height']))
            self.assertTrue(imported[relative]['importable'])
            if SOURCE.is_dir(): self.assertEqual(raw, (SOURCE / reference['source']).read_bytes())
        catalog = json.loads((DATA / 'catalog.json').read_text())
        for sound in self.art['sounds'].values():
            for path_field, hash_field in [('original','sha256Original'),('playback','sha256Playback')]:
                self.assertEqual(hashlib.sha256((ASSETS / sound[path_field]).read_bytes()).hexdigest(), sound[hash_field])
            self.assertEqual(catalog['combatSounds'][sound['sourceId']], sound['playback'])
            self.assertTrue(imported[sound['playback']]['importable'])
        self.assertFalse(self.art['originalPixelsModified'])
        self.assertFalse(self.art['engineRenderingVerified'])

    def test_corrected_putty_and_all_effect_rectangles_remain_inside_original_sheets(self):
        for name, effect in self.art['effects'].items():
            self.assertEqual(effect['frameWidth'] * effect['columns'], effect['pixelWidth'])
            self.assertEqual(effect['frameHeight'] * effect['rows'], effect['pixelHeight'])
            for row in range(effect['rows']):
                for frame in range(effect['columns']):
                    self.assertLessEqual(frame * effect['frameWidth'] + effect['frameWidth'], effect['pixelWidth'])
                    self.assertLessEqual(row * effect['rowStride'] + effect['frameHeight'], effect['pixelHeight'])
        putty = self.art['effects']['putty']
        self.assertEqual((putty['columns'], putty['rows'], putty['animationFrames']), (15,4,14))
        self.assertEqual((putty['sourceRowStride'], putty['correctedRowStride'], putty['rowStride']), (81,52,52))
        self.assertGreater(3 * putty['sourceRowStride'] + putty['frameHeight'], putty['pixelHeight'])
        with Image.open(ASSETS / putty['texture']) as image:
            alpha = image.convert('RGBA').getchannel('A')
            for row in range(4):
                for frame in range(14):
                    self.assertIsNotNone(alpha.crop((frame*81,row*52,(frame+1)*81,(row+1)*52)).getbbox())
        self.assertEqual((self.art['effects']['twigs']['columns'], self.art['effects']['twigs']['variants']), (10,5))

    def test_swf_evidence_rebuilds_from_shipped_original_binary(self):
        path = DATA / self.art['sourceFiles'][SWF_FILE]['file']
        self.assertEqual(read_catapult_swf(path), self.art['sourceTrace'])

    @unittest.skipUnless(SOURCE.is_dir(), 'Complete original source needed for deterministic preparation')
    def test_preparation_is_deterministic_and_never_changes_any_asset(self):
        before = {p.relative_to(ASSETS).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
                  for p in ASSETS.rglob('*') if p.is_file()}
        with tempfile.TemporaryDirectory(prefix='bym-catapult-') as directory:
            rules, art = prepare_catapult(SOURCE, ASSETS, Path(directory))
            self.assertEqual(rules, self.rules)
            self.assertEqual(art, self.art)
        after = {p.relative_to(ASSETS).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
                 for p in ASSETS.rglob('*') if p.is_file()}
        self.assertEqual(before, after)


if __name__ == '__main__': unittest.main()
