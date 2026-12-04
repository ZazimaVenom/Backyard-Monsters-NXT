#!/usr/bin/env python3
"""Exercise the actual local exit/leave helpers with explicit Unreal substitutes.

No engine, save I/O, process exit, Slate rendering or Windows link is executed.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import re
import subprocess
import tempfile
from pathlib import Path

ROOT=Path(__file__).resolve().parents[2]
RUNTIME=ROOT/'Plugins/BackyardMMO/Source/BackyardMMO'
ADAPTERS=Path(__file__).resolve().parent/'Adapters'
CONTROLLER=RUNTIME/'Private/BYMPlayerController.cpp'
HUD=RUNTIME/'Private/BYMHUD.cpp'


def member(source: str, signature: str) -> str:
    start=source.index(signature);opening=source.index('{',start);depth=1;cursor=opening+1
    while depth:
        if source[cursor]=='{':depth+=1
        if source[cursor]=='}':depth-=1
        cursor+=1
    return source[start:cursor]+'\n'


def wiring(source: str) -> list[str]:
    menu=member(source,'    TSharedRef<SWidget> MenuDialog()')
    button=member(source,'    TSharedRef<SWidget> MenuSessionButton(')
    action=member(source,'    void MenuSessionAction(')
    checks={
        'explicit visible Exit Game action': 'MenuSessionButton(TEXT("Exit Game"),true)' in menu and 'Actions->AddSlot().AutoHeight().Padding(0,4)[Exit]' in menu,
        'retained local leave action': 'TEXT("Stop host and return to menu"):TEXT("Log out"),false' in menu and '[Leave]' in menu,
        'session callbacks remain bound': 'MenuSessionAction(bExitGame)' in button,
        'pending commands cannot block leaving': 'Idle()' not in button and 'Idle()' not in action,
        'information yields height before fixed actions': 'Body->AddSlot().FillHeight(1).Padding(0,0,0,10)[Information]' in menu and 'Body->AddSlot().AutoHeight()[Actions]' in menu,
        'session helpers call the real controller routes': 'PC->ExitGame()' in action and 'PC->LeaveServer()' in action,
        'failed host save is surfaced inside menu': 'MenuExitError=PC->StatusMessage' in action and 'return MenuExitError;' in menu,
    }
    return [name for name,ok in checks.items() if not ok]


PRELUDE=r'''
#include "CoreMinimal.h"
#include <iostream>
#undef WITH_DEV_AUTOMATION_TESTS
#define WITH_DEV_AUTOMATION_TESTS 0
struct UBYMSettings { bool bSaveOnShutdown=true; };
UBYMSettings Settings;
template<class T>const T* GetDefault(){return &Settings;}
struct UBYMServerSubsystem {
 bool Success=true,Running=true;int Calls=0;
 bool IsAuthorityRunning()const{return Running;}
 bool SaveNow(FString& Error){++Calls;if(!Success)Error=TEXT("disk full");return Success;}
};
struct UGameInstance {
 UBYMServerSubsystem* Server=nullptr;
 template<class T>T* GetSubsystem(){return static_cast<T*>(Server);}
};
struct ABYMPlayerController {
 bool Local=true,Host=false;UGameInstance* GI=nullptr;FString StatusMessage;int Leaves=0;
 bool IsLocalController()const{return Local;}
 bool IsHost()const{return Host;}
 UGameInstance* GetGameInstance()const{return GI;}
 void LeaveServer(){++Leaves;}
 bool ExitGame();
};
namespace EQuitPreference { enum Type { Quit,Background }; }
struct UKismetSystemLibrary {
 static inline int Calls=0;static inline const void* Context=nullptr;
 static inline ABYMPlayerController* Player=nullptr;static inline EQuitPreference::Type Preference=EQuitPreference::Background;
 static inline bool Ignore=true;
 static void QuitGame(const void* C,ABYMPlayerController* P,EQuitPreference::Type Q,bool I){++Calls;Context=C;Player=P;Preference=Q;Ignore=I;}
};
'''
TESTS=r'''
int main(){
 int Assertions=0;
 #define CHECK(C) do{++Assertions;if(!(C)){std::cerr<<"line "<<__LINE__<<": "<<#C<<'\n';return 1;}}while(false)
 UBYMServerSubsystem Server;UGameInstance GI;GI.Server=&Server;
 auto P=MakeShared<ABYMPlayerController>();P->GI=&GI;P->Host=true;
 P->Local=false;CHECK(!P->ExitGame());CHECK(Server.Calls==0);CHECK(UKismetSystemLibrary::Calls==0);
 P->Local=true;P->GI=nullptr;CHECK(P->ExitGame());CHECK(UKismetSystemLibrary::Calls==1);CHECK(P->StatusMessage.IsEmpty());
 P->GI=&GI;GI.Server=nullptr;CHECK(P->ExitGame());CHECK(UKismetSystemLibrary::Calls==2);CHECK(P->StatusMessage.IsEmpty());
 GI.Server=&Server;Server.Running=false;CHECK(P->ExitGame());CHECK(Server.Calls==0);CHECK(UKismetSystemLibrary::Calls==3);
 Server.Running=true;Server.Success=false;CHECK(!P->ExitGame());CHECK(Server.Calls==1);CHECK(UKismetSystemLibrary::Calls==3);CHECK(P->StatusMessage.Contains(TEXT("disk full")));CHECK(P->StatusMessage.Contains(TEXT("still running")));
 Server.Success=true;CHECK(P->ExitGame());CHECK(Server.Calls==2);CHECK(UKismetSystemLibrary::Calls==4);CHECK(UKismetSystemLibrary::Context==P.Get());CHECK(UKismetSystemLibrary::Player==P.Get());CHECK(UKismetSystemLibrary::Preference==EQuitPreference::Quit);CHECK(!UKismetSystemLibrary::Ignore);
 P->Host=false;Server.Success=false;CHECK(P->ExitGame());CHECK(Server.Calls==2);CHECK(UKismetSystemLibrary::Calls==5);
 P->Host=true;P->GI=nullptr;Settings.bSaveOnShutdown=false;CHECK(P->ExitGame());CHECK(Server.Calls==2);CHECK(UKismetSystemLibrary::Calls==6);
 Settings.bSaveOnShutdown=true;P->GI=&GI;
 FMenu Menu;Menu.PC=P;Menu.MenuSessionAction(true);CHECK(Server.Calls==3);CHECK(UKismetSystemLibrary::Calls==6);CHECK(Menu.MenuExitError.Contains(TEXT("disk full")));
 Server.Success=true;Menu.MenuSessionAction(true);CHECK(Server.Calls==4);CHECK(UKismetSystemLibrary::Calls==7);CHECK(Menu.MenuExitError.IsEmpty());
 P->Host=false;Menu.MenuSessionAction(false);CHECK(P->Leaves==1);CHECK(UKismetSystemLibrary::Calls==7);CHECK(Server.Calls==4);
 Menu.MenuSessionAction(true);CHECK(P->Leaves==1);CHECK(UKismetSystemLibrary::Calls==8);CHECK(Server.Calls==4);
 Menu.PC.Reset();Menu.MenuSessionAction(true);Menu.MenuSessionAction(false);CHECK(UKismetSystemLibrary::Calls==8);CHECK(P->Leaves==1);
 std::cout<<Assertions<<" actual exit/leave assertions passed\n";return 0;
}

'''


def run(cxx: str)->dict:
    paths={Path(__file__).resolve(),CONTROLLER,HUD,RUNTIME/'Public/BYMPlayerController.h',RUNTIME/'Private/BYMGameInstance.cpp',RUNTIME/'Private/BYMServerSubsystem.cpp',RUNTIME/'Public/BYMSettings.h'}
    paths.update(ADAPTERS.glob('*.h'))
    def hashes():return {p.relative_to(ROOT).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)}
    before=hashes();hud=HUD.read_text();controller=CONTROLLER.read_text()
    errors=wiring(hud)
    if errors:raise RuntimeError('Menu wiring: '+', '.join(errors))
    negative=hud.replace('Actions->AddSlot().AutoHeight().Padding(0,4)[Exit]','Actions->AddSlot().AutoHeight().Padding(0,4)[SNullWidget::NullWidget]')
    if not wiring(negative):raise RuntimeError('Missing exit row negative control escaped')
    if '#include "Kismet/KismetSystemLibrary.h"' not in controller:raise RuntimeError('QuitGame needs its direct Kismet header')
    shutdown=member((RUNTIME/'Private/BYMGameInstance.cpp').read_text(),'void UBYMGameInstance::Shutdown()')
    if 'Server->StopAuthority()' not in shutdown:raise RuntimeError('Normal GameInstance shutdown must retain host stop/save')
    stop=member((RUNTIME/'Private/BYMServerSubsystem.cpp').read_text(),'void UBYMServerSubsystem::StopAuthority()')
    if 'bSaveOnShutdown' not in stop or 'SaveInternal(Error)' not in stop:raise RuntimeError('Host shutdown must retain enabled save flush')
    action=member(hud,'    void MenuSessionAction(')
    code=PRELUDE+member(controller,'bool ABYMPlayerController::ExitGame()')+'\nstruct FMenu { TSharedPtr<ABYMPlayerController> PC;FString MenuExitError;\n'+action+'\n};\n'+TESTS
    with tempfile.TemporaryDirectory(prefix='bym-menu-exit-') as temp:
        cpp=Path(temp)/'test.cpp';binary=Path(temp)/'test';cpp.write_text(code)
        built=subprocess.run([cxx,'-std=c++17','-O1','-Wall','-Wextra','-Werror','-I'+str(ADAPTERS),str(cpp),'-o',str(binary)],text=True,capture_output=True)
        if built.returncode:raise RuntimeError(built.stderr)
        tested=subprocess.run([str(binary)],text=True,capture_output=True)
        if tested.returncode:raise RuntimeError(tested.stdout+tested.stderr)
    match=re.search(r'(\d+) actual exit/leave assertions passed',tested.stdout)
    after=hashes();changed=[p for p,h in before.items() if after.get(p)!=h]
    if changed:raise RuntimeError('Menu exit inputs changed: '+', '.join(changed))
    return {'result':'PASS','assertions':int(match[1]),'source_contract_checks':11,'scope':'Actual controller ExitGame and HUD MenuSessionAction bodies with substituted engine quit/save/local-role services, plus source wiring contracts. No actual save I/O, native shutdown, Slate layout, UHT/UBT or Windows build.','output':tested.stdout,'inputs_changed_during_run':changed,'sha256':before}

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--cxx',default='g++');parser.add_argument('--record',action='store_true');args=parser.parse_args()
    report=run(args.cxx);text=json.dumps(report,indent=2)+'\n'
    if args.record:Path(__file__).with_name('menu-exit-results.json').write_text(text)
    print(text)
