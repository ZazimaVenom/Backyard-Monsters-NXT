"""Original-source and raster checks for HCC, Juicer and active Zafreeti.

These tests verify retained source and independently composite every authored
Juicer cell; they do not execute Unreal rendering or the C++ simulation.
"""
from __future__ import annotations

import hashlib
import json
from pathlib import Path
import re
import unittest

from PIL import Image, ImageOps


class MonsterManagementSourceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.plugin = Path(__file__).resolve().parents[1] / 'Plugins/BackyardMMO'
        cls.assets = cls.plugin / 'SourceAssets'
        cls.data = cls.plugin / 'Content/Data'
        cls.original = cls.data / 'Original/MonsterManagement'
        cls.report = json.loads((cls.data / 'monster-management-provenance.json').read_text())
        cls.catalog = json.loads((cls.data / 'catalog.json').read_text())
        cls.buildings = {b['id']: b for b in cls.catalog['buildings']}
        cls.monsters = {m['id']: m for m in cls.catalog['monsters']}

    def source(self, relative):
        return (self.original / relative).read_text(encoding='utf-8-sig')

    def test_original_reference_hashes(self):
        self.assertEqual(len(self.report['sources']), 27)
        for entry in self.report['sources'].values():
            raw = (self.original / entry['file']).read_bytes()
            self.assertEqual(len(raw), entry['bytes'])
            self.assertEqual(hashlib.sha256(raw).hexdigest(), entry['sha256'])

    def test_original_management_prices_and_prerequisites(self):
        hcc = self.buildings[16]
        self.assertEqual(len(hcc['levels']), 1)
        level = hcc['levels'][0]
        self.assertEqual([level[k] for k in ('twigs', 'pebbles', 'putty', 'time', 'hp')],
                         [4000000, 4000000, 4000000, 90000, 64000])
        self.assertEqual(level['requirements'], [[14, 1, 3], [13, 3, 2]])
        self.assertEqual(hcc['quantityByTownHall'][:5], [0, 0, 0, 1, 1])
        levels = self.buildings[9]['levels']
        self.assertEqual([level['time'] for level in levels], [300, 7200, 21600])
        for index, level in enumerate(levels):
            self.assertEqual(level['requirements'], [[14, 1, index + 1], [15, 1, 1]])
            self.assertEqual([level[k] for k in ('twigs', 'pebbles', 'putty')],
                             [[1000] * 3, [10000] * 3, [100000] * 3][index])

    def test_hcc_queue_constants_from_original(self):
        source = self.source('HATCHERYCC.as')
        constants = dict(re.findall(r'(\w+):(?:u?int)\s*=\s*(\d+)', source))
        self.assertEqual(constants['DEFAULT_QUEUE_LIMIT'], '20')
        popup = self.source('HATCHERYCCPOPUP.as')
        self.assertIn('var _loc3_:int = 7;', popup)
        self.assertIn('length - 1', popup)
        self.assertIn('0.75', self.source('BUILDING16.as'))

    def test_juicer_runtime_requests_one_missing_cell(self):
        code = self.source('BUILDING9.as')
        self.assertIn('_animTick == 52', code)
        self.assertIn('new Rectangle(60 * _animTick, 0, 60, 39)', code)
        self.assertIn('this._frameNumber % 2 == 0', code)
        self.assertIn('_animTick = 2', code)
        with Image.open(self.assets / 'buildings/monsterjuiceloosener/anim.2.png') as image:
            self.assertEqual(image.size, (3060, 39))
        for level in self.buildings[9]['levels']:
            animation = level['animation']
            self.assertEqual(animation['frames'], 51)
            self.assertEqual(animation['sourcePlaybackFrames'], 52)
            self.assertEqual(animation['sourceFrameCycle'], list(range(51)) + [50])
            self.assertEqual(animation['fps'], 20)
            self.assertFalse(animation['loop'])
            self.assertEqual(animation['idleFrame'], 0)
            self.assertNotIn('damaged', animation)

    def test_every_juicer_cell_is_original_composited_pixels(self):
        level = self.buildings[9]['levels'][0]
        animation = level['animation']
        base = self.assets / self.buildings[9]['imageBaseURL']
        frame_width, frame_height = animation['frameWidth'], animation['frameHeight']
        with Image.open(base / 'shadow.2.jpg') as source:
            shadow = Image.new('RGBA', source.size, (0, 0, 0, 0))
            shadow.putalpha(ImageOps.invert(source.convert('L')))
        with Image.open(base / 'top.2.png') as source:
            top = source.convert('RGBA')
        with Image.open(base / 'anim.2.png') as source:
            strip = source.convert('RGBA')
        with Image.open(self.assets / animation['texture']) as source:
            atlas = source.convert('RGBA')
        self.assertEqual((frame_width, frame_height, animation['pivotX'], animation['pivotY']),
                         (99, 84, 44, 17))
        for frame in range(51):
            expected = Image.new('RGBA', (99, 84))
            expected.alpha_composite(shadow, (0, 33))
            expected.alpha_composite(top, (0, 9))
            expected.alpha_composite(strip.crop((frame * 60, 0, (frame + 1) * 60, 39)), (14, 0))
            x, y = frame % 8 * 99, frame // 8 * 84
            self.assertEqual(atlas.crop((x, y, x + 99, y + 84)).tobytes(), expected.tobytes(), frame)
        with Image.open(self.assets / level['composite']['texture']) as source:
            self.assertEqual(source.convert('RGBA').tobytes(), atlas.crop((0, 0, 99, 84)).tobytes())
        # All three levels use the same original Juicer layers and atlas.
        self.assertEqual(len({level['animation']['texture'] for level in self.buildings[9]['levels']}), 1)

    def test_hcc_keeps_original_static_art(self):
        self.assertNotIn('animation', self.buildings[16]['levels'][0])
        self.assertEqual(self.buildings[16]['imageBaseURL'], 'buildings/hatcherycontrolcenter/')

    def test_zafreeti_uses_active_healer_source_and_original_art(self):
        healer = self.monsters['C15']
        self.assertFalse(healer['sourceBlocked'])
        self.assertTrue(healer['antiHeal'])
        self.assertTrue(self.monsters['C16']['sourceBlocked'])
        self.assertEqual([level['damage'] for level in healer['levels']], [-400, -550, -700, -850, -1000])
        self.assertEqual(healer['range'], 150)
        self.assertEqual(healer['sprite']['directions'], 32)
        self.assertEqual(healer['sprite']['rows'], 1)
        self.assertEqual(healer['presentation']['hover']['baseOffsetPixels'], -144)
        self.assertNotIn('/rebalance/', healer['projectileSource'])
        self.assertIn('/Zafreeti.as:', healer['projectileSource'])
        self.assertEqual(healer['projectileKey'], 'healball')
        self.assertEqual(self.catalog['effects']['healball']['sourceShape'], 1563)
        self.assertIn('Spawn2', self.source('com/monsters/monsters/creeps/Zafreeti.as'))

    def test_new_atlas_is_in_fixed_import_manifest(self):
        entries = {entry['source']: entry for entry in json.loads((self.data / 'asset-manifest.json').read_text())['assets']}
        texture = self.buildings[9]['levels'][0]['animation']['texture']
        entry = entries[texture]
        self.assertTrue(entry['importable'])
        self.assertEqual(entry['sha256'], hashlib.sha256((self.assets / texture).read_bytes()).hexdigest())
        self.assertTrue(entry['objectPath'].startswith('/BackyardMMO/Art/'))
        self.assertIn('juice', self.catalog['combatSounds'])

    def test_vorg_keeps_active_source_stats_and_event_gate_metadata(self):
        vorg = self.monsters['C16']
        # The source switch is false even when the account uses Map Room 3.
        # Per-owner event eligibility never rewrites the original blocked flag.
        self.assertIn('k_USE_REBALANCED_MONSTERS:Boolean = false', self.source('CREATURELOCKER.as'))
        self.assertTrue(vorg['sourceBlocked'])
        self.assertTrue(vorg['antiHeal'])
        self.assertEqual([level['damage'] for level in vorg['levels']], [-60, -70, -80, -90, -100, -110])
        self.assertEqual([level['speed'] for level in vorg['levels']], [1.5, 1.75, 2, 2.25, 2.5, 2.5])
        self.assertEqual(vorg['range'], 150)
        self.assertEqual(vorg['hp'], 750)
        self.assertEqual(vorg['housing'], 60)
        self.assertEqual(vorg['time'], 1200)
        self.assertEqual(vorg['unlockResource'], 384000)
        self.assertEqual(vorg['unlockTime'], 129600)
        self.assertEqual(vorg['sprite']['directions'], 32)
        self.assertEqual(vorg['sprite']['animations']['walk']['rows'], [0, 1, 2])
        self.assertEqual(vorg['sprite']['animations']['walk']['fps'], 24)
        self.assertEqual(vorg['sprite']['animations']['death']['rows'], [0])
        self.assertEqual(vorg['presentation']['hover']['baseOffsetPixels'], -144)
        self.assertIn('/Vorg.as:', vorg['projectileSource'])
        self.assertNotIn('/rebalance/', vorg['projectileSource'])
        self.assertEqual(vorg['projectileKey'], 'healball')
        self.assertIn('25, damage, 0, FIREBALLS.TYPE_FIREBALL', self.source('com/monsters/monsters/creeps/Vorg.as'))

    def test_giblets_use_original_clip_pixels_and_pivot(self):
        giblet = self.catalog['effects']['juicerGiblet']
        self.assertEqual(giblet['sourceShape'], 1707)
        self.assertEqual((giblet['pivotX'], giblet['pivotY']), (2.55, 2.8))
        with Image.open(self.assets / giblet['texture']) as image:
            self.assertEqual(image.size, (6, 6))
        self.assertIn('symbol1709', giblet['source'])
        self.assertIn('Sine.easeInOut', self.source('GIBLET.as'))


if __name__ == '__main__':
    unittest.main()
