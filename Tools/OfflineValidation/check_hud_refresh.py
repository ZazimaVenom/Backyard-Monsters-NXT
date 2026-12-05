#!/usr/bin/env python3
"""Exercise the production HUD refresh guards, worker ordering and roster text.

Tests compile the actual decision blocks and text attributes. Counters stand
in for Slate tree construction, number formatting and the dialog fingerprint.
No UI is painted. These results describe work avoided, not UE frame times.
"""
from pathlib import Path
import argparse
import hashlib
import json
import subprocess
import tempfile

from check_admin_controller import ADAPTERS, COMMON, RUNTIME, member

HUD = RUNTIME / "Private/BYMHUD.cpp"
SETUP = r'''
// The portable std::string-derived adapter otherwise returns its base type.
static FString operator+(FString Left,const TCHAR* Right){Left+=Right;return Left;}
static int Formats=0;
struct FText {
    FString Value;
    static FText GetEmpty(){return {};}
    static FText FromString(const FString& Value){++Formats;return {Value};}
    static FText AsNumber(int64 Value){return {std::to_string(Value)};}
    FString ToString()const{return Value;}
};
template<class T> struct TWeakPtr {
    std::weak_ptr<T> Value;
    TWeakPtr& operator=(const TSharedPtr<T>& In){Value=In;return *this;}
    TSharedPtr<T> Pin()const{return Value.lock();}
};
'''
STATE = r'''
struct HUD {
    TSharedPtr<FJsonObject> Snapshot;
    TWeakPtr<FJsonObject> StructureSource;
    mutable TWeakPtr<FJsonObject> WorkerSource;
    mutable TArray<TSharedPtr<FJsonObject>> OrderedWorkers;
    FString Popup,SeenStructure,SeenDeployment,Layout="one";
    int Scans=0,Builds=0;
    bool bRefreshPopup=false,InfernoArmy=false;
    FString StructuralKey(){++Scans;return Layout;}
    bool UsingInfernoResources()const{return InfernoArmy;}
    TSharedPtr<FJsonObject> Champions()const{return BYMUI::Object(Snapshot,"champions");}
    FString MissionText(const FString& Id,const TCHAR* Field)const{return BYMUI::String(Mission(Id),Field);}
'''
TESTS = r'''
};
using namespace BYMUI;
static TSharedPtr<FJsonObject> Sample() {
    return Parse(R"({"yard":{"id":"a"},"home":{"workers":{"entries":[{"id":"a","state":"idle"},{"id":"b","state":"building"}]},
    "missions":{"entries":[{"id":"Q","description":"one"}]},"army":{"C1":6}},
    "catalog":{"monsters":[{"id":"C1"}]},"monsterOptions":{"C1":{"currentStats":{"level":3}}},
    "champions":{"active":{"id":"first","type":"x","level":1}}})");
}
int main(){
    HUD H;
    H.Snapshot=Sample();
    auto Summary=H.MissionLabel("Q");
    auto CountLabel=H.DeployLabel("C1","Pokey");
    H.UpdateDeployment();
    for (int Frame=0; Frame<600; ++Frame){
        // A revision arrives at 10 Hz in this fixture. The board is moving,
        // only troop counts and HP are changing. No dialogs are showing.
        if(Frame%6==0){
            H.Snapshot=Sample();
            Object(H.Home(),"army")->SetNumberField("C1",Frame/6);
            Object(H.Champions(),"active")->SetNumberField("hp",600-Frame);
            H.UpdateDeployment();
        }
        H.UpdateDialog(Frame%6==0);
        EXPECT(!H.bRefreshPopup);
        EXPECT(CountLabel().Value==FString("Pokey L3  x")+FString::FromInt(Frame/6));
        EXPECT(Summary().Value=="one");
        EXPECT(String(H.WorkerAt(0),"id")=="b");
        EXPECT(String(H.WorkerAt(1),"id")=="a");
        EXPECT(!H.WorkerAt(2));
    }
    EXPECT(H.Scans==0);
    EXPECT(H.Builds==1);
    EXPECT(Formats==200);
    H.Snapshot=Sample();
    H.Mission("Q")->SetStringField("description","two");
    H.WorkerAt(0); // Ensure the next revision cannot reuse a stale worker.
    EXPECT(Summary().Value=="two");
    H.Snapshot=Parse(R"({"home":{"workers":{"entries":[{"id":"replacement","state":"idle"}]}}})");
    EXPECT(String(H.WorkerAt(0),"id")=="replacement");
    EXPECT(!H.WorkerAt(1));
    EXPECT(Summary().Value.IsEmpty());
    H.Snapshot.Reset();
    EXPECT(!H.WorkerAt(0)&&CountLabel().Value.IsEmpty()&&Summary().Value.IsEmpty());
    H.Snapshot=Sample();
    H.Popup="Army";H.UpdateDialog(false);
    EXPECT(H.bRefreshPopup&&H.Scans==1);
    H.bRefreshPopup=false;
    for(int I=0;I<120;++I)H.UpdateDialog(false);
    EXPECT(H.Scans==1);
    H.Snapshot=Sample();H.UpdateDialog(true);
    EXPECT(!H.bRefreshPopup&&H.Scans==2);
    H.Layout="changed";H.UpdateDialog(true);EXPECT(H.bRefreshPopup&&H.Scans==3);
    H.bRefreshPopup=false;H.Popup="Bunker";H.Layout="local selection";H.UpdateDialog(false);
    EXPECT(H.bRefreshPopup&&H.Scans==4);
    H.bRefreshPopup=false;
    for(auto Name:{"ChampionRename","ChampionConfirm","YardPlanner"}){H.Popup=Name;H.UpdateDialog(true);}
    EXPECT(H.Scans==4&&!H.bRefreshPopup);
    H.UpdateDeployment();EXPECT(H.Builds==1);
    Object(H.Champions(),"active")->SetNumberField("level",2);H.UpdateDeployment();EXPECT(H.Builds==2);
    Object(H.Champions(),"active")->SetStringField("id","replacement");H.UpdateDeployment();EXPECT(H.Builds==3);
    Object(H.Snapshot,"catalog")->SetArrayField("monsters",{});H.UpdateDeployment();EXPECT(H.Builds==4);
    H.InfernoArmy=true;H.UpdateDeployment();EXPECT(H.Builds==5);
    std::cout<<Assertions<<" HUD assertions passed. 600 ticks, 100 revisions, 0 dialog scans, 1 tray build, 200 row text evaluations across 2 labels in stable scenario.";
}
'''


def main(cxx):
    source = HUD.read_text()
    assert "Snapshot=PC->GetSnapshotObject();" in source and "PC->LastSnapshot" not in source
    methods = lambda names: "".join(member(source, "    " + sig) for sig in names)
    helpers = methods(["TSharedPtr<FJsonObject> Parse(", "TSharedPtr<FJsonObject> Object(",
                       "FString String(", "double Number(", "FString Count(", "TArray<TSharedPtr<FJsonValue>> Array("])
    accessors = methods(["TSharedPtr<FJsonObject> Yard()const", "TSharedPtr<FJsonObject> Home()const",
                         "TSharedPtr<FJsonObject> WorkerAt(", "TSharedPtr<FJsonObject> Missions()const",
                         "TSharedPtr<FJsonObject> Mission(const FString&", "TSharedPtr<FJsonObject> MonsterOption(",
                         "TSharedPtr<FJsonObject> MonsterStats("])
    dialog = member(source, '        if(!Popup.IsEmpty()&&Popup!=TEXT("YardPlanner")')
    deploy = member(source, "    void RefreshDeployment()")
    gate = deploy[deploy.index("        using namespace BYMUI;"):deploy.index("        TSharedRef<SVerticalBox> Tray=")]
    mission_label = member(source, "[this,Id,Label=MakeShared<FSnapshotLabel>()]()")
    deployment_label = member(deploy, "[this,Id,Name,Label=MakeShared<FSnapshotLabel>()]()")
    code = (COMMON + SETUP + "namespace BYMUI {\n" + helpers + "}\n" + STATE + accessors
            + member(source, "    struct FSnapshotLabel") + ";\n"
            + "void UpdateDialog(bool bSnapshotChanged){\n" + dialog + "}\n"
            + "void UpdateDeployment(){\n" + gate + "++Builds;}\n"
            + "auto MissionLabel(FString Id){using namespace BYMUI;return " + mission_label + ";}\n"
            + "auto DeployLabel(FString Id,FString Name){using namespace BYMUI;return " + deployment_label + ";}\n"
            + TESTS)
    with tempfile.TemporaryDirectory() as temp:
        src = Path(temp)/"hud.cpp"
        exe = Path(temp)/"hud"
        src.write_text(code)
        subprocess.run([cxx,"-std=c++17","-O1","-Wall","-Wextra","-Werror","-I"+str(ADAPTERS),str(src),"-o",str(exe)],check=True)
        output = subprocess.check_output([str(exe)],text=True)
    assert source == HUD.read_text()
    print(json.dumps(dict(result="PASS", output=output, scope=__doc__,
                          hud_sha256=hashlib.sha256(HUD.read_bytes()).hexdigest()),indent=2))


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxx", default="g++")
    main(parser.parse_args().cxx)
