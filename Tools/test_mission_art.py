"""Original mission artwork, source geometry and explicit missing-file fallbacks."""
from pathlib import Path
import hashlib
import json
import os
import unittest

from PIL import Image
from prepare_mission_art import read_source_ui, prepare_mission_art, SHAPES


ROOT = Path(__file__).resolve().parents[1]
PLUGIN = ROOT / 'Plugins/BackyardMMO'
DATA = PLUGIN / 'Content/Data'
ASSETS = PLUGIN / 'SourceAssets'
SOURCE = Path(os.environ.get('BYM_ORIGINAL_SOURCE', str(ROOT.parents[1] / 'work/original/backyard-monsters-refitted')))


class MissionArtTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.art = json.loads((DATA / 'mission-art.json').read_text())
        cls.rules = json.loads((DATA / 'missions-rules.json').read_text())['missions']

    def test_all_58_missions_resolve_and_missing_images_are_explicit(self):
        self.assertEqual(len(self.art['missions']), 58)
        by_id = {row['id']: row for row in self.art['missions']}
        self.assertEqual(len(by_id), 58)
        for mission in self.rules:
            row = by_id[mission['id']]
            for field, request_key, directory in [('icon', 'questicon', 'missionicon'), ('image', 'questimage', 'popups')]:
                requested = directory + '/' + mission[request_key]
                self.assertEqual(row['requested' + ('Icon' if field == 'icon' else 'Image')], requested)
                self.assertEqual(row[field + 'Fallback'], not (ASSETS / requested).is_file())
                self.assertTrue((ASSETS / row[field + 'Texture']).is_file())
                if not row[field + 'Fallback']:
                    self.assertEqual(row[field + 'Texture'], requested)
        # Representative missing named image has an explicit existing source
        # alternative; existing source icons must never be needlessly replaced.
        self.assertEqual(by_id['T2']['imageTexture'], 'popups/building-cannon.png')
        self.assertTrue(by_id['T2']['imageFallback'])
        self.assertFalse(by_id['BL1']['iconFallback'])
        self.assertEqual(by_id['UC2']['iconTexture'], 'monsters/C2-portrait.jpg')
        self.assertEqual(by_id['C51']['requestedIcon'], 'missionicon/icon_catapult.png')
        self.assertEqual(by_id['C51']['iconTexture'], 'buildingthumbs/51.1.png')
        self.assertTrue(by_id['C51']['iconFallback'])
        self.assertEqual(by_id['C51']['imageTexture'], 'popups/building-catapult.png')
        self.assertFalse(by_id['C51']['imageFallback'])

    def test_tribe_portraits_are_explicit_fallbacks_and_popup_art_is_exact(self):
        rows = {row['id']: row for row in self.art['missions']}
        for index, tribe in enumerate(('legionnaire','kozu','abunakki','dreadnaut'), 1):
            row = rows[f'WM{index}']
            self.assertTrue(row['iconFallback'])
            self.assertFalse(row['imageFallback'])
            self.assertEqual(row['iconTexture'], f'monsters/tribe_{tribe}_50.jpg')
            self.assertEqual(row['imageTexture'], f'popups/tribe_{tribe}.v2.png')

    def test_chosen_original_bytes_dimensions_and_import_manifest(self):
        manifest = json.loads((DATA / 'asset-manifest.json').read_text())
        entries = manifest['assets'] if isinstance(manifest, dict) else manifest
        # The established manifest records paths in "source".
        imported = {entry.get('source', entry.get('path')) for entry in entries}
        for relative, expected in self.art['inputs'].items():
            path = ASSETS / relative
            self.assertEqual(hashlib.sha256(path.read_bytes()).hexdigest(), expected['sha256'])
            with Image.open(path) as image:
                self.assertEqual(image.size, (expected['width'], expected['height']))
            self.assertIn(relative, imported)
            if SOURCE.is_dir():
                self.assertEqual(path.read_bytes(), (SOURCE / expected['source']).read_bytes())
        self.assertFalse(self.art['engineRenderingVerified'])

    def test_source_frame_and_row_state_relationships(self):
        trace = self.art['sourceTrace']
        menu = trace['sprites']['1948']['frames'][0]
        self.assertEqual(menu['2']['id'], 1943)
        self.assertEqual(menu['23']['id'], 1947)
        frame = trace['sprites']['1943']['frames'][0]
        self.assertEqual(frame['11']['id'], 1929)
        self.assertEqual(frame['1']['matrix'][4:], [16, 30])
        row = trace['sprites']['2577']['frames']
        self.assertNotIn('10', row[0])
        self.assertEqual(row[1]['9']['id'], 2574)
        self.assertEqual(row[1]['10']['id'], 135)
        self.assertEqual(row[1]['10']['matrix'][4:], [4.9, 4])
        background = trace['sprites']['2571']
        self.assertEqual(background['frames'][0]['1']['id'], 1911)
        self.assertEqual(background['frames'][1]['1']['id'], 2567)
        self.assertEqual(background['frames'][3]['1']['id'], 2569)
        self.assertEqual(background['labels']['4'], 'shiny1')
        self.assertEqual(self.art['layout']['rowHeight'], 32)
        self.assertEqual(self.art['layout']['defaultSlots'], 4)
        self.assertEqual(self.art['layout']['slotsWithoutPriority'], 5)

    def test_source_fonts_and_resource_reward_boxes(self):
        text = self.art['sourceTrace']['text']
        self.assertEqual((text['1942']['fontId'], text['1942']['fontPixels'], text['1942']['colorRGBA']), (31, 16, [255, 255, 255, 255]))
        self.assertEqual((text['2572']['fontId'], text['2572']['fontPixels']), (36, 11))
        self.assertEqual((text['2573']['fontId'], text['2573']['fontPixels']), (4, 11))
        resources = self.art['sourceTrace']['sprites']['2039']['frames']
        ids = [resources[n]['2' if n < 4 else '1']['id'] for n in range(5)]
        self.assertEqual(ids, [2026, 2029, 2030, 2031, 2032])
        for name, ident in SHAPES.items():
            self.assertEqual(self.art['ui'][name]['texture'], f'source_client/shapes/{ident}.png')

    @unittest.skipUnless((SOURCE / 'client/scripts/_assets/assets.swf').is_file(), 'Original source tree needed for independent SWF reconstruction')
    def test_ui_evidence_reconstructs_from_original_binary(self):
        swf = SOURCE / 'client/scripts/_assets/assets.swf'
        self.assertEqual(read_source_ui(swf), self.art['sourceTrace'])
        for relative, expected in self.art['sourceFiles'].items():
            path = SOURCE / relative
            self.assertEqual(hashlib.sha256(path.read_bytes()).hexdigest(), expected['sha256'])
            self.assertEqual(path.stat().st_size, expected['bytes'])

    @unittest.skipUnless((SOURCE / 'client/scripts/_assets/assets.swf').is_file(), 'Original source tree needed for complete preparation')
    def test_preparation_is_deterministic_and_does_not_generate_new_images(self):
        import tempfile
        before = {p.relative_to(ASSETS).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
                  for p in ASSETS.rglob('*') if p.is_file()}
        with tempfile.TemporaryDirectory(prefix='bym-mission-art-') as directory:
            actual = prepare_mission_art(SOURCE, ASSETS, Path(directory), self.rules)
            self.assertEqual(actual, self.art)
        after = {p.relative_to(ASSETS).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
                 for p in ASSETS.rglob('*') if p.is_file()}
        self.assertEqual(before, after)


if __name__ == '__main__':
    unittest.main()
