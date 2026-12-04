"""Compile the production neighbour time rules and check retained source evidence.

These are focused arithmetic/source checks. The separate Unreal automation tests
exercise the actual simulation's admission, reload and pair history integration.
"""
import datetime
import os
import pathlib
import shutil
import subprocess
import tempfile
import unittest
from zoneinfo import ZoneInfo

ROOT = pathlib.Path(__file__).resolve().parents[1]
PRIVATE = ROOT / "Plugins/BackyardMMO/Source/BackyardMMO/Private"
ORIGINAL = ROOT / "Plugins/BackyardMMO/Content/Data/Original/InfernoMap/server/src"


class InfernoNeighbourSourceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.config = (ORIGINAL / "config/NeighbourConfig.ts").read_text()
        cls.history = (ORIGINAL / "services/maproom/attackHistory.ts").read_text()
        cls.controller = (ORIGINAL / "controllers/maproom/getNeighbours.ts").read_text()
        cls.attack = (ORIGINAL / "controllers/base/load/modes/infernoModeAttack.ts").read_text()
        compiler = shutil.which("g++") or shutil.which("clang++")
        if not compiler:
            raise unittest.SkipTest("A C++17 compiler is required for isolated neighbour time checks")
        cls.temp = tempfile.TemporaryDirectory(prefix="bym-neighbour-time-")
        directory = pathlib.Path(cls.temp.name)
        production = (PRIVATE / "BYMSimulationInfernoNeighbours.inl").read_text()
        rules = production[production.index("namespace BYMInfernoNeighbours"):production.index("bool FBYMSimulation::FImpl::InfernoNeighbourPairHidden")]
        cpp = directory / "neighbours.cpp"
        cpp.write_text("""#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <string>
using int32=std::int32_t;
struct FMath { template<class T> static T Min(T A,T B){return std::min(A,B);} };
""" + rules + """
int main(int argc,char**argv){
if(argc!=5)return 2;
const std::string K(argv[1]);
const double A=std::strtod(argv[2],nullptr),B=std::strtod(argv[3],nullptr),C=std::strtod(argv[4],nullptr);
using namespace BYMInfernoNeighbours;
std::cout<<std::setprecision(17);
if(K=="recent")std::cout<<Recent(A,B);
else if(K=="hidden")std::cout<<Hidden(static_cast<int32>(A),B,C);
else if(K=="active")std::cout<<Active(A,B);
else if(K=="refresh")std::cout<<RefreshDue(A,static_cast<int32>(B),C);
else if(K=="count")std::cout<<CountOnAttack(static_cast<int32>(A),B,C);
else if(K=="midnight")std::cout<<LocalDayStart(A);
else return 3;
}
""")
        cls.exe = directory / "neighbours"
        result = subprocess.run([compiler, "-std=c++17", "-Wall", "-Wextra", "-Werror", str(cpp), "-o", str(cls.exe)], capture_output=True, text=True)
        if result.returncode:
            raise AssertionError(result.stderr)

    @classmethod
    def tearDownClass(cls):
        if hasattr(cls, "temp"):
            cls.temp.cleanup()

    def native(self, kind, a, b=0, c=0, timezone="UTC"):
        env = {**os.environ, "TZ": timezone}
        return float(subprocess.check_output([str(self.exe), kind, str(a), str(b), str(c)], text=True, env=env))

    def test_source_constants_distinguish_inactivity_from_exclusion(self):
        for declaration in ("NEIGHBOUR_INACTIVE_DAYS = 30", "DAILY_ATTACK_LIMIT = 10", "ATTACK_LIMIT_EXCLUSION_DAYS = 14", "REVENGE_WINDOW_DAYS = 14", "NEIGHBOUR_REFRESH_HOURS = 24", "NEIGHBOUR_TARGET = 40", "NEIGHBOUR_SOFT_CAP = 50"):
            self.assertIn(declaration, self.config)
        self.assertIn("RETRY_CACHE_MINUTES = 30", self.controller)
        self.assertIn("cache.neighbors.length < 10", self.controller)

    def test_directed_count_is_written_on_attack_start_and_not_expired_at_midnight(self):
        self.assertIn("await recordAttack(user.userid, defender.userid, BaseType.INFERNO, permission)", self.attack)
        self.assertIn("todayStart.setHours(0, 0, 0, 0)", self.history)
        self.assertIn("attacks_today = isFirstToday ? 1 : neighbourAttack.attacks_today + 1", self.history)
        self.assertIn("attacks_today >= DAILY_ATTACK_LIMIT && last_attack_at >= exclusionStart", self.history)

    def test_fourteen_day_inclusive_pair_window(self):
        last = 1_800_000_000
        end = last + 14 * 86400
        self.assertEqual(self.native("hidden", 9, last, end), 0)
        self.assertEqual(self.native("hidden", 10, last, end), 1)
        self.assertEqual(self.native("hidden", 10, last, end + .01), 0)
        self.assertEqual(self.native("recent", last, end), 1)
        self.assertEqual(self.native("recent", last, end + .01), 0)
        self.assertEqual(self.native("recent", 0, 1), 0)

    def test_thirty_day_activity_and_strict_refresh_boundaries(self):
        last = 1_800_000_000
        self.assertEqual(self.native("active", last, last + 30 * 86400), 1)
        self.assertEqual(self.native("active", last, last + 30 * 86400 + .01), 0)
        for count, seconds in ((0, 1800), (9, 1800), (10, 86400), (180, 86400)):
            self.assertEqual(self.native("refresh", last, count, last + seconds), 0)
            self.assertEqual(self.native("refresh", last, count, last + seconds + .01), 1)
        self.assertEqual(self.native("refresh", 0, 180, last), 1)

    def test_midnight_uses_host_calendar_and_preserves_count_until_next_attack(self):
        zone = "Australia/Sydney"
        previous = datetime.datetime(2026, 12, 4, 23, 59, 59, tzinfo=ZoneInfo(zone)).timestamp()
        midnight = previous + 1
        self.assertEqual(self.native("count", 9, previous - 1, previous, timezone=zone), 10)
        self.assertEqual(self.native("count", 10, previous, midnight, timezone=zone), 1)
        self.assertEqual(self.native("midnight", midnight + 12345, timezone=zone), midnight)
        self.assertEqual(self.native("hidden", 10, previous, midnight + 86400, timezone=zone), 1)

    def test_daylight_saving_midnight_is_not_fixed_86400_second_bucket(self):
        zone = "America/New_York"
        start = datetime.datetime(2026, 3, 8, 0, 0, tzinfo=ZoneInfo(zone)).timestamp()
        next_start = datetime.datetime(2026, 3, 9, 0, 0, tzinfo=ZoneInfo(zone)).timestamp()
        self.assertEqual(next_start - start, 23 * 3600)
        self.assertEqual(self.native("midnight", next_start - 1, timezone=zone), start)
        self.assertEqual(self.native("count", 9, start + 1, next_start - 1, timezone=zone), 10)
        self.assertEqual(self.native("count", 10, next_start - 1, next_start, timezone=zone), 1)

    def test_retaliation_credits_have_no_time_expiry_in_source(self):
        getter = self.history.split("export const getRetaliationsOwed", 1)[1].split("export const getRecentOpponentIds", 1)[0]
        self.assertNotIn("last_attack_at", getter)
        self.assertIn("return incomingAttack.retaliations_owed", getter)
        self.assertIn("last_attack_at: { $gte: cutoff }", self.history)


if __name__ == "__main__":
    unittest.main()
