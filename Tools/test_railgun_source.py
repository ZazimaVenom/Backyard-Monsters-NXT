"""Original Railgun source semantics, source-only rebuild and media integrity."""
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
from prepare_railgun import (BUILDING_TYPE, ENGLISH_FILE, RAIL_FILE, SHARED_SOURCES,
    SOURCE_FILES, SWF_FILE, TOWER_FILE, prepare_railgun, read_railgun_rules, source_projectile)

ROOT=Path(__file__).resolve().parents[1];PLUGIN=ROOT/'Plugins/BackyardMMO';DATA=PLUGIN/'Content/Data';ASSETS=PLUGIN/'SourceAssets'
SOURCE=Path(os.environ.get('BYM_ORIGINAL_SOURCE',str(ROOT.parents[1]/'work/original/backyard-monsters-refitted')))


class RailgunSourceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rules=json.loads((DATA/'railgun-rules.json').read_text());cls.art=json.loads((DATA/'railgun-art.json').read_text())
        cls.catalog=json.loads((DATA/'catalog.json').read_text());cls.building=next(b for b in cls.catalog['buildings'] if b['id']==BUILDING_TYPE)
        cls.original=next(b for b in json.loads((DATA/'Original/YARD_PROPS.json').read_text()) if b['id']==BUILDING_TYPE)
        cls.retained=DATA/'Original/Railgun';cls.manifest={x['source']:x for x in json.loads((DATA/'asset-manifest.json').read_text())['assets']}

    def test_eight_original_levels_match_independent_raw_catalog(self):
        self.assertEqual(self.rules['buildingType'],118);self.assertEqual(self.rules['name'],'Railgun')
        self.assertEqual(len(self.rules['levels']),8)
        for i,level in enumerate(self.rules['levels']):
            raw=self.original;cost=raw['costs'][i];stat=raw['stats'][i]
            self.assertEqual(level['cost'],dict(zip(('twigs','pebbles','putty','goo'),[cost[f'r{j}'] for j in range(1,5)])))
            self.assertEqual(level['buildSeconds'],cost['time']);self.assertEqual(level['requirements'],cost['re'])
            self.assertEqual(level['hp'],raw['hp'][i]);self.assertEqual(level['repairSeconds'],raw['repairTime'][i])
            self.assertEqual(level['damage'],stat['damage']);self.assertEqual(level['rangePixels'],stat['range'])
        self.assertEqual([x['damage'] for x in self.rules['levels']],[400,600,900,1200,1600,2000,2200,2500])
        self.assertEqual([x['rangePixels'] for x in self.rules['levels']],[300,315,330,345,360,380,390,400])

    def test_source_gates_prices_quantities_and_footprint_are_not_invented(self):
        a,z=self.rules['levels'][0],self.rules['levels'][-1]
        self.assertEqual(a['cost'],dict(twigs=2000000,pebbles=2400000,putty=1600000,goo=0));self.assertEqual(a['requirements'],[[14,1,5]])
        self.assertEqual(z['cost'],dict(twigs=27000000,pebbles=27000000,putty=26500000,goo=0));self.assertEqual(z['requirements'],[[14,1,10]])
        self.assertEqual(self.rules['quantityByTownHall'],[0,0,0,0,0,2,3,3,3,3,3])
        self.assertEqual(self.rules['placementPixels'],70);self.assertEqual(self.rules['placementCells'],4)
        self.assertEqual(self.building['collisionFootprints'],[[0,0,70,70]]);self.assertEqual(self.building['size'],64)

    def test_cadence_distinguishes_initial_acquisition_and_steady_firing(self):
        rules=self.rules['combatRules'];self.assertEqual(self.rules['sourceSimulationHz'],72)
        self.assertEqual((rules['initialCooldownTicks'],rules['reacquireTicks'],rules['shotCooldownTicks']),(160,30,320))
        self.assertEqual((rules['crowdedThreshold'],rules['crowdedDivisor']),(150,15))
        for level in self.rules['levels']:
            self.assertEqual(level['rateTicks'],160);self.assertAlmostEqual(level['attackIntervalSeconds'],320/72)
        self.assertEqual(self.rules['sourceDisplayHz'],40)

    def test_separate_source_coordinate_domains_and_finite_geometry(self):
        r=self.rules['combatRules'];self.assertEqual(r['acquisitionISOOffset'],[0,35]);self.assertEqual(r['retainedTargetCartesianOffset'],[0,0])
        self.assertEqual(r['aimCartesianOffset'],[35,35]);self.assertEqual(r['muzzleISOOffset'],[0,15])
        self.assertEqual(r['beamLengthISOPixels'],r['beamSegmentISOPixels']*r['beamSegments']);self.assertEqual(r['beamLengthISOPixels'],1600)
        self.assertEqual(r['candidateRadiusCartesianPixels'],1600);self.assertEqual(r['hitRadiusISOPixels'],20)
        self.assertFalse(r['tangentHits']);self.assertFalse(r['beamBlockedByBuildings'])
        self.assertIn('without assigning',r['sourceRetentionQuirk']);self.assertIn('finite segment',r['sourceFiniteCircleQuirk'])

    def test_primary_visibility_differs_from_piercing_victim_admission(self):
        r=self.rules['combatRules'];self.assertEqual(r['acquisitionTargetMode'],0);self.assertEqual(r['beamTargetMode'],-1)
        self.assertTrue(r['primaryTargetMustBeVisible']);self.assertTrue(r['beamGroundInvisibleEligible']);self.assertFalse(r['flyingVictims']);self.assertTrue(r['defendersExcluded'])
        self.assertEqual((r['damageHealthBase'],r['damageHealthScale']),(.5,.5));self.assertFalse(r['damageUsesIntegerTruncation']);self.assertTrue(r['receivesStrongholdTowerDamageBonus'])
        self.assertIn('victimDamageMultiplier',r['damageFormula'])

    def test_retained_sources_are_complete_and_hash_exact(self):
        self.assertEqual(set(self.art['sourceFiles']),set(SOURCE_FILES)|set(SHARED_SOURCES))
        for original,record in self.art['sourceFiles'].items():
            raw=(DATA/record['file']).read_bytes();self.assertEqual(len(raw),record['bytes']);self.assertEqual(hashlib.sha256(raw).hexdigest(),record['sha256'])
            if (SOURCE/original).is_file():self.assertEqual(raw,(SOURCE/original).read_bytes())

    def test_rules_rebuild_using_only_shipped_original_references(self):
        self.assertEqual(read_railgun_rules(self.retained,DATA),self.rules)

    def test_embedded_projectile_resolves_original_symbol_shape_and_bounds(self):
        result=source_projectile((DATA/SHARED_SOURCES[SWF_FILE]).read_bytes());self.assertEqual(result,self.art['projectileSymbol'])
        self.assertEqual((result['spriteId'],result['shapeId'],result['frames']),(1564,1563,1));self.assertEqual(result['shapeBoundsPixels'],[-4.5,4.5,-4.5,4.5])
        orb=self.art['combatPresentation']['railgunOrb'];self.assertEqual(orb['texture'],'source_client/shapes/1563.png');self.assertEqual((orb['pixelWidth'],orb['pixelHeight'],orb['pivotX'],orb['pivotY']),(10,10,4.5,4.5))

    def test_turret_atlases_remain_original_cells_with_distinct_damage_width(self):
        for state,width in [('normal',96),('damaged',97)]:
            layer=self.art['railgunLayers'][state]['turret'];self.assertEqual((layer['frameWidth'],layer['frameHeight']),(width,56))
            self.assertEqual((layer['frames'],layer['columns'],layer['rows'],layer['directions']),(32,32,1,1));self.assertEqual((layer['pivotX'],layer['pivotY']),(49,9))
            self.assertEqual(layer['sourceAimFrames'],list(range(31)));self.assertEqual(layer['mode'],'directional');self.assertFalse(layer['loop'])
            with Image.open(ASSETS/layer['texture']) as image:self.assertEqual(image.size,(width*32,56))
        for level in self.building['levels']:self.assertEqual(level['railgunLayers'],self.art['railgunLayers'])

    def test_independent_layers_reconstruct_exact_original_frame_zero_pixels(self):
        for state,label in [('normal','composite'),('damaged','damagedComposite')]:
            layers=self.art['railgunLayers'][state];old=self.building['levels'][0][label]
            target=Image.new('RGBA',(old['pixelWidth'],old['pixelHeight']),(0,0,0,0))
            for name in ('base','turret'):
                d=layers[name]
                with Image.open(ASSETS/d['texture']) as loaded:
                    image=loaded.convert('RGBA')
                    if name=='turret':image=image.crop((0,0,d['frameWidth'],d['frameHeight']))
                target.alpha_composite(image,(old['pivotX']-d['pivotX'],old['pivotY']-d['pivotY']))
            with Image.open(ASSETS/old['texture']) as existing:self.assertEqual(target.tobytes(),existing.convert('RGBA').tobytes())

    def test_original_media_and_preexisting_line_have_verified_hashes(self):
        self.assertFalse(self.art['originalPixelsModified']);self.assertFalse(self.art['engineRenderingVerified'])
        for relative,item in self.art['inputs'].items():
            raw=(ASSETS/relative).read_bytes();self.assertEqual(hashlib.sha256(raw).hexdigest(),item['sha256']);self.assertEqual(item['sha256'],self.manifest[relative]['sha256'])
            if (SOURCE/item['source']).is_file():self.assertEqual(raw,(SOURCE/item['source']).read_bytes())
        shared=self.art['sharedDerived'];self.assertEqual(hashlib.sha256((ASSETS/shared['texture']).read_bytes()).hexdigest(),shared['sha256'])

    def test_new_base_assets_are_registered_for_automatic_import(self):
        self.assertEqual(len(self.art['derived']),2)
        for entry in self.art['derived']:
            record=self.manifest[entry['texture']];self.assertTrue(record['importable']);self.assertEqual(record['sha256'],entry['sha256'])
            self.assertTrue(record['objectPath'].startswith('/BackyardMMO/Art/derived/buildings/railgun/'))
            self.assertEqual((record['width'],record['height']),(90,53))
            self.assertEqual({p['texture'] for p in entry['sourceLayers']},{'buildings/railguntower/shadow.3.jpg','buildings/railguntower/top.3'+('.damaged' if 'damaged' in entry['texture'] else '')+'.png'})
        allpaths=[v['objectPath'].lower() for v in self.manifest.values() if v.get('importable')];self.assertEqual(len(allpaths),len(set(allpaths)))
        setup=(ROOT/'Plugins/BackyardMMO/Source/BackyardMMOEditor/Private/BYMEditorSetup.cpp').read_text()
        self.assertIn('SourceDigest(Root / TEXT("Content/Data/asset-manifest.json"))',setup)

    def test_audio_is_existing_original_and_pcm_conversion(self):
        sound=self.art['sound'];self.assertEqual(sound['sourceId'],'railgun1');self.assertEqual(self.art['combatPresentation']['soundVolume'],.8)
        for path,key in [(sound['original'],'sha256Original'),(sound['playback'],'sha256Playback')]:self.assertEqual(hashlib.sha256((ASSETS/path).read_bytes()).hexdigest(),sound[key])
        with wave.open(str(ASSETS/sound['playback']),'rb') as stream:self.assertEqual(stream.getnframes(),sound['frames']);self.assertEqual(stream.getsampwidth(),2)

    def test_source_fade_uses_display_frames_not_simulation_ticks(self):
        p=self.art['combatPresentation'];self.assertEqual((p['sourceDisplayHz'],p['fadeStartFrame'],p['fadeEndFrame'],p['removeFrame']),(40,10,15,16))
        self.assertEqual(p['fadePerFrame'],.2);self.assertEqual((p['beamSegments'],p['segmentISOPixels']),(50,32));self.assertEqual(p['glowColor'],35003);self.assertEqual(p['trailWidthPixels'],1)
        self.assertEqual(p['damageArtThreshold'],.5);self.assertEqual(p['damageArtComparison'],'strictly_less')

    def test_missing_optional_source_art_is_not_fabricated(self):
        for relative in self.art['missingOptionalOriginalFiles']:self.assertFalse((ASSETS/relative).exists())
        self.assertTrue((ASSETS/self.art['menu']['texture']).is_file())
        self.assertEqual(self.art['destroyed']['topdestroyed']['texture'],'buildings/railguntower/top.3.destroyed.png')

    def test_preparation_rebuilds_assets_and_metadata_from_shipped_evidence(self):
        with tempfile.TemporaryDirectory() as temp:
            base=Path(temp);assets=base/'SourceAssets';data=base/'Data';data.mkdir()
            needed=set(self.art['inputs'])|{self.art['sharedDerived']['texture'],self.art['sound']['original'],self.art['sound']['playback']}
            for relative in needed:
                target=assets/relative;target.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(ASSETS/relative,target)
            catalog=copy.deepcopy(self.catalog);before=copy.deepcopy(catalog)
            rules,art=prepare_railgun(self.retained,assets,data,catalog['buildings'],DATA)
            self.assertEqual(rules,self.rules);self.assertEqual(art,self.art);self.assertEqual(catalog,before)
            for entry in art['derived']:self.assertEqual((assets/entry['texture']).read_bytes(),(ASSETS/entry['texture']).read_bytes())

    def test_semantic_source_mutations_are_rejected(self):
        mutations=[
            (RAIL_FILE,'Targeting.getOldStyleTargets(-1)','Targeting.getOldStyleTargets(1)'),
            (RAIL_FILE,'0.5 + 0.5 / maxHealth * health','0.75 + 0.25 / maxHealth * health'),
            (RAIL_FILE,'getCreepsInRange(1600,','getCreepsInRange(1599,'),
            (RAIL_FILE,'param4:Number = 20','param4:Number = 21'),
            (RAIL_FILE,'_loc7_) <= 0','_loc7_) < 0'),
            (RAIL_FILE,'while (_loc7_ < 50)','while (_loc7_ < 49)'),
            (RAIL_FILE,'this._fireCount > 10','this._fireCount > 11'),
            (RAIL_FILE,'57.2957795 + 30','57.2957795 + 15'),
            (TOWER_FILE,'this._fireTick += _rate * 2;','this._fireTick += _rate;'),
            (TOWER_FILE,'this._fireTick = 30;','this._fireTick = 31;'),
            (TOWER_FILE,'"118": 0','"118": 1'),
            (TOWER_FILE,'CREEPS._creepCount > 150','CREEPS._creepCount > 151'),
        ]
        for relative,old,new in mutations:
            with self.subTest(relative=relative,mutation=old),tempfile.TemporaryDirectory() as temp:
                source=Path(temp)
                for name in SOURCE_FILES:
                    target=source/name;target.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(self.retained/name,target)
                target=source/relative
                if not target.exists():target.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(DATA/SHARED_SOURCES[relative],target)
                text=target.read_text();self.assertIn(old,text);target.write_text(text.replace(old,new))
                with self.assertRaises(ValueError):read_railgun_rules(source,DATA)

    def test_actual_original_map_sites_contain_railguns_without_template_edits(self):
        rules=json.loads((DATA/'maproom-rules.json').read_text());counts={t['key']:sum(b['type']==118 for b in t['buildings']) for t in rules['templates']}
        self.assertEqual(sum(counts.values()),37);self.assertEqual(sum(v>0 for v in counts.values()),14)
        self.assertEqual(counts['resources_30'],2);self.assertEqual(counts['outposts_abunakki_50'],3)


if __name__=='__main__':unittest.main()
