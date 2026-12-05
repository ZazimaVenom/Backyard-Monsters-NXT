#!/usr/bin/env python3
"""Replay an idle, unshielded player's world using the production simulation.

    python Tools/OfflineValidation/benchmark_bot_raids.py --verify
    python Tools/OfflineValidation/benchmark_bot_raids.py --project-root /path/to/old/release

The optional --verify gate requires both a settled player defense and rival
ladder activity. Times are simulated seconds. Costs are for Tick and any rival
pump on this machine, excluding rendering, host IO and snapshot generation.
"""
from __future__ import annotations
import argparse
import concurrent.futures
import configparser
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

from benchmark_host_frames import input_files

HERE = Path(__file__).resolve().parent


def compile_benchmark(root, build, cxx, jobs):
    validation = root / "Tools/OfflineValidation"
    public = root / "Plugins/BackyardMMO/Source/BackyardMMO/Public"
    sources, _ = input_files(root)
    # Mirror the portable suite's settings adapter and apply the selected
    # release's numeric/boolean overrides (including its rival scheduler).
    config = configparser.ConfigParser(strict=False, interpolation=None)
    config.read(root / "Config/DefaultGame.ini", encoding="utf-8-sig")
    overrides = config["/Script/BackyardMMO.BYMSettings"]
    fields = []
    for kind, key, value in re.findall(r"^\s*(FString|int32|float|bool)\s+(\w+)\s*=\s*([^;]+);",
                                       (public / "BYMSettings.h").read_text(encoding="utf-8"), re.M):
        if key in overrides and kind != "FString":
            if kind == "int32":
                value = str(overrides.getint(key))
            elif kind == "float":
                value = repr(overrides.getfloat(key)) + "f"
            else:
                value = str(overrides.getboolean(key)).lower()
        fields.append(f"{kind} {key} = {value};")
    (build / "BYMSettings.h").write_text(
        '#pragma once\n#include "CoreMinimal.h"\nstruct UBYMSettings {\n' + "\n".join(fields) + '\n};\n'
        'template<class T>T* GetMutableDefault(){static T Value;return &Value;}\n'
        'template<class T>const T* GetDefault(){return GetMutableDefault<T>();}\n', encoding="utf-8")
    pump = "PumpRivals(" in (public / "BYMSimulation.h").read_text(encoding="utf-8")
    flags = ["-std=c++17", "-O1", "-I" + str(build), "-I" + str(validation / "Adapters"),
             "-I" + str(public), f"-DBYM_HAS_RIVAL_PUMP={int(pump)}"]

    def compile_one(src):
        obj = build / (src.name + ".o")
        subprocess.run([cxx, *flags, "-c", str(src), "-o", str(obj)], check=True)
        return str(obj)

    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as pool:
        objects = list(pool.map(compile_one, sources + [HERE / "BotRaidBenchmark.cpp"]))
    exe = build / ("raids.exe" if os.name == "nt" else "raids")
    subprocess.run([cxx, *objects, "-lz", "-o", str(exe)], check=True)
    return exe, pump


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--project-root", type=Path, default=HERE.parents[1])
    parser.add_argument("--seconds", type=int, default=600)
    parser.add_argument("--rivals", type=int, default=5000)
    parser.add_argument("--town-hall", type=int, choices=(1, 2, 3), default=3)
    parser.add_argument("--cxx", default=os.environ.get("CXX", "g++"))
    parser.add_argument("--jobs", type=int, default=2)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--verify", action="store_true", help="Fail if either type of raid never settled")
    args = parser.parse_args()
    if not 1 <= args.seconds <= 86400 or not 1 <= args.rivals <= 10000 or args.jobs < 1:
        parser.error("Use 1–86400 seconds, 1–10000 rivals and at least one build job")
    root = args.project_root.resolve()
    with tempfile.TemporaryDirectory(prefix="bym-raids-") as tmp:
        exe, pump = compile_benchmark(root, Path(tmp), args.cxx, args.jobs)
        env = dict(os.environ, BYM_OFFLINE_CONTENT=str(root / "Plugins/BackyardMMO/Content"),
                   MALLOC_ARENA_MAX="1", MALLOC_TRIM_THRESHOLD_="262144")
        result = subprocess.check_output([str(exe), str(args.seconds), str(args.rivals), str(args.town_hall)],
                                         text=True, env=env)
    report = json.loads(result)
    report["foreground_rival_pump"] = pump
    for key in ("first_raid_s", "first_player_defense_s"):
        if report[key] < 0:
            report[key] = None
    text = json.dumps(report, indent=2) + "\n"
    print(text, end="")
    if args.output:
        args.output.write_text(text, encoding="utf-8")
    if args.verify and not (report["player_results"] and report["first_wave_troops"] and
                            report["settled_raids"] > report["player_results"] and report["bots_with_positive_rp"]):
        raise SystemExit("Expected a deployed, settled player defense and settled rival ladder activity")


if __name__ == "__main__":
    main()
