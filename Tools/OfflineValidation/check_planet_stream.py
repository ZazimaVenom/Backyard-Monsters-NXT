#!/usr/bin/env python3
"""Exercise the compiled planet request and reply methods with a fake clock, RPC
loopback and explicit sender credit. No Unreal build, sockets or rendered UI."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile

from check_admin_controller import ADAPTERS, COMMON, CONTROLLER, HEADER, RUNTIME, member

ADAPTER = r'''
#include "BYMWorldMapViewRules.h"
struct FPlatformTime { static inline double Now = 1.; static double Seconds() { return Now; } };
struct FSender {
    bool Pending = false;
    int Queued = 0;
    bool HasInFlight() const { return Pending; }
    int GetQueuedFrames() const { return Queued; }
};
struct UBYMServerSubsystem {
    int Calls = 0;
    FString Operation, Account;
    TSharedPtr<FJsonObject> Latest;
    FString Execute(const FString& User, const FString& Op, const FString& Json)
    {
        ++Calls; Account = User; Operation = Op; Latest = ReadJson(Json);
        return TEXT("{\"ok\":true,\"map\":{\"available\":true}}");
    }
};
struct UGameInstance {
    UBYMServerSubsystem Server;
    template<class T> T* GetSubsystem() { return &Server; }
};
struct ABYMPlayerController {
    bool bAuthenticated=true, Authority=true, Local=false, Allowed=true;
    FString AuthenticatedId=TEXT("owner"), LastWorldMap, LastInfernoMap, LastTribeTargetMap, StatusMessage;
    TSharedPtr<FJsonObject> WorldMapResponse;
    int32 WorldMapRevision=0, InfernoMapRevision=0, TribeTargetRevision=0;
    UGameInstance GI;
    FSender NetworkSenders[3];
    int Sent=0, Channel=-1;
    bool Required=true;
    bool HasAuthority() const { return Authority; }
    bool IsLocalController() const { return Local; }
    bool AllowServerCall(int32, bool RequireAuth) { return Allowed && RequireAuth && !AuthenticatedId.IsEmpty(); }
    UGameInstance* GetGameInstance() { return &GI; }
    void ServerWorldMap(int32 X,int32 Y,int32 Radius,const FString& Cell,int32 Page)
    { ServerWorldMap_Implementation(X,Y,Radius,Cell,Page); }
    void QueueNetworkPayload(uint8 Id, const FString& Payload, bool MustDeliver)
    { ++Sent; Channel=Id; Required=MustDeliver; ApplyWorldMapJson(Payload); }
    void RequestWorldMap(int32,int32,int32,const FString&,int32);
    void ServerWorldMap_Implementation(int32,int32,int32,const FString&,int32);
    void FlushPendingMapRequest();
    void FlushServerMapRequest();
    void ApplyWorldMapJson(const FString&);
'''
TESTS = r'''
int main() {
    ABYMPlayerController PC;
    auto& Host=PC.GI.Server;
    PC.RequestWorldMap(-1,-1,15,"",0);
    EXPECT(PC.Sent==1 && Host.Calls==1 && PC.Channel==1 && !PC.Required);
    EXPECT(Host.Operation=="mapView" && Host.Account=="owner" && CatapultFlag(Host.Latest,"compactViewport"));
    EXPECT(CatapultNumber(Host.Latest,"x")==-1 && CatapultNumber(Host.Latest,"y")==-1);
    EXPECT(PC.WorldMapRevision==1 && CatapultFlag(ObjectField(PC.WorldMapResponse,"map"),"available"));
    // A long drag spans numerous local and server throttle windows. An
    // unacknowledged frame must not cause superseded host viewport rebuilds.
    auto& Credit=PC.NetworkSenders[1];
    Credit.Pending=true;
    for(int Step=1;Step<=120;++Step) {
        FPlatformTime::Now+=.017;
        PC.RequestWorldMap(490+Step,Step,15,"cell-490-1",0);
        PC.FlushPendingMapRequest();PC.FlushServerMapRequest();
        EXPECT(Host.Calls==1 && PC.Sent==1);
    }
    PC.RequestWorldMap(801,253,100,"cell-801-253",2);
    FPlatformTime::Now+=.31;
    PC.FlushPendingMapRequest();
    EXPECT(PC.bServerMapRequestQueued && PC.ServerMapX==801 && PC.ServerOwnedPage==2);
    Credit.Pending=false;Credit.Queued=1;
    PC.FlushServerMapRequest();EXPECT(Host.Calls==1);
    Credit.Queued=0;
    PC.FlushServerMapRequest();
    EXPECT(Host.Calls==2 && PC.Sent==2 && !PC.bServerMapRequestQueued);
    EXPECT(CatapultNumber(Host.Latest,"x")==801 && CatapultNumber(Host.Latest,"y")==253);
    EXPECT(CatapultNumber(Host.Latest,"ownedPage")==2 && CatapultNumber(Host.Latest,"radius")==15);
    EXPECT(StringField(Host.Latest,"selected")=="cell-801-253");
    PC.RequestWorldMap(801,253,15,"cell-801-253",2);
    FPlatformTime::Now+=.31;PC.FlushPendingMapRequest();EXPECT(Host.Calls==2);
    FPlatformTime::Now+=1.;PC.RequestWorldMap(801,253,15,"cell-801-253",2);EXPECT(Host.Calls==3);
    // Surface selections survive intervening Inferno and malformed messages.
    PC.ApplyWorldMapJson(R"({"ok":true,"infernoMap":{"entries":[]}})");
    PC.ApplyWorldMapJson("not-json");
    EXPECT(PC.InfernoMapRevision==1 && PC.WorldMapRevision==3);
    EXPECT(CatapultFlag(ObjectField(PC.WorldMapResponse,"map"),"available"));
    // A listen host has no remote chunk credits. Only local sessions bypass them.
    PC.Local=true;Credit.Pending=true;FPlatformTime::Now+=.32;
    PC.RequestWorldMap(802,253,4,"cell-802-253",0);EXPECT(Host.Calls==4);
    PC.bAuthenticated=false;FPlatformTime::Now+=.32;
    PC.RequestWorldMap(803,254,4,"cell-803-254",0);EXPECT(Host.Calls==4);
    std::cout<<Assertions<<" planet stream assertions passed\n";
}
'''


def main(cxx):
    source, header = CONTROLLER.read_text(), HEADER.read_text()
    helpers = ''.join(member(source, '    '+signature) for signature in (
        'TSharedPtr<FJsonObject> ReadJson(', 'FString WriteJson(', 'FString StringField(',
        'TSharedPtr<FJsonObject> ObjectField(', 'double CatapultNumber(', 'bool CatapultFlag('))
    methods = ''.join(member(source, 'void ABYMPlayerController::'+name+'(') for name in (
        'RequestWorldMap', 'FlushPendingMapRequest', 'ServerWorldMap_Implementation',
        'FlushServerMapRequest', 'ApplyWorldMapJson'))
    fields = header[header.index('    double LastLocalMapRequestAt'):header.index('    TWeakObjectPtr<ABYMBoard> Board;')]
    with tempfile.TemporaryDirectory(prefix='bym-planet-stream-') as temp:
        cpp, binary = Path(temp)/'stream.cpp', Path(temp)/'stream'
        cpp.write_text(COMMON + helpers + ADAPTER + fields + '};\n' + methods + TESTS)
        subprocess.run([cxx, '-std=c++17', '-O1', '-Wall', '-Wextra', '-Werror', '-Wno-unused-parameter',
                        '-I'+str(ADAPTERS), '-I'+str(RUNTIME/'Public'), '-I'+str(RUNTIME/'Private'),
                        str(cpp), '-o', str(binary)], check=True)
        report = subprocess.check_output([str(binary)], text=True).strip()
        print(json.dumps(dict(result='PASS', output=report, scope=__doc__), indent=2))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cxx', default='g++')
    main(parser.parse_args().cxx)
