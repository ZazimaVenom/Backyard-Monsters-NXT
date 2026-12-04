// Executes the actual host-admin parser, trust gate, canonical account lookup,
// dispatch, SaveNow callback and success/error logging. The simulation method
// here is an explicit seam; its real arithmetic/rollback is covered separately
// by native BYMAdminGrantTests.cpp in the complete runtime suite.
void TestAdminGrantCommands()
{
    FFixture F;auto& Sim=*F.Server.Simulation;
    const TArray<FString> Valid={TEXT("giveshiny VISITOR 25"),TEXT("giveresource visitor twigs 20"),TEXT("giveresources Offline 15"),TEXT("givemonster offline C1 2"),TEXT("givexp Host 30"),TEXT("giverp host 10")};
    const TArray<FString> Verbs={TEXT("giveshiny"),TEXT("giveresource"),TEXT("giveresources"),TEXT("givemonster"),TEXT("givexp"),TEXT("giverp")};
    for(int32 I=0;I<Valid.Num();++I)
    {
        const FString Reply=F.Command(Valid[I]);CHECK(Succeeded(Reply));CHECK(Sim.LastGrantKind==Verbs[I]);CHECK(FixtureWorldSaveCalls==I+1);CHECK(FixtureSaveAccountsCalls==0);
        CHECK(Sim.LastGrantId==(I<2?TEXT("remote-id"):I<4?TEXT("offline-id"):TEXT("host-id")));
        CHECK(Reply.Contains(I<2?TEXT("Visitor"):I<4?TEXT("Offline"):TEXT("Host")));CHECK(Reply.Contains(TEXT("Host world save committed")));
        CHECK(F.Server.AdminEvents.Last().Category==TEXT("admin"));CHECK(F.Server.AdminEvents.Last().Actor==TEXT("Host"));CHECK(F.Server.AdminEvents.Last().Message.Contains(TEXT("Granted")));
    }
    const int32 PriorCalls=Sim.GrantCalls,PriorSaves=FixtureWorldSaveCalls;
    for(const FString& Command:TArray<FString>{TEXT("giveshiny"),TEXT("giveshiny Visitor"),TEXT("giveshiny Visitor 5 extra"),TEXT("giveresource Visitor twigs"),TEXT("giveresources Visitor twigs 2"),TEXT("givemonster Visitor C1"),TEXT("givexp Visitor 1.5"),TEXT("giverp Visitor -2"),TEXT("giveshiny Visitor 0"),TEXT("giveshiny Visitor 1000000001"),TEXT("giveshiny Visitor 1e5"),TEXT("giveshiny Visitor +1"),TEXT("giveshiny Visitor NaN"),TEXT("giveshiny Visitor 9999999999999999999"),TEXT("giveshiny Visit 2"),TEXT("giveshiny unknown 2")})
    {CHECK(!Succeeded(F.Command(Command)));CHECK(Sim.GrantCalls==PriorCalls);CHECK(FixtureWorldSaveCalls==PriorSaves);}
    CHECK(!Succeeded(F.Server.ExecuteHostAdmin(&F.Remote,TEXT("giveshiny Visitor 25"))));CHECK(!Succeeded(F.Server.ExecuteHostAdmin(&F.Unauthenticated,TEXT("giverp Host 20"))));CHECK(Sim.GrantCalls==PriorCalls);
    F.Server.AccountToConnection.Add(F.Host.AccountId,TEXT("mismatched-binding"));CHECK(!Succeeded(F.Command(TEXT("givexp Host 10"))));CHECK(Sim.GrantCalls==PriorCalls);F.Server.AccountToConnection.Add(F.Host.AccountId,F.Host.ConnectionKey);
    CHECK(Succeeded(F.Command(TEXT("giveshiny Host 1000000000"))));CHECK(Sim.LastGrantAmount==1000000000LL);
    const int64 BeforeFailure=Sim.GrantUnits;FixtureWorldSaveSuccess=false;
    for(const FString& Command:Valid)
    {
        const int32 BeforeSave=FixtureWorldSaveCalls;const FString Reply=F.Command(Command);CHECK(!Succeeded(Reply));CHECK(Reply.Contains(TEXT("fixture world save failure")));CHECK(Reply.Contains(TEXT("rolled back")));
        CHECK(Sim.GrantUnits==BeforeFailure);CHECK(FixtureWorldSaveCalls==BeforeSave+1);CHECK(F.Server.AdminEvents.Last().Category==TEXT("error"));CHECK(!F.Server.AdminEvents.Last().Message.Contains(TEXT("Host world save committed")));
    }
    FixtureWorldSaveSuccess=true;Sim.GrantAllowed=false;const int32 BeforeRejected=FixtureWorldSaveCalls;
    CHECK(!Succeeded(F.Command(TEXT("givemonster Visitor G1 1"))));CHECK(FixtureWorldSaveCalls==BeforeRejected);CHECK(Sim.GrantUnits==BeforeFailure);CHECK(F.Server.AdminEvents.Last().Category==TEXT("error"));
    Sim.GrantAllowed=true;CHECK(Succeeded(F.Command(TEXT("giveshiny Offline 1"))));CHECK(Sim.LastGrantId==TEXT("offline-id"));CHECK(Sim.GrantUnits==BeforeFailure+1);
    CHECK(BYMHostAdmin::Help().Contains(TEXT("giveshiny")));CHECK(BYMHostAdmin::Help().Contains(TEXT("giveresources")));CHECK(BYMHostAdmin::Help().Contains(TEXT("givemonster")));CHECK(BYMHostAdmin::Help().Contains(TEXT("givexp")));CHECK(BYMHostAdmin::Help().Contains(TEXT("giverp")));
}
