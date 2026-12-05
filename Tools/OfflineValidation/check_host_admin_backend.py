#!/usr/bin/env python3
"""Execute production host-admin methods with explicit engine/I/O substitutes.

This is not an Unreal build, native SaveGame execution, a real connection kick,
Slate rendering, or live network test. The fixture executes the real parser,
permission checks, command dispatch, auth revalidation and moderation transaction. The host frame
fixture counts dispatches into a substitute simulation with a controlled clock.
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
FIXTURES=Path(__file__).resolve().parent/'HostAdminBackend'
SERVER=RUNTIME/'Private/BYMServerSubsystem.cpp'
HEADER=RUNTIME/'Public/BYMServerSubsystem.h'

def member(text: str, signature: str) -> str:
    """Extract a production definition, preserving its source text unchanged."""
    start=text.index(signature)
    at=text.index('{',start)
    opening=at
    depth=0
    state='code'
    while at<len(text):
        c=text[at];n=text[at:at+2]
        if state=='line':
            if c=='\n':state='code'
        elif state=='block':
            if n=='*/':state='code';at+=1
        elif state in ('string','char'):
            if c=='\\':at+=1
            elif c==('"' if state=='string' else "'"):state='code'
        else:
            if n=='//':state='line';at+=1
            elif n=='/*':state='block';at+=1
            elif c=='"':state='string'
            elif c=="'":state='char'
            elif c=='{':depth+=1
            elif c=='}':
                depth-=1
                if depth==0:return text[start:at+1]+'\n'
        at+=1
    raise RuntimeError('Unterminated production definition: '+signature)

def enhanced_core() -> str:
    s=(ADAPTERS/'CoreMinimal.h').read_text()
    s=s.replace('class FString:public std::string {','enum class ESPMode { NotThreadSafe, ThreadSafe };\nclass FString:public std::string {')
    # Keep FString enhancements in this isolated fixture; shared adapters are unchanged.
    s=s.replace(' int32 Compare(',''' FString ToLower()const{FString s=*this;for(char& c:s)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));return s;}
 bool Equals(const FString&other,ESearchCase kind=ESearchCase::CaseSensitive)const{return Compare(other,kind)==0;}
 FString TrimStartAndEnd()const{size_t a=0,b=size();while(a<b&&std::isspace(static_cast<unsigned char>((*this)[a])))++a;while(b>a&&std::isspace(static_cast<unsigned char>((*this)[b-1])))--b;return substr(a,b-a);}
 FString& TrimStartAndEndInline(){*this=TrimStartAndEnd();return *this;}
 int32 Compare(''')
    s=s.replace('template<class T>class TSharedPtr:', 'template<class T, ESPMode Mode=ESPMode::NotThreadSafe>class TSharedPtr:')
    s=s.replace('template<class U>TSharedPtr(const TSharedPtr<U>&p)', 'template<class U,ESPMode Other>TSharedPtr(const TSharedPtr<U,Other>&p)')
    s=s.replace(' TSharedPtr<T> ToSharedRef()', ' TSharedPtr<T,Mode> ToSharedRef()')
    s=s.replace('template<class T>using TSharedRef=TSharedPtr<T>;', 'template<class T,ESPMode Mode=ESPMode::NotThreadSafe>using TSharedRef=TSharedPtr<T,Mode>;')
    s=s.replace('template<class T,class...A>TSharedPtr<T> MakeShared(A&&...a){return TSharedPtr<T>(std::make_shared<T>(std::forward<A>(a)...));}', 'template<class T,ESPMode Mode=ESPMode::NotThreadSafe,class...A>TSharedPtr<T,Mode> MakeShared(A&&...a){return TSharedPtr<T,Mode>(std::make_shared<T>(std::forward<A>(a)...));}')
    s=s.replace('template<class T>using TUniquePtr=std::unique_ptr<T>;', '''template<class T>class TUniquePtr:public std::unique_ptr<T>{public:using std::unique_ptr<T>::unique_ptr;TUniquePtr()=default;TUniquePtr(std::unique_ptr<T>&& p):std::unique_ptr<T>(std::move(p)){}bool IsValid()const{return this->get()!=nullptr;}void Reset(){this->reset();}};''')
    s=s.replace(' static double FloorToDouble(double v)', ' static double CeilToDouble(double v){return std::ceil(v); }\n static double FloorToDouble(double v)')
    s+='\ntemplate<class Signature>using TFunction=std::function<Signature>;\n'
    return s


METHODS=[
 'bool UBYMServerSubsystem::IsHostWorld() const',
 'bool UBYMServerSubsystem::TickAuthority(',
 'bool UBYMServerSubsystem::IsAuthorityRunning() const',
 'bool UBYMServerSubsystem::SaveNow(',
 'bool UBYMServerSubsystem::ConsumeAttempt(',
 'TSharedPtr<FBYMPreparedAuthentication, ESPMode::ThreadSafe> UBYMServerSubsystem::PrepareAuthentication(',
 'bool UBYMServerSubsystem::FinishAuthentication(',
 'void UBYMServerSubsystem::Disconnect(',
 'bool UBYMServerSubsystem::IsAccountOnline(',
 'bool UBYMServerSubsystem::IsLocalHostConnection(',
 'bool UBYMServerSubsystem::CanUseHostAdmin(',
 'bool UBYMServerSubsystem::IsProtectedHostAccount(',
 'void UBYMServerSubsystem::AddAdminEvent(',
 'void UBYMServerSubsystem::DrainSimulationActivity()',
 'void UBYMServerSubsystem::RevokeAccountSession(',
 'bool UBYMServerSubsystem::CommitAccountBan(',
 'FString UBYMServerSubsystem::GetHostAdminSnapshot(',
 'FString UBYMServerSubsystem::ExecuteHostAdmin(',
]
SIMULATION=r'''
#pragma once
#include "CoreMinimal.h"
#include "Templates/Function.h"
struct FBYMServerActivity { double Time=0;FString Category,Actor,Message; };
class FBYMSimulation {
public:TSet<FString> Yards;TMap<FString,bool> Online;TArray<FBYMServerActivity> Activity;
 int32 TickCalls=0,PumpCalls=0,InlineRivalTicks=0;
 bool InBattle=false;
 double LastTickTime=0;float LastElapsed=0;
 bool HasActiveBattles()const{return InBattle;}
 void Tick(double Now,float Elapsed,bool DeferRivals=false){
  ++TickCalls;LastTickTime=Now;LastElapsed=Elapsed;
  if(!DeferRivals)++InlineRivalTicks;
 }
 void PumpRivals(){++PumpCalls;}
 int32 GrantCalls=0;int64 GrantUnits=0,LastGrantAmount=0;bool GrantAllowed=true;FString LastGrantId,LastGrantKind,LastGrantItem;
 bool GrantAdmin(const FString& Id,const FString& Kind,const FString& Item,int64 Amount,TFunctionRef<bool(FString&)> Commit,FString& Result,FString& Error){
  ++GrantCalls;LastGrantId=Id;LastGrantKind=Kind;LastGrantItem=Item;LastGrantAmount=Amount;Result.Reset();Error.Reset();
  if(!GrantAllowed){Error=TEXT("fixture grant capacity failure");return false;}
  const int64 Previous=GrantUnits;GrantUnits+=Amount;
  if(!Commit(Error)){GrantUnits=Previous;Error+=TEXT(" The grant was rolled back.");return false;}
  Result=FString::Printf(TEXT("Granted %lld test units; new value %lld."),static_cast<long long>(Amount),static_cast<long long>(GrantUnits));return true;
 }
 bool AddPlayer(const FString& Id,const FString&,FString&){Yards.Add(Id);return true;}
 void RemovePlayer(const FString& Id){Yards.Remove(Id);}
 void SetPlayerOnline(const FString& Id,bool Value){Online.Add(Id,Value);}
 void DrainServerActivity(TArray<FBYMServerActivity>& Out){Out=Activity;Activity.Reset();}
 int32 GetActiveRivalCount()const{return 1000;}
 int32 GetActiveBattleCount()const{return 3;}
};
'''
MOCKS=r'''
static bool FixtureSaveAccountsSuccess=true,FixtureWorldSaveSuccess=true;
static int32 FixtureSaveAccountsCalls=0,FixtureWorldSaveCalls=0;
static TMap<FString,FBYMStoredAccount> FixtureCommittedAccounts;
UBYMServerSubsystem::UBYMServerSubsystem()=default;
UBYMServerSubsystem::~UBYMServerSubsystem()=default;
void UBYMServerSubsystem::Deinitialize(){}
void UBYMServerSubsystem::CleanupAuthState(){}
bool UBYMServerSubsystem::SaveAccounts(FString& Error){++FixtureSaveAccountsCalls;Error.Reset();if(!FixtureSaveAccountsSuccess){Error=TEXT("fixture disk failure");return false;}FixtureCommittedAccounts=Accounts;FixtureLifecycleCalls.Add(TEXT("account commit"));return true;}
bool UBYMServerSubsystem::SaveInternal(FString& Error){++FixtureWorldSaveCalls;Error.Reset();if(!FixtureWorldSaveSuccess){Error=TEXT("fixture world save failure");return false;}LastSaveUnix=FixtureUnix;return true;}
'''

def create_fixture(build: Path, source: str) -> Path:
    (build/'CoreMinimal.h').write_text(enhanced_core())
    (build/'BYMServerSubsystem.h').write_text(HEADER.read_text())
    for name,text in {
        'Containers/Ticker.h':'#pragma once\n',
        'Subsystems/GameInstanceSubsystem.h':'#pragma once\n',
        'BYMServerSubsystem.generated.h':'',
        'BYMSimulation.h':SIMULATION,
    }.items():
        path=build/name;path.parent.mkdir(parents=True,exist_ok=True);path.write_text(text)
    settings=(RUNTIME/'Public/BYMSettings.h').read_text()
    fields=re.findall(r'^\s*((?:FString|int32|float|bool)\s+\w+\s*=\s*[^;]+;)',settings,re.M)
    settings_code='struct UBYMSettings{\n'+'\n'.join(fields)+'\n};\nstatic UBYMSettings Settings;\ntemplate<class T>const T* GetDefault(){return &Settings;}\n'
    code=(FIXTURES/'engine_services.h').read_text().replace('#pragma once\n','',1)+'\n'+settings_code+'\n#include "BYMServerSubsystem.h"\n'
    code+=member(source,'struct FBYMPreparedAuthentication')+';\n'
    code+='constexpr int32 MaximumAccounts=100000;\n'
    for signature in ['    FString JSON(', '    FString Failure(', '    bool ParseJSON(', '    bool ValidUsername(', '    bool ValidPassword(']:code+=member(source,signature)
    code+=MOCKS
    for signature in METHODS:code+=member(source,signature)
    code+='\nint Assertions=0;\n#define CHECK(X) do{++Assertions;if(!(X)){std::cerr<<__LINE__<<": "<<#X<<"\\n";std::exit(1);}}while(false)\n'
    for name in ['policy_tests.inl','command_tests.inl','auth_tests.inl','grant_tests.inl','frame_tests.inl']:code+=(FIXTURES/name).read_text()+'\n'
    code+='int main(){TestPolicy();TestAuthorityAndRoster();TestModerationTransactions();TestHostCommandsAndLog();TestAuthenticationRevalidation();TestRegistrationCommitFailure();TestAdminGrantCommands();TestAuthorityFrames();std::cout<<Assertions<<" actual host-admin assertions passed\\n";}\n'
    cpp=build/'test.cpp';cpp.write_text(code);return cpp

def execute(cxx: str, build: Path, source: str) -> tuple[int,str]:
    cpp=create_fixture(build,source);binary=build/'test'
    cmd=[cxx,'-std=c++17','-O1','-Wall','-Wextra','-Werror','-Wno-unused-parameter','-Wno-type-limits','-I'+str(build),'-I'+str(ADAPTERS),'-I'+str(RUNTIME/'Public'),str(cpp),str(RUNTIME/'Private/BYMHostAdmin.cpp'),'-o',str(binary)]
    compiled=subprocess.run(cmd,text=True,capture_output=True)
    if compiled.returncode:raise RuntimeError(compiled.stdout+compiled.stderr)
    result=subprocess.run([str(binary)],text=True,capture_output=True)
    return result.returncode,result.stdout+result.stderr

def source_contracts(source: str, account_header: str, controller: str, controller_header: str) -> list[str]:
    errors=[]
    load=member(source,'bool UBYMServerSubsystem::LoadAccounts(')
    save=member(source,'bool UBYMServerSubsystem::SaveAccounts(')
    validate=member(source,'bool UBYMServerSubsystem::AddLoadedAccount(')
    for name in ['bBanned','BanUntilUnix','BannedAtUnix','BanReason','BannedBy']:
        if not re.search(r'UPROPERTY\(SaveGame\)\s+\w+\s+'+name+r'\b',account_header):errors.append('native SaveGame property '+name)
        if f'Record.{name} = Value.{name}' not in load:errors.append('native load '+name)
        if f'Value.{name} = Record.{name}' not in save:errors.append('native write '+name)
        if f'Actual.{name} != Expected.{name}' not in save:errors.append('native roundtrip verification '+name)
    if 'Saved->SchemaVersion != 1 && Saved->SchemaVersion != 2' not in load:errors.append('old native schema migration')
    if 'BYMHostAdmin::ValidBanRecord' not in validate:errors.append('loaded ban record validation')
    game_rpc=member(controller,'void ABYMPlayerController::ServerCommand_Implementation(')
    if 'ExecuteHostAdmin' in game_rpc or 'GetHostAdminSnapshot' in game_rpc or 'GrantAdmin' in game_rpc:errors.append('generic RPC isolation')
    if re.search(r'UFUNCTION\([^)]*(?:Server|Client)[^)]*\)[^;]*HostAdmin',controller_header):errors.append('admin must not expose RPC')
    snapshot=''.join(member(source,sign) for sign in ('FString UBYMServerSubsystem::GetSnapshot(',
        'TSharedPtr<FJsonObject> UBYMServerSubsystem::GetSnapshotObject(', 'FString UBYMServerSubsystem::EncodeSnapshot('))
    if any(x in snapshot for x in ['AdminEvents','BanReason','PasswordHash','BanUntilUnix']):errors.append('remote snapshot confidentiality')
    if 'Accounts = NativeAccounts;' not in member(source,'bool UBYMServerSubsystem::LoadWorld('):errors.append('native ban extensions survive legacy identity comparison')
    return errors

def utf16_checks(cxx: str, build: Path) -> tuple[int,str]:
    build.mkdir(parents=True,exist_ok=True)
    (build/'CoreMinimal.h').write_text((FIXTURES/'utf16_core.h').read_text())
    binary=build/'policy'
    result=subprocess.run([cxx,'-std=c++17','-O1','-Wall','-Wextra','-Werror','-I'+str(build),'-I'+str(RUNTIME/'Public'),str(FIXTURES/'utf16_tests.cpp'),str(RUNTIME/'Private/BYMHostAdmin.cpp'),'-o',str(binary)],capture_output=True,text=True)
    if result.returncode:raise RuntimeError(result.stdout+result.stderr)
    result=subprocess.run([str(binary)],capture_output=True,text=True)
    if result.returncode:raise RuntimeError(result.stdout+result.stderr)
    match=re.search(r'(\d+) UTF-16 policy assertions passed',result.stdout)
    return int(match[1]),result.stdout

def negatives(source: str) -> list[tuple[str,str]]:
    changes=[]
    def change(label,signature,old,new):
        body=member(source,signature)
        if old not in body:raise RuntimeError('Negative control no longer binds: '+label)
        changes.append((label,source.replace(body,body.replace(old,new,1),1)))
    change('local-controller check','bool UBYMServerSubsystem::CanUseHostAdmin(', '|| !Caller->IsLocalController()', '')
    change('bound reverse connection','bool UBYMServerSubsystem::CanUseHostAdmin(', '&& BoundConnection && *BoundConnection == Key', '&& (BoundConnection || true)')
    change('ban commit rollback','bool UBYMServerSubsystem::CommitAccountBan(', '*Account = Previous;\n        Error =', 'Error =')
    block='''        if (BYMHostAdmin::IsBanned(Account->bBanned, Account->BanUntilUnix, static_cast<double>(FDateTime::UtcNow().ToUnixTimestamp())))
        { Error = TEXT("This account is banned on this host."); return false; }
'''
    change('in-flight ban revalidation','bool UBYMServerSubsystem::FinishAuthentication(',block,'')
    change('permission revocation before kick','void UBYMServerSubsystem::RevokeAccountSession(', 'if (!Connection.IsEmpty()) Disconnect(Connection, AccountId);', '')
    change('shutdown save failure','FString UBYMServerSubsystem::ExecuteHostAdmin(', 'if (!SaveNow(Error))', 'if (false)')
    change('private credential leak','FString UBYMServerSubsystem::GetHostAdminSnapshot(', 'return JSON(Result);', 'Result->SetStringField(TEXT("passwordHash"), Accounts.FindChecked(Caller->GetAuthenticatedId()).PasswordHash); return JSON(Result);')
    change('bounded activity history','void UBYMServerSubsystem::AddAdminEvent(', 'if (AdminEvents.Num() >= BYMHostAdmin::MaximumEvents) AdminEvents.RemoveAt(0, AdminEvents.Num() - BYMHostAdmin::MaximumEvents + 1);', '')
    change('rival pump omitted','bool UBYMServerSubsystem::TickAuthority(', 'Simulation->PumpRivals();', '')
    return changes

def run(cxx: str,record: bool=False) -> dict:
    paths={Path(__file__).resolve(),SERVER,HEADER,RUNTIME/'Public/BYMHostAdmin.h',RUNTIME/'Private/BYMHostAdmin.cpp',RUNTIME/'Public/BYMAccountSaveGame.h',RUNTIME/'Public/BYMSettings.h',RUNTIME/'Public/BYMPlayerController.h',RUNTIME/'Private/BYMPlayerController.cpp',RUNTIME/'Public/BYMSimulation.h'}
    paths.update(p for p in FIXTURES.rglob('*') if p.is_file());paths.update(p for p in ADAPTERS.rglob('*') if p.is_file())
    def hashes():return {p.relative_to(ROOT).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)}
    before=hashes();source=SERVER.read_text()
    account_header=(RUNTIME/'Public/BYMAccountSaveGame.h').read_text();controller=(RUNTIME/'Private/BYMPlayerController.cpp').read_text();controller_header=(RUNTIME/'Public/BYMPlayerController.h').read_text()
    errors=source_contracts(source,account_header,controller,controller_header)
    if errors:raise RuntimeError('Host-admin source contracts: '+', '.join(errors))
    if not source_contracts(source,account_header.replace('UPROPERTY(SaveGame) bool bBanned','bool bBanned'),controller,controller_header):raise RuntimeError('Missing native SaveGame property negative escaped')
    marker='Object->SetObjectField(TEXT("server"), Server);'
    projected=member(source,'TSharedPtr<FJsonObject> UBYMServerSubsystem::GetSnapshotObject(')
    if marker not in projected:raise RuntimeError('Missing server projection for snapshot confidentiality control')
    leak=source.replace(projected,projected.replace(marker,marker+' Object->SetStringField(TEXT("secret"), PasswordHash);'))
    if 'remote snapshot confidentiality' not in source_contracts(leak,account_header,controller,controller_header):
        raise RuntimeError('Leaked credential in object snapshot was not detected')
    with tempfile.TemporaryDirectory(prefix='bym-admin-backend-') as temp:
        code,output=execute(cxx,Path(temp),source)
        if code:raise RuntimeError(output)
        utf16_count,utf16_output=utf16_checks(cxx,Path(temp)/'utf16')
        negative_results=[]
        for label,modified in negatives(source):
            failed,negative_output=execute(cxx,Path(temp),modified)
            if failed==0:raise RuntimeError('Behavioral negative control escaped: '+label)
            negative_results.append({'name':label,'required_failure':negative_output.strip()})
    matched=re.search(r'(\d+) actual host-admin assertions passed',output)
    changed=[name for name,digest in before.items() if hashes().get(name)!=digest]
    if changed:raise RuntimeError('Validation inputs changed: '+', '.join(changed))
    report={'result':'PASS','assertions':int(matched[1])+utf16_count,'subsystem_and_ascii_policy_assertions':int(matched[1]),'utf16_policy_assertions':utf16_count,'behavioral_negative_controls':negative_results,'native_property_negative_controls':1,'snapshot_confidentiality_negative_controls':1,'source_contract_checks':26,'production_subsystem_bodies':len(METHODS),'scope':'Actual complete BYMHostAdmin policy/parser (narrow and UTF-16 adapters) and selected actual server subsystem bodies with explicit engine role, roster, time, simulation dispatch counters, SaveAccounts/world I/O, and controller close services. No Unreal build, native .sav I/O, actual socket close, native UI or live networking executed.','output':output+utf16_output,'inputs_changed_during_run':changed,'sha256':before}
    if record:Path(__file__).with_name('host-admin-backend-results.json').write_text(json.dumps(report,indent=2)+'\n')
    return report

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--cxx',default='g++');parser.add_argument('--record',action='store_true');args=parser.parse_args();print(json.dumps(run(args.cxx,args.record),indent=2))
