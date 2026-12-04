"""Independent Inferno artwork and alternate-catalog integrity checks."""
from __future__ import annotations
import copy
import hashlib
import json
from pathlib import Path
import tempfile
import shutil
import unittest
from PIL import Image
from prepare_inferno_art import (LAVA_SOURCES, SOURCE_FILENAME_ALIASES,
    read_inferno_rows, prepare_inferno_art)

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / 'Plugins/BackyardMMO/Content/Data'
ASSETS = ROOT / 'Plugins/BackyardMMO/SourceAssets'
RETAINED = DATA / 'Original/InfernoArt'


class InfernoArtTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.art = json.loads((DATA / 'inferno-art.json').read_text())
        cls.catalog = json.loads((DATA / 'catalog.json').read_text())
        cls.original = {v['id']: v for v in read_inferno_rows(RETAINED)}
        cls.buildings = {v['id']: v for v in cls.catalog['infernoBuildings']}
        cls.manifest = {v['source']: v for v in json.loads((DATA / 'asset-manifest.json').read_text())['assets']}

    def test_all_original_ids_are_separate_from_overworld(self):
        self.assertEqual(set(self.buildings), set(range(1,136)))
        main = {v['id']: v for v in self.catalog['buildings']}
        self.assertNotEqual(self.buildings[1]['name'], main[1]['name'])
        self.assertNotEqual(self.buildings[14]['texture'], main[14]['texture'])
        for identity, building in self.buildings.items():
            self.assertEqual(building['resourceDomain'], 'inferno')
            self.assertEqual(len(building['levels']), len(self.original[identity].get('costs', [])))
            for i, level in enumerate(building['levels']):
                for key, alias, index in zip(('bones','coal','sulfur','magma'), ('twigs','pebbles','putty','goo'), range(1,5)):
                    self.assertEqual(level[key], self.original[identity]['costs'][i].get(f'r{index}',0))
                    self.assertEqual(level[alias], level[key])

    def test_underhall_and_cavern_use_the_original_footprints(self):
        self.assertEqual(self.buildings[14]['collisionFootprints'], [[0,0,160,160]])
        self.assertEqual(self.buildings[127]['collisionFootprints'], [[0,0,190,160]])
        for identity in (1,2,3,4): self.assertEqual(self.buildings[identity]['collisionFootprints'], [[0,0,70,70]])

    def test_inferno_harvester_layers_respect_source_cells_and_unused_tail_frames(self):
        for identity in (1,2,3,4):
            for level in self.buildings[identity]['levels']:
                layered = level['layeredAnimation']
                self.assertIn('base', layered)
                for layer in layered['layers']:
                    with Image.open(ASSETS / layer['texture']) as source:
                        self.assertEqual(source.size, (layer['frameWidth']*layer['columns'],layer['frameHeight']))
                    self.assertLessEqual(layer['frames'], layer['columns'])
                    self.assertEqual(layer['sourceFrameCycle'], list(range(layer['frames'])))
                    self.assertEqual(layer['fastTickDivisor'],10)
                    self.assertEqual(layer['slowTickDivisor'],10)
        bones = self.buildings[1]['levels'][2]['layeredAnimation']['layers'][0]
        self.assertEqual((bones['columns'],bones['frames']),(55,50))
        self.assertEqual(len(self.buildings[2]['levels'][0]['layeredAnimation']['layers']),3)

    def test_inferno_tower_layers_are_independent_original_atlases(self):
        for identity in (129,130,132):
            for level in self.buildings[identity]['levels']:
                variants=level['infernoTowerLayers']
                self.assertIn('normal',variants)
                for variant in variants.values():
                    self.assertIn('base',variant)
                    self.assertNotEqual(variant['base']['texture'],level['texture'])
                    for layer in variant['layers']:
                        with Image.open(ASSETS/layer['texture']) as source:
                            self.assertEqual(source.size,(layer['frameWidth']*layer['columns'],layer['frameHeight']))
                        self.assertLessEqual(layer['frames'],layer['columns'])
                        self.assertEqual(layer['mode'],'host_tower_frame')
        self.assertEqual(self.buildings[129]['levels'][0]['infernoTowerLayers']['normal']['layers'][0]['frames'],33)
        self.assertNotIn('damaged',self.buildings[132]['levels'][0]['infernoTowerLayers'])
        self.assertNotIn('infernoTowerLayers',self.buildings[128]['levels'][0])

    def test_lava_is_original_opaque_composite_with_safe_outer_border(self):
        terrain = self.art['terrain']
        self.assertEqual(terrain['sourceSamples'],list(LAVA_SOURCES))
        self.assertEqual(self.catalog['terrain']['infernoField'],terrain['texture'])
        with Image.open(ASSETS / terrain['texture']) as picture:
            self.assertEqual(picture.size,(1000,500));self.assertEqual(picture.getchannel('A').getextrema(),(255,255))
        self.assertEqual(terrain['seed'],0);self.assertTrue(terrain['stitch'])
        self.assertIn('not pixel-verified',terrain['pixelMatchStatus'])

    def test_real_inferno_hud_icons_and_aliases_are_preserved(self):
        self.assertEqual(self.art['sourceFilenameAliases'],SOURCE_FILENAME_ALIASES)
        for name, shape in zip(('bones','coal','sulfur','magma'),(682,685,688,691)):
            row = self.art['resources'][name]
            self.assertEqual(row['icon']['texture'],f'source_client/shapes/{shape}.png')
            with Image.open(ASSETS / row['texture']) as picture:self.assertEqual(picture.size,(148,56))
        self.assertFalse(self.art['originalPixelsModified']);self.assertFalse(self.art['engineRenderingVerified'])

    def test_original_assets_and_retained_source_are_hashed_exactly(self):
        for path, record in self.art['inputs'].items():
            raw=(ASSETS/path).read_bytes();self.assertEqual(hashlib.sha256(raw).hexdigest(),record['sha256'])
            self.assertEqual(record['sha256'],self.manifest[path]['sha256'])
        for record in self.art['derived']:
            self.assertEqual(hashlib.sha256((ASSETS/record['texture']).read_bytes()).hexdigest(),record['sha256'])
            self.assertEqual(record['sha256'],self.manifest[record['texture']]['sha256'])
        for record in self.art['sourceFiles'].values():
            self.assertEqual(hashlib.sha256((DATA/record['file']).read_bytes()).hexdigest(),record['sha256'])

    def test_vacuum_target_tower_projectile_speeds_are_original(self):
        main={v['id']:v for v in self.catalog['buildings']}
        self.assertEqual([x['projectileSpeed']for x in main[21]['levels']],[10,10,10,12,15,17,18,19,20,20])
        self.assertEqual([x['projectileSpeed']for x in main[115]['levels']],[20,24,28,32,36,40,44,48])
        self.assertEqual([x['projectileSpeed']for x in main[132]['levels']],[14,15,16,17,18,19])

    def test_source_only_regeneration_is_identical_and_never_changes_overworld_art(self):
        with tempfile.TemporaryDirectory(prefix='bym-inferno-art-') as temporary:
            root=Path(temporary);assets=root/'assets';data=root/'data';data.mkdir()
            for relative in self.art['inputs']:
                target=assets/relative;target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(ASSETS/relative,target)
            shutil.copy2(DATA/'asset-manifest.json',data/'asset-manifest.json')
            original={p:(assets/p).read_bytes() for p in self.art['inputs']}
            catalog=copy.deepcopy(self.catalog)
            report=prepare_inferno_art(RETAINED,assets,data,catalog,DATA)
            self.assertEqual(catalog,self.catalog)
            self.assertEqual(report,self.art)
            self.assertEqual(original,{p:(assets/p).read_bytes() for p in self.art['inputs']})
            for record in self.art['derived']:
                self.assertEqual((assets/record['texture']).read_bytes(),(ASSETS/record['texture']).read_bytes())


if __name__=='__main__': unittest.main()
