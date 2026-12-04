 // A separate saved-wallet fixture keeps all pre-existing Store tests intact.
 // Purchases below still use the actual HUD quote builder, command allowlist,
 // host command implementation, network codec and save reader/writer.
 auto BoostSeed=ReadJson(WriteJson(ReadySave.ToSharedRef()));
 Object(SavedYard(BoostSeed,Owner),TEXT("economy"))->SetNumberField(TEXT("shiny"),100000);
 FBYMSimulation BoostSim;EXPECT(BoostSim.Initialize(BoostSeed,Error));
 BoostSim.Tick(Number(ReadJson(ReadyRaw),TEXT("now")),0.f);
 auto BoostRaw=RoundTrip(BoostSim.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,BoostRaw);
 const double BoostStart=Number(BoostRaw,TEXT("now"));
 const TCHAR* NewCodes[]={TEXT("PRO1"),TEXT("PRO2"),TEXT("PRO3"),TEXT("MOD"),TEXT("MDOD"),TEXT("MSOD"),TEXT("TOD"),TEXT("BST")};
 const int Prices[]={32,250,1100,500,500,500,600,225};
 const double Durations[]={86400.,604800.,2419200.,84600.,86400.,86400.,86400.,604800.};
 const double Multipliers[]={1.,1.,1.,1.25,.7,1.5,1.25,.8};
 TArray<FString> BoostRequests;double Shield=Number(Object(BoostRaw,TEXT("home")),TEXT("shieldUntil"));
 for(int I=0;I<8;++I){
  const FString Code=NewCodes[I];const auto Offer=Product(BoostRaw,Code);
  EXPECT(Bool(Offer,TEXT("canBuy")));EXPECT(Number(Offer,TEXT("price"))==Prices[I]);EXPECT(Number(Offer,TEXT("durationSeconds"))==Durations[I]);EXPECT(Number(Offer,TEXT("multiplier"))==Multipliers[I]);
  EXPECT(!UI.StoreProductText(Code).IsEmpty());EXPECT(!UI.StoreProductText(Code,true).IsEmpty());
  UI.ClearCommand();UI.PrepareStorePurchase(Code);EXPECT(UI.StorePurchaseCurrent());EXPECT(UI.SentOperation.IsEmpty());EXPECT(UI.Popup==TEXT("StoreConfirm"));
  const double BeforeSpend=Shiny(BoostRaw),BeforeEarned=Earned(BoostRaw);
  // UI rejection must come from actual freshness code, not a disabled sink.
  auto Display=UI.Product(Code);Display->SetNumberField(TEXT("expiresAt"),1);EXPECT(!UI.StorePurchaseCurrent());UI.ConfirmStorePurchase();EXPECT(UI.SentOperation.IsEmpty());Refresh(UI,Controller,BoostRaw);
  Display=UI.Product(Code);Display->SetStringField(TEXT("kind"),TEXT("resource"));EXPECT(!UI.StorePurchaseCurrent());UI.ConfirmStorePurchase();EXPECT(UI.SentOperation.IsEmpty());Refresh(UI,Controller,BoostRaw);
  Display=UI.Product(Code);Display->SetNumberField(TEXT("revision"),Number(Offer,TEXT("revision"))+1);EXPECT(!UI.StorePurchaseCurrent());Refresh(UI,Controller,BoostRaw);
  Display=UI.Product(Code);Display->SetNumberField(TEXT("price"),Prices[I]+1);EXPECT(!UI.StorePurchaseCurrent());Refresh(UI,Controller,BoostRaw);
  if(I<3){Display=UI.Product(Code);Display->SetNumberField(TEXT("expectedShieldUntil"),Shield+1);EXPECT(!UI.StorePurchaseCurrent());UI.ConfirmStorePurchase();EXPECT(UI.SentOperation.IsEmpty());Refresh(UI,Controller,BoostRaw);}
  EXPECT(UI.StorePurchaseCurrent());UI.ConfirmStorePurchase();EXPECT(UI.SentOperation==TEXT("shopBuy"));EXPECT(HostOperationAllowed(UI.SentOperation));
  const FString RequestText=UI.SentPayload;const auto Request=ReadJson(RequestText);BoostRequests.Add(RequestText);
  EXPECT(String(Request,TEXT("code"))==Code);EXPECT(Number(Request,TEXT("maxPrice"))==Prices[I]);EXPECT(Request->HasField(TEXT("expiresAt")));EXPECT(Number(Request,TEXT("expiresAt"))==0);
  EXPECT(Request->HasField(TEXT("expectedShieldUntil"))==(I<3));if(I<3)EXPECT(Number(Request,TEXT("expectedShieldUntil"))==Shield);
  // Missing, wrong-type, forged and stale inputs cannot spend any Shiny.
  for(int V=0;V<(I<3?9:6);++V){auto Forged=ReadJson(RequestText);
   if(V==0)Forged->RemoveField(TEXT("expiresAt"));if(V==1)Forged->SetNumberField(TEXT("expiresAt"),1);
   if(V==2)Forged->SetStringField(TEXT("expiresAt"),TEXT("0"));if(V==3)Forged->SetNumberField(TEXT("revision"),Number(Offer,TEXT("revision"))+1);
   if(V==4)Forged->SetNumberField(TEXT("maxPrice"),Prices[I]-1);if(V==5)Forged->SetNumberField(TEXT("revision"),.5);
   if(V==6)Forged->RemoveField(TEXT("expectedShieldUntil"));if(V==7)Forged->SetNumberField(TEXT("expectedShieldUntil"),Shield+1);if(V==8)Forged->SetStringField(TEXT("expectedShieldUntil"),TEXT("0"));
   EXPECT(!Accepted(BoostSim.Execute(Owner,TEXT("shopBuy"),WriteJson(Forged.ToSharedRef()))));EXPECT(Shiny(ReadJson(BoostSim.Snapshot(Owner,FString())))==BeforeSpend);
  }
  EXPECT(Accepted(BoostSim.Execute(Owner,TEXT("shopBuy"),RequestText)));
  BoostRaw=RoundTrip(BoostSim.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,BoostRaw);const auto Bought=Product(BoostRaw,Code);
  EXPECT(Shiny(BoostRaw)==BeforeSpend-Prices[I]);EXPECT(Earned(BoostRaw)==BeforeEarned);EXPECT(Number(Bought,TEXT("expiresAt"))==BoostStart+Durations[I]);EXPECT(Bool(Bought,TEXT("active")));EXPECT(!Bool(Bought,TEXT("canBuy")));EXPECT(!String(Bought,TEXT("reason")).IsEmpty());
  EXPECT(Number(Bought,TEXT("revision"))==Number(Offer,TEXT("revision"))+1);EXPECT(!Accepted(BoostSim.Execute(Owner,TEXT("shopBuy"),RequestText)));
  UI.ClearCommand();UI.ConfirmStorePurchase();EXPECT(UI.SentOperation.IsEmpty());UI.PrepareStorePurchase(Code);EXPECT(!UI.StorePurchaseCurrent());
  if(I<3){Shield=FMath::Max(BoostStart,Shield)+Durations[I];EXPECT(Number(Object(BoostRaw,TEXT("home")),TEXT("shieldUntil"))==Shield);EXPECT(Number(Bought,TEXT("expectedShieldUntil"))==Shield);EXPECT(Bool(Object(UI.Shop(),TEXT("protection")),TEXT("paidActive")));}
  const FString OfferText=UI.StoreProductOffer(Code);EXPECT(OfferText.Contains(TEXT("Active:")));EXPECT(OfferText.Contains(Duration(Durations[I])));EXPECT(OfferText.Contains(FString::FromInt(Prices[I])));
  if(Code==TEXT("MOD"))EXPECT(OfferText.Contains(Duration(84600)));
 }
 for(const TCHAR* Code:{TEXT("MOD"),TEXT("MDOD"),TEXT("MSOD"),TEXT("TOD")}){EXPECT(UI.PublicStoreBoostVisible(Code,false));EXPECT(!UI.PublicStoreBoostVisible(Code,true));EXPECT(UI.PublicStoreBoostLabel(Code,false).Contains(TEXT(" remaining")));}
 EXPECT(UI.WorkerIconTexture()==TEXT("source_client/shapes/132.png"));
 EXPECT(Number(Object(Object(BoostRaw,TEXT("home")),TEXT("workers")),TEXT("toolsExpiresAt"))==BoostStart+604800);
 FPlatformTime::Now+=604800;EXPECT(UI.WorkerIconTexture()==TEXT("source_client/shapes/130.png"));
 FPlatformTime::Now-=1;EXPECT(UI.WorkerIconTexture()==TEXT("source_client/shapes/132.png"));FPlatformTime::Now-=604799;Refresh(UI,Controller,BoostRaw);
 const auto Combat=Object(UI.Shop(),TEXT("combatBoosts"));EXPECT(Number(Combat,TEXT("damageMultiplier"))==1.25);EXPECT(Number(Combat,TEXT("damageTakenMultiplier"))==.7);EXPECT(Number(Combat,TEXT("moveMultiplier"))==1.5);EXPECT(Number(Combat,TEXT("attackRateMultiplier"))==1.5);EXPECT(Number(Combat,TEXT("towerMultiplier"))==1.25);
 EXPECT(Number(Object(UI.Shop(),TEXT("tools")),TEXT("multiplier"))==.8);EXPECT(Number(Object(UI.Shop(),TEXT("tools")),TEXT("expiresAt"))==BoostStart+604800);
 // A visiting player's public yard never includes private timers or wallet.
 auto BoostVisit=ReadJson(BoostSim.Snapshot(Rival,Owner));const auto VisitorShop=Object(Object(BoostVisit,TEXT("yard")),TEXT("shop"));
 for(const TCHAR* Key:{TEXT("products"),TEXT("combatBoosts"),TEXT("tools"),TEXT("protection"),TEXT("shiny")})EXPECT(!VisitorShop||!VisitorShop->HasField(Key));
 FStoreMenus VisitorUI;Refresh(VisitorUI,Controller,BoostVisit);
 EXPECT(VisitorUI.PublicStoreCombatMask(false)==7);for(const TCHAR* Code:{TEXT("MOD"),TEXT("MDOD"),TEXT("MSOD"),TEXT("TOD")}){EXPECT(VisitorUI.PublicStoreBoostVisible(Code,false));EXPECT(!VisitorUI.PublicStoreBoostLabel(Code,false).Contains(TEXT(" remaining")));}
 // Presentation-only battle fixture separates the two public sides while the
 // home/private store still contains all four timers. Never leak those timers.
 auto Fight=MakeShared<FJsonObject>();Fight->SetStringField(TEXT("attacker"),Owner);Fight->SetStringField(TEXT("defender"),Rival);Fight->SetNumberField(TEXT("attackerStoreCombatMask"),1);Fight->SetNumberField(TEXT("defenderStoreCombatMask"),2);Fight->SetBoolField(TEXT("defenderTowerBoost"),true);
 UI.Snapshot->SetObjectField(TEXT("battle"),Fight);EXPECT(UI.PublicStoreBoostVisible(TEXT("MOD"),true));EXPECT(!UI.PublicStoreBoostVisible(TEXT("MDOD"),true));EXPECT(!UI.PublicStoreBoostVisible(TEXT("MSOD"),true));EXPECT(!UI.PublicStoreBoostVisible(TEXT("TOD"),true));
 EXPECT(!UI.PublicStoreBoostVisible(TEXT("MOD"),false));EXPECT(UI.PublicStoreBoostVisible(TEXT("MDOD"),false));EXPECT(!UI.PublicStoreBoostVisible(TEXT("MSOD"),false));EXPECT(UI.PublicStoreBoostVisible(TEXT("TOD"),false));
 EXPECT(UI.PublicStoreBoostLabel(TEXT("MOD"),true).Contains(TEXT(" remaining")));EXPECT(!UI.PublicStoreBoostLabel(TEXT("MDOD"),false).Contains(TEXT(" remaining")));Refresh(UI,Controller,BoostRaw);
 FBYMSimulation BoostReload;EXPECT(BoostReload.Initialize(BoostSim.Serialize(),Error));BoostReload.Tick(BoostStart,0.f);
 BoostRaw=RoundTrip(BoostReload.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,BoostRaw);
 for(int I=0;I<8;++I){EXPECT(Number(Product(BoostRaw,NewCodes[I]),TEXT("expiresAt"))==BoostStart+Durations[I]);EXPECT(!Accepted(BoostReload.Execute(Owner,TEXT("shopBuy"),BoostRequests[I])));}
 EXPECT(Number(Object(BoostRaw,TEXT("home")),TEXT("shieldUntil"))==Shield);
 // The visible timer is live; it is not cached from opening the Store.
 FPlatformTime::Now+=60;EXPECT(UI.StoreProductOffer(TEXT("MOD")).Contains(Duration(84540)));FPlatformTime::Now-=60;Refresh(UI,Controller,BoostRaw);
 BoostReload.Tick(BoostStart+84600,0.f);BoostRaw=RoundTrip(BoostReload.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,BoostRaw);
 EXPECT(!Bool(Product(BoostRaw,TEXT("MOD")),TEXT("active")));EXPECT(Bool(Product(BoostRaw,TEXT("MOD")),TEXT("canBuy")));EXPECT(Bool(Product(BoostRaw,TEXT("MDOD")),TEXT("active")));EXPECT(Number(Object(UI.Shop(),TEXT("combatBoosts")),TEXT("damageMultiplier"))==1);
 EXPECT(!UI.StoreProductOffer(TEXT("MOD")).Contains(TEXT("Active:")));EXPECT(UI.StoreProductOffer(TEXT("MDOD")).Contains(Duration(1800)));
 BoostReload.Tick(BoostStart+604801,0.f);BoostRaw=RoundTrip(BoostReload.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,BoostRaw);
 EXPECT(UI.WorkerIconTexture()==TEXT("source_client/shapes/130.png"));EXPECT(!Bool(Product(BoostRaw,TEXT("BST")),TEXT("active")));EXPECT(Bool(Product(BoostRaw,TEXT("BST")),TEXT("canBuy")));EXPECT(Number(Object(UI.Shop(),TEXT("tools")),TEXT("multiplier"))==1);
 EXPECT(Bool(Product(BoostRaw,TEXT("PRO3")),TEXT("active")));EXPECT(Number(Object(BoostRaw,TEXT("home")),TEXT("shieldUntil"))==Shield);
 // Expired historical quotes remain rejected; a fresh actual HUD quote works.
 EXPECT(!Accepted(BoostReload.Execute(Owner,TEXT("shopBuy"),BoostRequests[3])));UI.ClearCommand();UI.PrepareStorePurchase(TEXT("MOD"));EXPECT(UI.StorePurchaseCurrent());UI.ConfirmStorePurchase();EXPECT(Accepted(BoostReload.Execute(Owner,TEXT("shopBuy"),UI.SentPayload)));
