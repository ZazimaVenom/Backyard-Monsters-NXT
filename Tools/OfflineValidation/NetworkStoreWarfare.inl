// Actual host Store commands, authoritative combat, save/reload and production
// codec. Unreal services remain explicit offline adapters, not socket traffic.
void ScenarioStoreWarfare(std::ofstream& Out)
{
    struct FStoreSettingsGuard
    {
        UBYMSettings* S=GetMutableDefault<UBYMSettings>();
        const int64 WallClock=FDateTime::OfflineUnixTimestamp();
        const int32 Cells=S->YardCells,Floor=S->ResourceStorageFloor,Resources=S->StartingResources;
        const float Production=S->ResourceProductionMultiplier,Movement=S->MonsterMovementMultiplier;
        const float Damage=S->CombatDamageMultiplier,Step=S->CombatSimulationStepSeconds,Duration=S->MaximumBattleSeconds;
        FStoreSettingsGuard(){S->YardCells=100;S->ResourceStorageFloor=20000000;S->StartingResources=20000000;S->ResourceProductionMultiplier=0;S->MonsterMovementMultiplier=1;S->CombatDamageMultiplier=1;S->CombatSimulationStepSeconds=.1f;S->MaximumBattleSeconds=300;}
        ~FStoreSettingsGuard(){FDateTime::OfflineUnixTimestamp()=WallClock;S->YardCells=Cells;S->ResourceStorageFloor=Floor;S->StartingResources=Resources;S->ResourceProductionMultiplier=Production;S->MonsterMovementMultiplier=Movement;S->CombatDamageMultiplier=Damage;S->CombatSimulationStepSeconds=Step;S->MaximumBattleSeconds=Duration;}
    } Guard;
    const FString Player(TEXT("benchmark-player")),Rival(TEXT("benchmark-rival"));
    const TCHAR* Codes[]={TEXT("PRO1"),TEXT("PRO2"),TEXT("PRO3"),TEXT("MOD"),TEXT("MDOD"),TEXT("MSOD"),TEXT("TOD"),TEXT("BST")};
    const int32 Prices[]={32,250,1100,500,500,500,600,225};
    const double Durations[]={86400.,604800.,2419200.,84600.,86400.,86400.,86400.,604800.};
    auto Bool=[](const FObject& O,const TCHAR* Key){bool Value=false;return O&&O->TryGetBoolField(Key,Value)&&Value;};
    auto Shop=[&](const FObject& Snapshot){return Child(Child(Snapshot,TEXT("home")),TEXT("shop"));};
    auto Product=[&](const FObject& Snapshot,const FString& Code)->FObject
    {for(const auto& Value:Array(Shop(Snapshot),TEXT("products")))if(String(Value->AsObject(),TEXT("code"))==Code)return Value->AsObject();return nullptr;};
    auto Snapshot=[&](FBYMSimulation& S,const FString& Id){return Parse(S.Snapshot(Id,FString()));};
    FBYMSimulation Seed;Initialize(Seed);const FObject Saved=Seed.Serialize();FObject Template;
    for(const auto& Value:Array(SavedYard(Saved,Player),TEXT("buildings")))if(Number(Value->AsObject(),TEXT("type"))==8)Template=Value->AsObject();
    Require(Template.IsValid(),"Store transport fixture needs its original building template");
    for(const FString& Id:{Player,Rival})
    {
        const FObject Yard=SavedYard(Saved,Id);FArray Buildings=Array(Yard,TEXT("buildings"));
        Child(Yard,TEXT("economy"))->SetArrayField(TEXT("mushrooms"),FArray());
        Child(Yard,TEXT("economy"))->SetNumberField(TEXT("shiny"),100000);
        if(Id==Rival){Buildings.Empty();Yard->SetArrayField(TEXT("hatcheries"),FArray());}
        auto Add=[&](const FString& Name,int32 Type,int32 X,int32 Y,double HP,int32 Level=1)
        {
            const FObject B=Parse(Write(Template));B->SetStringField(TEXT("id"),Name);B->SetNumberField(TEXT("type"),Type);
            B->SetNumberField(TEXT("level"),Level);B->SetNumberField(TEXT("targetLevel"),Level);B->SetNumberField(TEXT("hp"),HP);
            B->SetNumberField(TEXT("x"),X);B->SetNumberField(TEXT("y"),Y);Buildings.Add(MakeShared<FJsonValueObject>(B));
        };
        Add(Id+TEXT("-store"),12,95,80,4000);
        if(Id==Rival)
        {
            Add(TEXT("store-tower"),20,110,23,17640,4);Add(TEXT("store-town"),14,80,80,94000,5);
            Add(TEXT("store-remote-a"),1,4,80,500);Add(TEXT("store-remote-b"),2,15,80,500);
        }
        else
        {
            for(const auto& Value:Buildings)if(Number(Value->AsObject(),TEXT("type"))==5)
            {Value->AsObject()->SetNumberField(TEXT("level"),5);Value->AsObject()->SetNumberField(TEXT("targetLevel"),5);Value->AsObject()->SetNumberField(TEXT("hp"),56000);}
            Child(Yard,TEXT("army"))->SetNumberField(TEXT("C10"),10);Child(Yard,TEXT("monsterLevels"))->SetNumberField(TEXT("C10"),1);
        }
        Yard->SetArrayField(TEXT("buildings"),Buildings);
    }
    FString Error;std::unique_ptr<FBYMSimulation> Simulation=std::make_unique<FBYMSimulation>();
    if(!Simulation->Initialize(Saved,Error))throw std::runtime_error(std::string("Store transport setup: ")+*Error);
    int32 Purchases=0,DuplicateRejections=0,PrivacyChecks=0,Reloads=0,ExpiryChecks=0;double Expiries[8]={};
    auto Buy=[&](const FString& Id,int32 Index)
    {
        const FObject Before=Snapshot(*Simulation,Id),Offer=Product(Before,Codes[Index]);
        Require(Bool(Offer,TEXT("canBuy"))&&Number(Offer,TEXT("price"))==Prices[Index],"Actual host Store quote unavailable or has wrong source price");
        const FObject Request=MakeShared<FJsonObject>();Request->SetStringField(TEXT("code"),Codes[Index]);
        Request->SetNumberField(TEXT("revision"),Number(Offer,TEXT("revision")));Request->SetNumberField(TEXT("maxPrice"),Prices[Index]);
        Request->SetNumberField(TEXT("expiresAt"),Number(Offer,TEXT("expiresAt")));
        if(Index<3)Request->SetNumberField(TEXT("expectedShieldUntil"),Number(Offer,TEXT("expectedShieldUntil")));
        const FString Reply=Simulation->Execute(Id,TEXT("shopBuy"),Write(Request));
        if(!Accepted(Reply))throw std::runtime_error(std::string("Store transport purchase: ")+*Reply);
        const FObject After=Snapshot(*Simulation,Id);const double Expiry=Number(Product(After,Codes[Index]),TEXT("expiresAt"));
        Require(Number(Shop(After),TEXT("shiny"))==Number(Shop(Before),TEXT("shiny"))-Prices[Index],"Store purchase failed exact one-time Shiny debit");
        Require(Expiry==Number(Before,TEXT("now"))+Durations[Index],"Store purchase uses a different source duration");
        Require(!Accepted(Simulation->Execute(Id,TEXT("shopBuy"),Write(Request))),"Store purchase replay spent Shiny twice");
        Require(Number(Shop(Snapshot(*Simulation,Id)),TEXT("shiny"))==Number(Shop(After),TEXT("shiny")),"Rejected Store replay changed wallet");
        ++Purchases;++DuplicateRejections;if(Id==Player)Expiries[Index]=Expiry;
    };
    auto CheckStatic=[&](const FObject& Current)
    {
        for(const auto& Value:Array(Shop(Current),TEXT("products")))
        {
            bool New=false;for(const TCHAR* Code:Codes)New=New||String(Value->AsObject(),TEXT("code"))==Code;if(!New)continue;
            for(const TCHAR* Key:{TEXT("texture"),TEXT("name"),TEXT("description"),TEXT("sourceDescription"),TEXT("sourceIcon"),TEXT("sourceGlowColor"),TEXT("nameTemplate"),TEXT("sourceCatalogDescription")})
                Require(!Value->AsObject()->HasField(Key),"Static new Store art/localization/provenance leaked into recurring host JSON");
        }
        ++PrivacyChecks;
    };
    const double Start=Number(Snapshot(*Simulation,Player),TEXT("now"));FString OwnerBaseline;
    for(int32 Sample=0;Sample<=30;++Sample)
    {
        if(Sample>0){FDateTime::OfflineUnixTimestamp()=static_cast<int64>(Start+Sample*2.);Simulation->Tick(Start+Sample*2.,2.f);}
        if(Sample>=1&&Sample<=8)Buy(Player,Sample-1);
        if(Sample==9)Buy(Rival,6);
        const FString Raw=Simulation->Snapshot(Player,FString());const FObject Current=Parse(Raw);CheckStatic(Current);
        const FObject Visit=Parse(Simulation->Snapshot(Rival,Player)),PublicYard=Child(Visit,TEXT("yard"));
        Require(!PublicYard->HasField(TEXT("shop"))&&!PublicYard->HasField(TEXT("shiny")),"Other player received owner's Store wallet or private timers");
        for(const TCHAR* Key:{TEXT("shiny"),TEXT("storePurchases"),TEXT("products"),TEXT("combatBoosts"),TEXT("tools"),TEXT("protection")})Require(!Child(PublicYard,TEXT("economy"))->HasField(Key),"Public terrain economy contains private Store data");
        Require(Number(Child(Child(Parse(Simulation->Snapshot(Player,Rival)),TEXT("yard")),TEXT("workers")),TEXT("toolsExpiresAt"))==0.,"Scouting incorrectly used visiting player's Sharper Tools timer");
        ++PrivacyChecks;Record(Out,"store_eight_products_and_protection_60s",Sample,Raw,OwnerBaseline);
        if(Sample==16)
        {
            const FObject Checkpoint=Simulation->Serialize();auto Reload=std::make_unique<FBYMSimulation>();
            if(!Reload->Initialize(Checkpoint,Error))throw std::runtime_error(std::string("Store transport owner reload: ")+*Error);
            Reload->Tick(Start+Sample*2.,0.f);Simulation=std::move(Reload);++Reloads;
            for(int32 I=0;I<8;++I)Require(Number(Product(Snapshot(*Simulation,Player),Codes[I]),TEXT("expiresAt"))==Expiries[I],"Host save/reload changed a paid product expiry");
        }
    }
    // Advance the actual server clock to twenty seconds before the purchased
    // MOD deadline. No duration is shortened or expiry rewritten in this case.
    double Clock=Expiries[3]-20.;FDateTime::OfflineUnixTimestamp()=static_cast<int64>(Clock);Simulation->Tick(Clock,0.f);
    const double Shield=Number(Child(Snapshot(*Simulation,Player),TEXT("home")),TEXT("shieldUntil"));
    Require(Shield>Clock,"Stacked protection did not survive the original duration advance");
    const FObject Invade=MakeShared<FJsonObject>();Invade->SetStringField(TEXT("target"),Rival);Invade->SetNumberField(TEXT("acceptedShieldUntil"),Shield);
    Require(Accepted(Simulation->Execute(Player,TEXT("invade"),Write(Invade))),"Boosted transport invasion could not start");
    Require(Accepted(Simulation->Execute(Player,TEXT("deploy"),TEXT("{\"type\":\"C10\",\"count\":1,\"x\":124,\"y\":23}"))),"Boosted transport army could not deploy");
    Require(Number(Child(Snapshot(*Simulation,Player),TEXT("home")),TEXT("shieldUntil"))==0.,"First accepted hostile action did not end paid protection");
    for(int32 I=0;I<3;++I)Require(Number(Product(Snapshot(*Simulation,Player),Codes[I]),TEXT("expiresAt"))==0.,"Protection product remained active after attacking");
    auto Battle=[&](FBYMSimulation& S){return Child(Snapshot(S,Player),TEXT("battle"));};
    auto Health=[&](const FObject& B){double Result=0;for(const auto& Value:Array(B,TEXT("troops")))Result+=Number(Value->AsObject(),TEXT("hp"));return Result;};
    auto BuildingHealth=[&](FBYMSimulation& S){const FObject Current=Snapshot(S,Player);double Result=0;for(const auto& V:Array(Child(Current,TEXT("yard")),TEXT("buildings")))Result+=Number(V->AsObject(),TEXT("hp"));return Result;};
    auto Position=[&](const FObject& B){Require(Array(B,TEXT("troops")).Num()==1,"Boosted fixture lost its live deployed troop");const FObject T=Array(B,TEXT("troops"))[0]->AsObject();return FVector2D(Number(T,TEXT("x")),Number(T,TEXT("y")));};
    const FObject BattleSave=Simulation->Serialize();const double InitialHealth=Health(Battle(*Simulation)),InitialBuildings=BuildingHealth(*Simulation);const FVector2D Origin=Position(Battle(*Simulation));
    auto Without=[&](int32 Index)
    {
        const FObject Copy=Parse(Write(BattleSave));const FObject Timed=Child(Child(Child(SavedYard(Copy,Player),TEXT("economy")),TEXT("storePurchases")),TEXT("timedBoosts"));
        FArray Values=Array(Timed,TEXT("expires"));Require(Values.Num()==8,"Control fixture missing persisted eight-product extension");Values[Index]=MakeShared<FJsonValueNumber>(0.);Timed->SetArrayField(TEXT("expires"),Values);
        auto Result=std::make_unique<FBYMSimulation>();if(!Result->Initialize(Copy,Error))throw std::runtime_error(std::string("Store combat paired control: ")+*Error);
        Result->Tick(Clock,0.f);return Result;
    };
    auto NoSpeed=Without(5),NoArmor=Without(4),NoDamage=Without(3);
    // Restart the boosted baseline through the same save reader as each
    // independent control, aligning transient scheduler/path-cache phase.
    auto PairedBaseline=std::make_unique<FBYMSimulation>();
    if(!PairedBaseline->Initialize(BattleSave,Error))throw std::runtime_error(std::string("Store paired baseline reload: ")+*Error);
    PairedBaseline->Tick(Clock,0.f);Require(Health(Battle(*PairedBaseline))==InitialHealth,"Paired baseline reload changed troop health");
    Simulation=std::move(PairedBaseline);++Reloads;
    FString BattleBaseline,ControlBaseline;bool SawArmor=false,SawDamage=false,SawExpiry=false;double SpeedRatio=0.,ArmorRatio=0.,DamageRatio=0.;
    const double BattleStart=Clock;int32 MaximumEvents=0;
    for(int32 Sample=0;Sample<=300;++Sample)
    {
        if(Sample>0)
        {
            if(Sample==1)
            {
                // A ground deployment starts at quarter-cell coordinates.
                // Measure before the first half-cell waypoint: Euclidean net
                // displacement after turning a corner is not traveled distance.
                Clock=BattleStart+.1;FDateTime::OfflineUnixTimestamp()=static_cast<int64>(Clock);
                Simulation->Tick(Clock,.1f);NoSpeed->Tick(Clock,.1f);NoArmor->Tick(Clock,.1f);NoDamage->Tick(Clock,.1f);
                const double BoostDistance=(Position(Battle(*Simulation))-Origin).Size(),PlainDistance=(Position(Battle(*NoSpeed))-Origin).Size();
                Require(PlainDistance>0,"Movement paired control did not move");SpeedRatio=BoostDistance/PlainDistance;
                Require(FMath::Abs(SpeedRatio-1.5)<.02,"Actual first straight movement step differs from source x1.5 paired control");
            }
            Clock=BattleStart+Sample*.2;FDateTime::OfflineUnixTimestamp()=static_cast<int64>(Clock);const float Delta=Sample==1?.1f:.2f;Simulation->Tick(Clock,Delta);
            if(!SawArmor)NoArmor->Tick(Clock,Delta);if(!SawDamage)NoDamage->Tick(Clock,Delta);
        }
        const FString Raw=Simulation->Snapshot(Player,FString());const FObject Current=Parse(Raw),CurrentBattle=Child(Current,TEXT("battle"));
        Require(CurrentBattle.IsValid(),"Boosted transport fixture ended before the sixty-second measurement");CheckStatic(Current);
        Require(Number(CurrentBattle,TEXT("attackerStoreCombatMask"))==(Clock<Expiries[3]?7:6),"Public combat mask does not follow exact purchased MOD expiry");
        Require(Number(CurrentBattle,TEXT("defenderStoreCombatMask"))==0&&Bool(CurrentBattle,TEXT("defenderTowerBoost")),"Battle applied the attacker's boosts to the defender");
        for(const TCHAR* Key:{TEXT("MODExpiresAt"),TEXT("MDODExpiresAt"),TEXT("MSODExpiresAt"),TEXT("TODExpiresAt"),TEXT("storeDamageUntil"),TEXT("storeArmorUntil"),TEXT("storeSpeedUntil")})
        {
            Require(!CurrentBattle->HasField(Key),"Private boost deadline entered public battle state");
            for(const auto& V:Array(CurrentBattle,TEXT("troops")))Require(!V->AsObject()->HasField(Key),"Private per-troop boost timers entered recurring payload");
        }
        ++PrivacyChecks;MaximumEvents=FMath::Max(MaximumEvents,Array(CurrentBattle,TEXT("events")).Num());Require(MaximumEvents<=128,"Boosted battle exceeded existing event-tail bound");
        if(!SawArmor&&InitialHealth-Health(CurrentBattle)>0)
        {
            const double PlainDamage=InitialHealth-Health(Battle(*NoArmor));Require(PlainDamage>0,"Armor paired control received no authoritative damage");ArmorRatio=(InitialHealth-Health(CurrentBattle))/PlainDamage;
            Require(FMath::Abs(ArmorRatio-.7)<.02,"Actual Beast Mode reduction differs from source x0.7 paired control");SawArmor=true;
        }
        if(!SawDamage&&InitialBuildings-BuildingHealth(*Simulation)>0)
        {
            const double PlainDamage=InitialBuildings-BuildingHealth(*NoDamage);Require(PlainDamage>0,"Damage paired control inflicted no authoritative damage");DamageRatio=(InitialBuildings-BuildingHealth(*Simulation))/PlainDamage;
            Require(FMath::Abs(DamageRatio-1.25)<.02,"Actual Monster Dust damage differs from source x1.25 paired control");SawDamage=true;
        }
        if(Clock>=Expiries[3])SawExpiry=true;
        Record(Out,"store_boosted_invasion_and_live_expiry_60s_at_5hz",Sample,Raw,BattleBaseline);
        // Same real snapshots, removing only the new Store view fields. This
        // measures incremental encoded metadata, not a different battle.
        const FObject Control=Parse(Raw);
        for(const TCHAR* YardKey:{TEXT("home"),TEXT("yard")})
        {
            const FObject Y=Child(Control,YardKey);if(!Y)continue;Y->RemoveField(TEXT("storeCombatMask"));Y->RemoveField(TEXT("storeTowerBoost"));
            if(const FObject Workers=Child(Y,TEXT("workers")))Workers->RemoveField(TEXT("toolsExpiresAt"));
            if(const FObject S=Child(Y,TEXT("shop")))
            {
                S->RemoveField(TEXT("combatBoosts"));S->RemoveField(TEXT("tools"));S->RemoveField(TEXT("protection"));FArray Kept;
                for(const auto& V:Array(S,TEXT("products"))){bool New=false;for(const TCHAR* Code:Codes)New=New||String(V->AsObject(),TEXT("code"))==Code;if(!New)Kept.Add(V);}S->SetArrayField(TEXT("products"),Kept);
            }
        }
        const FObject CB=Child(Control,TEXT("battle"));for(const TCHAR* Key:{TEXT("attackerStoreCombatMask"),TEXT("defenderStoreCombatMask"),TEXT("defenderTowerBoost"),TEXT("shieldConsentUntil")})CB->RemoveField(Key);
        Record(Out,"store_same_battle_without_boost_metadata_60s_at_5hz",Sample,Write(Control),ControlBaseline);
        if(Sample==50)
        {
            const FObject Save=Simulation->Serialize();auto Reload=std::make_unique<FBYMSimulation>();
            if(!Reload->Initialize(Save,Error))throw std::runtime_error(std::string("Store boosted midbattle reload: ")+*Error);
            Reload->Tick(Clock,0.f);Require(Health(Battle(*Reload))==Health(CurrentBattle),"Boosted reload changed actual troop health");
            Require(Number(Battle(*Reload),TEXT("attackerStoreCombatMask"))==7,"Boosted reload lost active owner modifiers");Simulation=std::move(Reload);++Reloads;
        }
    }
    Require(SawArmor&&SawDamage&&SawExpiry,"Actual boosted battle did not exercise damage, armor and live expiry");
    const double HealthLost=InitialHealth-Health(Battle(*Simulation));Require(HealthLost>0,"Boosted battle did not inflict actual host damage");
    Require(Accepted(Simulation->Execute(Player,TEXT("retreat"),TEXT("{}"))),"Boosted transport retreat failed");
    FDateTime::OfflineUnixTimestamp()=static_cast<int64>(Expiries[6]+1.);Simulation->Tick(Expiries[6]+1.,0.f);
    for(int32 I=3;I<=6;++I){Require(!Bool(Product(Snapshot(*Simulation,Player),Codes[I]),TEXT("active")),"Expired combat purchase remained active");++ExpiryChecks;}
    Require(Bool(Product(Snapshot(*Simulation,Player),TEXT("BST")),TEXT("active")),"Day-long combat expiry incorrectly removed seven-day worker tools");
    FDateTime::OfflineUnixTimestamp()=static_cast<int64>(Expiries[7]+1.);Simulation->Tick(Expiries[7]+1.,0.f);Require(!Bool(Product(Snapshot(*Simulation,Player),TEXT("BST")),TEXT("active")),"Expired worker tools remained active");++ExpiryChecks;
    std::cout<<"STORE_WARFARE_NETWORK_SCENARIO 31 301 "<<Purchases<<' '<<DuplicateRejections<<' '<<PrivacyChecks<<' '<<Reloads<<' '<<ExpiryChecks<<' '<<SpeedRatio<<' '<<ArmorRatio<<' '<<DamageRatio<<' '<<HealthLost<<' '<<MaximumEvents<<std::endl;
}
