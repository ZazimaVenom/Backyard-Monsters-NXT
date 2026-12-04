#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMChaosTestFixture.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
namespace BYMInfernoRoutingTests
{
using namespace BYMChaosTests;
FString YardId(){return FString(TEXT("inferno:"))+Owner;}
FObject Request(){FObject P=Obj();P->SetStringField(TEXT("yard"),YardId());return P;}
FObject View(const FBYMSimulation& Sim){return Snapshot(Sim,Owner,YardId());}
double Wallet(const FBYMSimulation& Sim,const FString& Id=Owner)
{return Num(Child(SavedYard(Sim.Serialize(),Id),TEXT("economy")),TEXT("shiny"));}
FObject Data(const TCHAR* Name)
{
 const auto Plugin=IPluginManager::Get().FindPlugin(TEXT("BackyardMMO"));FString Text;
 if(!Plugin||!FFileHelper::LoadFileToString(Text,*FPaths::Combine(FPaths::Combine(Plugin->GetContentDir(),TEXT("Data")),Name)))return nullptr;
 return Decode(Text);
}
FObject Speedup(const FObject& SnapshotObject,const FString& BuildingId)
{
 for(const auto& V:Array(Child(Child(SnapshotObject,TEXT("home")),TEXT("shop")),TEXT("speedups")))
  if(Str(V->AsObject(),TEXT("building"))==BuildingId)return V->AsObject();
 return nullptr;
}
FObject StoreProduct(const FBYMSimulation& Sim,const FString& Code)
{
 for(const auto& V:Array(Child(Child(View(Sim),TEXT("home")),TEXT("shop")),TEXT("products")))
  if(Str(V->AsObject(),TEXT("code"))==Code)return V->AsObject();
 return nullptr;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoOwnershipRoutingTest,"BackyardMMO.Inferno.RoutingCrossOwnerAndAccountIsolation",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMInfernoOwnershipRoutingTest::RunTest(const FString& Parameters)
{
 FSettingsGuard Guard;const FObject Save=Fixture(*this);if(!Save)return false;FBYMSimulation Sim;if(!Load(*this,Sim,Save))return false;
 const FObject Own=View(Sim),OwnPublic=Child(Own,TEXT("yard"));
 TestEqual(TEXT("Inferno has its own yard identity"),Str(OwnPublic,TEXT("id")),YardId());
 TestEqual(TEXT("Owned context points at the Inferno yard"),Str(Own,TEXT("ownYardId")),YardId());
 TestEqual(TEXT("Account identity remains the main account"),Str(Own,TEXT("selfId")),Owner);
 TestTrue(TEXT("Inferno domain is explicit in the yard view"),Flag(OwnPublic,TEXT("inferno")));
 TestFalse(TEXT("A secondary yard is not an authenticated account"),Sim.HasYard(YardId()));
 TestEqual(TEXT("The ladder counts accounts, not secondary yards"),Array(Decode(Sim.Ladder(0)),TEXT("entries")).Num(),2);
 const FObject Foreign=Snapshot(Sim,Other,YardId());
 TestEqual(TEXT("Another account cannot inspect private Inferno state"),Str(Child(Foreign,TEXT("yard")),TEXT("id")),Other);
 FObject P=Request();P->SetStringField(TEXT("building"),TEXT("inferno-underhall"));
 TestFalse(TEXT("Another account cannot mutate an Inferno building"),Accepted(Sim.Execute(Other,TEXT("repair"),Encode(P))));
 TestFalse(TEXT("A synthetic yard id cannot authenticate directly"),Accepted(Sim.Execute(YardId(),TEXT("collect"),TEXT("{}"))));
 TestFalse(TEXT("Secondary context cannot invoke main-account mission claims"),Do(Sim,TEXT("missionClaim"),P));
 TestFalse(TEXT("Secondary context cannot navigate the overworld map"),Do(Sim,TEXT("mapView"),P));
 P->SetStringField(TEXT("yard"),Other);TestFalse(TEXT("Primary context cannot switch to another account"),Do(Sim,TEXT("collect"),P));
 const FObject Persisted=Sim.Serialize();TestEqual(TEXT("Main account array remains separate"),Array(Persisted,TEXT("yards")).Num(),2);
 TestEqual(TEXT("Exactly one secondary is in Inferno storage"),Array(Child(Persisted,TEXT("inferno")),TEXT("yards")).Num(),1);
 for(const auto& V:Array(Persisted,TEXT("yards")))TestFalse(TEXT("No secondary becomes a duplicate account save"),Flag(V->AsObject(),TEXT("inferno")));
 FBYMSimulation Reload;if(!Load(*this,Reload,Persisted))return false;
 TestEqual(TEXT("Secondary ownership survives host save reload"),Str(Child(View(Reload),TEXT("yard")),TEXT("id")),YardId());return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoShinyRoutingTest,"BackyardMMO.Inferno.SharedShinyQuotesPurchaseReplayAndFailure",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMInfernoShinyRoutingTest::RunTest(const FString& Parameters)
{
 FSettingsGuard Guard;const FObject Save=Fixture(*this);if(!Save)return false;const FObject Secondary=SavedInferno(Save),Hall=Building(Secondary,14);
 Hall->SetNumberField(TEXT("level"),5);Hall->SetNumberField(TEXT("targetLevel"),6);Hall->SetNumberField(TEXT("hp"),94000);
 Hall->SetNumberField(TEXT("workRemaining"),7201);Hall->SetStringField(TEXT("jobId"),TEXT("inferno-shared-wallet-job"));Hall->SetNumberField(TEXT("speedupRevision"),0);
 FBYMSimulation Sim;if(!Load(*this,Sim,Save))return false;const double Before=Wallet(Sim),OtherBefore=Wallet(Sim,Other);const FObject Own=View(Sim);
 TestEqual(TEXT("Inferno HUD displays the account Shiny wallet"),Num(Child(Child(Own,TEXT("home")),TEXT("shop")),TEXT("shiny")),Before);
 TestEqual(TEXT("Secondary save has no copied wallet"),Num(Child(SavedInferno(Sim.Serialize()),TEXT("economy")),TEXT("shiny")),0.);
 const FObject Offer=Speedup(Own,TEXT("inferno-underhall"));bool CanBuy=false;
 for(const auto& V:Array(Offer,TEXT("options")))if(Str(V->AsObject(),TEXT("code"))==TEXT("SP2"))CanBuy=Flag(V->AsObject(),TEXT("canBuy"));
 TestTrue(TEXT("Speedup quote eligibility uses shared Shiny"),CanBuy);
 FObject P=Request();P->SetStringField(TEXT("building"),TEXT("inferno-underhall"));P->SetStringField(TEXT("job"),TEXT("inferno-shared-wallet-job"));
 P->SetStringField(TEXT("kind"),TEXT("building"));P->SetStringField(TEXT("code"),TEXT("SP2"));P->SetNumberField(TEXT("revision"),0);P->SetNumberField(TEXT("maxPrice"),20);
 TestFalse(TEXT("Another account cannot spend the owner's Shiny"),Accepted(Sim.Execute(Other,TEXT("shopSpeedup"),Encode(P))));
 TestTrue(TEXT("Owned Inferno speedup uses shared wallet"),Do(Sim,TEXT("shopSpeedup"),P));
 TestEqual(TEXT("One source-hour purchase charges main account"),Wallet(Sim),Before-20.);
 TestEqual(TEXT("Other account wallet stays unchanged"),Wallet(Sim,Other),OtherBefore);
 TestEqual(TEXT("Temporary projection cleared after success"),Num(Child(SavedInferno(Sim.Serialize()),TEXT("economy")),TEXT("shiny")),0.);
 TestFalse(TEXT("Stale request cannot charge twice"),Do(Sim,TEXT("shopSpeedup"),P));
 TestEqual(TEXT("Failure preserves main wallet"),Wallet(Sim),Before-20.);
 TestEqual(TEXT("Temporary projection cleared after rejection"),Num(Child(SavedInferno(Sim.Serialize()),TEXT("economy")),TEXT("shiny")),0.);
 FBYMSimulation Reload;if(!Load(*this,Reload,Sim.Serialize()))return false;
 TestFalse(TEXT("Replay remains stale after reload"),Do(Reload,TEXT("shopSpeedup"),P));TestEqual(TEXT("Reload preserves single wallet"),Wallet(Reload),Before-20.);return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoYardReaderTest,"BackyardMMO.Inferno.OriginalStarterFractionalFootprintsAndStrictDomains",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMInfernoYardReaderTest::RunTest(const FString& Parameters)
{
 FSettingsGuard Guard;const FObject Save=Fixture(*this),Rules=Data(TEXT("inferno-rules.json")),Catalog=Data(TEXT("catalog.json"));
 if(!Save||!Rules||!Catalog){AddError(TEXT("Original Inferno starter fixtures unavailable."));return false;}
 const FObject Secondary=SavedInferno(Save),Template=Building(Secondary,14);FArray Structures;int32 Index=0;
 for(const auto& V:Array(Child(Rules,TEXT("starter")),TEXT("buildings")))
 {
  const FObject Source=V->AsObject();const int32 Type=static_cast<int32>(Num(Source,TEXT("type"))),Level=static_cast<int32>(Num(Source,TEXT("level")));double HP=0;
  for(const auto& DefinitionValue:Array(Catalog,TEXT("infernoBuildings")))if(Num(DefinitionValue->AsObject(),TEXT("id"))==Type)
   for(const auto& LevelValue:Array(DefinitionValue->AsObject(),TEXT("levels")))if(Num(LevelValue->AsObject(),TEXT("level"))==Level)HP=Num(LevelValue->AsObject(),TEXT("hp"));
  if(!TestTrue(TEXT("Original starter structure resolves its Inferno definition"),HP>0))return false;
  Structures.Add(MakeShared<FJsonValueObject>(MakeBuilding(Template,FString::Printf(TEXT("source-starter-%d"),Index++),Type,Level,HP,
   25.+Num(Source,TEXT("sourceX"))/20.,20.+Num(Source,TEXT("sourceY"))/20.)));
 }
 Secondary->SetArrayField(TEXT("buildings"),Structures);FBYMSimulation Sim;if(!Load(*this,Sim,Save))return false;
 const FObject Roundtrip=Sim.Serialize(),Loaded=SavedInferno(Roundtrip);
 TestEqual(TEXT("Original starter structures survive strict validation"),Array(Loaded,TEXT("buildings")).Num(),Structures.Num());
 const FObject Coal=Building(Loaded,2),Bones=Building(Loaded,1);
 if(!TestTrue(TEXT("Original starter contains both collectors"),Coal.IsValid()&&Bones.IsValid()))return false;
 TestEqual(TEXT("Original half-cell adjacency remains exact"),Num(Coal,TEXT("y"))-Num(Bones,TEXT("y")),3.5);
 TestEqual(TEXT("Inferno initial monster is retained"),Num(Child(Loaded,TEXT("monsterLevels")),TEXT("IC1")),1.);
 TestFalse(TEXT("Inferno does not receive an invented Pokey"),Child(Loaded,TEXT("monsterLevels"))->HasField(TEXT("C1")));
 FBYMSimulation Again;if(!Load(*this,Again,Roundtrip))return false;
 FObject P=Request();TestTrue(TEXT("Owned Inferno collection works"),Do(Again,TEXT("collect"),P));
 FBYMSimulation AfterCollect;if(!Load(*this,AfterCollect,Again.Serialize()))return false;
 const FObject MissionState=Child(Child(SavedInferno(Again.Serialize()),TEXT("missions")),TEXT("states"));
 TestTrue(TEXT("Inferno actions cannot duplicate main quest ledger"),!MissionState||MissionState->Values.IsEmpty());
 auto Reject=[&](const FObject& Bad,const TCHAR* Label){FBYMSimulation Rejected;FString Error;TestFalse(Label,Rejected.Initialize(Bad,Error));};
 FObject Bad=Clone(Roundtrip);Building(SavedInferno(Bad),2)->SetNumberField(TEXT("y"),Num(Coal,TEXT("y"))-.1);Reject(Bad,TEXT("True fractional overlap is rejected"));
 Bad=Clone(Roundtrip);Building(SavedYard(Bad),13)->SetNumberField(TEXT("x"),Num(Building(SavedYard(Bad),13),TEXT("x"))+.5);Reject(Bad,TEXT("Overworld retains integer-grid validation"));
 Bad=Clone(Roundtrip);Child(SavedInferno(Bad),TEXT("monsterLevels"))->SetNumberField(TEXT("C1"),1);Reject(Bad,TEXT("Inferno progression rejects surface species"));
 Bad=Clone(Roundtrip);Child(SavedYard(Bad),TEXT("monsterLevels"))->SetNumberField(TEXT("IC1"),1);Reject(Bad,TEXT("Surface progression rejects Inferno species"));
 Bad=Clone(Roundtrip);SavedInferno(Bad)->RemoveField(TEXT("economy"));Reject(Bad,TEXT("Inferno cannot invoke legacy surface wallet and mushroom migration"));return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoStoreRoutingTest,"BackyardMMO.Inferno.ShopDomainSharedShinyAndIndependentPurchases",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMInfernoStoreRoutingTest::RunTest(const FString& Parameters)
{
 FSettingsGuard Guard;const FObject Save=Fixture(*this);if(!Save)return false;
 Child(SavedInferno(Save),TEXT("resources"))->SetNumberField(TEXT("twigs"),0);
 FBYMSimulation Sim;if(!Load(*this,Sim,Save))return false;
 const FObject BeforeSave=Sim.Serialize();const double Before=Wallet(Sim),OtherBefore=Wallet(Sim,Other);
 const double MainBones=Num(Child(SavedYard(BeforeSave),TEXT("resources")),TEXT("twigs"));
 TestTrue(TEXT("Original Inferno store opens without surface Store12"),Flag(Child(Child(View(Sim),TEXT("home")),TEXT("shop")),TEXT("storeAvailable")));
 const FObject Bundle=StoreProduct(Sim,TEXT("BR11I"));
 if(!TestTrue(TEXT("Inferno resource bundle quote is available"),Bundle.IsValid()&&Flag(Bundle,TEXT("canBuy"))))return false;
 const double Price=Num(Bundle,TEXT("price")),Quantity=Num(Bundle,TEXT("quantity")),Capacity=Num(Bundle,TEXT("capacity"));
 FObject P=Request();P->SetStringField(TEXT("code"),TEXT("BR11I"));P->SetNumberField(TEXT("revision"),Num(Bundle,TEXT("revision")));
 P->SetNumberField(TEXT("maxPrice"),Price);P->SetNumberField(TEXT("capacity"),Capacity);P->SetNumberField(TEXT("maxQuantity"),Quantity);
 TestFalse(TEXT("Foreign account cannot buy resources for this Inferno yard"),Accepted(Sim.Execute(Other,TEXT("shopBuy"),Encode(P))));
 TestTrue(TEXT("Inferno bundle purchases from account Shiny"),Do(Sim,TEXT("shopBuy"),P));
 TestEqual(TEXT("Bundle reaches only Inferno storage"),Num(Child(SavedInferno(Sim.Serialize()),TEXT("resources")),TEXT("twigs")),Quantity);
 TestEqual(TEXT("Bundle does not add surface resources"),Num(Child(SavedYard(Sim.Serialize()),TEXT("resources")),TEXT("twigs")),MainBones);
 TestEqual(TEXT("Bundle spends the shared main wallet once"),Wallet(Sim),Before-Price);
 TestFalse(TEXT("Inferno resource purchase replay is rejected"),Do(Sim,TEXT("shopBuy"),P));
 for(const TCHAR* Code:{TEXT("BR11"),TEXT("HOD"),TEXT("TOD"),TEXT("BEW"),TEXT("POD"),TEXT("BST")})
 {
  TestFalse(TEXT("Surface-only store item is absent from Inferno offers"),StoreProduct(Sim,Code).IsValid());
  FObject Forged=Request();Forged->SetStringField(TEXT("code"),Code);Forged->SetNumberField(TEXT("revision"),Num(StoreProduct(Sim,TEXT("BR11I")),TEXT("revision")));
  Forged->SetNumberField(TEXT("expectedLevel"),0);Forged->SetNumberField(TEXT("maxPrice"),1000000);
  Forged->SetNumberField(TEXT("capacity"),Capacity);Forged->SetNumberField(TEXT("maxQuantity"),Capacity);Forged->SetNumberField(TEXT("expiresAt"),0);
  TestFalse(TEXT("Host rejects forged surface purchase in Inferno context"),Do(Sim,TEXT("shopBuy"),Forged));
 }
 TestEqual(TEXT("Rejected products cannot spend account Shiny"),Wallet(Sim),Before-Price);
 for(const TCHAR* Code:{TEXT("ENLI"),TEXT("BIP")})
 {
  const FObject Offer=StoreProduct(Sim,Code);TestTrue(TEXT("Original Inferno permanent purchase is offered"),Offer.IsValid()&&Flag(Offer,TEXT("canBuy")));
  P=Request();P->SetStringField(TEXT("code"),Code);P->SetNumberField(TEXT("expectedLevel"),0);
  TestTrue(TEXT("Inferno permanent purchase succeeds"),Do(Sim,TEXT("shopBuy"),P));
  TestFalse(TEXT("Permanent purchase rejects stale tier replay"),Do(Sim,TEXT("shopBuy"),P));
 }
 const FObject After=Sim.Serialize(),InfernoEconomy=Child(SavedInferno(After),TEXT("economy")),MainEconomy=Child(SavedYard(After),TEXT("economy"));
 TestEqual(TEXT("Inferno expansion persists on the secondary yard"),Num(InfernoEconomy,TEXT("expansionLevel")),1.);
 TestEqual(TEXT("Inferno packing persists on the secondary yard"),Num(InfernoEconomy,TEXT("packingLevel")),1.);
 TestEqual(TEXT("Surface expansion remains independent"),Num(MainEconomy,TEXT("expansionLevel")),0.);
 TestEqual(TEXT("Surface packing remains independent"),Num(MainEconomy,TEXT("packingLevel")),0.);
 TestEqual(TEXT("Packing increases Inferno resource capacity by ten percent"),Num(StoreProduct(Sim,TEXT("BR11I")),TEXT("capacity")),Capacity*1.1);
 TestEqual(TEXT("Original first expansion and packing tiers charge fifty each"),Wallet(Sim),Before-Price-100.);
 TestEqual(TEXT("Another account wallet stays private"),Wallet(Sim,Other),OtherBefore);
 TestEqual(TEXT("Secondary never persists a duplicate Shiny wallet"),Num(InfernoEconomy,TEXT("shiny")),0.);
 FBYMSimulation Reload;if(!Load(*this,Reload,After))return false;
 TestEqual(TEXT("Inferno bundle and tiers survive reload"),Num(Child(SavedInferno(Reload.Serialize()),TEXT("resources")),TEXT("twigs")),Quantity);
 TestEqual(TEXT("Reload retains a single charged account wallet"),Wallet(Reload),Before-Price-100.);return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoRepairRoutingTest,"BackyardMMO.Inferno.FreeRepairAndQuotedFixUseOwnYardAndSharedShiny",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMInfernoRepairRoutingTest::RunTest(const FString& Parameters)
{
 FSettingsGuard Guard;const FObject Save=Fixture(*this);if(!Save)return false;
 Building(SavedInferno(Save),14)->SetNumberField(TEXT("hp"),1000);
 FBYMSimulation Sim;if(!Load(*this,Sim,Save))return false;const double Before=Wallet(Sim);
 const double SurfaceHP=Num(Building(SavedYard(Sim.Serialize()),14),TEXT("hp"));
 TestFalse(TEXT("Unstarted Inferno repair cannot buy FIX"),Flag(StoreProduct(Sim,TEXT("FIX")),TEXT("canBuy")));
 FObject P=Request();TestTrue(TEXT("Inferno starts all ordinary repairs for free"),Do(Sim,TEXT("repairAll"),P));
 TestEqual(TEXT("Starting Inferno repairs does not spend Shiny"),Wallet(Sim),Before);
 TestTrue(TEXT("Inferno Under Hall records active repair"),Flag(Building(SavedInferno(Sim.Serialize()),14),TEXT("repairing")));
 const FObject Quote=StoreProduct(Sim,TEXT("FIX"));
 if(!TestTrue(TEXT("Inferno FIX is available without a surface Store12"),Quote.IsValid()&&Flag(Quote,TEXT("canBuy"))))return false;
 const double Price=Num(Quote,TEXT("price"));
 P=Request();P->SetStringField(TEXT("code"),TEXT("FIX"));P->SetNumberField(TEXT("revision"),Num(Quote,TEXT("revision")));
 P->SetNumberField(TEXT("maxPrice"),Price);P->SetNumberField(TEXT("maxCount"),Num(Quote,TEXT("damagedCount")));
 P->SetNumberField(TEXT("maxDamage"),Num(Quote,TEXT("missingHealth")));P->SetStringField(TEXT("repairKey"),Str(Quote,TEXT("repairKey")));
 TestFalse(TEXT("Foreign account cannot approve this Inferno repair"),Accepted(Sim.Execute(Other,TEXT("shopBuy"),Encode(P))));
 TestTrue(TEXT("Quoted Inferno FIX restores its yard"),Do(Sim,TEXT("shopBuy"),P));
 const FObject After=Sim.Serialize(),Hall=Building(SavedInferno(After),14);
 TestEqual(TEXT("Under Hall restores source maximum health"),Num(Hall,TEXT("hp")),200000.);
 TestFalse(TEXT("Finished repair clears its active flag"),Flag(Hall,TEXT("repairing")));
 TestEqual(TEXT("FIX leaves the surface Town Hall untouched"),Num(Building(SavedYard(After),14),TEXT("hp")),SurfaceHP);
 TestEqual(TEXT("FIX charges the account wallet by its host quote"),Wallet(Sim),Before-Price);
 TestEqual(TEXT("FIX does not persist a secondary Shiny wallet"),Num(Child(SavedInferno(After),TEXT("economy")),TEXT("shiny")),0.);
 TestFalse(TEXT("FIX replay cannot spend again"),Do(Sim,TEXT("shopBuy"),P));
 FBYMSimulation Reload;if(!Load(*this,Reload,Sim.Serialize()))return false;
 TestEqual(TEXT("Repaired Inferno health survives reload"),Num(Building(SavedInferno(Reload.Serialize()),14),TEXT("hp")),200000.);
 TestEqual(TEXT("Repair account charge survives reload"),Wallet(Reload),Before-Price);return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoOverdriveBoundaryTest,"BackyardMMO.Inferno.IncubatorOverdriveExpirySplitsCatchUpAndReload",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMInfernoOverdriveBoundaryTest::RunTest(const FString& Parameters)
{
 FSettingsGuard Guard;
 struct FTrainingGuard { float& Value;float Prior;~FTrainingGuard(){Value=Prior;} } TrainingGuard{Guard.S->TrainingTimeMultiplier,Guard.S->TrainingTimeMultiplier};
 Guard.S->TrainingTimeMultiplier=1;
 const FObject Save=Fixture(*this);if(!Save)return false;const FObject Secondary=SavedInferno(Save),Template=Building(Secondary,14);
 FArray Buildings=Array(Secondary,TEXT("buildings"));
 Buildings.Add(MakeShared<FJsonValueObject>(MakeBuilding(Template,TEXT("inferno-incubator"),13,1,4000,50,40)));
 Buildings.Add(MakeShared<FJsonValueObject>(MakeBuilding(Template,TEXT("inferno-compound"),128,6,130000,64,40)));
 Secondary->SetArrayField(TEXT("buildings"),Buildings);Child(Secondary,TEXT("monsterLevels"))->SetNumberField(TEXT("IC8"),1);
 FObject Hatchery=Obj();Hatchery->SetStringField(TEXT("building"),TEXT("inferno-incubator"));Hatchery->SetObjectField(TEXT("active"),Obj());Hatchery->SetArrayField(TEXT("queue"),FArray());
 Secondary->SetArrayField(TEXT("hatcheries"),FArray{MakeShared<FJsonValueObject>(Hatchery)});
 FBYMSimulation Sim;if(!Load(*this,Sim,Save))return false;const double Epoch=Num(Snapshot(Sim),TEXT("now"));
 const FObject Offer=StoreProduct(Sim,TEXT("HODI"));
 if(!TestTrue(TEXT("Original Inferno overdrive is purchasable with a completed Incubator"),Offer.IsValid()&&Flag(Offer,TEXT("canBuy"))))return false;
 FObject P=Request();P->SetStringField(TEXT("code"),TEXT("HODI"));P->SetNumberField(TEXT("revision"),Num(Offer,TEXT("revision")));P->SetNumberField(TEXT("maxPrice"),30);
 TestTrue(TEXT("Original one-hour Inferno overdrive purchase succeeds"),Do(Sim,TEXT("shopBuy"),P));
 TestEqual(TEXT("Original first Incubator overdrive uses fourfold production"),Num(StoreProduct(Sim,TEXT("HODI")),TEXT("multiplier")),4.);
 Sim.Tick(Epoch+3590.,0);
 P=Request();P->SetStringField(TEXT("building"),TEXT("inferno-incubator"));P->SetStringField(TEXT("type"),TEXT("IC8"));P->SetNumberField(TEXT("count"),1);
 if(!TestTrue(TEXT("Paid King Wormzer training starts ten seconds before expiry"),Do(Sim,TEXT("train"),P)))return false;
 const FObject BeforeCrossing=Sim.Serialize();
 auto Remaining=[](const FBYMSimulation& Current)
 {
  const FObject Saved=SavedInferno(Current.Serialize());
  for(const auto& V:Array(Saved,TEXT("hatcheries")))
   if(Str(V->AsObject(),TEXT("building"))==TEXT("inferno-incubator"))return Num(Child(V->AsObject(),TEXT("active")),TEXT("remaining"));
  return -1.;
 };
 TestEqual(TEXT("King Wormzer starts with original 2700 unboosted seconds"),Remaining(Sim),2700.);
 Sim.Tick(Epoch+3610.,0);
 TestEqual(TEXT("Catch-up credits ten boosted seconds and ten ordinary seconds"),Remaining(Sim),2650.);
 TestEqual(TEXT("Expired Inferno overdrive returns to normal production"),Num(Child(Child(Child(View(Sim),TEXT("home")),TEXT("shop")),TEXT("overdrive")),TEXT("multiplier")),1.);
 FBYMSimulation Reload,Stepped;if(!Load(*this,Reload,BeforeCrossing)||!Load(*this,Stepped,BeforeCrossing))return false;
 Reload.Tick(Epoch+3610.,0);Stepped.Tick(Epoch+3600.,0);Stepped.Tick(Epoch+3610.,0);
 TestEqual(TEXT("Reloaded catch-up cannot extend the expired paid multiplier"),Remaining(Reload),2650.);
 TestEqual(TEXT("Large catch-up equals explicit expiry-boundary advancement"),Remaining(Reload),Remaining(Stepped));
 TestEqual(TEXT("Paid overdrive keeps the secondary Shiny wallet empty"),Num(Child(SavedInferno(Reload.Serialize()),TEXT("economy")),TEXT("shiny")),0.);return true;
}
}
#endif
