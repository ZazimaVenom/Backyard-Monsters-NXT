#!/usr/bin/env python3
"""Compile the production snapshot delivery and enrichment paths against test services.

Exercises controller refresh, server projection of connection status, remote
encoding, client decode, cache reuse and revision publication. Simulation input,
clock, roles, session, transport sink and selection callbacks are substitutes.
There is no Unreal renderer, actor lifecycle, network socket or native engine.
"""
import argparse
import json
import os
import re
import subprocess
import tempfile
from pathlib import Path

from check_admin_controller import ADAPTERS, COMMON, CONTROLLER, HEADER, ROOT, RUNTIME, member
from check_construction_discovery import controller_fields, production_parts

STUBS = r'''
#include "Misc/DateTime.h"
#include "BYMCatapultRules.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
struct FPlatformTime { static double Seconds(){return 1000.;} };
template<class T> const T* GetDefault(){static T Defaults;return &Defaults;}
// Count actual calls via the serializer boundary, including any accidental
// string round trip added inside the controller or the subsystem later.
struct FCountingSerializer {
 static inline int Reads=0, Writes=0;
 static void Clear(){Reads=Writes=0;}
 template<class... A> static bool Deserialize(A&&... Args){
    ++Reads;return FJsonSerializer::Deserialize(std::forward<A>(Args)...);
 }
 template<class... A> static bool Serialize(A&&... Args){
    ++Writes;return FJsonSerializer::Serialize(std::forward<A>(Args)...);
 }
};
#define FJsonSerializer FCountingSerializer
using FObject=TSharedPtr<FJsonObject>;
struct FSimInput {
 FObject Next;
 int Calls=0;
 FString Account,View;
 FObject SnapshotObject(const FString& Id,const FString& Yard){
     ++Calls;Account=Id;View=Yard;return Next;
 }
};
struct UBYMServerSubsystem {
 bool Online=true;
 bool IsAccountOnline(const FString& Account){return Online&&Account=="owner";}
 TSharedPtr<FSimInput> Simulation=MakeShared<FSimInput>();
 TArray<int32> AccountToConnection{1,2};
 double LastSaveUnix=900.,LastAutosaveMonotonic=950.;
 FString LastSaveError;
 FObject GetSnapshotObject(const FString&,const FString&);
 static FString EncodeSnapshot(const FObject&);
};
struct UGameInstance {
 UBYMServerSubsystem Server;
 template<class T>T* GetSubsystem(){return &Server;}
};
struct ABYMPlayerController {
 __METADATA__
 __GETTER__
 bool Authority=true,Local=true,bNetworkFailed=false;
 FString AuthenticatedId="owner",ViewedYardId="home",LastQueuedSnapshotIdentity;
 FString PendingProtectionOperation,PendingProtectionSelf,PendingProtectionYard,PendingProtectionBattle;
 FString PlacementMode,SelectedBuilding,CatapultArmHistoryBattle,StatusMessage;
 TSet<FString> RetiredCatapultArms;
 double NextSnapshotAt=0,CatapultSnapshotTime=0,CatapultSnapshotClock=0;
 int SnapshotRevision=0,SelectionClears=0,WireCalls=0;
 FObject CatapultSnapshotCache,Observed;
 bool Reliable=false;
 int Stream=-1;
 FString Payload;
 UGameInstance Instance;
 bool IsLocalController()const{return Local;}
 bool HasAuthority()const{return Authority;}
 UGameInstance* GetGameInstance(){return &Instance;}
 void QueueNetworkPayload(int Channel,const FString& Json,bool Barrier){
     ++WireCalls;Stream=Channel;Payload=Json;Reliable=Barrier;
 }
 void ClearChampionDeploymentSelection(){++SelectionClears;}
 void CancelProtectionAction(){PendingProtectionOperation.Empty();}
 void ReconcileChampionDeploymentSelection(){Observed=GetSnapshotObject();}
 void ReconcileChaosSelection(){}
 void ReconcileCatapultSelection(){}
 void RefreshTrapPlacement(){}
 void RefreshSnapshot(bool Force=false);
 void ApplySnapshotJson(const FString&);
 void ApplySnapshotObject(const FObject&);
 FString EnrichSnapshotLocally(const FString&);
};
'''
TEST = r'''
FObject Yard(){
 return ReadJson(R"({"now":950,"selfId":"owner","ownYardId":"home","home":{},"yard":{"id":"home","ownerId":"owner","buildings":[{"type":1,"level":1}]},"rules":{"constructionTimeMultiplier":1},"buildableTypes":[1]})");
}
FObject Card(const FObject& Data) {
 const TArray<TSharedPtr<FJsonValue>>* Cards=nullptr;
 auto Catalog=ObjectField(Data,"catalog");
 if(!Catalog||!Catalog->TryGetArrayField("buildings",Cards)||!Cards||Cards->Num()!=1)return nullptr;
 return (*Cards)[0]->AsObject();
}
int main(){
 using Counter=FCountingSerializer;
 ABYMPlayerController Host;
 auto& Server=Host.Instance.Server;
 auto& Sim=*Server.Simulation;
 Sim.Next=Yard();
 for(int Case=0;Case<3;++Case){
    Host.Authority=Case!=0;Host.AuthenticatedId=Case==1?"":"owner";Host.bNetworkFailed=Case==2;
    Host.RefreshSnapshot();EXPECT(Sim.Calls==0&&Host.SnapshotRevision==0);
 }
 Host.bNetworkFailed=false;
 EXPECT(Server.GetSnapshotObject("other","home")->HasField("error"));
 EXPECT(Server.GetSnapshotObject("owner",FString(129,'x'))->HasField("error"));
 EXPECT(Sim.Calls==0);
 Host.RefreshSnapshot(); // First login loads the original catalog and artwork metadata.
 EXPECT(Host.GetSnapshotObject()==Sim.Next&&Host.Observed==Sim.Next);
 EXPECT(Host.SnapshotRevision==1&&Sim.Calls==1&&Host.WireCalls==0);
 EXPECT(Sim.Account=="owner"&&Sim.View=="home");
 EXPECT(std::abs(Host.NextSnapshotAt-1000.-GetDefault<UBYMSettings>()->YardSnapshotIntervalSeconds)<1e-5);
 const auto OldCard=Card(Sim.Next);
 EXPECT(OldCard&&StringField(OldCard,"name")=="Twig Snapper"&&CatapultNumber(OldCard,"time")==15);
 EXPECT(CatapultNumber(ObjectField(Sim.Next,"server"),"online")==2);
 for(int i=0;i<20;++i){
    Sim.Next=Yard();Sim.Next->SetNumberField("now",951+i);
    Counter::Clear();Host.RefreshSnapshot(i%2==0);
    EXPECT(Counter::Reads==0&&Counter::Writes==0);
    EXPECT(Host.WireCalls==0&&Host.SnapshotRevision==2+i&&Host.Observed==Sim.Next);
    EXPECT(Host.CatapultSnapshotTime==951+i&&Card(Sim.Next)==OldCard);
 }
 Sim.Next=Yard();ObjectField(Sim.Next,"yard")->SetBoolField("inferno",true);
 Host.RefreshSnapshot();EXPECT(StringField(Card(Sim.Next),"name")=="Bone Cruncher");
 Sim.Next=Yard();Host.RefreshSnapshot();EXPECT(Card(Sim.Next)==OldCard);
 Sim.Next=Yard();ObjectField(Sim.Next,"rules")->SetNumberField("constructionTimeMultiplier",2);
 Host.RefreshSnapshot();EXPECT(Card(Sim.Next)!=OldCard&&CatapultNumber(Card(Sim.Next),"time")==30);
 EXPECT(CatapultNumber(OldCard,"time")==15);
 Sim.Next=Yard();Sim.Next->SetArrayField("buildableTypes",{});Host.RefreshSnapshot();EXPECT(!Card(Sim.Next));
 ABYMPlayerController Remote;Remote.Local=false;
 auto& Frames=*Remote.Instance.Server.Simulation;
 for(int Phase=0;Phase<6;++Phase){
    Frames.Next=Yard();
    if(Phase>=2&&Phase<=4){
        Remote.ViewedYardId="rival";
        ObjectField(Frames.Next,"yard")->SetStringField("id","rival");
        Frames.Next->SetObjectField("battle",ReadJson(R"({"id":"fight","defender":"rival","attacker":"owner"})"));
    }
    if(Phase==5)Frames.Next->SetObjectField("completedBattle",ReadJson(R"({"id":"fight"})"));
    Counter::Clear();Remote.RefreshSnapshot(Phase==4);
    EXPECT(Counter::Reads==0&&Counter::Writes==1);
    EXPECT(Remote.WireCalls==Phase+1&&Remote.Stream==0&&!Remote.GetSnapshotObject());
    EXPECT(Remote.Reliable==(Phase==0||Phase==2||Phase==4||Phase==5));
    const double Period=Phase>=2&&Phase<=4?GetDefault<UBYMSettings>()->BattleSnapshotIntervalSeconds:GetDefault<UBYMSettings>()->YardSnapshotIntervalSeconds;
    EXPECT(std::abs(Remote.NextSnapshotAt-1000.-Period)<1e-5);
    EXPECT(!Remote.Payload.Contains("catalog")&&!Frames.Next->HasField("catalog"));
    Counter::Clear();Host.ApplySnapshotJson(Remote.Payload);
    EXPECT(Counter::Reads==1&&Counter::Writes==0);
    EXPECT(Host.Observed==Host.GetSnapshotObject()&&Host.Observed->HasField("catalog"));
    EXPECT(Host.Observed!=Frames.Next&&Host.SnapshotRevision==26+Phase);
 }
 EXPECT(Host.SelectionClears==2);
 const auto Before=Host.GetSnapshotObject();
 Host.ApplySnapshotJson("invalid");
 Host.ApplySnapshotObject(nullptr);
 EXPECT(Host.GetSnapshotObject()==Before&&Host.SnapshotRevision==31);
 Counter::Clear();Host.ApplySnapshotJson(FString(1000001,' '));
 EXPECT(Counter::Reads==0&&Host.GetSnapshotObject()==Before&&Host.SnapshotRevision==31);
 std::cout<<Assertions<<" snapshot publication assertions passed\n";
}
'''

def run(cxx):
    pc, header = CONTROLLER.read_text(), HEADER.read_text()
    server = (RUNTIME/'Private/BYMServerSubsystem.cpp').read_text()
    settings = (RUNTIME/'Public/BYMSettings.h').read_text()
    fields = re.findall(r'^\s*((?:FString|int32|float|bool)\s+\w+\s*=\s*[^;]+;)', settings, re.M)
    helpers, _, enrichment, _ = production_parts()
    getter = member(header, 'TSharedPtr<FJsonObject> GetSnapshotObject() const')
    stubs = STUBS.replace('__METADATA__',controller_fields()).replace('__GETTER__',getter)
    methods = ''.join(member(server, sig) for sig in [
        '    FString JSON(', '    FString Failure(', 'FString UBYMServerSubsystem::EncodeSnapshot(',
        'TSharedPtr<FJsonObject> UBYMServerSubsystem::GetSnapshotObject('])
    methods += member(pc, 'void ABYMPlayerController::RefreshSnapshot(')
    methods += member(pc, 'void ABYMPlayerController::ApplySnapshotJson(')
    apply = member(pc, 'void ABYMPlayerController::ApplySnapshotObject(')
    methods += apply[:apply.index('#if WITH_DEV_AUTOMATION_TESTS')]+'}\n'
    source = COMMON+'struct UBYMSettings {\n'+'\n'.join(fields)+'\n};\n'+stubs+helpers+methods+enrichment+TEST
    with tempfile.TemporaryDirectory(prefix='bym-snapshot-') as td:
        cpp = Path(td)/'snapshot.cpp'
        binary = Path(td)/'snapshot'
        cpp.write_text(source)
        subprocess.run([cxx,'-std=c++17','-Wall','-Wextra','-Werror','-Wshadow','-Wno-unused-parameter',
                        '-Wno-misleading-indentation','-I'+str(ADAPTERS),'-I'+str(RUNTIME/'Public'),
                        str(cpp),'-o',str(binary)], check=True)
        env = dict(os.environ,BYM_OFFLINE_CONTENT=str(ROOT/'Plugins/BackyardMMO/Content'))
        return subprocess.run([str(binary)],check=True,env=env,capture_output=False)

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cxx',default=os.environ.get('CXX','g++'))
    run(parser.parse_args().cxx)
