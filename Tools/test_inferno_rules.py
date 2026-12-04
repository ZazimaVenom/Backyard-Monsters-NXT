"""Original Inferno rules, starter layout and complete camp provenance."""
import hashlib
import json
from pathlib import Path
import unittest
from prepare_inferno_rules import extract, literal, REFERENCES

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / 'Plugins/BackyardMMO/Content/Data'
SOURCE = DATA / 'Original/Inferno'


class InfernoSourceRulesTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rules = json.loads((DATA / 'inferno-rules.json').read_text())
        cls.catalog = json.loads((DATA / 'catalog.json').read_text())

    def test_regenerates_exactly_from_retained_source(self):
        self.assertEqual(extract(SOURCE), self.rules)

    def test_all_source_provenance_bytes_match(self):
        self.assertEqual({v['path'] for v in self.rules['provenance']}, set(REFERENCES))
        for row in self.rules['provenance']:
            self.assertEqual(hashlib.sha256((SOURCE / row['path']).read_bytes()).hexdigest(), row['sha256'])

    def test_original_emergence_gate_timing_and_wave_composition(self):
        e = self.rules['emergence']
        self.assertEqual((e['townHallLevel'], e['stages'], e['intermissionSeconds'], e['warningSeconds']), (5, 5, 43200, 3))
        self.assertTrue(e['progressBeforeDefense'])
        self.assertTrue(e['firstRevealSkipsAttackIfYardRuined'])
        self.assertEqual(e['portalSourcePosition'], [-1200, -150])
        self.assertEqual([len(w['groups']) for w in e['waves']], [4, 4, 5, 5, 5])
        self.assertEqual([g['monster'] for g in e['waves'][0]['groups']], ['IC1','IC1','IC2','IC3'])
        self.assertEqual([g['count']['coefficient'] for g in e['waves'][4]['groups']], [70,30,20,30,25])
        self.assertEqual([g['count']['round'] for g in e['waves'][4]['groups']], ['ceil','floor','ceil','ceil','floor'])
        self.assertEqual(e['waveStrengthPointThresholds'], [1000000,3000000,6000000,15000000,50000000])
        self.assertEqual(e['waveStrengthValues'], [.4,.5,.6,.7,.8,.9])
        for wave in e['waves']:
            for group in wave['groups']:
                self.assertEqual(group['sourceSpawnAngle'],186)
                self.assertIn(group['sourceSpawnRadius'],(300,350,400,500,600,700))

    def test_all_thirteen_original_descent_layouts_are_unabridged(self):
        camps = self.rules['descent']['templates']
        self.assertEqual([t['baseId'] for t in camps],list(range(201,214)))
        self.assertEqual([len(t['buildings']) for t in camps],[242,234,589,405,546,477,415,419,469,578,496,689,264])
        self.assertEqual(self.rules['descent']['objectiveBuildingType'],14)
        self.assertTrue(self.rules['descent']['preserveFailedCampDamage'])
        for camp in camps:
            ids = [b['id'] for b in camp['buildings']]
            self.assertEqual(len(ids),len(set(ids)))
            self.assertEqual(sum(b['type']==14 for b in camp['buildings']),1)
            for building in camp['buildings']:
                self.assertEqual(building['sourceX'],building['source']['X'])
                self.assertEqual(building['sourceY'],building['source']['Y'])
                self.assertEqual(building['level'],building['source'].get('l',1))
        self.assertEqual(camps[5]['monsters'],{'IC1':10})
        self.assertEqual(camps[12]['monsters'],{'IC8':10,'IC5':3})
        self.assertEqual(len(self.rules['postDescentTemplates']),21)

    def test_original_starting_yard_and_separate_wallet(self):
        starter = self.rules['starter']
        self.assertEqual(starter['resources'],{'r1':59168,'r2':60090,'r3':59849,'r4':55864})
        self.assertEqual(starter['currencyNames'],['Bone','Coal','Sulfur','Magma'])
        self.assertEqual(starter['monsterInitiallyUnlocked'],'IC1')
        self.assertEqual([(b['type'],b['level'],b['sourceX'],b['sourceY']) for b in starter['buildings']],
                         [(14,1,-100,0),(1,1,60,0),(2,1,60,70),(6,3,130,0),(6,3,130,80)])
        silo = next(b for b in self.catalog['infernoBuildings'] if b['id']==6)
        self.assertEqual(starter['baseStorage'] + 2*silo['levels'][2]['capacity'],70000)

    def test_every_authored_camp_building_level_exists_in_alternate_catalog(self):
        buildings={b['id']:b for b in self.catalog['infernoBuildings']}
        for camp in self.rules['descent']['templates']:
            for b in camp['buildings']:
                self.assertIn(b['type'],buildings)
                self.assertGreaterEqual(b['level'],1)
                self.assertLessEqual(b['level'],len(buildings[b['type']]['levels']))

    def test_worker_and_mushroom_domains_are_source_requirements(self):
        queue=(SOURCE/'client/scripts/QUEUE.as').read_text()
        mushrooms=(SOURCE/'client/scripts/MUSHROOMS.as').read_text()
        self.assertIn('if (!BASE.isMainYard)',queue)
        self.assertIn('param1 += STORE._storeData.BEW.q;',queue)
        self.assertIn('if (!BASE.isMainYard)',mushrooms)
        self.assertIn('return;',mushrooms.split('if (!BASE.isMainYard)',1)[1].split('mushroomCount = 0',1)[0])

if __name__ == '__main__':
    unittest.main()
