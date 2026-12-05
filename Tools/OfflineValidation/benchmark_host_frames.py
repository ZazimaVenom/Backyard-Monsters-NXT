#!/usr/bin/env python3
"""Measure production Tick and yard/invasion snapshots through the offline adapters.

Run from the release project. Use --project-root /path/to/other/release to
measure that source with the exact same fixture. Optional test tool only.
"""
from __future__ import annotations
import argparse
import ast
from collections import defaultdict
import concurrent.futures
import hashlib
import json
import math
import os
from pathlib import Path
import re
import shutil
import statistics
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent


def digest(path):
    h = hashlib.sha256()
    with path.open("rb") as stream:
        for part in iter(lambda: stream.read(1024 * 1024), b""):
            h.update(part)
    return h.hexdigest()


def input_files(root):
    validation = root / "Tools/OfflineValidation"
    module = root / "Plugins/BackyardMMO/Source/BackyardMMO"
    # Share the portable suite's production unit list. No test body is required.
    tree = ast.parse((validation / "run.py").read_text(encoding="utf-8"))
    production = next(ast.literal_eval(node.value) for node in tree.body
                      if isinstance(node, ast.Assign) and isinstance(node.targets[0], ast.Name)
                      and node.targets[0].id == "PRODUCTION")
    sources = [module / "Private" / name for name in production]
    deps = set(sources)
    pending = list(sources)
    while pending:
        src = pending.pop()
        for name in re.findall(r'^\s*#include\s+"([^"]+)"', src.read_text(encoding="utf-8"), re.M):
            for directory in (src.parent, validation / "Adapters", module / "Public", module / "Private"):
                item = (directory / name).resolve()
                if item.is_file():
                    if item not in deps:
                        deps.add(item)
                        pending.append(item)
                    break
    deps.add(module / "Public/BYMSettings.h")
    deps.add(validation / "run.py")
    deps.update((root / "Plugins/BackyardMMO/Content/Data").glob("*.json"))
    deps.update(p for p in (validation / "Adapters").rglob("*") if p.is_file())
    return sources, sorted(deps)


def compile_benchmark(root, build, args, sources):
    validation = root / "Tools/OfflineValidation"
    public = root / "Plugins/BackyardMMO/Source/BackyardMMO/Public"
    fields = re.findall(r"^\s*((?:FString|int32|float|bool)\s+\w+\s*=\s*[^;]+;)",
                        (public / "BYMSettings.h").read_text(encoding="utf-8"), re.M)
    (build / "BYMSettings.h").write_text(
        '#pragma once\n#include "CoreMinimal.h"\nstruct UBYMSettings {\n' + "\n".join(fields) + '\n};\n'
        'template<class T>T* GetMutableDefault(){static T Value;return &Value;}\n'
        'template<class T>const T* GetDefault(){return GetMutableDefault<T>();}\n', encoding="utf-8")
    direct = "SnapshotObject(" in (public / "BYMSimulation.h").read_text(encoding="utf-8")
    flags = ["-std=c++17", "-O1", "-I" + str(build), "-I" + str(validation / "Adapters"),
             "-I" + str(public), "-DBYM_BENCH_OBJECT=" + str(int(direct))]

    def compile_one(src):
        obj = build / (src.name + ".o")
        subprocess.run([args.cxx, *flags, "-c", str(src), "-o", str(obj)], check=True)
        return str(obj)

    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        objects = list(pool.map(compile_one, sources + [HERE / "HostFrameBenchmark.cpp"]))
    exe = build / ("benchmark.exe" if os.name == "nt" else "benchmark")
    subprocess.run([args.cxx, *objects, "-lz", "-o", str(exe)], check=True)
    return exe, direct


def distribution(samples):
    values = sorted(samples)
    return {"n": len(values), "median": round(statistics.median(values), 6),
            "p95": values[math.ceil(.95 * len(values)) - 1], "max": values[-1]}


def summarize(lines, seconds, direct):
    metrics = defaultdict(dict)
    for line in lines.splitlines():
        case, step, phase, cpu, wall = line.split()
        sample = int(step)
        key = case, phase
        if sample in metrics[key]:
            raise ValueError("Duplicate measurement")
        metrics[key][sample] = (float(cpu), float(wall))
    report = {}
    for case, count in [("yard", seconds), ("invasion", seconds * 10)]:
        for phase in ["tick", "object"] if direct else ["tick", "snapshot", "parse"]:
            stride = 1 if phase == "tick" else 2
            if set(metrics[case, phase]) != set(range(stride, count + 1, stride)):
                raise ValueError(f"Incomplete {case} {phase} measurements")
        if not direct:
            for step, value in metrics[case, "snapshot"].items():
                metrics[case, "snapshot_plus_parse"][step] = tuple(
                    round(a+b, 6) for a,b in zip(value, metrics[case, "parse"][step]))
        report[case] = {phase: {"cpu_ms": distribution(v[0] for v in values.values()),
                                "wall_ms": distribution(v[1] for v in values.values())}
                        for (mode, phase), values in metrics.items() if mode == case}
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--project-root", type=Path, default=HERE.parents[1])
    parser.add_argument("--rivals", type=int, default=5000)
    parser.add_argument("--seconds", type=int, default=40, help="Even number from 2 to 40, per mode")
    parser.add_argument("--jobs", type=int, default=2)
    parser.add_argument("--cxx", default=os.environ.get("CXX", "g++"))
    parser.add_argument("--output", type=Path)
    parser.add_argument("--snapshot-output", type=Path, help="Keep generated synthetic fixture snapshots as JSON Lines")
    args = parser.parse_args()
    if args.seconds not in range(2, 41, 2) or not 0 <= args.rivals <= 10000 or args.jobs < 1:
        parser.error("Invalid duration, population or job count")
    root = args.project_root.resolve()
    sources, deps = input_files(root)

    def fingerprint():
        h = hashlib.sha256()
        for p in deps:
            h.update((p.relative_to(root).as_posix() + "\0" + digest(p) + "\n").encode())
        return h.hexdigest()

    report = {"compiler": subprocess.check_output([args.cxx, "--version"], text=True).splitlines()[0],
              "flags": "-std=c++17 -O1", "rivals": args.rivals, "simulated_seconds_per_case": args.seconds,
              "source_and_data_sha256": fingerprint(), "fixture_sha256": digest(HERE / "HostFrameBenchmark.cpp"),
              "runner_sha256": digest(Path(__file__)),
              "scope": "Portable single-process simulation with test-only Unreal adapters and deterministic clocks. "
                       "One online account and an offline rival. Starter yard at 1 Hz and 10 deployed Pokeys against "
                       "a real starter yard at 10 Hz. Snapshot every second tick. CPU and wall milliseconds per call. "
                       "Serialized mode adds the cost of one JSON parse to reconstruct a usable object. Direct mode "
                       "validates serialized output outside the timed interval. Startup, host metadata, networking, "
                       "enrichment, controller, rendering and frame rate are excluded."}
    with tempfile.TemporaryDirectory(prefix="bym-host-frames-") as tmp:
        build = Path(tmp)
        exe, direct = compile_benchmark(root, build, args, sources)
        archive = build / "sample.jsonl"
        env = dict(os.environ, BYM_OFFLINE_CONTENT=str(root / "Plugins/BackyardMMO/Content"))
        for delivery in (["serialized", "direct"] if direct else ["serialized"]):
            proc = subprocess.run([str(exe), str(args.seconds), str(args.rivals), str(archive), delivery],
                                  stdout=subprocess.PIPE, text=True, env=env, check=True)
            report[delivery] = summarize(proc.stdout, args.seconds, delivery=="direct")
            with archive.open("rb") as stream:
                count = 0
                canonical = hashlib.sha256()
                for row in stream:
                    snapshot = json.loads(row)
                    version = snapshot.pop("runtimeVersion")
                    if version != report.setdefault("runtime_version", version):
                        raise ValueError("Inconsistent runtime version")
                    canonical.update((json.dumps(snapshot, sort_keys=True, separators=(",",":")) + "\n").encode())
                    count += 1
                report["canonical_sha256_excluding_runtime_version"] = canonical.hexdigest()
            if count != args.seconds * 11 // 2:
                raise ValueError("Incomplete frame archive")
            output_hash = digest(archive)
            if output_hash != report.setdefault("snapshot_stream_sha256", output_hash):
                raise ValueError("Serialized and object snapshots differ")
            report["snapshots_per_delivery"] = count
        if report["source_and_data_sha256"] != fingerprint():
            raise ValueError("Simulation inputs changed during benchmark, repeat with stable inputs")
        if args.snapshot_output:
            shutil.copyfile(archive, args.snapshot_output)
    report["result"] = "PASS"
    text = json.dumps(report,indent=2) + "\n"
    if args.output:
        args.output.write_text(text,encoding="utf-8")
    print(text,end="")


if __name__ == "__main__":
    main()
