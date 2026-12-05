#!/usr/bin/env python3
"""Compare presentation work using real yard and battle views from the simulation benchmark.

Supply the 0.4.0 release archive and a snapshot JSONL. Uses both releases' actual
catalog enrichment bodies and lightweight consumers that reproduce the prior
controller, board and HUD reads. Excludes boot, simulation, draw and widget work.
"""
import argparse, hashlib, json, os, subprocess, tempfile, zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
PLUGIN = HERE.parents[1] / 'Plugins/BackyardMMO'
MODULE = PLUGIN / 'Source/BackyardMMO'
PRELUDE = r'''
#include "CoreMinimal.h"
#include "BYMCatapultRules.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include <ctime>
#include <stdexcept>
'''

def harness(name, header, cpp):
    fields = header[header.index('    TSharedPtr<FJsonObject> LocalCatalog;'):header.index('    BYMNetworkStream::FSender')]
    fields += header[header.index('    TSharedPtr<FJsonObject> LocalChampionRules'):header.index('    TSharedPtr<FJsonObject> SelectedChaosQuote;')]
    code = 'namespace '+name+' {\nclass ABYMPlayerController { public:\n'+fields+'\nFString StatusMessage;\nFString EnrichSnapshotLocally(const FString& Json);\n'
    if name == 'Current':
        code += 'void EnrichSnapshotObject(const TSharedPtr<FJsonObject>& SnapshotObject);\n'
    return code + '};\n'+cpp[cpp.index('FString ABYMPlayerController::EnrichSnapshotLocally('):]+'\n}\n'

TEST = r'''
using Obj = TSharedPtr<FJsonObject>;
static double ms(std::clock_t t) { return (std::clock()-t)*1000./CLOCKS_PER_SEC; }
static void emit(const char* tag, std::vector<double> a) {
    std::sort(a.begin(),a.end());
    std::cout<<tag<<" "<<a.size()<<" "<<a[a.size()/2]<<" "<<a[(a.size()*95+99)/100-1]<<" "<<a.back()<<"\n";
}
int main(int argc, char** argv) {
    if(argc!=2)return 1;
    std::ifstream file(argv[1]);
    Previous::ABYMPlayerController oldPC;
    Current::ABYMPlayerController newPC;
    std::string line;
    FString lastText;
    Obj retained, oldBoard, oldHUD, oldPCState;
    std::vector<double> before[2], direct[2], decoded[2];
    while(std::getline(file,line)) {
        const FString raw(line);
        auto fresh=ReadJson(raw);
        const int phase=ObjectField(fresh,"battle")?1:0;
        if(!fresh || !ObjectField(fresh,"yard"))return 2;
        if(lastText.IsEmpty()){
            lastText=oldPC.EnrichSnapshotLocally(raw);
            retained=ReadJson(raw); newPC.EnrichSnapshotObject(retained);
            if(WriteJson(retained.ToSharedRef())!=lastText)return 3;
            oldPCState=ReadJson(lastText);oldHUD=ReadJson(lastText);oldBoard=ReadJson(lastText);
        }
        // The former path read the previous identity plus three consumers.
        // Only one raw read is charged. Additional authority conversions and
        // command-specific lookups are deliberately excluded.
        auto start=std::clock();
        const FString previous=StringField(ObjectField(ReadJson(lastText),"yard"),"id");
        lastText=oldPC.EnrichSnapshotLocally(raw);
        oldPCState=ReadJson(lastText); oldBoard=ReadJson(lastText); oldHUD=ReadJson(lastText);
        before[phase].push_back(ms(start));
        if(previous.IsEmpty()||!oldBoard||!oldPCState||!oldHUD)return 4;
        // On a listen server the simulation hands over a fresh object. The
        // input reconstruction above stands in for that producer, outside timing.
        start=std::clock();
        const auto current=StringField(ObjectField(retained,"yard"),"id");
        newPC.EnrichSnapshotObject(fresh); retained=fresh;
        direct[phase].push_back(ms(start));
        if(current!=previous||WriteJson(retained.ToSharedRef())!=lastText)return 5;
        fresh.Reset();
        start=std::clock();
        auto remote=ReadJson(raw); newPC.EnrichSnapshotObject(remote); retained=remote;
        decoded[phase].push_back(ms(start));
        if(WriteJson(retained.ToSharedRef())!=lastText)return 6;
    }
    for(int i=0;i<2;++i){
        if(before[i].size()<10)return 7;
        emit(i?"battle_040":"yard_040",before[i]);
        emit(i?"battle_local":"yard_local",direct[i]);
        emit(i?"battle_remote":"yard_remote",decoded[i]);
    }
}
'''

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('baseline',type=Path)
    ap.add_argument('jsonl',type=Path)
    args=ap.parse_args()
    with zipfile.ZipFile(args.baseline) as z:
        def old(path):
            return z.read('BackyardMonstersNXT-v0.4.0/Plugins/BackyardMMO/Source/BackyardMMO/'+path).decode()
        h,c='Public/BYMPlayerController.h','Private/BYMPlayerController.cpp'
        current=(MODULE/c).read_text()
        helpers=current[current.index('    TSharedPtr<FJsonObject> ReadJson('):current.index('    void Wipe(')]
        source=PRELUDE+helpers+harness('Previous',old(h),old(c))+harness('Current',(MODULE/h).read_text(),current)+TEST
    with tempfile.TemporaryDirectory() as tmp:
        path=Path(tmp)
        (path/'main.cpp').write_text(source)
        subprocess.run([os.getenv('CXX','g++'),'-O2','-std=c++17','-I'+str(HERE/'Adapters'),'-I'+str(MODULE/'Public'),str(path/'main.cpp'),'-o',str(path/'check')],check=True)
        result=subprocess.run([str(path/'check'),str(args.jsonl)],env=dict(os.environ,BYM_OFFLINE_CONTENT=str(PLUGIN/'Content')),stdout=subprocess.PIPE,text=True,check=True)
    rows={}
    for row in result.stdout.splitlines():
        tag,n,median,p95,maximum=row.split()
        rows[tag]=dict(samples=int(n),median=float(median),p95=float(p95),maximum=float(maximum))
    print(json.dumps(dict(result='PASS',scope=__doc__,unit='portable process CPU milliseconds per warm refresh',output_parity='Every enriched view matches 0.4.0 byte-for-byte under the adapter serializer.',harness_sha256=hashlib.sha256(source.encode()).hexdigest(),input_sha256=hashlib.sha256(args.jsonl.read_bytes()).hexdigest(),timings=rows),indent=2))
if __name__=='__main__':
    main()
