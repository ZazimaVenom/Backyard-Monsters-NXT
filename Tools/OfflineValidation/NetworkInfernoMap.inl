// Actual post-Descent map commands and actual compressed transport codec.
// The shared test fixture seeds completed progression; unlock/construction is
// not measured. This does not run Slate, sockets, or the Unreal RPC scheduler.
void ScenarioInfernoMap(std::ofstream& Out)
{
    namespace Fixture=BYMInfernoMapTests;
    Fixture::FSettingsGuard SettingsGuard;FAutomationTestBase FixtureTest;
    const FObject Saved=Fixture::TwoOwners(FixtureTest);Require(Saved.IsValid(),"Inferno map transport fixture failed");
    FBYMSimulation Simulation;Require(Fixture::Load(FixtureTest,Simulation,Saved),"Inferno map transport fixture reload failed");
    const FString Owner=Fixture::Owner,Rival=Fixture::Other;
    const FString RivalReply=Simulation.Execute(Rival,TEXT("infernoMap"),TEXT("{}"));
    Require(Accepted(RivalReply),"Actual rival Inferno map request failed");
    const FObject RivalMap=Child(Parse(RivalReply),TEXT("infernoMap"));
    std::set<std::string> RivalCampIds;FObject RivalCamp;
    for(const auto& Value:Array(RivalMap,TEXT("entries")))
    {
        const FObject E=Value->AsObject();if(String(E,TEXT("kind"))!=TEXT("wild"))continue;
        Require(String(E,TEXT("ownerId"))==Rival,"Rival received another account's personal camp");
        RivalCampIds.insert(std::string(*String(E,TEXT("id"))));RivalCamp=E;
    }
    Require(RivalCampIds.size()==7&&RivalCamp.IsValid(),"Rival map does not contain exactly seven personal camps");
    Require(Accepted(Simulation.Execute(Rival,TEXT("infernoMapScout"),Fixture::Encode(Fixture::Request(RivalCamp)))),"Actual rival personal camp scout failed");
    Require(Array(Child(Simulation.Serialize(),TEXT("infernoMap")),TEXT("camps")).Num()==1,"Rival scout must materialize one private camp");
    const double Start=Number(Parse(Simulation.Snapshot(Owner,FString())),TEXT("now"));
    FString MapBaseline,IdleBaseline;int32 MapFrames=0,IdleFrames=0,PrivacyChecks=0,ExactRoundTrips=0,UnchangedOwnerSnapshots=0;
    int32 PersonalEntries=0,TotalEntries=0;int64 FullCompressedMapBytes=0;
    auto CheckPrivate=[&](const FString& Raw,bool bOrdinarySnapshot)
    {
        for(const auto& Id:RivalCampIds)Require(!Raw.Contains(FString(Id)),"Other owner's private Inferno camp entered this payload");
        if(bOrdinarySnapshot)
        {
            Require(!Parse(Raw)->HasField(TEXT("infernoMap"))&&!Raw.Contains(TEXT("\"infernoMap\"")),"Full Inferno map entered recurring yard snapshot");
            Require(!Raw.Contains(TEXT("infernowild:")),"Personal camp identity entered idle closed-map snapshot");
        }
        ++PrivacyChecks;
    };
    // The native UI requests only while visible, every 15 seconds. Record that
    // response cadence independently of the normal owner snapshot baseline.
    for(int32 Sample=0;Sample<=4;++Sample)
    {
        if(Sample>0)Simulation.Tick(Start+Sample*15.,15.f);
        const FString Before=Simulation.Snapshot(Owner,FString());CheckPrivate(Before,true);
        const FString Raw=Simulation.Execute(Owner,TEXT("infernoMap"),TEXT("{}"));
        Require(Accepted(Raw),"Actual owner Inferno map response failed");CheckPrivate(Raw,false);
        const FObject Map=Child(Parse(Raw),TEXT("infernoMap"));Require(Map.IsValid(),"Actual map response channel envelope missing");
        const FArray& Entries=Array(Map,TEXT("entries"));TotalEntries=Entries.Num();PersonalEntries=0;int32 HomeEntries=0,RivalEntries=0;
        std::set<std::string> OwnCampIds;
        for(const auto& Value:Entries)
        {
            const FObject E=Value->AsObject();const FString Kind=String(E,TEXT("kind"));
            if(Kind==TEXT("wild"))
            {
                ++PersonalEntries;Require(String(E,TEXT("ownerId"))==Owner,"Owner map leaked other-owner personal camp");
                OwnCampIds.insert(std::string(*String(E,TEXT("id"))));
            }
            else if(Kind==TEXT("home")){++HomeEntries;Require(String(E,TEXT("ownerId"))==Owner,"Owner map home identity changed");}
            else if(Kind==TEXT("rival")){++RivalEntries;Require(String(E,TEXT("ownerId"))==Rival,"Fixture public rival identity changed");}
            for(const TCHAR* Field:{TEXT("buildings"),TEXT("army"),TEXT("resources"),TEXT("queue"),TEXT("workers"),TEXT("state"),TEXT("texture"),TEXT("frames")})
                Require(!E->HasField(Field),"Private yard state or static source art entered compact map entry");
        }
        Require(PersonalEntries==7&&OwnCampIds.size()==7&&HomeEntries==1&&RivalEntries==1&&TotalEntries==9,"Owner map must contain seven personal camps, its home and one real public neighbour");
        for(const auto& Id:OwnCampIds)Require(!RivalReply.Contains(FString(Id)),"Owner personal camp leaked into rival map response");++PrivacyChecks;
        const FString After=Simulation.Snapshot(Owner,FString());Require(Before==After,"Reading on-demand Inferno map changed normal owner snapshot");++UnchangedOwnerSnapshots;
        BYMNetworkSnapshot::FEncoded Full;FString Error,Decoded;
        Require(BYMNetworkSnapshot::Encode(Raw,FString(),false,true,Full,Error)&&Full.bHasUpdate&&Full.bCompressed&&!Full.bDelta,"Inferno response failed real compressed full encoding");
        Require(BYMNetworkSnapshot::Decode(Full,FString(),Decoded,Error)&&Decoded==Raw,"Compressed Inferno response did not reconstruct exact original bytes");
        ++ExactRoundTrips;FullCompressedMapBytes+=Full.Bytes.Num();
        Record(Out,"inferno_map_on_demand_60s_at_15s",Sample,Raw,MapBaseline);++MapFrames;
    }
    // Closing the map has no simulation command: stop requesting its response.
    // The ordinary snapshot channel continues at its normal two-second cadence.
    for(int32 Sample=0;Sample<=30;++Sample)
    {
        if(Sample>0)Simulation.Tick(Start+60.+Sample*2.,2.f);
        const FString Raw=Simulation.Snapshot(Owner,FString());CheckPrivate(Raw,true);
        const FObject Control=Parse(Raw);Control->RemoveField(TEXT("infernoMap"));
        Require(Write(Control)==Raw,"Removing an absent map field changed idle bytes");
        BYMNetworkSnapshot::FEncoded Actual,WithoutMap;FString Error;
        Require(BYMNetworkSnapshot::Encode(Raw,IdleBaseline,true,true,Actual,Error)
            &&BYMNetworkSnapshot::Encode(Write(Control),IdleBaseline,true,true,WithoutMap,Error),"Closed-map comparison codec failed");
        Require(Actual.Bytes==WithoutMap.Bytes&&Actual.bHasUpdate==WithoutMap.bHasUpdate&&Actual.bDelta==WithoutMap.bDelta
            &&Actual.bCompressed==WithoutMap.bCompressed,"Closed-map snapshots carry incremental map payload bytes");
        Record(Out,"inferno_closed_map_idle_yard_60s",Sample,Raw,IdleBaseline);++IdleFrames;
    }
    Require(Array(Child(Simulation.Serialize(),TEXT("infernoMap")),TEXT("camps")).Num()==1,"Reading map/idle snapshots materialized extra private camps");
    Require(MapFrames==5&&IdleFrames==31&&UnchangedOwnerSnapshots==5,"Inferno map benchmark cadence did not complete");
    std::cout<<"INFERNO_MAP_NETWORK_SCENARIO "<<MapFrames<<' '<<IdleFrames<<' '<<PersonalEntries<<' '<<TotalEntries<<' '
        <<PrivacyChecks<<' '<<ExactRoundTrips<<' '<<UnchangedOwnerSnapshots<<' '<<FullCompressedMapBytes<<" 0"<<std::endl;
}
