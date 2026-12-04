"""Original Lab raster, independent strip and preparation regressions.

No Unreal rendering is executed. C++ selectors have separate native tests.
"""
from __future__ import annotations
import hashlib
import json
from pathlib import Path
import shutil
import tempfile
import unittest
from PIL import Image, ImageOps
from prepare_lab_presentation import prepare


class LabPresentationSourceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.root = Path(__file__).resolve().parents[1]
        cls.plugin = cls.root / 'Plugins/BackyardMMO'
        cls.assets = cls.plugin / 'SourceAssets'
        cls.data = cls.plugin / 'Content/Data'
        cls.catalog = json.loads((cls.data / 'catalog.json').read_text())
        cls.building = next(b for b in cls.catalog['buildings'] if b['id'] == 116)
        cls.layered = cls.building['levels'][0]['layeredAnimation']
        cls.report = json.loads((cls.data / 'lab-presentation-provenance.json').read_text())

    def test_independent_strip_cycles_and_source_offsets(self):
        layers = self.layered['layers']
        self.assertEqual([layer['frames'] for layer in layers], [32, 5, 5])
        self.assertEqual([(l['frameWidth'], l['frameHeight']) for l in layers], [(54, 48), (33, 31), (33, 31)])
        self.assertEqual([(l['pivotX'], l['pivotY']) for l in layers], [(28, 30), (66, -26), (-32, -26)])
        self.assertEqual([l['sourceRandomStartFrames'] for l in layers], [30, 3, 3])
        for layer in layers:
            self.assertEqual(layer['sourceFrameCycle'], list(range(layer['frames'])))
            self.assertEqual([layer['sourceDisplayHz'], layer['fastTickDivisor'], layer['slowTickDivisor']], [40, 3, 10])
            self.assertEqual(layer['pausedFrameBehavior'], 'hold')
            self.assertEqual(layer['sourceDisplayPhaseCount'], 1)
            self.assertEqual(layer['rows'], 1)
        self.assertTrue(all(level['layeredAnimation'] == self.layered for level in self.building['levels']))

    def test_base_is_original_static_layers_without_baked_animation(self):
        parts = []
        specs = self.building['levels'][0]['imageLayers']
        for name in ['shadow', 'top']:
            relative = self.building['imageBaseURL'] + specs[name][0]
            with Image.open(self.assets / relative) as source:
                image = source.convert('RGBA')
            if name == 'shadow':
                alpha = ImageOps.invert(image.convert('L'))
                image = Image.new('RGBA', image.size, (0, 0, 0, 0))
                image.putalpha(alpha)
            parts.append((image, *specs[name][1]))
        left, top = min(x for _, x, _ in parts), min(y for _, _, y in parts)
        right = max(x + image.width for image, x, _ in parts)
        bottom = max(y + image.height for image, _, y in parts)
        expected = Image.new('RGBA', (right-left, bottom-top), (0, 0, 0, 0))
        for image, x, y in parts:
            expected.alpha_composite(image, (x-left, y-top))
        base = self.layered['base']
        with Image.open(self.assets / base['texture']) as prepared:
            self.assertEqual(prepared.size, expected.size)
            self.assertEqual(prepared.convert('RGBA').tobytes(), expected.tobytes())
        self.assertEqual((base['pivotX'], base['pivotY']), (-left, -top))

    def test_every_source_layer_hash_and_cell_is_in_bounds(self):
        for source in self.report['sourceLayers']:
            self.assertEqual(hashlib.sha256((self.assets / source['texture']).read_bytes()).hexdigest(), source['sha256'])
        for layer in self.layered['layers']:
            with Image.open(self.assets / layer['texture']) as strip:
                width, height = layer['frameWidth'], layer['frameHeight']
                self.assertEqual(strip.size, (width * layer['frames'], height))
                cells = [strip.crop((i*width, 0, (i+1)*width, height)).tobytes() for i in range(layer['frames'])]
                self.assertGreater(len(set(cells)), 1)
                self.assertEqual(len(cells), layer['frames'])

    def test_venom_original_pixels_and_transparent_descriptor_padding(self):
        descriptor = self.catalog['effects']['labVenom']
        with Image.open(self.assets / descriptor['sourceTexture']) as image:
            source = image.convert('RGBA')
        with Image.open(self.assets / descriptor['texture']) as image:
            prepared = image.convert('RGBA')
        self.assertEqual(prepared.size, (16, 26))
        self.assertEqual(prepared.crop((0, 0, 14, 22)).tobytes(), source.tobytes())
        self.assertFalse(prepared.crop((14, 0, 16, 26)).getchannel('A').getbbox())
        self.assertFalse(prepared.crop((0, 22, 16, 26)).getchannel('A').getbbox())
        self.assertEqual(descriptor['frames'], 1)

    def test_rocket_uses_active_fireball_bitmap_origin_and_original_strip(self):
        rocket = self.catalog['effects']['labRocket']
        self.assertEqual(rocket['texture'], 'monsters/daverocket.png')
        self.assertEqual([rocket[k] for k in ['frameWidth', 'frameHeight', 'pivotX', 'pivotY', 'frames']], [16, 16, 8, 8, 32])
        self.assertEqual(rocket['mode'], 'directional')
        code = (self.data / 'Original/MonsterManagement/FIREBALL.as').read_text()
        self.assertIn('_loc3_.x = -(_loc2_.width * 0.5)', code)
        self.assertIn('_loc3_.y = -(_loc2_.height * 0.5)', code)

    def test_manifest_imports_only_two_new_derived_images_with_exact_hashes(self):
        manifest = {e['source']: e for e in json.loads((self.data / 'asset-manifest.json').read_text())['assets']}
        self.assertEqual(self.report['derived'], ['derived/buildings/lab/116_base.png', 'derived/effects/lab/venom.png'])
        for relative in self.report['derived']:
            entry = manifest[relative]
            self.assertTrue(entry['importable'])
            self.assertEqual(entry['sha256'], hashlib.sha256((self.assets / relative).read_bytes()).hexdigest())
            self.assertEqual(entry['bytes'], (self.assets / relative).stat().st_size)

    def test_preparer_is_repeatable_and_preserves_all_other_catalog_fields(self):
        with tempfile.TemporaryDirectory(prefix='bym-lab-art-') as temporary:
            root = Path(temporary)
            plugin = root / 'Plugins/BackyardMMO'
            data, assets = plugin / 'Content/Data', plugin / 'SourceAssets'
            data.mkdir(parents=True)
            for name in ['catalog.json', 'asset-manifest.json']:
                shutil.copy2(self.data / name, data / name)
            originals = {entry['texture'] for entry in self.report['sourceLayers']} | {'effects/venom_icon.v2.png'}
            for relative in originals:
                (assets / relative).parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(self.assets / relative, assets / relative)
            original_hashes = {p: hashlib.sha256((assets/p).read_bytes()).hexdigest() for p in originals}
            prepare(root)
            first = {p.relative_to(root).as_posix(): p.read_bytes() for p in root.rglob('*') if p.is_file()}
            prepare(root)
            self.assertEqual(first, {p.relative_to(root).as_posix(): p.read_bytes() for p in root.rglob('*') if p.is_file()})
            self.assertEqual(original_hashes, {p: hashlib.sha256((assets/p).read_bytes()).hexdigest() for p in originals})
            self.assertEqual(json.loads((data / 'catalog.json').read_text()), self.catalog)


if __name__ == '__main__':
    unittest.main()
