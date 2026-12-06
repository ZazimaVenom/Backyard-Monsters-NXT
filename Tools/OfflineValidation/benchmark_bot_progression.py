#!/usr/bin/env python3
"""Run a fresh, mixed rival population through the actual authority loop.

    python Tools/OfflineValidation/benchmark_bot_progression.py --verify
    python Tools/OfflineValidation/benchmark_bot_progression.py --hours 24 --project-root ../old
    python Tools/OfflineValidation/benchmark_bot_progression.py --withdrawal --verify

Requires Python 3.9+, a C++17 compiler and zlib, as for the raid benchmark.
Uses the selected project's default settings and original costs/timers. Only
population is scaled down for the soak. Observations are snapshots, not a
record of every command. A moving, upgraded or repaired starter structure
keeps its identity. A trap is explicitly excluded from visible expansion.

The separate --withdrawal check uses one regular rival and a human control
against identical newly built defenses. Fixture commands pay for two Pokeys
and deploy one. Rival decisions are deferred during setup only. After launch,
normal AI and combat updates run until a defense win or the battle deadline.
"""
from __future__ import annotations

import argparse
from collections import Counter
import json
import os
from pathlib import Path
import statistics
import subprocess
import tempfile

from benchmark_bot_raids import compile_benchmark
from benchmark_host_frames import input_files

HERE = Path(__file__).resolve().parent
TRAPS = {24, 117}  # BYMTrapRules::IsTrap
COLLECTORS = {1, 2, 3, 4}
STARTER = sorted([14, 15, 5, 6, 13, 8, 1, 2, 3, 4, 20])


def compile_probe(root, build, cxx, jobs, withdrawal=False):
    # Reuse the raid benchmark's config-aware production objects. Exactly
    # one main is linked here, with the same public header and adapters.
    _, pump = compile_benchmark(root, build, cxx, jobs)
    if not pump:
        raise ValueError("The host frame path requires v0.4.2 or later")
    sources, _ = input_files(root)
    objects = [str(build / (src.name + ".o")) for src in sources]
    source = "BotWithdrawalBenchmark.cpp" if withdrawal else "BotProgressionBenchmark.cpp"
    exe = build / ("progress.exe" if os.name == "nt" else "progress")
    subprocess.run([cxx, "-std=c++17", "-O1", "-I" + str(build),
                    "-I" + str(root / "Tools/OfflineValidation/Adapters"),
                    "-I" + str(root / "Plugins/BackyardMMO/Source/BackyardMMO/Public"),
                    str(HERE / source), *objects, "-lz", "-o", str(exe)],
                   check=True)
    return exe


def starter_shape(yard):
    return (sorted(b["type"] for b in yard["buildings"]) == STARTER and
            all(b["targetLevel"] == b["level"] == 1 for b in yard["buildings"]))


def trained(yard):
    return sum(yard["army"].values()) > 0 or bool(yard["training"])


def summarize(lines, rivals, types):
    samples, initial, beginners = [], {}, set()
    for line in lines:
        raw = json.loads(line)
        yards = {y["id"]: y for y in raw["yards"]}
        if len(yards) != rivals or any(not y["bot"] for y in yards.values()):
            raise ValueError("Unexpected population")
        if not samples:
            if raw["seconds"] != 0 or any(not starter_shape(y) or y["army"] or y["training"]
                                          for y in yards.values()):
                raise ValueError("Not a fresh world")
            initial = {i: {b["id"] for b in y["buildings"]} for i, y in yards.items()}
            beginners = {i for i, y in yards.items() if y.get("beginnerVersion")}
            if not beginners or len(beginners) == rivals:
                raise ValueError("Select settings with both regular and beginner rivals")
        if yards.keys() != initial.keys() or beginners != {i for i, y in yards.items() if y.get("beginnerVersion")}:
            raise ValueError("World roster or beginner membership changed")
        for i in beginners:
            y = yards[i]
            if (not starter_shape(y) or {b["id"] for b in y["buildings"]} != initial[i] or
                    y["monsterLevels"] != {"C1": 1} or set(y["army"]) - {"C1"} or
                    any(t["type"] != "C1" for t in y["training"]) or y["earnedExperience"] or
                    y["monsterUnlock"] or y["monsterResearch"] or 2 in y["missions"]["states"].values() or
                    any(y["economy"][k] for k in ("purchasedWorkers", "expansionLevel", "packingLevel"))):
                raise ValueError("A beginner expanded or progressed")
        regular = [y for i, y in yards.items() if i not in beginners]
        new = [(y["id"], b) for y in regular for b in y["buildings"]
               if b["id"] not in initial[y["id"]]]
        completed = [(i, b) for i, b in new if b["level"] > 0 and b["type"] not in TRAPS]
        counts = Counter(types[b["type"]] for _, b in completed)
        halls = Counter(next(b["level"] for b in y["buildings"] if b["type"] == 14) for y in regular)
        samples.append({
            "seconds": raw["seconds"],
            "min_regular_decisions": min(y["decisions"] for y in regular),
            "regular_with_collection": sum(y["missions"]["stats"].get("singleclickbank", 0) > 0
                                           for y in regular),
            "regular_with_paid_workers": sum(y["economy"]["purchasedWorkers"] > 0 for y in regular),
            "regular_with_mushrooms_picked": sum(y["economy"]["mushroomsPicked"] > 0 for y in regular),
            "regular_with_new_visible_building": len({i for i, _ in completed}),
            "regular_with_new_collector": len({i for i, b in completed if b["type"] in COLLECTORS}),
            "new_visible_completed": len(completed),
            "new_visible_under_construction": sum(b["level"] == 0 and b["type"] not in TRAPS for _, b in new),
            "completed_by_building": dict(sorted(counts.items())),
            "traps_present": sum(b["type"] in TRAPS for _, b in new),
            "regular_with_nontrap_upgrade": sum(any(b["level"] > 1 and b["type"] not in TRAPS
                                                     for b in y["buildings"]) for y in regular),
            "regular_town_halls": dict(sorted(halls.items())),
            "regular_with_extra_species": sum(len(y["monsterLevels"]) > 1 for y in regular),
            "regular_with_researched_species": sum(any(v > 1 for v in y["monsterLevels"].values()) for y in regular),
            "regular_with_mission_claims": sum(2 in y["missions"]["states"].values() for y in regular),
            "regular_with_stock_or_queue": sum(trained(y) for y in regular),
            "beginners_with_stock_or_queue": sum(trained(yards[i]) for i in beginners),
            "regular_with_battle_result": sum(bool(y["wins"] or y["losses"]) for y in regular),
            "wins": sum(y["wins"] for y in yards.values()),
            "losses": sum(y["losses"] for y in yards.values()),
            "peak_concurrent_battles": raw["peak_battles"],
            "regular_median_balances": {k: statistics.median(y["resources"][k] for y in regular)
                                        for k in ("twigs", "pebbles", "putty", "goo")},
        })
    if not samples:
        raise ValueError("No world samples")
    return {"regular_rivals": rivals - len(beginners), "beginner_rivals": len(beginners),
            "beginner_profiles_intact": True, "first_raid_seconds": raw["first_raid_s"],
            "scope": "Portable production simulation. Fresh yards, unchanged costs, no manual commands. "
                     "Counts of new visible buildings exclude all starter IDs, traps and pending work.",
            "samples": samples}


def verify(report):
    last = report["samples"][-1]
    if not (last["regular_with_new_visible_building"] == report["regular_rivals"] and
            last["regular_with_collection"] == report["regular_rivals"] and
            last["regular_with_nontrap_upgrade"] and last["regular_with_battle_result"] and
            last["regular_with_mission_claims"] and last["regular_with_new_collector"] and
            any(s["regular_with_stock_or_queue"] and s["beginners_with_stock_or_queue"]
                for s in report["samples"])):
        raise SystemExit("Expected visible expansion by every regular rival, plus collection infrastructure, "
                         "upgrades, mission claims, training and settled raids in this population")


def verify_withdrawal(report):
    bot, human = report["rival_attack"], report["human_attack"]
    if not (bot["first_empty_s"] == human["first_empty_s"] and
            bot["unused_reserve"] == human["unused_reserve"] == 1 and
            bot["empty_active_s"] <= 2.0 and bot["settled_s"] < bot["deadline_s"] and
            human["settled_s"] == human["deadline_s"] and human["empty_active_s"] > 2.0):
        raise SystemExit("Expected a prompt AI withdrawal while preserving the human deployment window")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--project-root", type=Path, default=HERE.parents[1])
    parser.add_argument("--hours", type=int, default=6)
    parser.add_argument("--rivals", type=int, default=20)
    parser.add_argument("--jobs", type=int, default=2)
    parser.add_argument("--cxx", default=os.environ.get("CXX", "g++"))
    parser.add_argument("--verify", action="store_true")
    parser.add_argument("--withdrawal", action="store_true",
                        help="Run the controlled defense comparison instead of the population soak")
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    if not 2 <= args.rivals <= 200 or not 1 <= args.hours <= 168 or args.jobs < 1:
        parser.error("Use 2–200 rivals, 1–168 hours and at least one build job")
    root = args.project_root.resolve()
    content = root / "Plugins/BackyardMMO/Content"
    with tempfile.TemporaryDirectory(prefix="bym-progress-") as tmp:
        exe = compile_probe(root, Path(tmp), args.cxx, args.jobs, args.withdrawal)
        env = dict(os.environ, BYM_OFFLINE_CONTENT=str(content))
        if args.withdrawal:
            report = json.loads(subprocess.check_output([str(exe)], text=True, env=env))
        else:
            catalog = json.loads((content / "Data/catalog.json").read_text(encoding="utf-8-sig"))
            types = {b["id"]: b["name"] for b in catalog["buildings"]}
            with subprocess.Popen([str(exe), str(args.rivals), str(args.hours)], text=True,
                                  env=env, stdout=subprocess.PIPE) as process:
                report = summarize(process.stdout, args.rivals, types)
            if process.returncode or report["samples"][-1]["seconds"] != args.hours * 3600:
                raise SystemExit("Incomplete benchmark")
    text = json.dumps(report, indent=2) + "\n"
    print(text, end="")
    if args.output:
        args.output.write_text(text, encoding="utf-8")
    if args.verify:
        if args.withdrawal:
            verify_withdrawal(report)
        else:
            verify(report)


if __name__ == "__main__":
    main()
