"""Original Inferno map and death-effect source-pixel checks."""
from __future__ import annotations
import hashlib,json,shutil,tempfile,unittest
from pathlib import Path
from PIL import Image
from prepare_inferno_frontier_art import prepare,read_source_display
ROOT=Path(__file__).resolve().parents[1];PLUGIN=ROOT/'Plugins/BackyardMMO';DATA=PLUGIN/'Content/Data';ASSETS=PLUGIN/'SourceAssets'
class InfernoFrontierArtTests(unittest.TestCase):
 @classmethod
 def setUpClass(cls):
  cls.art=json.loads((DATA/'inferno-map-art.json').read_text());cls.effects=json.loads((DATA/'inferno-monster-art.json').read_text())
  cls.manifest={x['source']:x for x in json.loads((DATA/'asset-manifest.json').read_text())['assets']}
 def test_all_twenty_pin_crops_match_original_pixels_exactly(self):
  with Image.open(ASSETS/'source_client/images/2777_pushpins_pushpins.png') as sheet:
   self.assertEqual(sheet.size,(105,100))
   for row,color in enumerate(('green','yellow','orange','red')):
    self.assertEqual(len(self.art['pinColors'][color]),5)
    for col,desc in enumerate(self.art['pinColors'][color]):
     with Image.open(ASSETS/desc['texture']) as crop:
      self.assertEqual(crop.size,(21,25));self.assertEqual(crop.tobytes(),sheet.crop((col*21,row*25,col*21+21,row*25+25)).tobytes())
 def test_burn_crops_preserve_source_blank_choice_and_three_visible_variants(self):
  self.assertEqual(self.effects['spurtzBurn']['sourceChoiceFrames'],[-1,0,1,2])
  source=(DATA/'Original/InfernoFrontierArt/client/scripts/EFFECTS.as').read_text()
  self.assertIn('80 * int(Math.random() * 4) - 80',source)
  with Image.open(ASSETS/'source_client/images/1816_bmd_burns_bmd_burns.png') as sheet:
   for i,item in enumerate(self.effects['spurtzBurn']['variants']):
    with Image.open(ASSETS/item['texture']) as crop:self.assertEqual(crop.tobytes(),sheet.crop((i*80,0,(i+1)*80,40)).tobytes())
 def test_original_map_minimap_and_portraits_are_actual_source_assets(self):
  self.assertEqual(self.art['background']['texture'],'ui/inferno_maproom1.jpg');self.assertEqual(self.art['mapSize'],[1600,1200]);self.assertEqual(self.art['viewport'],[700,385])
  self.assertEqual(self.art['minimap']['texture'],'source_client/shapes/2773.png');self.assertEqual(self.art['wildPortrait']['texture'],'monsters/tribe_moloch_50.jpg')
  self.assertEqual(self.art['displayTrace']['sprites']['2776']['frames'][0]['2']['id'],2774)
  self.assertEqual(self.art['displayTrace']['sprites']['2774']['frames'][0]['1']['id'],2773)
 def test_source_registration_and_placeholder_are_not_generic_ui_replacements(self):
  self.assertEqual(self.art['marker']['portraitOrigin'],[-22,14]);self.assertEqual(self.art['marker']['portraitSize'],[44,44]);self.assertEqual(self.art['marker']['pinOrigin'],[-8,0])
  frames=self.art['displayTrace']['sprites'];self.assertEqual(frames['2781']['frames'][0]['3']['id'],1285)
  self.assertEqual(frames['1285']['frames'][0]['3']['id'],1284)
  with Image.open(ASSETS/self.art['portraitPlaceholder']['texture']) as im:self.assertEqual(im.size,(50,50));self.assertEqual(im.mode,'RGBA')
 def test_input_hashes_and_manifest_cover_every_added_image(self):
  for relative,entry in self.art['inputs'].items():self.assertEqual(hashlib.sha256((ASSETS/relative).read_bytes()).hexdigest(),entry['sha256'])
  for entry in self.art['derived']:
   self.assertEqual(hashlib.sha256((ASSETS/entry['texture']).read_bytes()).hexdigest(),entry['sha256']);self.assertEqual(self.manifest[entry['texture']]['sha256'],entry['sha256']);self.assertTrue(self.manifest[entry['texture']]['importable'])
  for ref in self.art['sourceFiles'].values():self.assertEqual(hashlib.sha256((DATA/ref['file']).read_bytes()).hexdigest(),ref['sha256'])
  self.assertFalse(self.art['originalPixelsModified']);self.assertFalse(self.art['engineRenderingVerified'])
 def test_dirt_frames_and_balthazar_shadow_use_source_geometry(self):
  dirt=self.effects['digParticles'];self.assertEqual((dirt['columns'],dirt['rows'],dirt['frames']),(3,1,3))
  with Image.open(ASSETS/dirt['texture']) as im:
   self.assertEqual(im.size,(24,6));self.assertEqual(im.mode,'RGBA')
   for frame in range(3):self.assertIsNotNone(im.crop((frame*8,0,frame*8+8,6)).getbbox())
  self.assertEqual(self.effects['balthazarShadow']['centerOffset'],[5.5,20])
  sprite=(DATA/'Original/InfernoFrontierArt/client/scripts/com/monsters/display/SpriteData.as').read_text()
  self.assertIn('FUBAR_X:int = 26',sprite);self.assertIn('FUBAR_Y:int = 36',sprite)
 def test_sabnox_active_source_uses_magma_and_tower_only_multiplier(self):
  source=(DATA/'Original/InfernoFrontierArt/client/scripts/com/monsters/monsters/creeps/inferno/Sabnox.as').read_text()
  self.assertIn('FIREBALLS.TYPE_MAGMA',source);self.assertIn('_targetBuilding._class == "tower"',source);self.assertIn('damage * 2',source)
  catalog=json.loads((DATA/'catalog.json').read_text());sabnox=next(x for x in catalog['monsters'] if x['id']=='IC7')
  self.assertEqual(sabnox['projectileKey'],'magma');self.assertIn('inferno/Sabnox.as',sabnox['projectileSource']);self.assertNotIn('Sabnoxv2',sabnox['projectileSource'])
 def test_reproduce_from_retained_source_without_altering_inputs(self):
  with tempfile.TemporaryDirectory(prefix='bym-inferno-frontier-art-') as tmp:
   assets=Path(tmp)/'assets';data=Path(tmp)/'data';data.mkdir()
   for relative in self.art['inputs']:
    target=assets/relative;target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(ASSETS/relative,target)
   shutil.copy2(DATA/'asset-manifest.json',data/'asset-manifest.json')
   fixture={'monsters':[{'id':'IC7','projectileKey':'fireball','projectileSource':'inactive/Sabnoxv2.as'}]}
   (data/'catalog.json').write_text(json.dumps(fixture))
   before={p:(assets/p).read_bytes() for p in self.art['inputs']}
   art,effects=prepare(DATA/'Original/InfernoFrontierArt',assets,data,DATA/'Original/Store/client/scripts/_assets/assets.swf')
   fixed=json.loads((data/'catalog.json').read_text())['monsters'][0];self.assertEqual(fixed['projectileKey'],'magma');self.assertIn('inferno/Sabnox.as',fixed['projectileSource'])
   self.assertEqual(art,self.art);self.assertEqual(effects,self.effects);self.assertEqual(before,{p:(assets/p).read_bytes() for p in self.art['inputs']})
   for item in art['derived']:self.assertEqual((assets/item['texture']).read_bytes(),(ASSETS/item['texture']).read_bytes())
   with Image.open(assets/'source_client/images/2777_pushpins_pushpins.png') as im:broken=im.crop((0,0,104,100))
   broken.save(assets/'source_client/images/2777_pushpins_pushpins.png')
   with self.assertRaisesRegex(ValueError,'pin atlas dimensions'):
    prepare(DATA/'Original/InfernoFrontierArt',assets,data,DATA/'Original/Store/client/scripts/_assets/assets.swf')
if __name__=='__main__':unittest.main()
