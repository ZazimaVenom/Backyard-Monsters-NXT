#!/usr/bin/env python3
"""Compile the production Map Room selection, details, command, quote and
control-scale methods. The clock, locale, modal navigation, pointer wrapper
and command transport are substituted. This does not paint or compile Slate."""
import argparse
import json
from pathlib import Path
import re
import subprocess
import tempfile

from check_admin_controller import ADAPTERS, COMMON, RUNTIME, member
from check_chaos_ui import VIEW

HUD = RUNTIME / "Private/BYMHUD.cpp"
MANIFEST = RUNTIME.parents[1] / "Content/Data/asset-manifest.json"

ADAPTER = r'''
template<class T> struct TWeakPtr {
    std::weak_ptr<T> Value;
    TWeakPtr& operator=(const TSharedPtr<T>& In){Value=In;return *this;}
    TSharedPtr<T> Pin()const{return Value.lock();}
};
struct HUD {
    mutable TWeakPtr<FJsonObject> SummarySource;
    mutable TSharedPtr<FJsonObject> CellSummary;
    mutable FString SummaryCellId;
    TSharedPtr<FJsonObject> WorldMap,MapConfirmedCost,Sent;
    FString SelectedMapCellId,Op,MapConfirmedCell,MapConfirmedTitle,MapConfirmedOwner,Popup;
    int64 MapConfirmedRevision=0;
    int Requests=0;
    bool Busy=false;
    float ViewportWidth=1920,ViewportHeight=1080;
    double ServerNow()const{return 100.;}
    bool Idle()const{return !Busy;}
    void ShowPopup(const FString& Name){Popup=Name;}
    void Command(const FString& Operation,const TSharedRef<FJsonObject>& Payload)
    {Op=Operation;Sent=Payload;Requests++;}
'''
TESTS = r'''
};
using namespace BYMUI;
int main(){
    HUD H;
    EXPECT(!H.MapSelectionReady()&&!H.MapCell());
    H.WorldMap=Parse(R"({
        "available":true,"homeCellId":"cell-2374-8",
        "cells":[{"id":"cell-2374-8","kind":101,"x":2374,"y":8,"name":"Player"},
                 {"id":"cell-2374-9","kind":100,"x":2374,"y":9},
                 {"id":"cell-1-1","kind":102,"x":1,"y":1,"level":40,"owned":false}],
        "selected":{"id":"cell-2374-8","kind":101,"x":2374,"y":8,"name":"Player","bookmarked":true}
    })");
    H.SelectedMapCellId="cell-2374-8";
    EXPECT(H.MapSelectionReady()); EXPECT(H.MapCellTitle(H.MapCell())=="Player");
    H.SelectedMapCellId="cell-2374-9";
    EXPECT(!H.MapSelectionReady()); EXPECT(H.PlanetCellInfo().Contains("Unoccupied ground"));
    const auto LastView=H.WorldMap;
    H.WorldMap=Parse(R"({"available":true,"cells":[]})");
    EXPECT(H.PlanetCellInfo().Contains("2374, 9")); EXPECT(!H.MapSelectionReady());
    H.WorldMap=LastView;
    // A delayed reply still contains the last selection. Never turn a compact
    // icon into a command or confirmation for a different site.
    H.SelectedMapCellId="cell-1-1";
    EXPECT(!H.MapSelectionReady()); EXPECT(H.PlanetCellInfo().Contains("Checking site"));
    H.MapCommand("mapBookmark"); EXPECT(H.Requests==0);
    H.MapCommand("mapInspect"); EXPECT(H.Requests==0);
    H.ConfirmMapAction("MapAttack"); EXPECT(H.Popup.IsEmpty());
    H.WorldMap->SetObjectField("selected",Parse(R"({
        "id":"cell-1-1","kind":102,"x":1,"y":1,"level":40,"bookmarked":false,
        "attackRevision":44,"ownerId":"rival","productionPerSecond":11,"damageReduction":23,
        "distanceBeyondRange":2,"attackCost":{"twigs":25000,"pebbles":25000,"putty":25000,"goo":0}
    })"));
    EXPECT(H.MapSelectionReady()); EXPECT(H.PlanetCellInfo().Contains("660 / min each"));
    EXPECT(H.PlanetCellInfo().Contains("23% damage reduction"));
    EXPECT(H.PlanetCellInfo().Contains("25000 Twigs")); EXPECT(!H.PlanetCellInfo().Contains("Goo"));
    H.MapCommand("mapBookmark");
    EXPECT(H.Requests==1); EXPECT(Bool(H.Sent,"enabled")); EXPECT(String(H.Sent,"cell")=="cell-1-1");
    EXPECT(Number(H.Sent,"expectedRevision")==44);
    H.ConfirmMapAction("MapAttack");
    EXPECT(H.Popup=="MapAttack"); EXPECT(H.MapConfirmedOwner=="rival"); EXPECT(H.MapConfirmedRevision==44);
    EXPECT(Number(H.MapConfirmedCost,"pebbles")==25000);
    H.Busy=true; H.MapCommand("mapInspect"); EXPECT(H.Requests==1);
    H.Busy=false; H.WorldMap->SetBoolField("available",false);
    H.MapCommand("mapInspect"); EXPECT(H.Requests==1); EXPECT(!H.MapSelectionReady());
    H.WorldMap=Parse(R"({"available":true,"cells":[{"id":"cell-1-1","kind":104,"x":1,"y":1}]})");
    EXPECT(H.MapCellKind(H.MapCell())=="Fortification");
    EXPECT(H.PlanetIcon(H.MapCell(),false)=="worldmap/icons/fortification_v2.png");
    H.WorldMap->SetObjectField("selected",Parse(R"({
        "id":"cell-1-1","kind":104,"owned":true,"bookmarked":true,"attackRevision":45,"ownerId":"owner"
    })"));
    H.MapCommand("mapBookmark"); EXPECT(H.Requests==2); EXPECT(!Bool(H.Sent,"enabled",true));
    H.MapCommand("mapRepair"); EXPECT(H.Op=="mapRepair"); EXPECT(Number(H.Sent,"expectedRevision")==45);
    H.ConfirmMapAction("MapAbandon"); EXPECT(H.Popup=="MapAbandon"); EXPECT(H.MapConfirmedOwner=="owner");
    H.WorldMap->SetStringField("homeCellId","cell-2374-8");
    H.ConfirmMapAction("MapRelocate"); EXPECT(H.MapConfirmedCell=="cell-2374-8");
    // Verify layout arithmetic here. BYMUILayoutTests arranges the actual
    // widgets and verifies the absolute screen bounds in Unreal.
    for(float DPI:{1.f,1.25f,1.5f,2.f})
        for(float W:{640.f,800.f,1280.f,1920.f,2560.f,3840.f})
            for(float Height:{360.f,600.f,720.f,1080.f,1440.f}){
                H.ViewportWidth=W/DPI; H.ViewportHeight=Height/DPI;
                const float Scale=H.PlanetControlScale();
                EXPECT(Scale>0&&Scale<=1);
                EXPECT(H.ViewportHeight/Scale-112.f>447.9f);
                EXPECT(H.ViewportWidth/Scale>979.9f);
                EXPECT(H.ViewportWidth-Scale*304.f>H.ViewportWidth*.68f);
            }
    std::cout<<Assertions<<" planet HUD assertions passed\n";
}
'''


def main(cxx):
    source = HUD.read_text(encoding="utf-8")
    utilities = "".join(member(source, "    " + signature) for signature in (
        "TSharedPtr<FJsonObject> Parse(", "TSharedPtr<FJsonObject> Object(", "FString String(",
        "double Number(", "bool Bool(", "FString Count(", "FString Duration(", "FString Cost("))
    methods = "".join(member(source, "    " + signature) for signature in (
        "TSharedPtr<FJsonObject> MapCell()const", "bool MapSelectionReady()const",
        "FString MapCellKind(", "FString MapCellTitle(", "void MapCommand(", "void ConfirmMapAction(",
        "float PlanetControlScale()const", "FString PlanetIcon(", "FString PlanetCellInfo()const"))
    assets = {row["source"] for row in json.loads(MANIFEST.read_text(encoding="utf-8"))["assets"]}
    icons = set(re.findall(r'"(worldmap/[^"]+\.png)"', source))
    if not icons or icons - assets:
        raise RuntimeError(f"Missing planet HUD manifest entries: {sorted(icons - assets)}")
    body = COMMON + VIEW + "namespace BYMUI {\n" + utilities + "}\n" + ADAPTER + methods + TESTS
    with tempfile.TemporaryDirectory(prefix="bym-planet-hud-") as directory:
        cpp, binary = Path(directory) / "planet.cpp", Path(directory) / "planet"
        cpp.write_text(body, encoding="utf-8")
        subprocess.run([cxx, "-std=c++17", "-O1", "-Wall", "-Wextra", "-Werror",
                        "-I" + str(ADAPTERS), str(cpp), "-o", str(binary)], check=True)
        report = subprocess.check_output([str(binary)], text=True).strip()
        print(json.dumps(dict(result="PASS", output=report, icons=len(icons),
                              viewport_dpi_combinations=120, scope=__doc__), indent=2))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxx", default="g++")
    main(parser.parse_args().cxx)
