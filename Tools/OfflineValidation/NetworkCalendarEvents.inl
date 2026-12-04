// Actual private event info/scout/invasion/deployment and host-clock expiry.
// The completed Town Hall/Map Room and twenty Pokeys are fixture setup only.
// Event objectives/rewards, calendar times and battle snapshots are production.
void ScenarioCalendarEvents(std::ofstream& Out)
{
    struct FEventNetworkGuard
    {
        UBYMSettings* S=GetMutableDefault<UBYMSettings>();
        const bool Enabled=S->bCreatureCarnageEnabled;
        const int32 Day=S->CreatureCarnageStartWeekday,Hour=S->CreatureCarnageStartHour,Days=S->CreatureCarnageDurationDays,Cells=S->YardCells;
        const float Production=S->ResourceProductionMultiplier;
        const int64 Clock=FDateTime::OfflineUnixTimestamp();
        FEventNetworkGuard(){S->bCreatureCarnageEnabled=true;S->CreatureCarnageStartWeekday=0;S->CreatureCarnageStartHour=0;S->CreatureCarnageDurationDays=6;S->YardCells=100;S->ResourceProductionMultiplier=0;}
        ~FEventNetworkGuard(){S->bCreatureCarnageEnabled=Enabled;S->CreatureCarnageStartWeekday=Day;S->CreatureCarnageStartHour=Hour;S->CreatureCarnageDurationDays=Days;S->YardCells=Cells;S->ResourceProductionMultiplier=Production;FDateTime::OfflineUnixTimestamp()=Clock;}
    } Guard;
    const auto Window=BYMEventCalendar::Resolve(static_cast<double>(Guard.Clock),true,0,0,6);
    Require(Window.Valid,"Host-local event test calendar failed");
    const double Start=Window.End-160.;FDateTime::OfflineUnixTimestamp()=static_cast<int64>(Start);
    FBYMSimulation Seed;Initialize(Seed);const FObject Saved=Seed.Serialize();
    const FString Owner(TEXT("benchmark-player")),Rival(TEXT("benchmark-rival"));
    for(const FString& Id:{Owner,Rival})
    {
        const FObject Yard=SavedYard(Saved,Id);FArray Buildings=Array(Yard,TEXT("buildings"));FObject Template;
        Child(Yard,TEXT("economy"))->SetArrayField(TEXT("mushrooms"),FArray());
        for(const auto& V:Buildings)
        {
            const FObject B=V->AsObject();
            if(Number(B,TEXT("type"))==14){B->SetNumberField(TEXT("level"),2);B->SetNumberField(TEXT("targetLevel"),2);B->SetNumberField(TEXT("hp"),8800);}
            if(Number(B,TEXT("type"))==13)Template=B;
        }
        Require(Template.IsValid(),"Carnage setup lacks source building template");
        Buildings.Add(MakeShared<FJsonValueObject>(BYMChaosTests::MakeBuilding(Template,Id+TEXT("-event-maproom"),11,1,5000,1,60)));
        Yard->SetArrayField(TEXT("buildings"),Buildings);Child(Yard,TEXT("army"))->SetNumberField(TEXT("C1"),20);
    }
    auto Simulation=std::make_unique<FBYMSimulation>();FString Error;
    Require(Simulation->Initialize(Saved,Error),"Carnage fixture failed host load");Simulation->Tick(Start,0.f);
    auto Events=[&](const FString& Who)->FObject{return Child(Parse(Simulation->Snapshot(Who,FString())),TEXT("events"));};
    auto Entry=[&](const FString& Who)->FObject
    {const FObject OwnerEvents=Events(Who);for(const auto& V:Array(OwnerEvents,TEXT("entries")))if(Number(V->AsObject(),TEXT("stage"))==1)return V->AsObject();return nullptr;};
    auto Request=[&](const FString& Who)
    {
        const FObject E=Entry(Who),P=MakeShared<FJsonObject>();Require(E.IsValid(),"Actual event entry missing");
        P->SetStringField(TEXT("event"),TEXT("creatureCarnage"));P->SetStringField(TEXT("target"),String(E,TEXT("target")));
        for(const TCHAR* Field:{TEXT("stage"),TEXT("runStart"),TEXT("generation")})P->SetNumberField(Field,Number(E,Field));
        P->SetNumberField(TEXT("acceptedShieldUntil"),Number(E,TEXT("attackerShieldUntil")));return P;
    };
    const FString OwnerTarget=String(Entry(Owner),TEXT("target")),RivalTarget=String(Entry(Rival),TEXT("target"));
    Require(!OwnerTarget.IsEmpty()&&OwnerTarget!=RivalTarget&&BYMChaosTests::Flag(Events(Owner),TEXT("active")),"Event fixtures are not separate active personal runs");
    int32 IdleFrames=0,BattleFrames=0,Scouts=0,Invades=0,Deployments=0,Reloads=0,Privacy=0,Rejections=0,Duplicates=0,ExpiryChecks=0;
    const FString OwnerRequest=Write(Request(Owner));
    const FString Info=Simulation->Execute(Owner,TEXT("eventInfo"),TEXT("{}"));
    Require(Accepted(Info)&&Array(Child(Parse(Info),TEXT("events")),TEXT("entries")).Num()==10,"Actual event-info response did not include ten objectives");
    Require(Accepted(Simulation->Execute(Rival,TEXT("eventScout"),Write(Request(Rival)))),"Actual other-owner event scout failed");++Scouts;
    Require(!Accepted(Simulation->Execute(Rival,TEXT("eventScout"),OwnerRequest)),"Other account scouted owner's private event");++Rejections;
    Require(!Accepted(Simulation->Execute(Rival,TEXT("eventInvade"),OwnerRequest)),"Other account invaded owner's private event");++Rejections;
    auto CheckPrivate=[&](const FString& Raw)
    {
        const FObject Current=Parse(Raw),Event=Child(Current,TEXT("events"));Require(Event.IsValid(),"Owner event summary missing");
        Require(Array(Event,TEXT("entries")).Num()==10,"Recurring event objective summary is unbounded or incomplete");
        for(const TCHAR* Field:{TEXT("templates"),TEXT("camps"),TEXT("rules"),TEXT("buildings"),TEXT("army"),TEXT("resources"),TEXT("image"),TEXT("logo"),TEXT("frames"),TEXT("art")})
            Require(!Event->HasField(Field),"Static event art/layout or full private yard state entered recurring summary");
        for(const auto& V:Array(Event,TEXT("entries")))
            for(const TCHAR* Field:{TEXT("buildings"),TEXT("resources"),TEXT("army"),TEXT("image"),TEXT("frames"),TEXT("sourceX"),TEXT("sourceY"),TEXT("state")})
                Require(!V->AsObject()->HasField(Field),"Event summary includes materialized camp/layout data");
        Require(!Raw.Contains(RivalTarget),"Owner received other player's personal event identity");++Privacy;
        const FString VisitorRaw=Simulation->Snapshot(Rival,OwnerTarget);
        Require(!VisitorRaw.Contains(OwnerTarget)&&String(Child(Parse(VisitorRaw),TEXT("yard")),TEXT("id"))!=OwnerTarget,"Visitor received another account's private event snapshot");++Privacy;
        Require(!Child(Child(Current,TEXT("yard")),TEXT("events"))&&!Child(Child(Current,TEXT("home")),TEXT("events")),"Private event list duplicated in yard payload");++Privacy;
    };
    auto RecordPair=[&](const char* Case,const char* ControlCase,int32 Sample,const FString& Raw,FString& Baseline,FString& ControlBaseline)
    {
        CheckPrivate(Raw);Record(Out,Case,Sample,Raw,Baseline);
        BYMNetworkSnapshot::FEncoded Duplicate;FString CodecError;
        Require(BYMNetworkSnapshot::Encode(Raw,Raw,true,true,Duplicate,CodecError)&&!Duplicate.bHasUpdate&&Duplicate.Bytes.IsEmpty(),"Unchanged event snapshot bypassed duplicate suppression");++Duplicates;
        const FObject Control=Parse(Raw);Control->RemoveField(TEXT("events"));Record(Out,ControlCase,Sample,Write(Control),ControlBaseline);
    };
    FString IdleBaseline,IdleControl,BattleBaseline,BattleControl;
    for(int32 Sample=0;Sample<=30;++Sample)
    {
        const double At=Start+Sample*2.;FDateTime::OfflineUnixTimestamp()=static_cast<int64>(At);if(Sample)Simulation->Tick(At,2.f);
        if(Sample==1){Require(Accepted(Simulation->Execute(Owner,TEXT("eventScout"),OwnerRequest)),"Actual owner event scout failed");++Scouts;}
        const FString Raw=Simulation->Snapshot(Owner,Owner);RecordPair("calendar_event_private_summary_idle_60s","calendar_same_idle_snapshots_without_event_summary_60s",Sample,Raw,IdleBaseline,IdleControl);++IdleFrames;
    }
    const double BattleStart=Window.End-40.;FDateTime::OfflineUnixTimestamp()=static_cast<int64>(BattleStart);Simulation->Tick(BattleStart,0.f);
    Require(Accepted(Simulation->Execute(Owner,TEXT("eventInvade"),Write(Request(Owner)))),"Actual personal event invasion failed");++Invades;
    const FString BattleId=String(Child(Parse(Simulation->Snapshot(Owner,OwnerTarget)),TEXT("battle")),TEXT("id"));Require(!BattleId.IsEmpty(),"Event host command did not create real battle");
    for(int32 Sample=0;Sample<=300;++Sample)
    {
        const double At=BattleStart+Sample*.2;FDateTime::OfflineUnixTimestamp()=static_cast<int64>(At);if(Sample)Simulation->Tick(At,.2f);
        if(Sample==40)
        {
            const FObject Before=Simulation->Serialize();auto Reload=std::make_unique<FBYMSimulation>();FString ReloadError;
            Require(Reload->Initialize(Before,ReloadError),"Active event battle failed host reconnect/reload");Simulation=std::move(Reload);++Reloads;
            Require(String(Child(Parse(Simulation->Snapshot(Owner,OwnerTarget)),TEXT("battle")),TEXT("id"))==BattleId,"Event battle identity lost on reconnect");
            Require(!Accepted(Simulation->Execute(Owner,TEXT("eventInvade"),OwnerRequest)),"Reconnect duplicate invasion opened second personal battle");++Rejections;
        }
        if(Sample==175)
        {
            const FObject Yard=Child(Parse(Simulation->Snapshot(Owner,OwnerTarget)),TEXT("yard")),P=MakeShared<FJsonObject>();
            P->SetStringField(TEXT("type"),TEXT("C1"));P->SetNumberField(TEXT("count"),10);
            P->SetNumberField(TEXT("x"),Number(Yard,TEXT("minX"))+1);P->SetNumberField(TEXT("y"),Number(Yard,TEXT("minY"))+1);
            Require(Accepted(Simulation->Execute(Owner,TEXT("deploy"),Write(P))),"Actual event monster deployment failed");++Deployments;
        }
        if(Sample==201)
        {
            const FObject Expired=Events(Owner);Require(!BYMChaosTests::Flag(Expired,TEXT("active"))&&Number(Expired,TEXT("completedStages"))==0&&!BYMChaosTests::Flag(Expired,TEXT("vorgUnlocked")),"Expired battle awarded event progress or reward");++ExpiryChecks;
            Require(Array(Simulation->Serialize(),TEXT("battles")).IsEmpty(),"Host wall-clock expiry did not close active event battle");++ExpiryChecks;
            Require(!Accepted(Simulation->Execute(Owner,TEXT("eventScout"),OwnerRequest))&&!Accepted(Simulation->Execute(Owner,TEXT("eventInvade"),OwnerRequest)),"Expired selection started a new private event attempt");Rejections+=2;++ExpiryChecks;
        }
        const FString Raw=Simulation->Snapshot(Owner,OwnerTarget);RecordPair("calendar_event_battle_reconnect_and_live_expiry_60s_at_5hz","calendar_same_battle_snapshots_without_event_summary_60s_at_5hz",Sample,Raw,BattleBaseline,BattleControl);++BattleFrames;
    }
    Require(Number(SavedYard(Simulation->Serialize(),Owner),TEXT("rp"))==Number(SavedYard(Saved,Owner),TEXT("rp")),"Event attempt changed PvP RP");
    std::cout<<"CALENDAR_EVENT_NETWORK_SCENARIO "<<IdleFrames<<' '<<BattleFrames<<' '<<Scouts<<' '<<Invades<<' '<<Deployments<<' '<<Reloads<<' '<<Privacy<<' '<<Rejections<<' '<<Duplicates<<' '<<ExpiryChecks<<std::endl;
}
