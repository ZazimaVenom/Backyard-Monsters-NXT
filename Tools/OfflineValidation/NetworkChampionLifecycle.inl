// Included inside BYMNetworkBenchmark. Actual host commands and actual codec;
// engine services are the same explicit offline adapters as the other cases.
void ScenarioChampionLifecycle(std::ofstream& Out)
{
    struct FSettingsRestore
    {
        UBYMSettings* S=GetMutableDefault<UBYMSettings>();
        const int32 Cells=S->YardCells,Floor=S->ResourceStorageFloor,Resources=S->StartingResources;
        const float Production=S->ResourceProductionMultiplier;
        FSettingsRestore(){S->YardCells=100;S->ResourceStorageFloor=20000000;S->StartingResources=20000000;S->ResourceProductionMultiplier=0;}
        ~FSettingsRestore(){S->YardCells=Cells;S->ResourceStorageFloor=Floor;S->StartingResources=Resources;S->ResourceProductionMultiplier=Production;}
    } Guard;
    const FString Player(TEXT("benchmark-player")),Rival(TEXT("benchmark-rival"));
    FBYMSimulation Seed;Initialize(Seed);const FObject Saved=Seed.Serialize();
    FObject Template;
    for(const auto& V:Array(SavedYard(Saved,Player),TEXT("buildings")))if(Number(V->AsObject(),TEXT("type"))==8)Template=V->AsObject();
    Require(Template.IsValid(),"Lifecycle benchmark building template missing");
    for(const FString& Id:{Player,Rival})
    {
        const FObject Yard=SavedYard(Saved,Id);FArray Buildings=Array(Yard,TEXT("buildings"));
        Child(Yard,TEXT("economy"))->SetArrayField(TEXT("mushrooms"),FArray());
        for(const auto& V:Buildings)
        {
            const FObject B=V->AsObject();
            if(Number(B,TEXT("type"))==14){B->SetNumberField(TEXT("level"),4);B->SetNumberField(TEXT("targetLevel"),4);B->SetNumberField(TEXT("hp"),42000);}
        }
        for(int32 Type:{114,119,9})
        {
            FObject B=Parse(Write(Template));B->SetStringField(TEXT("id"),Id+FString::Printf(TEXT("-lifecycle-%d"),Type));
            B->SetNumberField(TEXT("type"),Type);B->SetNumberField(TEXT("level"),1);B->SetNumberField(TEXT("targetLevel"),1);
            B->SetNumberField(TEXT("hp"),Type==114?10000:16000);B->SetNumberField(TEXT("x"),Type==114?2:Type==119?16:30);B->SetNumberField(TEXT("y"),2);
            Buildings.Add(MakeShared<FJsonValueObject>(B));
        }
        Yard->SetArrayField(TEXT("buildings"),Buildings);
        Child(Yard,TEXT("army"))->SetNumberField(TEXT("C2"),20);Child(Yard,TEXT("monsterLevels"))->SetNumberField(TEXT("C2"),1);
        Child(Yard,TEXT("army"))->SetNumberField(TEXT("C1"),20);
    }
    FBYMSimulation Simulation;FString Error;
    if(!Simulation.Initialize(Saved,Error))throw std::runtime_error(std::string("Lifecycle benchmark setup: ")+*Error);
    auto State=[&](const FString& Id){return Child(Parse(Simulation.Snapshot(Id,Id)),TEXT("champions"));};
    auto Invoke=[&](const FString& Id,const FObject& Action)
    {
        Require(Action.IsValid()&&Child(Action,TEXT("payload")).IsValid(),"Lifecycle benchmark missing actual host quote");
        const FString Reply=Simulation.Execute(Id,String(Action,TEXT("operation")),Write(Child(Action,TEXT("payload"))));
        if(!Accepted(Reply))throw std::runtime_error(std::string("Lifecycle benchmark command: ")+*Reply);
    };
    auto Raise=[&](const FString& Id)
    {
        const FObject Current=State(Id);
        for(const auto& V:Array(Current,TEXT("choices")))if(String(V->AsObject(),TEXT("type"))==TEXT("G1"))
        {Invoke(Id,Child(V->AsObject(),TEXT("raise")));return;}
        Require(false,"Lifecycle benchmark Gorgo source choice missing");
    };
    Raise(Player);
    const FString ChampionId=String(Child(State(Player),TEXT("active")),TEXT("id"));
    const double FeedReady=Number(Child(State(Player),TEXT("active")),TEXT("feedReadyAt"));
    Simulation.Tick(FeedReady+1.,0.f);Raise(Rival);
    Invoke(Rival,Child(Child(Child(State(Rival),TEXT("active")),TEXT("actions")),TEXT("freeze")));
    const FArray RivalEvents=Array(State(Rival),TEXT("presentationEvents"));
    Require(RivalEvents.Num()==1,"Actual rival freeze did not emit one private notification");
    const FString RivalEventId=String(RivalEvents[0]->AsObject(),TEXT("id"));
    const double Start=Number(Parse(Simulation.Snapshot(Player,Player)),TEXT("now"));
    FString Baseline,ControlBaseline;std::map<std::string,std::string> ImmutableEvents;
    int32 DuplicateSuppressions=0,PrivacyChecks=0,StableChecks=0,MaxEvents=0;std::set<std::string> Kinds;
    auto EmptyEvents=[&](const FString& Raw,const char* Message)
    {Require(Array(Child(Parse(Raw),TEXT("champions")),TEXT("presentationEvents")).IsEmpty(),Message);++PrivacyChecks;};
    for(int32 Sample=0;Sample<=30;++Sample)
    {
        if(Sample>0)Simulation.Tick(Start+Sample*2.,2.f);
        if(Sample>=1&&Sample<=4)
        {
            const FObject Current=State(Player);FObject Individual=Child(Current,TEXT("active"));
            if(Sample==3){Require(Array(Current,TEXT("frozen")).Num()==1,"Thaw benchmark must select its actual frozen individual");Individual=Array(Current,TEXT("frozen"))[0]->AsObject();}
            const TCHAR* Action=Sample==1?TEXT("feed"):Sample==2?TEXT("freeze"):Sample==3?TEXT("thaw"):TEXT("release");
            Invoke(Player,Child(Child(Individual,TEXT("actions")),Action));
        }
        const FString Raw=Simulation.Snapshot(Player,Player);const FObject Current=Parse(Raw),Champions=Child(Current,TEXT("champions"));
        const FArray& Events=Array(Champions,TEXT("presentationEvents"));MaxEvents=FMath::Max(MaxEvents,Events.Num());
        Require(Events.Num()==FMath::Min(Sample,4),"Lifecycle notification count does not match successful commands");
        for(const auto& V:Events)
        {
            const FObject E=V->AsObject();const FString Id=String(E,TEXT("id")),Kind=String(E,TEXT("kind"));
            Require(!Id.IsEmpty()&&String(E,TEXT("champion"))==ChampionId,"Notification lost its unique host champion identity");
            Kinds.insert(std::string(*Kind));const std::string Key(*Id),Bytes(*Write(E));
            const auto Existing=ImmutableEvents.find(Key);
            if(Existing==ImmutableEvents.end())ImmutableEvents.emplace(Key,Bytes);
            else{Require(Existing->second==Bytes,"Cosmetic notification mutated with per-frame movement/animation");++StableChecks;}
            for(const TCHAR* KeyName:{TEXT("route"),TEXT("path"),TEXT("particles"),TEXT("frame"),TEXT("age"),TEXT("texture"),TEXT("frames"),TEXT("position"),TEXT("frozen")})
                Require(!E->HasField(KeyName),"Per-frame trajectory/art or Chamber contents entered cosmetic wire event");
            Require(Number(E,TEXT("at"))>=Start&&Number(E,TEXT("sourceSpeedPixelsPerSecond"))==27.,"Notification must capture source timing/speed once");
            if(Kind==TEXT("feed"))
            {
                const FArray& Food=Array(E,TEXT("food"));Require(Food.Num()==1,"Original Gorgo level1 feed must have one diet species");
                Require(String(Food[0]->AsObject(),TEXT("type"))==TEXT("C2")&&Number(Food[0]->AsObject(),TEXT("count"))==8.,"Wire diet diverges from host-paid source food");
            }
        }
        Require(!Raw.Contains(RivalEventId),"Other owner's cosmetic event leaked into owner snapshot");
        EmptyEvents(Simulation.Snapshot(Player,Rival),"Scouting sends private lifecycle notifications");
        const FString RivalOwn=Simulation.Snapshot(Rival,Rival);
        Require(!RivalOwn.Contains(ChampionId),"Owner's champion event leaked into another account");++PrivacyChecks;
        Require(!Simulation.Ladder(0).Contains(ChampionId)&&!Simulation.Ladder(0).Contains(RivalEventId),"Private lifecycle event leaked into RP ladder");++PrivacyChecks;
        Record(Out,"champion_lifecycle_host_commands_60s",Sample,Raw,Baseline);
        // Counterfactual control is the exact same actual snapshot, removing
        // only the new optional presentationEvents field. No synthetic game
        // state or alternate transport implementation is substituted.
        FObject Control=Parse(Raw);Child(Control,TEXT("champions"))->Values.Remove(TEXT("presentationEvents"));
        Record(Out,"champion_lifecycle_same_snapshots_without_notices_60s",Sample,Write(Control),ControlBaseline);
        BYMNetworkSnapshot::FEncoded Duplicate;FString CodecError;
        Require(BYMNetworkSnapshot::Encode(Raw,Raw,true,true,Duplicate,CodecError)&&!Duplicate.bHasUpdate&&Duplicate.Bytes.IsEmpty(),"Unchanged lifecycle snapshot failed duplicate suppression");++DuplicateSuppressions;
    }
    Require(ImmutableEvents.size()==4&&Kinds.size()==4&&MaxEvents==4,"Benchmark did not cover each actual lifecycle action once");
    const FObject FinalSave=Simulation.Serialize();const FObject FinalYard=SavedYard(FinalSave,Player);
    Require(Number(Child(FinalYard,TEXT("army")),TEXT("C2"))==12.,"Lifecycle animations charged food more than once");
    Require(Array(Child(FinalYard,TEXT("champions")),TEXT("entries")).IsEmpty(),"Release did not commit independently of visual travel");
    for(const auto& Pair:ImmutableEvents)Require(!Write(FinalSave).Contains(FString(Pair.first)),"Transient visual receipt entered world persistence");
    FBYMSimulation Reloaded;
    if(!Reloaded.Initialize(FinalSave,Error))throw std::runtime_error(std::string("Lifecycle benchmark reload: ")+*Error);
    EmptyEvents(Reloaded.Snapshot(Player,Player),"Reload replayed cosmetic history");
    Require(Accepted(Simulation.Execute(Player,TEXT("invade"),TEXT("{\"target\":\"benchmark-rival\"}"))),"Lifecycle privacy invasion rejected");
    EmptyEvents(Simulation.Snapshot(Player,Player),"Explicit home view during invasion leaks lifecycle events");
    EmptyEvents(Simulation.Snapshot(Player,FString()),"Battle snapshot carries home lifecycle history");
    Require(Accepted(Simulation.Execute(Player,TEXT("retreat"),TEXT("{}"))),"Lifecycle privacy invasion retreat rejected");
    Simulation.Tick(Start+130.,0.f);
    EmptyEvents(Simulation.Snapshot(Player,Player),"Expired lifecycle notifications remain in the wire payload");
    std::cout<<"CHAMPION_LIFECYCLE_NETWORK_SCENARIO 31 "<<ImmutableEvents.size()<<' '<<DuplicateSuppressions<<' '<<PrivacyChecks<<' '<<StableChecks<<' '<<MaxEvents<<std::endl;
}
