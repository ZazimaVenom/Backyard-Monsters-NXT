"""Original Inferno loot boundaries against the production C++ arithmetic.

This compiles only the isolated arithmetic namespace, not Unreal or the full
simulation. Full authority, wallet and reload tests belong to native simulation
validation. Retained Flash sources independently establish the rule constants.
"""
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
PRIVATE = ROOT / "Plugins/BackyardMMO/Source/BackyardMMO/Private"
ORIGINAL = ROOT / "Plugins/BackyardMMO/Content/Data/Original"


class InfernoMapLootSourceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.storage = (ORIGINAL / "InfernoMap/client/scripts/BSTORAGE.as").read_text()
        cls.collector = (ORIGINAL / "InfernoMap/client/scripts/BRESOURCE.as").read_text()
        cls.foundation = (ORIGINAL / "InfernoMap/client/scripts/BFOUNDATION.as").read_text()
        cls.attack = (ORIGINAL / "InfernoMap/client/scripts/ATTACK.as").read_text()
        cls.mode = (ORIGINAL / "Champions/client/scripts/GLOBAL.as").read_text()
        compiler = shutil.which("g++") or shutil.which("clang++")
        if not compiler:
            raise unittest.SkipTest("A C++17 compiler is needed for the isolated arithmetic checks")
        cls.temp = tempfile.TemporaryDirectory(prefix="bym-inferno-loot-")
        path = pathlib.Path(cls.temp.name)
        source = (PRIVATE / "BYMSimulationInfernoMapLoot.inl").read_text()
        arithmetic = source[source.index("namespace BYMInfernoMapLoot"):source.index("void FBYMSimulation::FImpl::InfernoMapLootBuilding")]
        harness = """#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
using int64 = std::int64_t; using int32 = std::int32_t;
struct FMath {
template<class T> static T Max(T A,T B){return std::max(A,B);}
template<class T> static T Min(T A,T B){return std::min(A,B);}
template<class T> static T Clamp(T X,T A,T B){return std::clamp(X,A,B);}
};
""" + arithmetic + """
int main(int argc,char** argv) {
if(argc<4)return 2;
const std::string Kind(argv[1]);
const int64 A=std::strtoll(argv[2],nullptr,10),B=std::strtoll(argv[3],nullptr,10);
if(Kind=="bonus")std::cout<<BYMInfernoMapLoot::Bonus(A,static_cast<int32>(B));
else if(Kind=="strike")std::cout<<BYMInfernoMapLoot::StorageStrikeCredit(A,B!=0);
else if(Kind=="destroy"&&(argc==5||argc==6))std::cout<<BYMInfernoMapLoot::StorageDestroyedDebit(static_cast<int32>(A),static_cast<int32>(B),std::strtoll(argv[4],nullptr,10),argc==6&&std::strtoll(argv[5],nullptr,10)!=0);
else return 3;
}
"""
        cpp = path / "loot.cpp"
        cpp.write_text(harness)
        cls.exe = path / "loot"
        result = subprocess.run([compiler, "-std=c++17", "-Wall", "-Wextra", "-Werror", str(cpp), "-o", str(cls.exe)], capture_output=True, text=True)
        if result.returncode:
            raise AssertionError(result.stderr)

    @classmethod
    def tearDownClass(cls):
        if hasattr(cls, "temp"):
            cls.temp.cleanup()

    def native(self, *args):
        return int(subprocess.check_output([str(self.exe), *map(str, args)], text=True))

    def test_original_destroyed_and_surviving_hits_are_separate(self):
        damage = self.foundation.split("override public function modifyHealth", 1)[1].split("public function SetProps", 1)[0]
        self.assertLess(damage.index("this.Destroyed(param2 != null)"), damage.index("if (Boolean(param2) && !this._destroyed)"))
        self.assertIn("this.Loot(_stored.Get());", self.collector)
        self.assertIn("_stored.Add(int(-_loc2_));", self.collector)

    def test_original_wild_canonical_mode_and_storage_loss(self):
        self.assertIn("setMode(infernoToDefaultMode(baseMode));", self.mode)
        self.assertIn("case GLOBAL.e_BASE_MODE.IWMATTACK:", self.mode)
        self.assertIn("return GLOBAL.e_BASE_MODE.WMATTACK;", self.mode)
        self.assertIn('_loc2_ *= 0.9;', self.storage)
        self.assertIn('if (GLOBAL.mode == "wmattack")', self.storage)
        self.assertIn('_loc2_ = int(_loc2_ / 5);', self.storage)

    def test_native_partial_storage_rounding_and_wild_penalty(self):
        for debit, pvp, wild in [(0, 0, 0), (1, 0, 0), (6, 5, 1), (99, 89, 17), (500, 450, 90), (2000, 1800, 360)]:
            self.assertEqual(self.native("strike", debit, 0), pvp)
            self.assertEqual(self.native("strike", debit, 1), wild)

    def test_native_low_level_bonus_uses_frozen_level(self):
        self.assertIn("if (LOGIN._playerLevel < 20)", self.attack)
        self.assertIn("(20 - LOGIN._playerLevel) * 0.03", self.attack)
        for level, credit in [(0, 160), (1, 157), (5, 145), (19, 103), (20, 100), (99, 100)]:
            self.assertEqual(self.native("bonus", 100, level), credit)
        self.assertEqual(self.native("bonus", 90, 5), 130)

    def test_native_destruction_percent_caps_and_magma_ceiling(self):
        for literal in ("_LOOT_MAX_TH:Number = 10000000", "_LOOT_MAX_SILO:Number = 4000000", "_LOOT_PCT_TH:Number = 0.1", "_LOOT_PCT_BASE:Number = 0.04", "_LOOT_GOO_LIMITER:Number = 0.5"):
            self.assertIn(literal, self.storage)
        self.assertIn("_loc4_ = Math.ceil(_loc4_ * _LOOT_GOO_LIMITER);", self.storage)
        for kind, resource, balance, debit in [(14, 0, 10000, 1000), (14, 3, 10000, 500), (6, 0, 10000, 400), (6, 3, 10000, 200), (14, 3, 29, 1), (14, 3, 30, 2), (14, 0, 1000000000, 10000000), (14, 3, 1000000000, 5000000), (6, 0, 1000000000, 4000000), (6, 3, 1000000000, 2000000)]:
            self.assertEqual(self.native("destroy", kind, resource, balance), debit)

    def test_source_maproom_three_does_not_half_magma(self):
        self.assertIn("if (_loc3_ == 4 && !MapRoomManager.instance.isInMapRoom3)", self.storage)
        for kind, balance, debit in [(14, 10000, 1000), (6, 10000, 400), (14, 29, 2), (14, 30, 3), (14, 1000000000, 10000000), (6, 1000000000, 4000000)]:
            self.assertEqual(self.native("destroy", kind, 3, balance, 1), debit)
        self.assertEqual(self.native("destroy", 14, 0, 10000, 1), self.native("destroy", 14, 0, 10000, 0))


if __name__ == "__main__":
    unittest.main()
