#!/usr/bin/env python3
"""Exercise the frame logger and local tick cadence using a synthetic clock.
No Unreal process, rendering or real frame measurements are involved."""
from check_admin_controller import ADAPTERS, CONTROLLER, HEADER, member
from pathlib import Path
import tempfile, subprocess, os, json, hashlib

PRE=r'''
#include "CoreMinimal.h"
#define UE_LOG(...)
struct FPlatformTime { static inline double Now=1.; static double Seconds(){return Now;} };
struct Super { static void Tick(float) {} };
struct Frames : TArray<double> {
    using TArray<double>::Reset;
    void Reset(int32 N){ Reset(); Reserve(N); }
};
struct ABYMPlayerController {
 bool Local=true, Authority=true;
 bool IsLocalController()const{return Local;}
 bool HasAuthority()const{return Authority;}
 bool IsMenuWorld()const{return false;}
 void FlushPendingMapRequest(){} void FlushCatapultCancellation(){}
 void FlushServerMapRequest(){} void FlushNetworkPayloads(){}
 void DisconnectAbusiveClient(const FString&){}
 void RefreshSnapshot(){FPlatformTime::Now+=.0075; NextSnapshotAt=FPlatformTime::Now+2.;}
 FString AuthenticatedId="local",StatusMessage;
 double NextSnapshotAt=0,ConnectedAt=1.;
 void BYMFrameStats(); void Tick(float);
'''
MAIN=r'''
int main(){
 ABYMPlayerController P;
 int n=0;
 #define CHECK(x) do{ ++n; if(!(x)){std::cerr<<#x<<std::endl;return 1;} }while(false)
 P.Local=false; P.BYMFrameStats(); CHECK(!P.bMeasuringFrames);
 P.Local=true; P.BYMFrameStats(); CHECK(P.bMeasuringFrames);
 P.BYMFrameStats(); CHECK(!P.bMeasuringFrames&&P.StatusMessage.Contains("before a full interval"));
 P.BYMFrameStats();
 P.Tick(0); CHECK(P.FrameIntervalsMs.IsEmpty());
 for (int i=1;i<=100;i++){
   FPlatformTime::Now=1.+i*.016+(i>=99?.084:0.);
   P.Tick(.016f);
 }
 P.BYMFrameStats();
 CHECK(P.StatusMessage.Contains("100 game ticks"));
 CHECK(P.StatusMessage.Contains("p95 16.00 ms"));
 CHECK(P.StatusMessage.Contains("p99 16.00 ms"));
 CHECK(P.StatusMessage.Contains("worst 100.00 ms"));
 CHECK(P.StatusMessage.Contains("1 over 33.33 ms"));
 CHECK(P.StatusMessage.Contains("peak host refresh 7.50 ms"));
 CHECK(P.FrameIntervalsMs.IsEmpty());
 P.Authority=false; P.BYMFrameStats();
 for(int i=0;i<=3600;i++){FPlatformTime::Now+=1./60.;P.Tick(1.f/60.f);}
 CHECK(!P.bMeasuringFrames);
 CHECK(P.StatusMessage.Contains("3600 game ticks, 60.0 FPS avg"));
 CHECK(!P.StatusMessage.Contains("peak host refresh"));
 CHECK(P.FrameIntervalsMs.IsEmpty());
 std::cout<<n<<" synthetic frame sampling checks passed";
}
'''

def main():
    cpp=CONTROLLER.read_text()
    begin=member(cpp,'void ABYMPlayerController::BeginPlay(')
    assert begin.index('if (!IsLocalController())')<begin.index('SetActorTickInterval(0.f)')
    h=HEADER.read_text()
    fields=h[h.index('    bool bMeasuringFrames'):h.index('    double RateWindowAt')].replace('TArray<double> FrameIntervalsMs','Frames FrameIntervalsMs')
    code=PRE+fields+'};\n'+member(cpp,'void ABYMPlayerController::Tick(')+member(cpp,'void ABYMPlayerController::BYMFrameStats(')+MAIN
    with tempfile.TemporaryDirectory() as tmp:
        path=Path(tmp)
        (path/'main.cpp').write_text(code)
        subprocess.run([os.getenv('CXX','g++'),'-std=c++17','-I'+str(ADAPTERS),str(path/'main.cpp'),'-o',str(path/'check')],check=True)
        result=subprocess.check_output([str(path/'check')],text=True)
    print(json.dumps(dict(result='PASS',scope=__doc__,output=result,code_sha256=hashlib.sha256(code.encode()).hexdigest()),indent=2))
if __name__=='__main__':
    main()
