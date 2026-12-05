#!/usr/bin/env python3
"""Run fresh host Snapshot -> actual controller catalog enrichment -> actual menu selection.

Extracts current production C++ bodies; uses the existing explicit Unreal API
adapters. This does not compile Slate, run Unreal, or validate Windows packaging.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
from run import PRODUCTION
from check_admin_controller import member as extract_member

ROOT = Path(__file__).resolve().parents[2]
RUNTIME = ROOT / 'Plugins/BackyardMMO/Source/BackyardMMO'
ADAPTERS = Path(__file__).resolve().parent / 'Adapters'
CONTROLLER = RUNTIME / 'Private/BYMPlayerController.cpp'
HUD = RUNTIME / 'Private/BYMHUD.cpp'

def hud_domain_helpers(extract):
    """Keep owner-domain guards verbatim, including Inferno identity checks."""
    source = (RUNTIME / 'Private/BYMHUDInferno.inl').read_text()
    return '\n'.join(extract(source, signature) for signature in (
        'TSharedPtr<FJsonObject> Inferno()const',
        'bool ViewingOwnInferno()const',
        'bool ViewingOwnYard()const',
    ))

def controller_fields():
    """Use the real local metadata-cache members, not a parallel test declaration."""
    header = (RUNTIME / 'Public/BYMPlayerController.h').read_text()
    block = re.search(r'    TSharedPtr<FJsonObject> LocalCatalog;.*?    bool bCatalogLoadAttempted = false;', header, re.S)
    if not block:
        raise RuntimeError('The production controller metadata-cache member block changed')
    champions = re.search(r'    TSharedPtr<FJsonObject> LocalChampionRules, LocalChampionArt;', header)
    if not champions:
        raise RuntimeError('The production champion metadata-cache declaration changed')
    additional = re.findall(r'    TSharedPtr<FJsonObject> Local(?:ChaosRules, LocalChaosArt|InfernoArt|CarnageArt);', header)
    if len(additional) != 3:
        raise RuntimeError('The production Chaos/Inferno/Carnage metadata-cache declarations changed')
    enrich = re.search(r'    void EnrichSnapshotObject\([^;]+;', header)
    if not enrich:
        raise RuntimeError('Missing native object enrichment declaration')
    return enrich.group(0) + '\n' + block.group(0) + '\n' + champions.group(0) + '\n' + '\n'.join(additional)

def production_parts():
    controller, hud = CONTROLLER.read_text(), HUD.read_text()
    # Use the same object enrichment as the local host and remote receiver.
    # Discovery fixtures still exercise the string boundary used by automation.
    enrichment = ''.join(extract_member(controller, signature) for signature in (
        'FString ABYMPlayerController::EnrichSnapshotLocally(',
        'void ABYMPlayerController::EnrichSnapshotObject(',
    ))
    helpers = controller[controller.index('    TSharedPtr<FJsonObject> ReadJson('):controller.index('    void Wipe(')]
    ui_helpers = hud[hud.index('    TSharedPtr<FJsonObject> Parse('):hud.index('    FString Count(')]
    construction = hud[hud.index('    TSharedRef<SWidget> Construction()'):hud.index('    TSharedRef<SWidget> BlueprintDialog()')]
    categories = re.search(r'        const TCHAR\* DecorationCategories\[\]=.*?;', construction).group(0)
    selection = construction[construction.index('        TArray<TSharedPtr<FJsonObject>> Entries;'):construction.index('        TSharedRef<SUniformGridPanel> Grid=')]
    page_loop = re.search(r'        for\(int32 I=BuildPage\*10;.*?\)\n', construction).group(0)
    return helpers, ui_helpers, enrichment, categories + '\n' + selection + '\n        TArray<int32> Cards;\n' + page_loop + '            Cards.Add(static_cast<int32>(Number(Entries[I],TEXT("id"))));\n        return Cards;\n'

def construction_layout_contract(source: str) -> list[str]:
    """Static regression guard, distinct from actual native Slate geometry tests."""
    compact = re.sub(r'\s+', '', source)
    required = {
        'five columns and two rows, including empty slots': 'for(int32Slot=FMath::Min(10,Entries.Num()-BuildPage*10);Slot<10;++Slot)',
        'empty slots occupy layout without accepting input': 'Grid->AddSlot(Slot%5,Slot/5).HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SBox).WidthOverride(120).HeightOverride(160).Visibility(EVisibility::HitTestInvisible)]',
        'real cards use the same fixed bounds': 'Grid->AddSlot((I%10)%5,(I%10)/5).HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SBox).WidthOverride(120).HeightOverride(160)[CardButton]]',
        'full source grid is constrained before responsive scaling': '[SNew(SBox).WidthOverride(650).HeightOverride(340)[Grid]]',
        'card art uses original source aspect dimensions': '[SNew(SBox).WidthOverride(static_cast<float>(ArtSize.X)).HeightOverride(static_cast<float>(ArtSize.Y))[CardImage]]',
        'pager remains outside the fill-height grid viewport': 'Body->AddSlot().AutoHeight().Padding(0,8,0,0)[Pager]',
    }
    failures = [name for name, snippet in required.items() if snippet not in compact]
    if compact.count('.Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)') < 2:
        failures.append('both source artwork and grid preserve aspect under downscaling')
    return failures


def check_sparse_layout_contract() -> int:
    source = HUD.read_text()
    construction = source[source.index('    TSharedRef<SWidget> Construction()'):source.index('    TSharedRef<SWidget> BlueprintDialog()')]
    failures = construction_layout_contract(construction)
    if failures:
        raise RuntimeError('Construction layout source contract failed: ' + '; '.join(failures))
    # A sparse page without reserved slots was the reported failure. This guard
    # must reject removal of that loop, rather than pass on unrelated dimensions.
    negative = construction.replace('Slot<10;++Slot', 'Slot<0;++Slot')
    if not construction_layout_contract(negative):
        raise RuntimeError('Sparse-grid negative control did not detect a removed reservation loop')
    return 8

PRELUDE = r'''
#include "CoreMinimal.h"
#include "BYMSimulation.h"
#include "BYMBuildInfo.h"
#include "BYMCatapultRules.h"
#include "BYMSettings.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
'''
CLASSES = r'''
class ABYMPlayerController {
__LOCAL_CATALOG_FIELDS__
public:
 FString StatusMessage;
 FString EnrichSnapshotLocally(const FString& Json);
};
struct FMenuSelection {
 TSharedPtr<FJsonObject> Snapshot;
 int32 BuildGroup=2, BuildPage=0, DecorationCategory=0;
 TSharedPtr<FJsonObject> Decoration(int32 Type)const {
   using namespace BYMUI;
   for(const auto& V:Array(Object(Object(Snapshot,TEXT("home")),TEXT("shop")),TEXT("decorations")))
     if(Number(V->AsObject(),TEXT("type"))==Type)return V->AsObject();
   return nullptr;
 }
 TArray<int32> Cards() { using namespace BYMUI;
'''
TESTS = r'''
static int Assertions=0;
#define EXPECT(value) do {++Assertions;if(!(value)){std::cerr<<"Assertion "<<Assertions<<" failed at line "<<__LINE__<<": "<<#value<<'\n';return 1;}}while(false)
static TSharedPtr<FJsonObject> Option(const TSharedPtr<FJsonObject>& Snapshot,int32 Type){
 using namespace BYMUI;return Object(Object(Snapshot,TEXT("buildOptions")),*FString::FromInt(Type));
}
int main(){
 using namespace BYMUI;
 // Keep the actual default economy and source prerequisite gates; only omit
 // unrelated bots to make a new-account discovery check quick and isolated.
 GetMutableDefault<UBYMSettings>()->RivalBotCount=0;
 FBYMSimulation Sim;FString Error;
 EXPECT(Sim.Initialize(nullptr,Error));EXPECT(Sim.AddPlayer(TEXT("menu-discovery"),TEXT("Menu discovery"),Error));
 const FString Raw=Sim.Snapshot(TEXT("menu-discovery"),FString());
 const auto Host=ReadJson(Raw);EXPECT(Host.IsValid());
 EXPECT(String(Host,TEXT("runtimeVersion"))==FString(BYMBuildInfo::Version()));
 TSet<int32> Allowed;for(const auto& V:Array(Host,TEXT("buildableTypes")))Allowed.Add(static_cast<int32>(V->AsNumber()));
 EXPECT(Allowed.Contains(9));EXPECT(Allowed.Contains(10));EXPECT(Allowed.Contains(16));EXPECT(Allowed.Contains(116));EXPECT(Allowed.Contains(51));EXPECT(Allowed.Contains(114));EXPECT(Allowed.Contains(119));
 ABYMPlayerController Controller;const auto Enriched=ReadJson(Controller.EnrichSnapshotLocally(Raw));
 EXPECT(Controller.StatusMessage.IsEmpty());EXPECT(Enriched.IsValid());
 FMenuSelection Menu;Menu.Snapshot=Enriched;const auto Cards=Menu.Cards();
 const TArray<int32> Expected={5,8,9,10,11,12,13,14,15,16};
 EXPECT(Cards.Num()==10);for(int32 Index=0;Index<Expected.Num();++Index)EXPECT(Cards[Index]==Expected[Index]);
 Menu.BuildPage=1;const auto SecondPage=Menu.Cards();EXPECT(SecondPage.Num()==5);EXPECT(SecondPage[0]==26);EXPECT(SecondPage[1]==51);EXPECT(SecondPage[2]==116);EXPECT(SecondPage[3]==133);EXPECT(SecondPage[4]==134);
 Menu.BuildPage=99;const auto ClampedPage=Menu.Cards();EXPECT(Menu.BuildPage==1);EXPECT(ClampedPage.Num()==5);for(int32 Index=0;Index<SecondPage.Num();++Index)EXPECT(ClampedPage[Index]==SecondPage[Index]);
 Menu.BuildPage=0;
 // Original catalog puts Cage and Chamber in group3: Defensive, not general Buildings.
 Menu.BuildGroup=3;TArray<int32> Defensive;for(int32 Page=0;Page<3;++Page){Menu.BuildPage=Page;for(int32 Type:Menu.Cards())if(!Defensive.Contains(Type))Defensive.Add(Type);}
 EXPECT(Defensive.Contains(114));EXPECT(Defensive.Contains(119));Menu.BuildGroup=2;Menu.BuildPage=0;
 for(int32 Type:{114,119}){const auto ChampionBuilding=Option(Enriched,Type);EXPECT(ChampionBuilding.IsValid());EXPECT(!Bool(ChampionBuilding,TEXT("canBuild")));EXPECT(!String(ChampionBuilding,TEXT("reason")).IsEmpty());
  TSharedPtr<FJsonObject> Art;for(const auto& V:Array(Object(Enriched,TEXT("catalog")),TEXT("buildings")))if(Number(V->AsObject(),TEXT("id"))==Type)Art=V->AsObject();
  EXPECT(Art.IsValid());EXPECT(String(Art,TEXT("menuTexture"))==FString::Printf(TEXT("buildingbuttons/%d.jpg"),Type));EXPECT(!String(Art,TEXT("requirementsText")).IsEmpty());}
 const auto ChampionState=Object(Enriched,TEXT("champions"));EXPECT(ChampionState.IsValid());EXPECT(Array(ChampionState,TEXT("definitions")).Num()==5);EXPECT(Object(ChampionState,TEXT("presentation")).IsValid());EXPECT(!ChampionState->HasField(TEXT("assetError")));
 const auto Juicer=Option(Enriched,9),Planner=Option(Enriched,10),HCC=Option(Enriched,16),Lab=Option(Enriched,116),Catapult=Option(Enriched,51);
 EXPECT(Catapult.IsValid());EXPECT(!Bool(Catapult,TEXT("canBuild")));EXPECT(!String(Catapult,TEXT("reason")).IsEmpty());
 EXPECT(Lab.IsValid());EXPECT(!Bool(Lab,TEXT("canBuild")));EXPECT(!String(Lab,TEXT("reason")).IsEmpty());
 EXPECT(Juicer.IsValid());EXPECT(Planner.IsValid());EXPECT(HCC.IsValid());EXPECT(Bool(Juicer,TEXT("canBuild")));EXPECT(!Bool(HCC,TEXT("canBuild")));
 EXPECT(!String(HCC,TEXT("reason")).IsEmpty());EXPECT(!Bool(Planner,TEXT("canBuild")));EXPECT(!String(Planner,TEXT("reason")).IsEmpty());
 TSharedPtr<FJsonObject> JuicerArt,PlannerArt,HCCArt,LabArt,CatapultArt;
 for(const auto& V:Array(Object(Enriched,TEXT("catalog")),TEXT("buildings"))){const auto B=V->AsObject();if(Number(B,TEXT("id"))==9)JuicerArt=B;if(Number(B,TEXT("id"))==10)PlannerArt=B;if(Number(B,TEXT("id"))==16)HCCArt=B;if(Number(B,TEXT("id"))==116)LabArt=B;if(Number(B,TEXT("id"))==51)CatapultArt=B;}
 EXPECT(CatapultArt.IsValid());EXPECT(String(CatapultArt,TEXT("menuTexture"))==TEXT("buildingbuttons/51.jpg"));EXPECT(!String(CatapultArt,TEXT("requirementsText")).IsEmpty());
 EXPECT(LabArt.IsValid());EXPECT(String(LabArt,TEXT("menuTexture"))==TEXT("buildingbuttons/116.jpg"));EXPECT(!String(LabArt,TEXT("requirementsText")).IsEmpty());
 EXPECT(JuicerArt.IsValid());EXPECT(PlannerArt.IsValid());EXPECT(HCCArt.IsValid());
 EXPECT(String(JuicerArt,TEXT("menuTexture"))==TEXT("buildingbuttons/9.jpg"));
 EXPECT(String(PlannerArt,TEXT("menuTexture"))==TEXT("buildingbuttons/10.jpg"));
 EXPECT(!String(PlannerArt,TEXT("requirementsText")).IsEmpty());
 EXPECT(String(HCCArt,TEXT("menuTexture"))==TEXT("buildingbuttons/16.jpg"));
 EXPECT(!String(HCCArt,TEXT("requirementsText")).IsEmpty());
 // A locked/unauthorised operation remains inspectable; construction selection
 // must not confuse host eligibility with catalogue visibility.
 EXPECT(Cards.Contains(10));EXPECT(Cards.Contains(16));EXPECT(Menu.BuildPage==0);
 // Negative control reproduces exactly the eight screenshot entries when an
 // older host omits all subsequently supported types. Never modify production gates.
 TArray<TSharedPtr<FJsonValue>> OlderTypes;for(const auto& V:Array(Host,TEXT("buildableTypes")))if(V->AsNumber()!=9&&V->AsNumber()!=10&&V->AsNumber()!=16&&V->AsNumber()!=116&&V->AsNumber()!=51&&V->AsNumber()!=114&&V->AsNumber()!=119&&V->AsNumber()!=133&&V->AsNumber()!=134)OlderTypes.Add(V);
 Host->SetArrayField(TEXT("buildableTypes"),OlderTypes);Menu.Snapshot=ReadJson(Controller.EnrichSnapshotLocally(WriteJson(Host.ToSharedRef())));
 const auto OlderCards=Menu.Cards();EXPECT(OlderCards.Num()==8);EXPECT(!OlderCards.Contains(9));EXPECT(!OlderCards.Contains(10));EXPECT(!OlderCards.Contains(16));EXPECT(!OlderCards.Contains(116));EXPECT(!OlderCards.Contains(51));EXPECT(!OlderCards.Contains(114));EXPECT(!OlderCards.Contains(119));
 std::cout<<"Host runtime version: "<<*String(Host,TEXT("runtimeVersion"))<<'\n';
 std::cout<<"Fresh current host -> actual catalog enrichment -> Buildings page: ";for(int32 V:Cards)std::cout<<V<<' ';std::cout<<'\n';
 std::cout<<"Second Buildings page: ";for(int32 V:SecondPage)std::cout<<V<<' ';std::cout<<'\n';
 std::cout<<"Yard Planner buildable="<<Bool(Planner,TEXT("canBuild"))<<", reason="<<*String(Planner,TEXT("reason"))<<'\n';
 std::cout<<"Juicer buildable="<<Bool(Juicer,TEXT("canBuild"))<<", reason="<<*String(Juicer,TEXT("reason"))<<'\n';
 std::cout<<"HCC buildable="<<Bool(HCC,TEXT("canBuild"))<<", reason="<<*String(HCC,TEXT("reason"))<<'\n';
 std::cout<<"Negative control omitting host types9/10/16/51/114/116/119/133/134 -> exactly8 cards.\n";
 std::cout<<Assertions<<" assertions passed. Not an Unreal engine/Slate run.\n";
 return 0;
}
'''

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cxx',default=os.environ.get('CXX','g++'))
    parser.add_argument('--record',action='store_true')
    args=parser.parse_args()
    paths={CONTROLLER,HUD,RUNTIME/'Public/BYMPlayerController.h',RUNTIME/'Public/BYMSettings.h',Path(__file__).resolve(),Path(__file__).with_name('run.py')}
    paths.update(RUNTIME/'Private'/name for name in PRODUCTION)
    paths.update((RUNTIME/'Private').glob('BYMSimulation*.inl'))
    paths.add(RUNTIME/'Private/BYMExperienceThresholds.inl')
    paths.update(p for p in ADAPTERS.rglob('*') if p.is_file())
    paths.update((ROOT/'Plugins/BackyardMMO/Content/Data').glob('*.json'))
    pending=list(paths)
    while pending:
        source=pending.pop()
        if source.suffix not in {'.cpp','.h','.inl'}:continue
        for include in re.findall(r'^\s*#include\s+"([^"]+)"',source.read_text(),re.M):
            for directory in (source.parent,ADAPTERS,RUNTIME/'Public',RUNTIME/'Private'):
                candidate=directory/include
                if candidate.is_file():
                    if candidate not in paths:paths.add(candidate);pending.append(candidate)
                    break
    def hashes():return {str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)}
    initial_hashes=hashes()
    layout_assertions=check_sparse_layout_contract()
    helpers,ui_helpers,enrichment,selection=production_parts()
    settings=(RUNTIME/'Public/BYMSettings.h').read_text()
    fields=re.findall(r'^\s*((?:FString|int32|float|bool)\s+\w+\s*=\s*[^;]+;)',settings,re.M)
    with tempfile.TemporaryDirectory(prefix='bym-menu-discovery-') as directory:
        build=Path(directory)
        (build/'BYMSettings.h').write_text('#pragma once\n#include "CoreMinimal.h"\nstruct UBYMSettings {\n'+'\n'.join(fields)+'\n};\ntemplate<class T>T* GetMutableDefault(){static T Value;return &Value;}\ntemplate<class T>const T* GetDefault(){return GetMutableDefault<T>();}\n')
        source=PRELUDE+helpers+'\nnamespace BYMUI {\n'+ui_helpers+'}\n'+CLASSES.replace('__LOCAL_CATALOG_FIELDS__',controller_fields())+selection+'}\n};\n'+enrichment+'\n'+TESTS
        (build/'main.cpp').write_text(source)
        command=[args.cxx,'-std=c++17','-O1','-Wall','-Wextra','-Werror','-Wno-unused-parameter','-Wno-misleading-indentation','-Wno-error=range-loop-construct','-I'+str(build),'-I'+str(ADAPTERS),'-I'+str(RUNTIME/'Public'),str(build/'main.cpp')]
        command += [str(RUNTIME/'Private'/name) for name in PRODUCTION]
        command += ['-lz','-o',str(build/'discovery')]
        print('Compiling actual simulation, extracted controller enrichment and construction selection with explicit test adapters...',flush=True)
        result=subprocess.run(command)
        if result.returncode:return result.returncode
        env=os.environ.copy();env['BYM_OFFLINE_CONTENT']=str(ROOT/'Plugins/BackyardMMO/Content')
        executed=subprocess.run([str(build/'discovery')],env=env,text=True,capture_output=True)
        print(executed.stdout,end='');print(executed.stderr,end='')
        final_hashes=hashes()
        changed=[name for name,digest in initial_hashes.items() if final_hashes.get(name)!=digest]
        result=executed.returncode
        if changed:
            print('Validation inputs changed during this run; rerun after edits finish: '+', '.join(changed))
            result=result or 3
        if args.record:
            report={'result':'PASS' if result==0 else 'FAIL','scope':'Actual fresh simulation snapshot, exact controller enrichment and exact Construction entry/page selection plus sparse-grid static source contracts and a reservation-loop negative control. Explicit Unreal adapters; not an engine, Slate or Windows packaging run.','output':executed.stdout+executed.stderr,'sparse_layout_source_assertions':layout_assertions,'inputs_changed_during_run':changed,'sha256':initial_hashes}
            Path(__file__).with_name('construction-discovery-results.json').write_text(json.dumps(report,indent=2)+'\n')
        return result

if __name__=='__main__':raise SystemExit(main())
