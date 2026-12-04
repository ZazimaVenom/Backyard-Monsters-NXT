"""Verify source-derived Missions data and safe extraction without Unreal."""
from __future__ import annotations

import hashlib
import json
import math
from pathlib import Path
import re
import unittest

from prepare_missions import (JUICER_IDS, MISSION_IDS, RESOURCE_IDS, SOURCE_FILES,
                              TOWN_MONSTER_IDS, UNLOCK_IDS, TRIBE_IDS, balanced, build_rules,
                              literal, resolve_unlock_object)


class MissionSourceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.plugin = Path(__file__).resolve().parents[1] / 'Plugins/BackyardMMO'
        cls.data = cls.plugin / 'Content/Data'
        cls.source = cls.data / 'Original/Missions'
        cls.rules = json.loads((cls.data / 'missions-rules.json').read_text())
        cls.provenance = json.loads((cls.data / 'mission-provenance.json').read_text())
        cls.missions = {row['id']: row for row in cls.rules['missions']}
        cls.quests = (cls.source / 'client/scripts/QUESTS.as').read_text(encoding='utf-8-sig')
        cls.english = json.loads((cls.source / 'server/public/gamestage/assets/english.json').read_text(encoding='utf-8-sig'))
        cls.english = cls.english.get('core', cls.english)
        # Independent JSON reader for the source's main array. It does not use
        # the conversion parser or its selected-ID list to determine values.
        cls.main, _ = json.JSONDecoder().raw_decode(cls.quests.split('_mainQuests =', 1)[1].lstrip())

    def text(self, relative):
        return (self.source / relative).read_text(encoding='utf-8-sig')

    def test_retained_source_bytes_and_hashes(self):
        self.assertEqual(len(SOURCE_FILES), 26)
        self.assertEqual(set(self.provenance['sources']), set(SOURCE_FILES))
        for relative, reference in self.provenance['sources'].items():
            with self.subTest(source=relative):
                data = (self.data / reference['file']).read_bytes()
                self.assertEqual(len(data), reference['bytes'])
                self.assertEqual(hashlib.sha256(data).hexdigest(), reference['sha256'])

    def test_rebuild_from_shipped_original_references(self):
        self.assertEqual(build_rules(self.source), self.rules)

    def test_exact_supported_ids_and_no_blocked_shiny_grants(self):
        self.assertEqual(len(self.main), 59)
        self.assertEqual(len(self.missions), 58)
        self.assertEqual(set(self.missions), MISSION_IDS)
        self.assertEqual((len(RESOURCE_IDS), len(TOWN_MONSTER_IDS), len(UNLOCK_IDS), len(JUICER_IDS)), (36, 2, 12, 4))
        self.assertEqual(self.provenance['blockedOriginalIds'], ['C0', 'C1', 'C8'])
        for identity in ('C0', 'C1', 'C8', 'D1', 'FAN', 'INVITE', 'HG1', 'SW4'):
            self.assertNotIn(identity, self.missions)
        self.assertTrue(all(mission['rewards']['shiny'] == 0 for mission in self.missions.values()))

    def test_main_definitions_match_independent_json_read(self):
        expected = [row for row in self.main if row['id'] in self.missions]
        self.assertEqual(len(expected), 46)
        for source in expected:
            with self.subTest(mission=source['id']):
                current = self.missions[source['id']]
                for key in ('order', 'group', 'rules', 'questicon', 'questimage'):
                    self.assertEqual(current[key], source[key])
                self.assertEqual(current['prereq'], [source['prereq']] if source.get('prereq') else [])
                self.assertEqual([current['rewards'][key] for key in ('twigs', 'pebbles', 'putty', 'goo', 'shiny')], source['reward'])
                self.assertEqual(current['rewards']['monsterType'], source.get('reward_creatureid', ''))
                self.assertEqual(current['rewards']['monsterCount'], source.get('monster_reward', 0))
                for key in ('name', 'description', 'hint'):
                    self.assertEqual(current[key], self.english[source[key]])

    def test_original_catapult_construction_mission(self):
        mission = self.missions['C51']
        self.assertEqual(mission['rules'], {'b51lvl': 1})
        self.assertEqual(mission['name'], 'Catapult')
        self.assertEqual(mission['description'], 'Build a Catapult')
        self.assertEqual(mission['rewards']['twigs'], 20000)
        self.assertEqual(sum(mission['rewards'][key] for key in ('pebbles', 'putty', 'goo', 'shiny', 'monsterCount')), 0)
        self.assertEqual((mission['order'], mission['group'], mission['prereq']), (36, 2, []))
        self.assertNotIn('C51', self.provenance['omittedMainIds'])
        self.assertEqual(self.provenance['missionCount'], 58)

    def test_original_four_tribe_town_hall_missions(self):
        expected = [(6500,6500,500,1500), (10000,)*4, (20000,)*4, (40000,)*4]
        self.assertEqual(TRIBE_IDS, {'WM1','WM2','WM3','WM4'})
        for index, reward in enumerate(expected, 1):
            mission = self.missions[f'WM{index}']
            self.assertEqual(mission['rules'], {f'destroy_tribe{index}': 1})
            self.assertEqual(mission['group'], 2)
            self.assertEqual(mission['prereq'], [])
            self.assertIn('Town Hall', mission['description'])
            self.assertEqual(tuple(mission['rewards'][key] for key in ('twigs','pebbles','putty','goo')), reward)
            self.assertEqual(mission['rewards']['shiny'], 0)
        wild = self.text('client/scripts/com/monsters/ai/WMBASE.as')
        self.assertIn('QUESTS.Check("destroy_tribe" + index, 1)', wild)
        self.assertIn('_loc2_.health == 0 && _loc2_._repairing == 0', wild)
        self.assertTrue(any('Bridge the original WM1-WM4' in item for item in self.provenance['hostAdaptations']))

    def test_exact_unlock_vector_and_nonsequential_dependencies(self):
        counts, _ = json.JSONDecoder().raw_decode(self.quests.split('var _loc1_:Array =', 1)[1].lstrip())
        self.assertEqual(counts, [0, 0, 10, 10, 10, 2, 15, 15, 15, 20, 20, 5, 2, 5, 5, 1])
        expected_predecessors = {'UC2': 'CR1', 'UC3': 'UC2', 'UC4': 'UC3', 'UC5': 'C14',
                                'UC6': 'UC5', 'UC7': 'UC6', 'UC8': 'UC7', 'UC9': 'C15',
                                'UC10': 'UC9', 'UC11': 'UC10', 'UC13': 'UC11', 'UC12': 'UC13'}
        for index in range(2, 14):
            mission = self.missions[f'UC{index}']
            self.assertEqual(mission['rules'], {'UNLOCK': f'C{index}'})
            self.assertEqual(mission['rewards']['monsterType'], f'C{index}')
            self.assertEqual(mission['rewards']['monsterCount'], counts[index])
            self.assertEqual(mission['prereq'], [expected_predecessors[mission['id']]])
            self.assertNotIn('#v1#', mission['name'] + mission['description'] + mission['hint'])
        self.assertEqual(self.missions['C15']['rewards']['monsterType'], 'C9')
        self.assertEqual(self.missions['C15']['rewards']['monsterCount'], 20)
        self.assertEqual(self.missions['C16']['prereq'], ['C14'])
        self.assertEqual(self.missions['C16']['rewards']['monsterType'], 'C14')
        self.assertEqual(self.missions['C16']['rewards']['monsterCount'], 5)
        self.assertLess(self.missions['UC13']['order'], self.missions['UC12']['order'])

    def test_resource_reward_xp_and_capacity_bypass_source(self):
        expected_xp = {'C51':400, 'U1':182, 'T1':80, 'CR3':160, 'C18':20, 'C17':20, 'CR2':60,
                       'S1':120, 'M1':60, 'CR1':140, 'C3':640, 'C13':170, 'T2':80, 'T3':600,
                       'C9':400, 'C10':200, 'C11':50, 'C12':40, 'S2':240, 'C4':400, 'M4':60,
                       'C5':400, 'C6':200, 'C7':200, 'C14':300, 'S3':480, 'S4':960, 'S5':1920,
                       'M2':400, 'M5':400, 'M6':4000, 'M3':1200, 'BK1':80, 'BK2':160,
                       'BK3':800, 'BK4':4000, 'BL1':40, 'BL2':400, 'BL3':4000, 'BL4':40000}
        self.assertEqual(set(expected_xp), RESOURCE_IDS | JUICER_IDS)
        for identity, xp in expected_xp.items():
            reward = self.missions[identity]['rewards']
            self.assertEqual(math.ceil(sum(reward[key] for key in ('twigs', 'pebbles', 'putty', 'goo', 'shiny')) / 50), xp)
        self.assertIn('BASE.Fund(r + 1, reward[r], true)', self.quests)
        self.assertIn('BASE.PointsAdd(Math.ceil(value / 50))', self.quests)
        base = self.text('client/scripts/BASE.as')
        fund = base.split('public static function Fund(', 1)[1].split('public static function', 1)[0]
        self.assertIn('param3', fund)
        self.assertRegex(fund, r'\|\|\s*param3')
        self.assertTrue(self.rules['rewardSemantics']['resourceStorageCapBypassed'])

    def test_original_partial_claim_requires_confirmation_and_full_nominal_xp(self):
        self.assertIn('HOUSING._housingSpace.Get() < storage * q.monster_reward', self.quests)
        self.assertIn('"msg_housinglimited", {"v1": quantity}), KEYS.Get("btn_collect"), CollectSpecial, [questID]', self.quests)
        partial = self.quests.split('public static function CollectSpecial(', 1)[1]
        self.assertIn('while (z < q.monster_reward)', partial)
        self.assertIn('value += CREATURES.GetProperty(q.reward_creatureid, "cResource")', partial)
        self.assertIn('_completed[questID] = 2', partial)
        self.assertIn('BASE.PointsAdd(Math.ceil(value / 50))', partial)
        self.assertEqual(self.rules['ui']['noHousing'], self.english['msg_quest_housing'])
        self.assertEqual(self.rules['ui']['partialHousing'], self.english['msg_housinglimited'])

    def test_ui_source_limits_order_and_claimed_prerequisite(self):
        menu = self.text('client/scripts/com/monsters/missions/UI_MISSIONMENU.as')
        for field, value in (('_numDisplayItems',10), ('_numDisplaySlots',4), ('_numPinnedItems',1), ('_ItemPaddingY',2)):
            self.assertRegex(menu, re.escape(field) + r':(?:int|Number) = ' + str(value))
        self.assertIn('QUESTS._completed[QUESTS._quests[_loc1_].prereq] == 2', menu)
        self.assertIn('_loc2_.sortOn("order", Array.NUMERIC)', menu)
        self.assertEqual(self.rules['ui']['visibleSlots'], 4)
        self.assertEqual(self.rules['ui']['pendingLimit'], 10)
        self.assertEqual(self.rules['ui']['pinnedLimit'], 1)
        self.assertEqual(self.rules['ui']['rowHeight'], 32)
        self.assertEqual(self.rules['missions'], sorted(self.rules['missions'], key=lambda row: (row['order'], row['id'])))
        self.assertTrue(all(row['priority'] == 0 for row in self.rules['missions']))

    def test_dynamic_counters_remain_live_tokens(self):
        tokens = set()
        for row in self.missions.values():
            for key in ('name', 'description', 'hint'):
                tokens.update(re.findall(r'#[^#]+#', row[key]))
        self.assertEqual(tokens, {'#mushroomspicked#', '#goldmushroomspicked#', '#monstersblended#'})
        self.assertIn('#monstersblended#/5000', self.missions['BL4']['description'])

    def test_dependencies_are_supported_and_acyclic(self):
        def visit(identity, ancestors):
            self.assertNotIn(identity, ancestors)
            for dependency in self.missions[identity]['prereq']:
                self.assertIn(dependency, self.missions)
                visit(dependency, ancestors | {identity})
        for identity in self.missions: visit(identity, set())

    def test_parser_rejects_executable_or_unknown_expressions(self):
        for malicious in ('{"a": execute()}', '{}; execute()', '{"a": SECRET}',
                          '{"a": new Unknown(1)}', '{"a": __import__("os")}',
                          '{"a": [1, 2].pop()}', '{"a": {"symbol": "SECRET"}}'):
            with self.subTest(expression=malicious):
                with self.assertRaises((ValueError, IndexError, SyntaxError)):
                    literal(malicious)
        with self.assertRaises(ValueError):
            resolve_unlock_object('{"id":"UC2","rules":{"UNLOCK":"C2"},"monster_reward":_loc1_[3]}', 2, {'C2':'Octo-ooze'}, [0,0,10,10])

    def test_balanced_reader_preserves_quoted_braces_and_rejects_incomplete_data(self):
        text = '{"a":"}[\\\"", "b":[1,{"c":true}]} trailing'
        value, end = balanced(text, 0)
        self.assertEqual(literal(value)['b'], [1, {'c': True}])
        self.assertEqual(text[end:], ' trailing')
        for invalid in ('[}', '{"a": [1,2}', '{"a":"unterminated}', '[/*broken'):
            with self.subTest(expression=invalid):
                with self.assertRaises(ValueError): balanced(invalid, 0)


if __name__ == '__main__': unittest.main()
