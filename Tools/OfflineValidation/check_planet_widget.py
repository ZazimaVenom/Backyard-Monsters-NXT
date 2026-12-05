#!/usr/bin/env python3
"""Compile the complete production planet widget against a small test-only API.

Checks input mapping, state changes, finite geometry, UV/index bounds and source
paths. The substitute uses an identity transform, approximate font metrics and
simulated capture. Run Unreal for real Slate layout, focus, DPI and GPU output.
"""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
PLUGIN = HERE.parents[1] / "Plugins/BackyardMMO"
RUNTIME = PLUGIN / "Source/BackyardMMO"


def make_fixture(directory):
    world = json.loads((PLUGIN / "Content/Data/maproom-world.json").read_text(encoding="utf-8"))
    cells = {(c["x"], c["y"]): c for c in world["cells"]
             if 235 <= c["x"] <= 265 and 235 <= c["y"] <= 265}
    cx, cy = 250, 250
    adjacent = {(1, 0), (-1, 0), (-1, 1), (0, 1), (-1, -1), (0, -1)}
    visible = []
    for y in range(cy - 15, cy + 16):
        for x in range(cx - 15, cx + 16):
            cell = cells.get((x, y), dict(x=x, y=y, kind=100, terrain=0))
            cell["id"] = f"cell-{x}-{y}"
            if (x, y) == (cx, cy):
                cell.update(kind=101, level=38, range=5, owned=True, ownerId="self",
                            name="Home", fullyFortified=True, shieldUntil=900)
            elif (x - cx, y - cy) in adjacent:
                cell.update(kind=104, level=38, owned=True, ownerId="self", name="Fortification",
                            fortifiesParent=True, parentX=cx, parentY=cy)
            elif cell["kind"] == 104:
                cell.update(fortifiesParent=(x + y) % 4 == (cell["parentX"] + cell["parentY"]) % 4)
            elif cell["kind"] == 102:
                cell.update(name="Resource Outpost", range=1 + cell["level"] // 10)
            elif cell["kind"] == 103:
                cell.update(name="Stronghold", range=10)
            elif cell["kind"] == 1:
                cell.update(name="Wild Monsters")
            visible.append(cell)
    home = next(c for c in visible if c["x"] == cx and c["y"] == cy)
    snapshot = dict(available=True, participant=True, centerX=cx, centerY=cy, radius=15,
                    width=1500, height=500, now=100, homeX=cx, homeY=cy, homeCellId=home["id"],
                    cells=visible, selected=home, ownedCells=[home], selfId="self")
    (directory / "worldfixture.json").write_text(json.dumps(snapshot), encoding="utf-8")


def make_headers(directory):
    s = directory / "stubs"
    shutil.copytree(HERE / "Adapters", s)
    shutil.copyfile(HERE / "PlanetWidget/FakeSlate.h", s / "FakeSlate.h")
    for header in ("Fonts/SlateFontInfo.h", "InputCoreTypes.h", "Widgets/SLeafWidget.h",
                   "Fonts/FontMeasure.h", "Framework/Application/SlateApplication.h",
                   "Rendering/DrawElements.h", "Rendering/SlateRenderer.h",
                   "Rendering/RenderingCommon.h", "Rendering/SlateResourceHandle.h",
                   "Styling/CoreStyle.h", "Styling/SlateBrush.h"):
        path = s / header
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text('#pragma once\n#include "FakeSlate.h"\n')
    # Only the temporary adapter copy gains the three widget-only operations.
    core = s / "CoreMinimal.h"
    code = core.read_text()
    code = code.replace("struct FMath{", "struct FMath{ template<class T> static T Lerp(T a,T b,T t){return a+(b-a)*t;}")
    code = code.replace("static const FVector2D ZeroVector;", "static const FVector2D ZeroVector; FVector2D& operator-=(FVector2D r){X-=r.X;Y-=r.Y;return *this;}")
    code = code.replace("FString Mid(", "FString LeftChop(int32 c)const{return Left(std::max(0,Len()-c));} FString Mid(")
    core.write_text(code)
    return s


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxx", default=os.environ.get("CXX", "g++"))
    parser.add_argument("--sanitize", action="store_true")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="bym-widget-") as temp:
        directory = Path(temp)
        headers = make_headers(directory)
        make_fixture(directory)
        flags = ["-std=c++20", "-O1", "-Wall", "-Wextra", "-Werror", "-Wshadow",
                 "-Wno-unused-parameter", "-Wno-misleading-indentation", "-Wno-missing-field-initializers"]
        if args.sanitize:
            flags += ["-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer"]
        exe = directory / "check"
        subprocess.run([args.cxx, *flags, "-I"+str(headers), "-I"+str(RUNTIME / "Private"),
                        "-I"+str(RUNTIME / "Public"), str(HERE / "PlanetWidget/Check.cpp"),
                        "-o", str(exe)], check=True)
        env = dict(os.environ, BYM_OFFLINE_CONTENT=str(PLUGIN / "Content"), ASSETS=str(PLUGIN / "SourceAssets"))
        output = subprocess.check_output([str(exe)], cwd=directory, env=env, text=True)
        print(json.dumps({"result": "PASS", "output": output.splitlines(),
                          "asan_ubsan": args.sanitize, "scope": __doc__}, indent=2))


if __name__ == "__main__":
    main()
