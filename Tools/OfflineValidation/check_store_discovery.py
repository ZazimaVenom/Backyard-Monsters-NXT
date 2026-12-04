#!/usr/bin/env python3
"""Run real host store discovery, extracted HUD consent, purchase and transport.

The simulation/codec compile intact. Controller enrichment and HUD action methods
are extracted verbatim; Unreal APIs and Slate navigation/RPC sinks are explicit
substitutes. This is not a native Unreal or Windows packaging run.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

from run import PRODUCTION
from check_construction_discovery import ROOT, RUNTIME, ADAPTERS, HUD, PRELUDE, controller_fields, hud_domain_helpers, production_parts
from check_mission_discovery import member, command_allowlist, input_paths as common_input_paths


def hud_methods() -> str:
    source = HUD.read_text()
    signatures = [
        '    double ServerNow()const',
        '    TSharedPtr<FJsonObject> Yard()const',
        '    TSharedPtr<FJsonObject> Home()const',
        '    TSharedPtr<FJsonObject> Shop()const',
        '    TSharedPtr<FJsonObject> Battle()const',
        '    bool ViewingHome()const',
        '    TSharedPtr<FJsonObject> Product(const FString& Code)const',
        '    TArray<TSharedPtr<FJsonObject>> StoreProductEntries()const',
        '    void SelectStoreProduct(',
        '    FString StoreResourceName(',
        '    FString StoreProductText(',
        '    FString StoreProductOffer(',
        '    void PrepareStorePurchase(',
        '    bool StorePurchaseCurrent()const',
        '    void ConfirmStorePurchase()',
        '    void OpenStoreConsumable(',
        '    void StartAllRepairs()',
        '    TSharedPtr<FJsonObject> SpeedupJob(',
        '    TSharedPtr<FJsonObject> SpeedupOption(',
        '    FString MonsterWorkSpeedupBuilding()',
        '    void OpenBuildingSpeedup(',
        '    bool StoreSpeedupCurrent(',
        '    void UseStoreSpeedup(',
        '    int32 PublicStoreCombatMask(',
        '    bool PublicStoreBoostVisible(',
        '    FString PublicStoreBoostLabel(',
        '    FString WorkerIconTexture()',
    ]
    return hud_domain_helpers(member) + '\n' + '\n'.join(member(source, signature) for signature in signatures)


def store_binding_contract(source: str) -> list[str]:
    """Static wiring proof; native editor tests own real Slate event/geometry."""
    store = member(source, '    TSharedRef<SWidget> StoreDialog()')
    confirm = member(source, '    TSharedRef<SWidget> StoreConfirmationDialog()')
    speedup = member(source, '    TSharedRef<SWidget> SpeedupStoreDialog()')
    icon = member(source, '    TSharedRef<SWidget> StoreIcon(')
    checks = {
        'product rows use actual selection helper': 'SelectStoreProduct(Code);' in store,
        'consumable review uses actual consent helper': 'if(Consumable){PrepareStorePurchase(Code);return;}' in store,
        'list consumes actual category helper': 'const auto Products=StoreProductEntries();' in store,
        'confirmation uses actual purchase helper': '[this](){ConfirmStorePurchase();}' in confirm,
        'confirm button checks quote freshness': '[this](){return StorePurchaseCurrent();}' in confirm,
        'free repair button uses actual batch helper': '[this](){StartAllRepairs();}' in store,
        'repair button uses host availability': 'Bool(Shop(),TEXT("canStartAllRepairs"))' in store,
        'speedup button uses actual guarded command helper': 'UseStoreSpeedup(BuildingId,JobId,Kind,Code,Revision,Quote);' in speedup,
        'speedup button uses actual freshness helper': 'return StoreSpeedupCurrent(BuildingId,JobId,Kind,Code,Revision,Quote);' in speedup,
        'original square foreground keeps proportional dimensions': '.WidthOverride(71).HeightOverride(71)[SNew(SImage).Image(ImageBrush(Picture))]' in icon,
        'original store frame remains on top': 'source_client/shapes/367.png' in icon and '.WidthOverride(72).HeightOverride(72)' in icon,
        'original store background stays separate': 'source_client/shapes/364.png' in icon,
        'product list scrolls above pinned actions': 'Body->AddSlot().FillHeight(1)[Items]' in store and 'Body->AddSlot().AutoHeight()[Actions]' in store,

    }
    return [name for name, passed in checks.items() if not passed]


def check_store_bindings() -> int:
    source = HUD.read_text()
    failures = store_binding_contract(source)
    if failures: raise RuntimeError('Store UI wiring contract failed: ' + '; '.join(failures))
    if not store_binding_contract(source.replace('[this](){ConfirmStorePurchase();}', '[this](){}')):
        raise RuntimeError('Store purchase binding negative control was not detected')
    if not store_binding_contract(source.replace('[this](){StartAllRepairs();}', '[this](){}')):
        raise RuntimeError('Store free-repair binding negative control was not detected')
    if not store_binding_contract(source.replace('UseStoreSpeedup(BuildingId,JobId,Kind,Code,Revision,Quote);', '')):
        raise RuntimeError('Store selected-speedup binding negative control was not detected')
    if not store_binding_contract(source.replace('.WidthOverride(71).HeightOverride(71)[SNew(SImage).Image(ImageBrush(Picture))]', '.WidthOverride(710).HeightOverride(71)[SNew(SImage).Image(ImageBrush(Picture))]')):
        raise RuntimeError('Store proportional-art negative control was not detected')
    return 17


TEXT_ADAPTER = r'''
// Deterministic monotonic clock; the actual HUD ServerNow helper is unchanged.
struct FPlatformTime {inline static double Now=1000.;static double Seconds(){return Now;}};
// Locale-specific number punctuation is an explicit substitute; actual Count,
// PlainText and StoreProductText control flow below is extracted unchanged.
class FText {
 FString Text;
public:
 static FText AsNumber(int64 Value){FText Result;Result.Text=std::to_string(Value);return Result;}
 FString ToString()const{return Text;}
};
'''


CLASSES = r'''
class ABYMPlayerController {
__LOCAL_FIELDS__
public:
 FString StatusMessage;
 FString EnrichSnapshotLocally(const FString& Json);
};
struct FStoreMenus {
 TSharedPtr<FJsonObject> Snapshot,StorePurchaseQuote;
 FString Popup,SelectedProduct,SpeedupBuilding,InspectedMonster;int32 ArmyTab=0;
 FString SentOperation,SentPayload;
 int32 StoreCategory=0;bool bRefreshPopup=false,bStoreOverdrivePage=false,bIdle=true;
 bool Idle()const{return bIdle;}
 double SampleTime=0,SampleClock=0;
 // Explicit substitutes: no actual Slate widget tree or network RPC executes.
 void ShowPopup(const FString& Name){Popup=Name;}
 void Command(const FString& Operation,const TSharedPtr<FJsonObject>& Request){
   SentOperation=Operation;SentPayload=WriteJson(Request.ToSharedRef());
 }
 void ClearCommand(){SentOperation.Empty();SentPayload.Empty();}
__HUD_METHODS__
};
'''


TESTS = r'''
using FObject=TSharedPtr<FJsonObject>;
static int Assertions=0,TransportFrames=0;
#define EXPECT(value) do {++Assertions;if(!(value)){std::cerr<<"Assertion "<<Assertions<<" failed at line "<<__LINE__<<": "<<#value<<'\n';return 1;}}while(false)
static bool Accepted(const FString& Reply){return BYMUI::Bool(ReadJson(Reply),TEXT("ok"));}
static FObject Product(const FObject& Snapshot,const FString& Code){
 for(const auto& Value:BYMUI::Array(BYMUI::Object(BYMUI::Object(Snapshot,TEXT("home")),TEXT("shop")),TEXT("products")))
  if(BYMUI::String(Value->AsObject(),TEXT("code"))==Code)return Value->AsObject();return nullptr;
}
static FObject SavedYard(const FObject& Save,const FString& Id){
 for(const auto& Value:BYMUI::Array(Save,TEXT("yards")))if(BYMUI::String(Value->AsObject(),TEXT("id"))==Id)return Value->AsObject();return nullptr;
}
static double Wallet(const FObject& Snapshot,const TCHAR* Resource){return BYMUI::Number(BYMUI::Object(BYMUI::Object(Snapshot,TEXT("home")),TEXT("resources")),Resource);}
static double Shiny(const FObject& Snapshot){return BYMUI::Number(BYMUI::Object(BYMUI::Object(Snapshot,TEXT("home")),TEXT("shop")),TEXT("shiny"));}
static double Earned(const FObject& Snapshot){return BYMUI::Number(BYMUI::Object(BYMUI::Object(Snapshot,TEXT("home")),TEXT("experience")),TEXT("earned"));}
static FObject Active(const FObject& Snapshot){
 for(const auto& Value:BYMUI::Array(BYMUI::Object(Snapshot,TEXT("home")),TEXT("hatcheries"))){auto Job=BYMUI::Object(Value->AsObject(),TEXT("active"));if(Job&&Job->HasField(TEXT("type")))return Job;}return nullptr;
}
static void ContentPath(const FString& Path){
#if defined(_WIN32)
 _putenv_s("BYM_OFFLINE_CONTENT",*Path);
#else
 setenv("BYM_OFFLINE_CONTENT",*Path,1);
#endif
}
static FObject RoundTrip(const FString& Raw,FString& Baseline,std::ofstream& Frames){
 BYMNetworkSnapshot::FEncoded Frame;FString Error,Decoded=Baseline;
 if(!BYMNetworkSnapshot::Encode(Raw,Baseline,true,true,Frame,Error))throw std::runtime_error("Actual store state encode failed");
 if(Frame.bHasUpdate&&!BYMNetworkSnapshot::Decode(Frame,Baseline,Decoded,Error))throw std::runtime_error("Actual store state decode failed");
 FObject Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("before"),Raw);Row->SetStringField(TEXT("after"),Decoded);
 Row->SetNumberField(TEXT("encodedBytes"),Frame.Bytes.Num());Frames<<*WriteJson(Row.ToSharedRef())<<'\n';
 Baseline=Raw;++TransportFrames;return ReadJson(Decoded);
}
static void Refresh(FStoreMenus& UI,ABYMPlayerController& Controller,const FObject& Raw){UI.Snapshot=ReadJson(Controller.EnrichSnapshotLocally(WriteJson(Raw.ToSharedRef())));UI.SampleTime=BYMUI::Number(Raw,TEXT("now"));UI.SampleClock=FPlatformTime::Seconds();}
int main(int argc,char** argv){
 if(argc!=4)return 2;
 using namespace BYMUI;std::ofstream Frames(argv[1]);const FString OriginalContent=std::getenv("BYM_OFFLINE_CONTENT");
 GetMutableDefault<UBYMSettings>()->RivalBotCount=0;
 GetMutableDefault<UBYMSettings>()->YardCells=100;
 // Keep source prices/requirements and normal starting resources. An odd
 // storage floor deliberately makes 10% fractional, distinguishing raw-XP
 // rounding from XP calculated incorrectly from the rounded credited award.
 GetMutableDefault<UBYMSettings>()->ResourceStorageFloor=1031;
 GetMutableDefault<UBYMSettings>()->TrainingTimeMultiplier=100.f;
 FBYMSimulation Sim;FString Error,Baseline;const FString Owner=TEXT("store-discovery"),Rival=TEXT("store-rival");
 EXPECT(Sim.Initialize(nullptr,Error));EXPECT(Sim.AddPlayer(Owner,TEXT("Store discovery"),Error));EXPECT(Sim.AddPlayer(Rival,TEXT("Rival"),Error));
 ABYMPlayerController Controller;FStoreMenus UI;
 auto Raw=RoundTrip(Sim.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);
 EXPECT(!Bool(UI.Shop(),TEXT("storeAvailable")));EXPECT(!Bool(Product(Raw,TEXT("BR11")),TEXT("canBuy")));
 UI.PrepareStorePurchase(TEXT("BR11"));EXPECT(UI.SentOperation.IsEmpty());
 const FString BuildReply=Sim.Execute(Owner,TEXT("build"),TEXT("{\"type\":12,\"x\":80,\"y\":80}"));
 if(!Accepted(BuildReply))std::cerr<<"General Store build: "<<*BuildReply<<'\n';EXPECT(Accepted(BuildReply));
 Sim.Tick(Number(Raw,TEXT("now"))+600.,0.f);
 Raw=RoundTrip(Sim.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);
 EXPECT(Bool(UI.Shop(),TEXT("storeAvailable")));EXPECT(Controller.StatusMessage.IsEmpty());
 EXPECT(Array(UI.Shop(),TEXT("products")).Num()==28);
 const FString ReadyRaw=WriteJson(Raw.ToSharedRef());const auto ReadySave=Sim.Serialize();
 // Immutable source names/art stay local; the host's mutable decision fields
 // remain authoritative after enrichment, including rows blocked by storage.
 int32 Resources=0,Overdrives=0,Production=0,Repairs=0,Protections=0,CombatBoosts=0,Tools=0;const TCHAR* ResourceKeys[]={TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")};
 for(const auto& Value:Array(UI.Shop(),TEXT("products"))){
  const auto Entry=Value->AsObject();const FString Kind=String(Entry,TEXT("kind"));if(Kind.IsEmpty())continue;
  const auto Host=Product(Raw,String(Entry,TEXT("code")));EXPECT(Host.IsValid());
  for(const TCHAR* Key:{TEXT("name"),TEXT("description"),TEXT("texture"),TEXT("category"),TEXT("order")})EXPECT(!Host->HasField(Key));
  EXPECT(!String(Entry,TEXT("name")).IsEmpty());EXPECT(!String(Entry,TEXT("texture")).IsEmpty());EXPECT(!String(Entry,TEXT("description")).IsEmpty());
  EXPECT(Bool(Entry,TEXT("canBuy"))==Bool(Host,TEXT("canBuy")));EXPECT(String(Entry,TEXT("reason"))==String(Host,TEXT("reason")));
  for(const TCHAR* Key:{TEXT("price"),TEXT("revision"),TEXT("quantity"),TEXT("capacity"),TEXT("xp"),TEXT("resource"),TEXT("multiplier"),TEXT("durationSeconds"),TEXT("expiresAt"),TEXT("repairCount"),TEXT("damagedCount"),TEXT("missingHealth"),TEXT("expectedShieldUntil")})EXPECT(Number(Entry,Key)==Number(Host,Key));
  EXPECT(String(Entry,TEXT("repairKey"))==String(Host,TEXT("repairKey")));EXPECT(Bool(Entry,TEXT("active"))==Bool(Host,TEXT("active")));
  if(Kind==TEXT("resource")){
   ++Resources;const FString Code=String(Entry,TEXT("code"));const int32 Index=Number(Entry,TEXT("resource"));const double Capacity=Number(Entry,TEXT("capacity"));
   const double Amount=Code.back()=='3'?FMath::Max(0.,Capacity-Wallet(Raw,ResourceKeys[Index])):Capacity*(Code.back()=='1'?.1:.5);
   EXPECT(Number(Entry,TEXT("quantity"))==std::ceil(Amount));EXPECT(Number(Entry,TEXT("xp"))==std::ceil(Amount*.3));
   EXPECT(Number(Entry,TEXT("price"))==std::ceil(std::pow(Amount/2.,.375)));
  }else if(Kind==TEXT("overdrive")){++Overdrives;EXPECT(Number(Entry,TEXT("durationSeconds"))==3600);EXPECT(!Bool(Entry,TEXT("tieractive")));}
  else if(Kind==TEXT("production")){++Production;EXPECT(String(Entry,TEXT("code"))==TEXT("POD"));EXPECT(Number(Entry,TEXT("price"))==200);EXPECT(Number(Entry,TEXT("multiplier"))==2);EXPECT(Number(Entry,TEXT("durationSeconds"))==43200);EXPECT(!Bool(Entry,TEXT("active")));}
  else if(Kind==TEXT("protection")){++Protections;EXPECT(String(Entry,TEXT("code")).StartsWith(TEXT("PRO")));EXPECT(Host->HasField(TEXT("expectedShieldUntil")));}
  else if(Kind==TEXT("combat")){++CombatBoosts;EXPECT(Number(Entry,TEXT("durationSeconds"))==(String(Entry,TEXT("code"))==TEXT("MOD")?84600.:86400.));}
  else if(Kind==TEXT("tools")){++Tools;EXPECT(String(Entry,TEXT("code"))==TEXT("BST"));EXPECT(Number(Entry,TEXT("multiplier"))==.8);EXPECT(Number(Entry,TEXT("durationSeconds"))==604800);}
  else{++Repairs;EXPECT(Kind==TEXT("repair"));EXPECT(String(Entry,TEXT("code"))==TEXT("FIX"));EXPECT(!Bool(Entry,TEXT("canBuy")));}
 }
 EXPECT(Resources==12);EXPECT(Overdrives==3);EXPECT(Production==1);EXPECT(Repairs==1);EXPECT(Protections==3);EXPECT(CombatBoosts==4);EXPECT(Tools==1);
 // Behaviour mutation controls compile the same actual HUD helpers with one
 // guard removed each. The very same stale-quote probe must catch every mutant.
 auto RejectsStale=[&](auto& Candidate,const FString& Key){
  Candidate.Snapshot=ReadJson(Controller.EnrichSnapshotLocally(ReadyRaw));Candidate.PrepareStorePurchase(TEXT("PRO1"));
  if(!Candidate.StorePurchaseCurrent())return false;auto P=Candidate.Product(TEXT("PRO1"));
  if(Key==TEXT("kind"))P->SetStringField(Key,TEXT("combat"));else P->SetNumberField(Key,Number(P,*Key)+1);
  const bool Stale=!Candidate.StorePurchaseCurrent();Candidate.ConfirmStorePurchase();return Stale&&Candidate.SentOperation.IsEmpty();
 };
 for(const TCHAR* Key:{TEXT("expiresAt"),TEXT("expectedShieldUntil"),TEXT("revision"),TEXT("kind"),TEXT("price")}){FStoreMenus Probe;EXPECT(RejectsStale(Probe,Key));}
 FStoreNoExpiry NoExpiry;EXPECT(!RejectsStale(NoExpiry,TEXT("expiresAt")));
 FStoreNoShield NoShield;EXPECT(!RejectsStale(NoShield,TEXT("expectedShieldUntil")));
 FStoreNoRevision NoRevision;EXPECT(!RejectsStale(NoRevision,TEXT("revision")));
 FStoreNoKind NoKind;EXPECT(!RejectsStale(NoKind,TEXT("kind")));
 FStoreNoPrice NoPrice;EXPECT(!RejectsStale(NoPrice,TEXT("price")));
 FStoreNoConfirm NoConfirm;EXPECT(!RejectsStale(NoConfirm,TEXT("expiresAt")));
 // Actual display helper must fall back when optional templates are either
 // present-but-empty (the original regression) or genuinely absent.
 const TCHAR* HODCodes[]={TEXT("HOD"),TEXT("HOD2"),TEXT("HOD3")};
 for(int32 Tier=0;Tier<3;++Tier){const FString Code=HODCodes[Tier];auto Entry=UI.Product(Code);
  const FString ExpectedName=TEXT("Hatchery Overdrive Stage ")+FString::FromInt(Tier+1);EXPECT(String(Entry,TEXT("name"))==ExpectedName);
  const FString ExpectedDescription=String(Entry,TEXT("description"));EXPECT(!ExpectedDescription.IsEmpty());
  for(int32 Mode=0;Mode<2;++Mode){
   if(Mode==0){Entry->SetStringField(TEXT("nameTemplate"),TEXT(""));Entry->SetStringField(TEXT("descriptionTemplate"),TEXT(""));}
   else{Entry->RemoveField(TEXT("nameTemplate"));Entry->RemoveField(TEXT("descriptionTemplate"));}
   EXPECT(UI.StoreProductText(Code)==ExpectedName);EXPECT(UI.StoreProductText(Code,true)==ExpectedDescription);
  }
 }
 EXPECT(!UI.StoreProductText(TEXT("BR11")).IsEmpty());EXPECT(!UI.StoreProductText(TEXT("BR11"),true).Contains(TEXT("{quantity}")));
 EXPECT(!UI.StoreProductText(TEXT("BR11"),true).Contains(TEXT("<")));
 // Real Store category selection and quoted purchase handler, not a hand-built
 // parallel payload implementation. Consent is an additional explicit step.
 UI.StoreCategory=0;const auto BuildingEntries=UI.StoreProductEntries();EXPECT(BuildingEntries.Num()==3);
 const TCHAR* BuildingOrder[]={TEXT("BEW"),TEXT("BST"),TEXT("ENL")};for(int I=0;I<3;++I)EXPECT(String(BuildingEntries[I],TEXT("code"))==BuildingOrder[I]);
 UI.StoreCategory=3;const auto ProtectionEntries=UI.StoreProductEntries();EXPECT(ProtectionEntries.Num()==7);
 const TCHAR* ProtectionOrder[]={TEXT("PRO1"),TEXT("PRO2"),TEXT("PRO3"),TEXT("MOD"),TEXT("MDOD"),TEXT("MSOD"),TEXT("TOD")};
 for(int I=0;I<7;++I)EXPECT(String(ProtectionEntries[I],TEXT("code"))==ProtectionOrder[I]);
 UI.SelectStoreProduct(TEXT("BST"));EXPECT(UI.SelectedProduct.IsEmpty());UI.SelectStoreProduct(TEXT("PRO3"));EXPECT(UI.SelectedProduct==TEXT("PRO3"));
 UI.StoreCategory=1;const auto ResourceEntries=UI.StoreProductEntries();EXPECT(ResourceEntries.Num()==13);
 // STORE.as main-yard Resources offers preserve this order, even though the
 // legacy host array originally emitted BIP before newer consumable products.
 for(int32 Resource=1;Resource<=4;++Resource)for(int32 Size=1;Size<=3;++Size)
  EXPECT(String(ResourceEntries[(Resource-1)*3+Size-1],TEXT("code"))==FString::Printf(TEXT("BR%d%d"),Resource,Size));
 EXPECT(String(ResourceEntries[12],TEXT("code"))==TEXT("BIP"));
 UI.SelectStoreProduct(TEXT("BR11"));EXPECT(UI.SelectedProduct==TEXT("BR11"));
 UI.SelectStoreProduct(TEXT("HOD"));EXPECT(UI.SelectedProduct==TEXT("BR11"));
 UI.StoreCategory=2;EXPECT(UI.StoreProductEntries().Num()==0);UI.bStoreOverdrivePage=true;
 const auto BoostEntries=UI.StoreProductEntries();EXPECT(BoostEntries.Num()==5);
 const TCHAR* BoostOrder[]={TEXT("POD"),TEXT("FIX"),TEXT("HOD"),TEXT("HOD2"),TEXT("HOD3")};
 for(int32 Index=0;Index<5;++Index)EXPECT(String(BoostEntries[Index],TEXT("code"))==BoostOrder[Index]);
 UI.SelectStoreProduct(TEXT("HOD2"));EXPECT(UI.SelectedProduct==TEXT("HOD2"));
 UI.StoreCategory=1;UI.bIdle=false;UI.PrepareStorePurchase(TEXT("BR11"));EXPECT(!UI.StorePurchaseCurrent());EXPECT(UI.SentOperation.IsEmpty());UI.bIdle=true;
 UI.SelectStoreProduct(TEXT("BR11"));UI.PrepareStorePurchase(TEXT("BR11"));EXPECT(UI.SentOperation.IsEmpty());EXPECT(UI.StorePurchaseCurrent());
 const auto Bundle=Product(Raw,TEXT("BR11"));EXPECT(Number(Bundle,TEXT("xp"))!=std::ceil(Number(Bundle,TEXT("quantity"))*.3));const double BeforeTwigs=Wallet(Raw,TEXT("twigs")),BeforeXP=Earned(Raw),BeforeShiny=Shiny(Raw);
 UI.ConfirmStorePurchase();EXPECT(UI.SentOperation==TEXT("shopBuy"));EXPECT(HostOperationAllowed(UI.SentOperation));
 const auto Payload=ReadJson(UI.SentPayload);EXPECT(String(Payload,TEXT("code"))==TEXT("BR11"));EXPECT(Number(Payload,TEXT("revision"))==Number(Bundle,TEXT("revision")));
 EXPECT(Number(Payload,TEXT("maxPrice"))==Number(Bundle,TEXT("price")));EXPECT(Number(Payload,TEXT("maxQuantity"))==Number(Bundle,TEXT("quantity")));EXPECT(Number(Payload,TEXT("capacity"))==Number(Bundle,TEXT("capacity")));
 const FString FirstPayload=UI.SentPayload;EXPECT(Accepted(Sim.Execute(Owner,UI.SentOperation,UI.SentPayload)));
 Raw=RoundTrip(Sim.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);
 EXPECT(Wallet(Raw,TEXT("twigs"))==BeforeTwigs+Number(Bundle,TEXT("quantity")));EXPECT(Earned(Raw)==BeforeXP+Number(Bundle,TEXT("xp")));EXPECT(Shiny(Raw)==BeforeShiny-Number(Bundle,TEXT("price")));
 EXPECT(Number(Product(Raw,TEXT("BR11")),TEXT("revision"))==Number(Bundle,TEXT("revision"))+1);
 EXPECT(!Accepted(Sim.Execute(Owner,TEXT("shopBuy"),FirstPayload)));EXPECT(Shiny(ReadJson(Sim.Snapshot(Owner,FString())))==Shiny(Raw));
 UI.ClearCommand();UI.ConfirmStorePurchase();EXPECT(UI.SentOperation.IsEmpty());
 // A collecting player may accept a smaller/cheaper Fill without another
 // quote. Resource spending or a packing upgrade invalidates that consent.
 UI.PrepareStorePurchase(TEXT("BR13"));EXPECT(UI.StorePurchaseCurrent());
 EXPECT(Accepted(Sim.Execute(Owner,TEXT("collect"),TEXT("{}"))));
 auto Collected=ReadJson(Sim.Snapshot(Owner,FString()));EXPECT(Wallet(Collected,TEXT("twigs"))>Wallet(Raw,TEXT("twigs")));
 Refresh(UI,Controller,Collected);EXPECT(UI.StorePurchaseCurrent());UI.ConfirmStorePurchase();EXPECT(UI.SentOperation==TEXT("shopBuy"));
 const double FillPrice=Number(Product(Collected,TEXT("BR13")),TEXT("price"));EXPECT(Accepted(Sim.Execute(Owner,UI.SentOperation,UI.SentPayload)));
 Raw=RoundTrip(Sim.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);EXPECT(Shiny(Raw)==Shiny(Collected)-FillPrice);
 EXPECT(Wallet(Raw,TEXT("twigs"))==Number(Product(Raw,TEXT("BR13")),TEXT("capacity")));EXPECT(!Bool(Product(Raw,TEXT("BR13")),TEXT("canBuy")));
 UI.ClearCommand();UI.PrepareStorePurchase(TEXT("BR43"));EXPECT(UI.StorePurchaseCurrent());UI.ConfirmStorePurchase();const FString GooQuote=UI.SentPayload;UI.ClearCommand();
 EXPECT(Accepted(Sim.Execute(Owner,TEXT("train"),TEXT("{\"type\":\"C1\",\"count\":1}"))));
 Raw=RoundTrip(Sim.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);
 EXPECT(!UI.StorePurchaseCurrent());UI.ConfirmStorePurchase();EXPECT(UI.SentOperation.IsEmpty());
 EXPECT(!Accepted(Sim.Execute(Owner,TEXT("shopBuy"),GooQuote)));
 UI.PrepareStorePurchase(TEXT("BR23"));EXPECT(UI.StorePurchaseCurrent());UI.ConfirmStorePurchase();const FString CapacityQuote=UI.SentPayload;UI.ClearCommand();
 EXPECT(Accepted(Sim.Execute(Owner,TEXT("shopBuy"),TEXT("{\"code\":\"BIP\",\"expectedLevel\":0}"))));
 Raw=RoundTrip(Sim.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);EXPECT(!UI.StorePurchaseCurrent());UI.ConfirmStorePurchase();EXPECT(UI.SentOperation.IsEmpty());EXPECT(!Accepted(Sim.Execute(Owner,TEXT("shopBuy"),CapacityQuote)));
 UI.PrepareStorePurchase(TEXT("BR21"));EXPECT(UI.StorePurchaseCurrent());UI.ConfirmStorePurchase();const auto Invalid=ReadJson(UI.SentPayload);Invalid->SetNumberField(TEXT("maxPrice"),0);
 EXPECT(!Accepted(Sim.Execute(Owner,TEXT("shopBuy"),WriteJson(Invalid.ToSharedRef()))));UI.ClearCommand();
 // Hatching retains base-work values while host-owned ETA reflects active
 // Overdrive. Same-stage replay and persisted revision stay rejected on load.
 UI.PrepareStorePurchase(TEXT("HOD"));EXPECT(UI.StorePurchaseCurrent());const auto BeforeJob=Active(Raw);EXPECT(BeforeJob.IsValid());
 const double BaseRemaining=Number(BeforeJob,TEXT("remaining")),BeforeHODShiny=Shiny(Raw);UI.ConfirmStorePurchase();EXPECT(UI.SentOperation==TEXT("shopBuy"));const FString HODPayload=UI.SentPayload;
 EXPECT(Accepted(Sim.Execute(Owner,UI.SentOperation,HODPayload)));Raw=RoundTrip(Sim.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);
 EXPECT(Shiny(Raw)==BeforeHODShiny-30);EXPECT(Number(Object(UI.Shop(),TEXT("overdrive")),TEXT("multiplier"))==4);
 EXPECT(Bool(Product(Raw,TEXT("HOD")),TEXT("tieractive")));EXPECT(!Bool(Product(Raw,TEXT("HOD")),TEXT("canBuy")));EXPECT(Number(Active(Raw),TEXT("remaining"))==BaseRemaining);
 EXPECT(std::abs(Number(Active(Raw),TEXT("wallRemaining"))-BaseRemaining/4.)<.000001);
 EXPECT(!Accepted(Sim.Execute(Owner,TEXT("shopBuy"),HODPayload)));
 const double HODNow=Number(Raw,TEXT("now")),Expires=Number(Object(UI.Shop(),TEXT("overdrive")),TEXT("expiresAt"));EXPECT(Expires==HODNow+3600.);
 Sim.Tick(HODNow+1.,0.f);Raw=RoundTrip(Sim.Snapshot(Owner,FString()),Baseline,Frames);EXPECT(std::abs(Number(Active(Raw),TEXT("remaining"))-(BaseRemaining-4.))<.000001);
 const auto Saved=Sim.Serialize();EXPECT(Object(Object(SavedYard(Saved,Owner),TEXT("economy")),TEXT("storePurchases")).IsValid());
 FBYMSimulation Reloaded;EXPECT(Reloaded.Initialize(Saved,Error));Reloaded.Tick(Number(Raw,TEXT("now")),0.f);
 Raw=RoundTrip(Reloaded.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);
 EXPECT(Number(Object(UI.Shop(),TEXT("overdrive")),TEXT("expiresAt"))==Expires);EXPECT(!Accepted(Reloaded.Execute(Owner,TEXT("shopBuy"),HODPayload)));
 // Neither visiting nor battle UI may spend home Shiny. The rival snapshot
 // never discloses that rival's private shop, purchases, or Overdrive state.
 UI.ClearCommand();auto Visit=ReadJson(Reloaded.Snapshot(Owner,Rival));Refresh(UI,Controller,Visit);
 const auto PublicShop=Object(Object(Visit,TEXT("yard")),TEXT("shop"));EXPECT(!PublicShop||!PublicShop->HasField(TEXT("products")));EXPECT(!PublicShop||!PublicShop->HasField(TEXT("overdrive")));
 UI.PrepareStorePurchase(TEXT("HOD2"));EXPECT(UI.SentOperation.IsEmpty());EXPECT(!UI.StorePurchaseCurrent());
 Refresh(UI,Controller,Raw);UI.Snapshot->SetObjectField(TEXT("battle"),MakeShared<FJsonObject>());UI.PrepareStorePurchase(TEXT("HOD2"));EXPECT(UI.SentOperation.IsEmpty());EXPECT(!UI.StorePurchaseCurrent());
 Reloaded.Tick(Expires+1.,0.f);Raw=RoundTrip(Reloaded.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);
 EXPECT(Number(Object(UI.Shop(),TEXT("overdrive")),TEXT("multiplier"))==1);EXPECT(Number(Object(UI.Shop(),TEXT("overdrive")),TEXT("expiresAt"))==0);EXPECT(!Bool(Product(Raw,TEXT("HOD")),TEXT("tieractive")));
 // The newly exposed production offer follows the same real entry/consent
 // path. Only the accepted host command may charge Shiny or start its timer.
 UI.ClearCommand();UI.OpenStoreConsumable(TEXT("POD"));EXPECT(UI.Popup==TEXT("Store"));EXPECT(UI.SelectedProduct==TEXT("POD"));
 EXPECT(UI.StoreProductText(TEXT("POD"))==TEXT("Production Overdrive"));EXPECT(!UI.StoreProductText(TEXT("POD"),true).IsEmpty());
 UI.PrepareStorePurchase(TEXT("POD"));EXPECT(UI.SentOperation.IsEmpty());EXPECT(UI.StorePurchaseCurrent());
 const double BeforePODShiny=Shiny(Raw),PODStart=Number(Raw,TEXT("now"));UI.ConfirmStorePurchase();
 EXPECT(UI.SentOperation==TEXT("shopBuy"));const FString PODPayload=UI.SentPayload;const auto PODRequest=ReadJson(PODPayload);
 EXPECT(Number(PODRequest,TEXT("maxPrice"))==200);EXPECT(String(PODRequest,TEXT("code"))==TEXT("POD"));
 EXPECT(Accepted(Reloaded.Execute(Owner,UI.SentOperation,PODPayload)));
 Raw=RoundTrip(Reloaded.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);
 EXPECT(Shiny(Raw)==BeforePODShiny-200);EXPECT(Number(Object(UI.Shop(),TEXT("productionOverdrive")),TEXT("multiplier"))==2);
 EXPECT(Number(Product(Raw,TEXT("POD")),TEXT("expiresAt"))==PODStart+43200);EXPECT(!Bool(Product(Raw,TEXT("POD")),TEXT("canBuy")));
 EXPECT(!Accepted(Reloaded.Execute(Owner,TEXT("shopBuy"),PODPayload)));UI.ClearCommand();UI.ConfirmStorePurchase();EXPECT(UI.SentOperation.IsEmpty());
 FBYMSimulation PODReload;EXPECT(PODReload.Initialize(Reloaded.Serialize(),Error));PODReload.Tick(Number(Raw,TEXT("now")),0.f);
 Raw=RoundTrip(PODReload.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);
 EXPECT(Number(Product(Raw,TEXT("POD")),TEXT("expiresAt"))==PODStart+43200);EXPECT(!Accepted(PODReload.Execute(Owner,TEXT("shopBuy"),PODPayload)));
 // Explicit saved-state damage fixture; normal host repairAll and shopBuy
 // actions perform the repair. The completed Store is itself destroyed.
 auto DamageSave=PODReload.Serialize();auto DamagedOwner=SavedYard(DamageSave,Owner);int DamagedBuildings=0;
 for(const auto& Value:Array(DamagedOwner,TEXT("buildings"))){auto B=Value->AsObject();const int Type=Number(B,TEXT("type"));
  if(Type==12||Type==14){B->SetNumberField(TEXT("hp"),Type==12?0:Number(B,TEXT("hp"))*.25);B->SetBoolField(TEXT("repairing"),false);++DamagedBuildings;}}
 EXPECT(DamagedBuildings==2);GetMutableDefault<UBYMSettings>()->ConstructionTimeMultiplier=100.f;
 FBYMSimulation RepairSim;EXPECT(RepairSim.Initialize(DamageSave,Error));RepairSim.Tick(Number(Raw,TEXT("now")),0.f);
 Raw=RoundTrip(RepairSim.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);
 EXPECT(!Bool(UI.Shop(),TEXT("storeAvailable")));EXPECT(Bool(UI.Shop(),TEXT("canStartAllRepairs")));EXPECT(!Bool(Product(Raw,TEXT("FIX")),TEXT("canBuy")));
 UI.ClearCommand();UI.OpenStoreConsumable(TEXT("FIX"));EXPECT(UI.SelectedProduct==TEXT("FIX"));
 const double RepairWallet=Shiny(Raw),RepairXP=Earned(Raw);UI.StartAllRepairs();EXPECT(UI.SentOperation==TEXT("repairAll"));EXPECT(HostOperationAllowed(UI.SentOperation));
 EXPECT(Accepted(RepairSim.Execute(Owner,UI.SentOperation,UI.SentPayload)));
 Raw=RoundTrip(RepairSim.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);UI.ClearCommand();
 EXPECT(Shiny(Raw)==RepairWallet);EXPECT(Earned(Raw)==RepairXP);EXPECT(!Bool(UI.Shop(),TEXT("storeAvailable")));EXPECT(Bool(Product(Raw,TEXT("FIX")),TEXT("canBuy")));
 EXPECT(UI.StoreProductText(TEXT("FIX"))==TEXT("Repair All Buildings"));EXPECT(!UI.StoreProductText(TEXT("FIX"),true).Contains(TEXT("{count}")));
 UI.PrepareStorePurchase(TEXT("FIX"));EXPECT(UI.StorePurchaseCurrent());UI.ConfirmStorePurchase();
 const FString RepairPayload=UI.SentPayload;const auto RepairRequest=ReadJson(RepairPayload);const auto RepairOffer=Product(Raw,TEXT("FIX"));
 EXPECT(String(RepairRequest,TEXT("repairKey"))==String(RepairOffer,TEXT("repairKey")));EXPECT(Number(RepairRequest,TEXT("maxCount"))==2);
 EXPECT(Number(RepairRequest,TEXT("maxDamage"))==Number(RepairOffer,TEXT("missingHealth")));EXPECT(RepairPayload.Len()<512);
 const double RepairPrice=Number(RepairOffer,TEXT("price"));EXPECT(RepairPrice>0);
 auto ForgedRepair=ReadJson(RepairPayload);ForgedRepair->SetNumberField(TEXT("maxPrice"),0);EXPECT(!Accepted(RepairSim.Execute(Owner,TEXT("shopBuy"),WriteJson(ForgedRepair.ToSharedRef()))));
 ForgedRepair=ReadJson(RepairPayload);ForgedRepair->SetStringField(TEXT("repairKey"),TEXT("stale"));EXPECT(!Accepted(RepairSim.Execute(Owner,TEXT("shopBuy"),WriteJson(ForgedRepair.ToSharedRef()))));
 EXPECT(Accepted(RepairSim.Execute(Owner,TEXT("shopBuy"),RepairPayload)));
 Raw=RoundTrip(RepairSim.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);UI.ClearCommand();
 EXPECT(Shiny(Raw)==RepairWallet-RepairPrice);EXPECT(Earned(Raw)==RepairXP);EXPECT(Number(Product(Raw,TEXT("FIX")),TEXT("damagedCount"))==0);
 EXPECT(Bool(UI.Shop(),TEXT("storeAvailable")));EXPECT(!Bool(UI.Shop(),TEXT("canStartAllRepairs")));EXPECT(!Bool(Product(Raw,TEXT("FIX")),TEXT("canBuy")));
 EXPECT(!Accepted(RepairSim.Execute(Owner,TEXT("shopBuy"),RepairPayload)));UI.ConfirmStorePurchase();EXPECT(UI.SentOperation.IsEmpty());
 FBYMSimulation RepairReload;EXPECT(RepairReload.Initialize(RepairSim.Serialize(),Error));RepairReload.Tick(Number(Raw,TEXT("now")),0.f);
 Raw=RoundTrip(RepairReload.Snapshot(Owner,FString()),Baseline,Frames);EXPECT(Number(Product(Raw,TEXT("FIX")),TEXT("damagedCount"))==0);EXPECT(Shiny(Raw)==RepairWallet-RepairPrice);
 EXPECT(!Accepted(RepairReload.Execute(Owner,TEXT("shopBuy"),RepairPayload)));
 GetMutableDefault<UBYMSettings>()->ConstructionTimeMultiplier=1.f;
 RepairReload.Tick(PODStart+43201,0.f);Raw=RoundTrip(RepairReload.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);
 EXPECT(Number(Object(UI.Shop(),TEXT("productionOverdrive")),TEXT("multiplier"))==1);EXPECT(Bool(Product(Raw,TEXT("POD")),TEXT("canBuy")));
 __STORE_BOOST_DISCOVERY__
 __STORE_SPEEDUP_DISCOVERY__
 // Actual file loading: absent store metadata disables only new rows, leaves
 // established worker/expansion products intact, and warns only once.
 ContentPath(FString(argv[2]));ABYMPlayerController Missing;FStoreMenus MissingUI;Refresh(MissingUI,Missing,ReadJson(ReadyRaw));
 EXPECT(!Missing.StatusMessage.IsEmpty());EXPECT(Bool(Product(MissingUI.Snapshot,TEXT("BEW")),TEXT("canBuy"))==Bool(Product(ReadJson(ReadyRaw),TEXT("BEW")),TEXT("canBuy")));
 for(const auto& Value:Array(MissingUI.Shop(),TEXT("products"))){const auto E=Value->AsObject();if(String(E,TEXT("kind")).IsEmpty())continue;EXPECT(!Bool(E,TEXT("canBuy")));EXPECT(!String(E,TEXT("reason")).IsEmpty());MissingUI.PrepareStorePurchase(String(E,TEXT("code")));EXPECT(MissingUI.SentOperation.IsEmpty());}
 Missing.StatusMessage=TEXT("Later command status");Missing.EnrichSnapshotLocally(ReadyRaw);EXPECT(Missing.StatusMessage==TEXT("Later command status"));
 // Deliberately malicious presentation fields must never override host prices,
 // amounts, revision, canBuy/reason, kind, XP, multiplier or expiry.
 ContentPath(FString(argv[3]));ABYMPlayerController Altered;FStoreMenus AlteredUI;const auto Ready=ReadJson(ReadyRaw);Refresh(AlteredUI,Altered,Ready);
 for(const auto& Value:Array(AlteredUI.Shop(),TEXT("products"))){const auto E=Value->AsObject();if(String(E,TEXT("kind")).IsEmpty())continue;const auto H=Product(Ready,String(E,TEXT("code")));EXPECT(H.IsValid());
  EXPECT(String(E,TEXT("kind"))==String(H,TEXT("kind")));EXPECT(Bool(E,TEXT("canBuy"))==Bool(H,TEXT("canBuy")));EXPECT(String(E,TEXT("reason"))==String(H,TEXT("reason")));EXPECT(Bool(E,TEXT("tieractive"))==Bool(H,TEXT("tieractive")));
  for(const TCHAR* Key:{TEXT("price"),TEXT("revision"),TEXT("quantity"),TEXT("capacity"),TEXT("xp"),TEXT("resource"),TEXT("multiplier"),TEXT("durationSeconds"),TEXT("expiresAt"),TEXT("repairCount"),TEXT("damagedCount"),TEXT("missingHealth"),TEXT("expectedShieldUntil")})EXPECT(Number(E,Key)==Number(H,Key));
  EXPECT(String(E,TEXT("repairKey"))==String(H,TEXT("repairKey")));EXPECT(Bool(E,TEXT("active"))==Bool(H,TEXT("active")));
 }
 ContentPath(OriginalContent);
 std::cout<<"Fresh host -> real Store construction -> controller enrichment -> actual HUD consent/payload -> host purchase -> codec -> save/reload passed.\n";
 std::cout<<"All 28 Store products, eight new paid boosts, expiry and shield freshness, six mutation controls, public effect/privacy display, selected Locker/two-Academy speedups, legacy resource/Overdrive/repair regressions and save/reload covered.\n";
 std::cout<<"STORE_DISCOVERY "<<Assertions<<' '<<TransportFrames<<" 6\n";return 0;
}
'''


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cxx', default=os.environ.get('CXX', 'g++'))
    parser.add_argument('--record', action='store_true')
    args = parser.parse_args()
    paths = common_input_paths() | {Path(__file__).resolve(), Path(__file__).with_name('StoreBoostDiscovery.inl'), Path(__file__).with_name('StoreSpeedupDiscovery.inl'), RUNTIME / 'Private/Tests/BYMMonsterSpeedupTests.cpp'}
    def hashes(): return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)}
    before = hashes()
    binding_assertions = check_store_bindings()
    helpers, ui_helpers, enrichment, _ = production_parts()
    classes = CLASSES.replace('__LOCAL_FIELDS__', controller_fields()).replace('__HUD_METHODS__', hud_methods())
    text_helpers = member(HUD.read_text(), '    FString Count(double Value)') + member(HUD.read_text(), '    FString PlainText(FString Value)') + member(HUD.read_text(), '    FString Duration(double Seconds)')
    native_fixture = (RUNTIME / 'Private/Tests/BYMMonsterSpeedupTests.cpp').read_text()
    fixture_helpers = native_fixture[native_fixture.index('namespace BYMMonsterSpeedupTests'):native_fixture.index('IMPLEMENT_SIMPLE_AUTOMATION_TEST(')] + '}\n'
    fixture_diagnostics = r'''
// Explicit precondition diagnostic sink for the verbatim native test fixture.
struct FAutomationTestBase {void AddError(const FString& E){throw std::runtime_error(*E);}
bool TestTrue(const FString& Label,bool Passed){if(!Passed)throw std::runtime_error(*Label);return Passed;}};
'''
    current = member(HUD.read_text(), '    bool StorePurchaseCurrent()const')
    mutations = {
        'FStoreNoExpiry': current.replace('Number(Item,TEXT("expiresAt"))==Number(StorePurchaseQuote,TEXT("expiresAt"))', 'true'),
        'FStoreNoShield': current.replace('Number(Item,TEXT("expectedShieldUntil"))==Number(StorePurchaseQuote,TEXT("expectedShieldUntil"))', 'true'),
        'FStoreNoRevision': current.replace('Number(Item,TEXT("revision"))!=Number(StorePurchaseQuote,TEXT("revision"))', 'false'),
        'FStoreNoKind': current.replace('String(Item,TEXT("kind"))!=String(StorePurchaseQuote,TEXT("kind"))', 'false'),
        'FStoreNoPrice': current.replace('Number(Item,TEXT("price"))>Number(StorePurchaseQuote,TEXT("maxPrice"))', 'false'),
    }
    mutation_classes = ''
    template = CLASSES[CLASSES.index('struct FStoreMenus'):]
    for name, changed_method in mutations.items():
        if changed_method == current: raise RuntimeError('Missing actual HUD mutation: ' + name)
        mutation_classes += template.replace('FStoreMenus', name).replace('__HUD_METHODS__', hud_methods().replace(current, changed_method))
    mutation_classes += template.replace('FStoreMenus', 'FStoreNoConfirm').replace('__HUD_METHODS__', hud_methods().replace('if(!StorePurchaseCurrent())return;', ''))
    source = PRELUDE + '#include "BYMNetworkSnapshot.h"\n#include <fstream>\n' + TEXT_ADAPTER + helpers + '\nnamespace BYMUI {\n' + ui_helpers + text_helpers + '}\n' + classes + mutation_classes + enrichment + '\n' + command_allowlist() + fixture_diagnostics + fixture_helpers + TESTS.replace('__STORE_BOOST_DISCOVERY__', Path(__file__).with_name('StoreBoostDiscovery.inl').read_text()).replace('__STORE_SPEEDUP_DISCOVERY__', Path(__file__).with_name('StoreSpeedupDiscovery.inl').read_text())
    fields = re.findall(r'^\s*((?:FString|int32|float|bool)\s+\w+\s*=\s*[^;]+;)', (RUNTIME / 'Public/BYMSettings.h').read_text(), re.M)
    with tempfile.TemporaryDirectory(prefix='bym-store-discovery-') as directory:
        build = Path(directory)
        (build / 'BYMSettings.h').write_text('#pragma once\n#include "CoreMinimal.h"\nstruct UBYMSettings {\n' + '\n'.join(fields) + '\n};\ntemplate<class T>T* GetMutableDefault(){static T Value;return &Value;}\ntemplate<class T>const T* GetDefault(){return GetMutableDefault<T>();}\n')
        (build / 'main.cpp').write_text(source)
        content = ROOT / 'Plugins/BackyardMMO/Content'
        controls = [build / 'missing-store', build / 'hostile-store']
        for control in controls:
            (control / 'Data').mkdir(parents=True)
            for filename in ('catalog.json', 'missions-rules.json', 'mission-art.json', 'planner-rules.json', 'planner-art.json', 'lab-rules.json', 'lab-art.json', 'catapult-rules.json', 'catapult-art.json', 'traps-rules.json', 'traps-art.json', 'railgun-rules.json', 'railgun-art.json', 'champions-rules.json', 'champions-art.json'):
                shutil.copy2(content / 'Data' / filename, control / 'Data' / filename)
        altered = json.loads((content / 'Data/store-rules.json').read_text())
        for product in altered['products']:
            product.update(price=-1, quantity=99999999, capacity=99999999, xp=99999999, revision=-1,
                           resource=99, canBuy=False, reason='Forged local decision', kind='forged',
                           multiplier=9999, durationSeconds=99999999, expiresAt=999999999999, tieractive=True,
                           expectedShieldUntil=999999999999, repairKey='forged', repairCount=999, damagedCount=999, missingHealth=99999999, active=True)
        (controls[1] / 'Data/store-rules.json').write_text(json.dumps(altered))
        compiler = subprocess.run([args.cxx, '--version'], text=True, capture_output=True, check=True).stdout.splitlines()[0]
        command = [args.cxx, '-std=c++17', '-O1', '-Wall', '-Wextra', '-Wshadow', '-Werror', '-Wno-unused-parameter', '-Wno-misleading-indentation']
        if 'clang' not in compiler.lower(): command += ['-Wno-dangling-reference', '-Wno-error=range-loop-construct']
        command += ['-I' + str(build), '-I' + str(ADAPTERS), '-I' + str(RUNTIME / 'Public'), str(build / 'main.cpp')]
        command += [str(RUNTIME / 'Private' / name) for name in PRODUCTION] + ['-lz', '-o', str(build / 'discovery')]
        print('Compiling actual store simulation/codec, controller enrichment and HUD consent/purchase methods with explicit substitutes...', flush=True)
        compiled = subprocess.run(command)
        if compiled.returncode: return compiled.returncode
        frames = build / 'frames.jsonl'
        env = os.environ.copy(); env['BYM_OFFLINE_CONTENT'] = str(content)
        executed = subprocess.run([str(build / 'discovery'), str(frames), *map(str, controls)], env=env, text=True, capture_output=True)
        print(executed.stdout, end=''); print(executed.stderr, end='')
        result = executed.returncode
        compared = 0
        for line in frames.read_text().splitlines():
            frame = json.loads(line)
            if json.loads(frame['before']) != json.loads(frame['after']):
                raise RuntimeError('Store state changed through the actual transport codec')
            compared += 1
        summary = re.search(r'STORE_DISCOVERY (\d+) (\d+) (\d+)', executed.stdout)
        if not summary or int(summary[2]) != compared or int(summary[3]) != len(mutations) + 1: result = result or 1
        after = hashes()
        changed = [name for name, digest in before.items() if after.get(name) != digest]
        if changed:
            print('Validation dependencies changed during the run: ' + ', '.join(changed))
            result = result or 3
        report = {
            'result': 'PASS' if result == 0 else 'FAIL', 'compiler': compiler,
            'assertions': int(summary[1]) if summary else 0, 'required_behavior_negative_controls': len(mutations) + 1, 'negative_controls': [*mutations, 'FStoreNoConfirm'], 'store_wiring_source_assertions': binding_assertions, 'real_snapshots_independently_compared': compared,
            'scope': 'Actual production simulation/codec, verbatim controller enrichment/command allowlist and HUD store labels/selection/consent/purchase/free-repair methods with explicit Unreal adapters and command/popup sinks and locale-neutral number formatting. The actual HUD ServerNow helper uses a deterministic monotonic clock. Real Store construction, resource math, replay/capacity/price, lower Fill, Hatchery and Production Overdrive expiry, free repairAll and FIX including a destroyed completed Store, quote damage/key limits, no repair XP, eight new boost purchases and exact source durations, shield/expiry/price/kind/revision freshness with six compiled mutations, actual native paid Locker/two-Academy fixture and actual selected-job HUD dispatch, missing/hostile metadata, public-side boost visibility/private clock labels and save/reload. Not Unreal UHT/UBT, Slate rendering or Windows packaging.',
            'output': executed.stdout + executed.stderr, 'inputs_changed_during_run': changed, 'sha256': before,
        }
        if args.record: Path(__file__).with_name('store-discovery-results.json').write_text(json.dumps(report, indent=2) + '\n')
        return result


if __name__ == '__main__': raise SystemExit(main())
