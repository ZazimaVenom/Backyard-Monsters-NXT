// Real host research, original prerequisite claims, weapon gifts, deployment,
// replay rejection and save/reload, measured through the production codec.
// Setup seeds completed source buildings and earned currency, not quest state.
void ScenarioChaosMissions(std::ofstream& Out)
{
    namespace Fixture=BYMChaosTests;
    Fixture::FSettingsGuard SettingsGuard;FAutomationTestBase FixtureTest;
    const FObject Save=Fixture::Fixture(FixtureTest);Require(Save.IsValid(),"Chaos mission network fixture missing");
    auto Simulation=std::make_unique<FBYMSimulation>();
    Require(Fixture::Load(FixtureTest,*Simulation,Save),"Chaos mission network fixture failed strict host reload");
    auto Mission=[&](const FString& Id)->FObject
    {const FObject OwnerMissions=Child(Fixture::Home(*Simulation),TEXT("missions"));for(const auto& V:Array(OwnerMissions,TEXT("entries")))if(String(V->AsObject(),TEXT("id"))==Id)return V->AsObject();return nullptr;};
    auto Request=[&](const FString& Id,bool Partial=false)
    {const FObject Q=Mission(Id),P=MakeShared<FJsonObject>();Require(Q.IsValid(),"Actual source quest is absent from private snapshot");P->SetStringField(TEXT("id"),Id);P->SetStringField(TEXT("yard"),Fixture::Owner);P->SetStringField(TEXT("token"),String(Q,TEXT("token")));P->SetBoolField(TEXT("acceptPartial"),Partial);return P;};
    for(const TCHAR* Id:{TEXT("C13"),TEXT("C14"),TEXT("C16")})
        Require(Fixture::Do(*Simulation,TEXT("missionClaim"),Request(Id,true)),"Actual Town Hall prerequisite claim failed");
    int32 Research=0,Claims=0,FullBlocks=0,Replays=0,Reloads=0,ReloadReplays=0,Launches=0,PrivacyChecks=0,Frames=0,Duplicates=0;
    for(const TCHAR* Type:{TEXT("decoy"),TEXT("vacuum")})
    {Require(Fixture::Do(*Simulation,TEXT("chaosResearchInstant"),Fixture::StartRequest(*Simulation,Type)),"Actual paid Chaos research failed");++Research;}
    const double Start=Number(Fixture::Snapshot(*Simulation),TEXT("now"));
    FString Baseline,ControlBaseline,FirstClaim,SecondClaim,StockIdentity;
    auto Stock=[&](){return Child(Fixture::ChaosView(*Simulation),TEXT("stock"));};
    auto SavedState=[&](const TCHAR* Id){return Number(Child(Child(Fixture::SavedYard(Simulation->Serialize()),TEXT("missions")),TEXT("states")),Id);};
    auto Award=[&](const TCHAR* Id,const TCHAR* Type,FString& Replay)
    {
        const FObject Q=Mission(Id);Require(Q&&Fixture::Flag(Q,TEXT("canClaim"))&&Number(Q,TEXT("xp"))==0&&Number(Q,TEXT("nominalWeapons"))==1,"Source free weapon quote is wrong");
        const FObject Before=Simulation->Serialize();const double XP=Number(Fixture::SavedYard(Before),TEXT("earnedExperience"));
        const double Shiny=Number(Fixture::ChaosView(*Simulation),TEXT("shiny"));const double Revision=Number(Fixture::ChaosView(*Simulation),TEXT("revision"));
        Replay=Write(Request(Id));Require(Accepted(Simulation->Execute(Fixture::Owner,TEXT("missionClaim"),Replay)),"Actual Chaos gift claim failed");++Claims;
        Require(String(Stock(),TEXT("type"))==Type&&Number(Stock(),TEXT("level"))==1&&!String(Stock(),TEXT("id")).IsEmpty(),"Claim did not create the researched deployable weapon");
        StockIdentity=String(Stock(),TEXT("id"));Require(Number(Fixture::ChaosView(*Simulation),TEXT("revision"))==Revision+1,"Gift revision changed more than once");
        const FObject After=Simulation->Serialize();
        Require(Write(Child(Fixture::SavedYard(Before),TEXT("resources")))==Write(Child(Fixture::SavedYard(After),TEXT("resources")))
            &&Write(Child(Fixture::SavedInferno(Before),TEXT("resources")))==Write(Child(Fixture::SavedInferno(After),TEXT("resources")))
            &&Number(Fixture::SavedYard(After),TEXT("earnedExperience"))==XP&&Number(Fixture::ChaosView(*Simulation),TEXT("shiny"))==Shiny,"Zero-cost weapon gift changed currency or XP");
        Require(!Accepted(Simulation->Execute(Fixture::Owner,TEXT("missionClaim"),Replay)),"Immediate gift replay succeeded");++Replays;
    };
    for(int32 Sample=0;Sample<=30;++Sample)
    {
        if(Sample>0)Simulation->Tick(Start+Sample*2.,2.f);
        if(Sample==1)Award(TEXT("SW4"),TEXT("decoy"),FirstClaim);
        if(Sample==2)
        {
            const FObject Q=Mission(TEXT("SW5"));Require(Q&&!Fixture::Flag(Q,TEXT("canClaim"))&&Number(Q,TEXT("acceptedWeapons"))==0,"Occupied Factory still offers another weapon gift");
            const FObject Before=Simulation->Serialize();const FString BeforeChaos=Write(Child(Fixture::SavedYard(Before),TEXT("chaos")));
            Require(!Fixture::Do(*Simulation,TEXT("missionClaim"),Request(TEXT("SW5"),true)),"Partial flag overwrote full Factory");++FullBlocks;
            Require(BeforeChaos==Write(Child(Fixture::SavedYard(Simulation->Serialize()),TEXT("chaos")))&&SavedState(TEXT("SW5"))==1,"Blocked gift mutated stock or consumed another quest");
        }
        if(Sample==4||Sample==12)
        {
            const FObject Before=Simulation->Serialize();auto Reload=std::make_unique<FBYMSimulation>();
            Require(Fixture::Load(FixtureTest,*Reload,Before),"Gift save reload failed");Simulation=std::move(Reload);++Reloads;
            Require(String(Stock(),TEXT("id"))==StockIdentity,"Gift identity changed on reload");
            const FString Replay=Sample==4?FirstClaim:SecondClaim;
            Require(!Accepted(Simulation->Execute(Fixture::Owner,TEXT("missionClaim"),Replay)),"Saved gift replay succeeded");++ReloadReplays;
        }
        if(Sample==5)
        {
            const FObject Invade=MakeShared<FJsonObject>();Invade->SetStringField(TEXT("target"),Fixture::Other);
            Require(Fixture::Do(*Simulation,TEXT("invade"),Invade),"Actual gifted-weapon invasion failed");
            const FObject Q=Child(Child(Fixture::Snapshot(*Simulation),TEXT("battle")),TEXT("chaosLaunch")),P=MakeShared<FJsonObject>();
            Require(String(Q,TEXT("stockId"))==StockIdentity,"Normal combat quote lost gift identity");
            for(const TCHAR* Field:{TEXT("battle"),TEXT("type"),TEXT("stockId")})P->SetStringField(Field,String(Q,Field));
            for(const TCHAR* Field:{TEXT("level"),TEXT("revision")})P->SetNumberField(Field,Number(Q,Field));
            P->SetNumberField(TEXT("x"),1);P->SetNumberField(TEXT("y"),1);
            Require(Fixture::Do(*Simulation,TEXT("chaosDeploy"),P),"Actual gifted weapon did not deploy");++Launches;
            Require(!Fixture::Do(*Simulation,TEXT("chaosDeploy"),P),"Gift deployment replay succeeded");
        }
        if(Sample==6)Require(Accepted(Simulation->Execute(Fixture::Owner,TEXT("retreat"),TEXT("{}"))),"Gift combat retreat failed");
        if(Sample==7)Award(TEXT("SW5"),TEXT("vacuum"),SecondClaim);
        const FString Raw=Simulation->Snapshot(Fixture::Owner,FString());const FObject Current=Parse(Raw),Missions=Child(Child(Current,TEXT("home")),TEXT("missions"));
        Require(!Child(Child(Current,TEXT("yard")),TEXT("missions")),"Private weapon quest duplicated in public yard");++PrivacyChecks;
        for(const auto& V:Array(Missions,TEXT("entries")))
        {
            const FObject E=V->AsObject();if(!String(E,TEXT("id")).StartsWith(TEXT("SW")))continue;
            for(const TCHAR* Field:{TEXT("name"),TEXT("description"),TEXT("iconTexture"),TEXT("imageTexture"),TEXT("questimage"),TEXT("questicon"),TEXT("rules")})
                Require(!E->HasField(Field),"Static Chaos quest art/rules/text entered recurring network snapshot");++PrivacyChecks;
        }
        const FObject Visitor=Parse(Simulation->Snapshot(Fixture::Other,Fixture::Owner));
        Require(!Child(Child(Visitor,TEXT("yard")),TEXT("missions"))&&!Child(Child(Visitor,TEXT("yard")),TEXT("chaos")),"Visitor received owner weapon reward state");++PrivacyChecks;
        Record(Out,"chaos_quest_actual_research_gifts_deploy_60s",Sample,Raw,Baseline);++Frames;
        BYMNetworkSnapshot::FEncoded Duplicate;FString Error;
        Require(BYMNetworkSnapshot::Encode(Raw,Raw,true,true,Duplicate,Error)&&!Duplicate.bHasUpdate&&Duplicate.Bytes.IsEmpty(),"Unchanged Chaos mission snapshot was retransmitted");++Duplicates;
        const FObject Control=Parse(Raw),ControlMissions=Child(Child(Control,TEXT("home")),TEXT("missions"));FArray Entries;
        for(const auto& V:Array(ControlMissions,TEXT("entries")))if(!String(V->AsObject(),TEXT("id")).StartsWith(TEXT("SW")))Entries.Add(V);
        ControlMissions->SetArrayField(TEXT("entries"),Entries);
        Record(Out,"chaos_same_snapshots_without_nine_quest_entries_60s",Sample,Write(Control),ControlBaseline);
    }
    Require(SavedState(TEXT("SW4"))==2&&SavedState(TEXT("SW5"))==2,"Real weapon gifts did not remain collected");
    std::cout<<"CHAOS_MISSION_NETWORK_SCENARIO "<<Frames<<' '<<Research<<' '<<Claims<<' '<<FullBlocks<<' '<<Replays<<' '<<Reloads<<' '<<ReloadReplays<<' '<<Launches<<' '<<PrivacyChecks<<' '<<Duplicates<<std::endl;
}
