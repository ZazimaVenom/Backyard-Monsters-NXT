"""Original Yard Planner source geometry, timeline and unmodified artwork."""
from pathlib import Path
import hashlib
import json
import os
import tempfile
import unittest

from PIL import Image
from prepare_planner import prepare_planner, read_planner_rules, read_planner_swf, SOURCE_FILES, SWF_FILE


ROOT = Path(__file__).resolve().parents[1]
PLUGIN = ROOT / 'Plugins/BackyardMMO'
DATA = PLUGIN / 'Content/Data'
ASSETS = PLUGIN / 'SourceAssets'
SOURCE = Path(os.environ.get('BYM_ORIGINAL_SOURCE', str(ROOT.parents[1] / 'work/original/backyard-monsters-refitted')))


class PlannerSourceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.art = json.loads((DATA / 'planner-art.json').read_text())
        cls.rules = json.loads((DATA / 'planner-rules.json').read_text())
        cls.catalog = json.loads((DATA / 'catalog.json').read_text())

    def test_original_geometry_and_zoom_steps(self):
        self.assertEqual(self.rules['buildingType'], 10)
        self.assertEqual(self.rules['variant'], 'original-old-planner')
        self.assertEqual(self.rules['ui']['sourceWindow'], {'x': 35, 'y': 65, 'width': 565, 'height': 425})
        self.assertEqual(self.rules['ui']['zoomSteps'], [.3, .75, 1.2])
        self.assertEqual(self.rules['sourceMoveSnapPixels'], 5)
        self.assertEqual(self.rules['sourcePanSnapPixels'], 10)
        self.assertEqual(self.rules['sourcePixelsPerGridCell'], 20)
        self.assertEqual(self.rules['ui']['title'], 'YARD PLANNER')
        self.assertEqual(self.rules['ui']['showRanges'], 'Show Tower Ranges')
        self.assertEqual(len(self.rules['ui']['tutorial']), 5)

    def test_all_catalog_types_map_to_actual_timeline(self):
        glyphs = self.art['ui']['glyphs']
        self.assertEqual(len(glyphs), len(self.catalog['buildings']) + 4)
        keys = {(g['type'], g['level']) for g in glyphs}
        self.assertEqual(len(keys), len(glyphs))
        self.assertEqual({g['type'] for g in glyphs}, {b['id'] for b in self.catalog['buildings']})
        frames = self.art['sourceTrace']['sprites']['2626']['frames']
        self.assertEqual(len(frames), 205)
        for glyph in glyphs:
            expected = 200 + glyph['level'] if glyph['type'] == 17 else glyph['type']
            self.assertEqual(glyph['frame'], expected)
            placement = frames[expected - 1].get('1')
            self.assertEqual(glyph['sourceFrameEmpty'], placement is None)
            if placement:
                self.assertEqual(glyph['shape'], placement['id'])
                self.assertEqual(glyph['texture'], f"source_client/shapes/{placement['id']}.png")
            else:
                self.assertNotIn('texture', glyph)
        self.assertEqual(next(g['shape'] for g in glyphs if g['type'] == 10), 2608)

    def test_wall_glyphs_follow_level_frames(self):
        walls = [g for g in self.art['ui']['glyphs'] if g['type'] == 17]
        self.assertEqual([g['level'] for g in walls], [1, 2, 3, 4, 5])
        self.assertEqual([g['frame'] for g in walls], [201, 202, 203, 204, 205])
        self.assertEqual([g['shape'] for g in walls], [2621, 2622, 2623, 2624, 2625])
        self.assertEqual([g['bounds'] for g in walls], [[0, 50, 0, 50]] * 5)

    def test_exact_range_and_overlay_shapes(self):
        for name, shape in [('blocked', 2596), ('hover', 2598), ('lock', 2627), ('range', 2851), ('frame', 1), ('mapBorder', 2010)]:
            self.assertEqual(self.art['ui'][name]['shape'], shape)
            self.assertEqual(self.art['ui'][name]['texture'], f'source_client/shapes/{shape}.png')
        self.assertEqual(self.art['ui']['range']['bounds'], [-50, 50, -50, 50])
        self.assertEqual(self.art['ui']['nextExpansionAlpha'], .5)
        # Shape8 was deduplicated by earlier releases; its existing alias is exact.
        self.assertEqual(self.art['ui']['button']['shape'], 8)
        self.assertEqual(self.art['ui']['button']['texture'], 'source_client/shapes/3032.png')

    def test_every_texture_is_present_unchanged_and_imported(self):
        manifest = json.loads((DATA / 'asset-manifest.json').read_text())
        entries = manifest['assets'] if isinstance(manifest, dict) else manifest
        imported = {entry.get('source', entry.get('path')) for entry in entries}
        self.assertEqual(len(self.art['inputs']), 37)
        for relative, expected in self.art['inputs'].items():
            path = ASSETS / relative
            self.assertEqual(hashlib.sha256(path.read_bytes()).hexdigest(), expected['sha256'])
            with Image.open(path) as image:
                self.assertEqual(image.size, (expected['width'], expected['height']))
            self.assertIn(relative, imported)
            if SOURCE.is_dir(): self.assertEqual(path.read_bytes(), (SOURCE / expected['source']).read_bytes())
        self.assertFalse(self.art['engineRenderingVerified'])

    def test_source_references_are_retained_with_hashes(self):
        for relative in SOURCE_FILES:
            expected = self.art['sourceFiles'][relative]
            raw = (DATA / expected['file']).read_bytes()
            self.assertEqual(len(raw), expected['bytes'])
            self.assertEqual(hashlib.sha256(raw).hexdigest(), expected['sha256'])
            if SOURCE.is_dir(): self.assertEqual(raw, (SOURCE / relative).read_bytes())
        self.assertIn('retained', self.art['sourceFiles'][SWF_FILE])

    def test_source_layout_places_four_original_controls(self):
        placements = self.art['ui']['sourcePlacements']
        named = {value.get('name'): value for value in placements.values()}
        self.assertEqual(named['bZoom1']['matrix'][4:], [610, 65])
        self.assertEqual(named['bZoom2']['matrix'][4:], [610, 100])
        self.assertEqual(named['bRanges']['matrix'][4:], [610, 150])
        self.assertEqual(named['bExpand']['matrix'][4:], [610, 185])
        self.assertEqual(named['title_txt']['id'], 1997)
        self.assertEqual(named['tName']['id'], 2011)
        self.assertEqual(self.art['ui']['sourceFonts'], self.art['sourceTrace']['text'])

    @unittest.skipUnless((SOURCE / SWF_FILE).is_file(), 'Original source tree needed for independent reconstruction')
    def test_actual_swf_and_actions_reconstruct_evidence(self):
        self.assertEqual(read_planner_swf(SOURCE / SWF_FILE), self.art['sourceTrace'])
        self.assertEqual(read_planner_rules(SOURCE), self.rules)
        self.assertEqual(hashlib.sha256((SOURCE / SWF_FILE).read_bytes()).hexdigest(), self.art['sourceFiles'][SWF_FILE]['sha256'])

    @unittest.skipUnless((SOURCE / SWF_FILE).is_file(), 'Original source tree needed for complete preparation')
    def test_preparation_is_deterministic_without_asset_writes(self):
        before = {p.relative_to(ASSETS).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest() for p in ASSETS.rglob('*') if p.is_file()}
        with tempfile.TemporaryDirectory(prefix='bym-planner-') as directory:
            rules, art = prepare_planner(SOURCE, ASSETS, Path(directory), self.catalog['buildings'])
            self.assertEqual(rules, self.rules)
            self.assertEqual(art, self.art)
        after = {p.relative_to(ASSETS).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest() for p in ASSETS.rglob('*') if p.is_file()}
        self.assertEqual(before, after)


if __name__ == '__main__':
    unittest.main()
