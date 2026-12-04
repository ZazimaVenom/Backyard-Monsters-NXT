#!/usr/bin/env python3
"""Extract the supplied Inferno emergence, Descent and starting-yard rules.

Reads restricted literals; never executes the Flash/TypeScript source. Does not
rewrite the shared asset manifest or catalog (prepare_inferno_presentation owns art).
"""
from __future__ import annotations
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil

REFERENCES = (
    "client/scripts/INFERNO_EMERGENCE_EVENT.as",
    "client/scripts/INFERNO_EMERGENCE_POPUPS.as",
    "client/scripts/INFERNO_PORTAL_ATTACK.as",
    "client/scripts/INFERNOPORTAL.as",
    "client/scripts/INFERNO_DESCENT_POPUPS.as",
    "client/scripts/MAPROOM_DESCENT.as",
    "client/scripts/INFERNOYARDPROPS.as",
    "client/scripts/BASE.as",
    "client/scripts/BUILDING14.as",
    "client/scripts/com/monsters/ai/WMBASE.as",
    "client/scripts/HOUSINGBUNKER.as",
    "client/scripts/HOUSING.as",
    "client/scripts/BRESOURCE.as",
    "client/scripts/QUEUE.as",
    "client/scripts/STORE.as",
    "client/scripts/MUSHROOMS.as",
    "client/scripts/WMATTACK.as",
    "client/scripts/CREEPS.as",
    "client/scripts/com/monsters/monsters/creeps/CreepBase.as",
    "client/scripts/com/monsters/maproom_inferno/DescentMonsterBase.as",
    "server/src/database/models/save.model.ts",
    "server/src/controllers/base/load/modes/infernoModeDescent.ts",
    "server/src/controllers/base/load/modes/infernoModeBuild.ts",
    "server/src/services/maproom/inferno/scaledInfernoTribes.ts",
    "server/src/game-data/tribes/inferno/molochTribes.ts",
)


def literal(text):
    from prepare_assets import LiteralParser
    return LiteralParser(text).value()


def read(source, relative):
    return (source / relative).read_text(encoding="utf-8-sig")


def extract(source: Path) -> dict:
    emergence = read(source, REFERENCES[0])
    match = re.search(r"TOWN_HALL_LEVEL_REQUIREMENT:int\s*=\s*(\d+)", emergence)
    if not match:
        raise ValueError("Missing original Cavern Town Hall requirement")
    minimum_hall = int(match.group(1))
    intermission = re.search(r"function get _intermissionDuration\(\):Number\s*\{\s*return (\d+)", emergence)
    max_level = re.search(r"function get _maxLevel\(\):Number\s*\{\s*return (\d+)", emergence)
    if not intermission or not max_level:
        raise ValueError("Missing original emergence timing")
    spawn = read(source, "client/scripts/WMATTACK.as")
    spawn = spawn[spawn.index("public static function SpawnB("):]
    strength_initial = re.search(r"var _loc11_:Number = ([.0-9]+)", spawn)
    strength_steps = re.findall(r"if \(_loc10_ > (\d+)\) \{\s*_loc11_ = ([.0-9]+);", spawn)
    if not strength_initial or len(strength_steps) != 5:
        raise ValueError("Original emergence strength thresholds are missing")
    attack = read(source, "client/scripts/INFERNO_PORTAL_ATTACK.as")
    expression = re.search(r"var _loc5_:Array = (\[.*?\]);", attack, re.S)
    if not expression:
        raise ValueError("Missing original emergence wave list")
    raw_waves = expression.group(1)
    raw_waves = re.sub(r"Math\.(ceil|floor)\(_loc4_ \* (\d+)\)", r'{"round": "\1", "coefficient": \2}', raw_waves)
    raw_waves = raw_waves.replace("_loc1_", "186")
    waves = []
    for stage, groups in enumerate(literal(raw_waves), 1):
        waves.append({"stage": stage, "groups": [{"monster": g[0], "movement": g[1], "count": g[2], "sourceSpawnRadius": g[3], "sourceSpawnAngle": g[4], "sourceGroup": g[5], "sourceFlag": g[6]} for g in groups]})
    if len(waves) != 5:
        raise ValueError("The source must contain all five emergence waves")
    descent = read(source, "server/src/game-data/tribes/inferno/molochTribes.ts")
    rows = literal(descent[re.search(r"export const molochTribes[^=]*=\s*", descent).end():])
    templates = []
    for row in rows:
        buildings = []
        for key, value in sorted(row["buildingdata"].items(), key=lambda item: int(item[0])):
            buildings.append({"id": str(key), "type": int(value["t"]), "level": int(value.get("l", 1)), "sourceX": value["X"], "sourceY": value["Y"], "source": value})
        base_id = int(row["baseid"])
        templates.append({"baseId": base_id, "stage": base_id - 200 if 201 <= base_id <= 213 else 0,
            "name": "Moloch", "buildings": buildings, "resources": row.get("resources", {}),
            "monsters": row.get("monsters", {}), "source": "server/src/game-data/tribes/inferno/molochTribes.ts"})
    stages = [row for row in templates if row["stage"]]
    if [row["baseId"] for row in stages] != list(range(201, 214)):
        raise ValueError("The source must contain all thirteen ordered Moloch Descent camps")
    base = read(source, "client/scripts/BASE.as")
    start = base.index("else if (BASE.isInfernoMainYardOrOutpost) {", base.index("buildingFoundation = addBuildingC(112)"))
    finish = base.index("_basePoints = 0;", start)
    starter = []
    for match in re.finditer(r"buildingFoundation.Setup\((\{.*?\})\);", base[start:finish], re.S):
        raw = match.group(1).replace("buildingCount++", "0")
        row = literal(raw)
        starter.append({"type": row["t"], "level": row["l"], "sourceX": row["X"], "sourceY": row["Y"]})
    if len(starter) != 5:
        raise ValueError("Original starter Inferno yard must contain five buildings")
    save = read(source, "server/src/database/models/save.model.ts")
    save = save[save.index("public static createInfernoSave"):]
    resources = literal(save[save.index("save.iresources =") + len("save.iresources ="):])
    return {
        "schema": 1,
        "emergence": {"townHallLevel": minimum_hall, "stages": int(max_level.group(1)),
            "intermissionSeconds": int(intermission.group(1)), "minimumYardHealthExclusive": .1,
            "warningSeconds": 3, "portalType": 127, "portalSourcePosition": [-1200, -150],
            "progressBeforeDefense": True, "firstRevealSkipsAttackIfYardRuined": True,
            "waveStrengthPointThresholds": [int(point) for point, _ in strength_steps],
            "waveStrengthValues": [float(strength_initial.group(1))] + [float(value) for _, value in strength_steps], "waveScale": {"lowLevelMaximum": 30, "lowDivisor": 60,
                "lowOffset": -.25, "lowMinimum": .01, "highOrigin": 30, "highDivisor": 16,
                "highOffset": .25, "highMinimum": .25, "highMaximum": 1}, "waves": waves},
        "descent": {"stages": 13, "firstBaseId": 201, "completionStat": 14,
            "objectiveBuildingType": 14, "objective": "destroy_under_hall", "sequential": True,
            "preserveFailedCampDamage": True, "templates": stages},
        "starter": {"buildings": starter, "resources": resources, "baseStorage": 10000,
            "monsterInitiallyUnlocked": "IC1", "currencyNames": ["Bone", "Coal", "Sulfur", "Magma"]},
        "postDescentTemplates": [row for row in templates if not row["stage"]],
        "provenance": [{"path": relative, "sha256": hashlib.sha256((source / relative).read_bytes()).hexdigest()} for relative in REFERENCES],
        "adaptations": [
            "Native host authority validates Cavern stage timing, army ownership and actual Under Hall destruction.",
            "Cavern emergence advances only when its native warning is accepted, so offline accounts are not attacked invisibly.",
            "The supplied server's first Inferno wallet is preserved exactly; no surface-resource substitution.",
            "Inferno storage is independent of surface Map Room storage; account identity, Shiny and rankings remain shared.",
            "The source 186-degree emergence approach is kept inside the native yard's left playable edge.",
            "Original random Compound resident assignment is host-seeded and saved so reloads cannot reassign defenders.",
            "Twenty-one post-Descent templates are retained as source data only; this update exposes the thirteen-stage Descent.",
        ],
    }


def prepare(source: Path, plugin: Path) -> dict:
    result = extract(source.resolve())
    data = plugin / "Content/Data"
    data.mkdir(parents=True, exist_ok=True)
    (data / "inferno-rules.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    original = data / "Original/Inferno"
    for relative in REFERENCES:
        dest = original / relative
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source / relative, dest)
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--plugin", type=Path, default=Path(__file__).resolve().parents[1] / "Plugins/BackyardMMO")
    args = parser.parse_args()
    result = prepare(args.source, args.plugin)
    print(f"Prepared {len(result['descent']['templates'])} original Descent camps, five emergence waves and the original Inferno starter yard.")
