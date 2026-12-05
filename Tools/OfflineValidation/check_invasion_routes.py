#!/usr/bin/env python3
"""Exercise a 100-Pokey invasion with the portable C++ simulation.

Run from the project root on Linux with GCC and zlib. Use --baseline /path/to/v0.4.0
to compare every save against another extracted project. Without --baseline only
the current source is measured. Timing is diagnostic and has no pass threshold.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import statistics
import subprocess
import tempfile
from run import ROOT, ADAPTERS, PRODUCTION

HERE = Path(__file__).resolve().parent
CASE = HERE / "InvasionRoutes.cpp"


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def build(cxx, project, work):
    src = project / "Plugins/BackyardMMO/Source/BackyardMMO"
    settings = (src / "Public/BYMSettings.h").read_text(encoding="utf-8")
    fields = re.findall(r"^\s*((?:FString|int32|float|bool)\s+\w+\s*=\s*[^;]+;)", settings, re.MULTILINE)
    if not fields:
        raise RuntimeError("Could not read production settings")
    work.mkdir()
    (work / "BYMSettings.h").write_text(
        '#pragma once\n#include "CoreMinimal.h"\nstruct UBYMSettings {\n' + '\n'.join(fields) + '\n};\n'
        + 'template<class T>T* GetMutableDefault(){static T Value;return &Value;}\n'
        + 'template<class T>const T* GetDefault(){return GetMutableDefault<T>();}\n', encoding="utf-8")
    exe = work / "invasion"
    subprocess.run([cxx, "-O1", "-fno-omit-frame-pointer", "-std=c++17", "-I" + str(work),
                    "-I" + str(ADAPTERS), "-I" + str(src / "Public"), "-I" + str(src / "Private/Tests"),
                    str(CASE), *(str(src / "Private" / name) for name in PRODUCTION), "-lz", "-o", str(exe)],
                   check=True)
    return exe


def stats(samples):
    ordered = sorted(samples)
    return {
        "mean_ms": round(statistics.mean(samples), 6),
        "median_ms": round(statistics.median(samples), 6),
        "p95_ms": ordered[284],  # nearest rank of 300 samples
        "p99_ms": ordered[296],
        "max_ms": ordered[-1],
        "over_60fps_frame_budget": sum(t > 1000 / 60 for t in samples),
    }


def summarize(times, states):
    values = [tuple(map(float, line.split())) for line in times.read_text().splitlines()]
    if len(values) != 300 or any(len(row) != 2 for row in values):
        raise RuntimeError("Expected 300 timed steps")
    with states.open("rb") as stream:
        if sum(1 for _ in stream) != 300:
            raise RuntimeError("Expected 300 world saves")
    cpu, elapsed = zip(*values)
    return {"cpu": stats(cpu), "elapsed": stats(elapsed), "world_save_stream_sha256": sha(states)}


def report(cxx, results):
    return {
        "result": "PASS",
        "compiler": subprocess.check_output([cxx, "--version"], text=True).splitlines()[0],
        "fixture": "Two starter yards, no rivals. The test save gives the attacker level 5 Flinger, level 7 Housing and 100 Pokeys. Normal invasion and deploy commands send all 100 to one corner. The defender retains all 11 starter buildings. One run per yard size.",
        "measurement": "300 successive 100 ms game steps per yard. std::clock measures single-process CPU time on Linux. steady_clock measures wall time including scheduling. Only simulation Tick is timed. World save generation is outside each interval. Percentiles use nearest rank. Timing varies with hardware and load.",
        "scope": "Portable C++ runtime with test-only Unreal API substitutes. No engine, rendering, HUD, networking or performance guarantee. The 16.67 ms comparison is a frame budget reference, not a frame rate measurement.",
        "fixture_sha256": sha(CASE),
        "cases": results,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--baseline", type=Path, help="Extracted baseline project root with Plugins and Content")
    parser.add_argument("--cxx", default=os.environ.get("CXX", "g++"))
    args = parser.parse_args()
    projects = {"baseline": args.baseline.resolve()} if args.baseline else {}
    projects["current"] = ROOT
    results = {}
    with tempfile.TemporaryDirectory(prefix="bym-invasion-") as temp:
        workspace = Path(temp)
        for name, project in projects.items():
            exe = build(args.cxx, project, workspace / name)
            env = dict(os.environ, BYM_OFFLINE_CONTENT=str(project / "Plugins/BackyardMMO/Content"))
            for height in (100, 40):
                states = exe.parent / f"{height}.jsonl"
                times = exe.parent / f"{height}.times"
                with times.open("w") as output:
                    subprocess.run([str(exe), str(height), str(states)], stdout=output, env=env, check=True)
                case = results.setdefault(f"{height * 5 // 4}x{height}", {})
                case[name] = summarize(times, states)
                if name == "current" and args.baseline:
                    if states.read_bytes() != (workspace / "baseline" / states.name).read_bytes():
                        raise RuntimeError(f"World save mismatch for yard height {height}")
                    case["identical_world_saves"] = 300
    print(json.dumps(report(args.cxx, results), indent=2))


if __name__ == "__main__":
    main()
