TSharedPtr<FJsonObject> Decode(const FString& Text)
{
    TSharedPtr<FJsonObject> Value;CHECK(ParseJSON(Text,Value));CHECK(Value.IsValid());return Value;
}
bool Succeeded(const FString& Text)
{auto Value=Decode(Text);bool Ok=false;CHECK(Value->TryGetBoolField(TEXT("ok"),Ok));return Ok;}
double NumberField(const TSharedPtr<FJsonObject>& Object,const FString& Key)
{double Value=0;CHECK(Object->TryGetNumberField(Key,Value));return Value;}
FString TextField(const TSharedPtr<FJsonObject>& Object,const FString& Key)
{FString Value;CHECK(Object->TryGetStringField(Key,Value));return Value;}
const TArray<TSharedPtr<FJsonValue>>& ArrayField(const TSharedPtr<FJsonObject>& Object,const FString& Key)
{const TArray<TSharedPtr<FJsonValue>>* Values=nullptr;CHECK(Object->TryGetArrayField(Key,Values));CHECK(Values!=nullptr);return *Values;}

struct FFixture
{
    UBYMServerSubsystem Server;UGameInstance GI;UWorld World;ABYMPlayerController Host,Remote,Unauthenticated;
    FFixture()
    {
        Settings.MaxPlayers=100;FixtureUnix=1806278400;FixtureMonotonic=1000;FixtureGameThread=true;
        FixtureSaveAccountsSuccess=true;FixtureWorldSaveSuccess=true;FixtureSaveAccountsCalls=0;FixtureWorldSaveCalls=0;FixtureCommittedAccounts.Reset();FixtureLifecycleCalls.Reset();
        Server.GI=&GI;Server.World=&World;GI.Server=&Server;GI.FirstLocal=&Host;Server.bRunning=true;Server.WorldLockDescriptor=1;
        Server.Simulation=MakeUnique<FBYMSimulation>();Server.AuthorityStartedAt=900;Server.LastAutosaveMonotonic=950;Server.LastSaveUnix=FixtureUnix-50;
        Host.GI=&GI;Host.World=&World;Host.Local=true;Host.LocalPlayer=true;Host.AccountId=TEXT("host-id");Host.ConnectionKey=TEXT("host-connection");
        Remote.GI=&GI;Remote.World=&World;Remote.AccountId=TEXT("remote-id");Remote.ConnectionKey=TEXT("remote-connection");
        Unauthenticated.GI=&GI;Unauthenticated.World=&World;Unauthenticated.ConnectionKey=TEXT("waiting-connection");Unauthenticated.bAuthenticated=false;
        World.Controllers.Add({&Host});World.Controllers.Add({&Remote});World.Controllers.Add({&Unauthenticated});
        AddAccount(Host.AccountId,TEXT("Host"));AddAccount(Remote.AccountId,TEXT("Visitor"));AddAccount(TEXT("offline-id"),TEXT("Offline"));
        Connect(Host);Connect(Remote);FixtureCommittedAccounts=Server.Accounts;
    }
    void AddAccount(const FString& Id,const FString& Name)
    {
        FBYMStoredAccount Value;Value.Id=Id;Value.Username=Name;Value.Salt=TEXT("PRIVATE-SALT-SENTINEL");Value.PasswordHash=TEXT("PRIVATE-HASH-SENTINEL");
        Server.Accounts.Add(Id,Value);Server.UsernameToId.Add(Name.ToLower(),Id);Server.Simulation->Yards.Add(Id);
    }
    void Connect(ABYMPlayerController& PC)
    {Server.ConnectionToAccount.Add(PC.ConnectionKey,PC.AccountId);Server.AccountToConnection.Add(PC.AccountId,PC.ConnectionKey);Server.AccountConnectedAt.Add(PC.AccountId,FixtureMonotonic-30);}
    FString Command(const FString& Text){return Server.ExecuteHostAdmin(&Host,Text);}
};

void TestAuthorityAndRoster()
{
    FFixture F;CHECK(F.Server.CanUseHostAdmin(&F.Host));CHECK(!F.Server.CanUseHostAdmin(nullptr));CHECK(!F.Server.CanUseHostAdmin(&F.Remote));CHECK(!F.Server.CanUseHostAdmin(&F.Unauthenticated));
    CHECK(!Succeeded(F.Server.GetHostAdminSnapshot(&F.Remote)));CHECK(!Succeeded(F.Server.ExecuteHostAdmin(&F.Remote,TEXT("ban Host"))));CHECK(FixtureSaveAccountsCalls==0);
    FixtureGameThread=false;CHECK(!F.Server.CanUseHostAdmin(&F.Host));FixtureGameThread=true;F.GI.FirstLocal=&F.Remote;CHECK(!F.Server.CanUseHostAdmin(&F.Host));F.GI.FirstLocal=&F.Host;
    F.Host.Authority=false;CHECK(!F.Server.CanUseHostAdmin(&F.Host));F.Host.Authority=true;
    F.Host.Local=false;CHECK(!F.Server.CanUseHostAdmin(&F.Host));F.Host.Local=true;
    F.Host.LocalPlayer=false;CHECK(!F.Server.CanUseHostAdmin(&F.Host));F.Host.LocalPlayer=true;
    UWorld OtherWorld;F.Host.World=&OtherWorld;CHECK(!F.Server.CanUseHostAdmin(&F.Host));F.Host.World=&F.World;
    UGameInstance OtherGI;F.Host.GI=&OtherGI;CHECK(!F.Server.CanUseHostAdmin(&F.Host));F.Host.GI=&F.GI;
    F.Server.AccountToConnection.Add(F.Host.AccountId,TEXT("mismatched-key"));CHECK(!F.Server.CanUseHostAdmin(&F.Host));F.Server.AccountToConnection.Add(F.Host.AccountId,F.Host.ConnectionKey);
    F.Host.ConnectionKey=TEXT("forged-key");CHECK(!F.Server.CanUseHostAdmin(&F.Host));F.Host.ConnectionKey=TEXT("host-connection");
    F.Host.AccountId=TEXT("offline-id");CHECK(!F.Server.CanUseHostAdmin(&F.Host));F.Host.AccountId=TEXT("host-id");
    F.Server.bRunning=false;CHECK(!F.Server.CanUseHostAdmin(&F.Host));F.Server.bRunning=true;
    F.World.NetMode=NM_Client;CHECK(!F.Server.CanUseHostAdmin(&F.Host));F.World.NetMode=NM_ListenServer;
    F.World.HasMode=false;CHECK(!F.Server.CanUseHostAdmin(&F.Host));F.World.HasMode=true;
    auto Snapshot=Decode(F.Server.GetHostAdminSnapshot(&F.Host));CHECK(NumberField(Snapshot,TEXT("online"))==2);CHECK(NumberField(Snapshot,TEXT("maxPlayers"))==100);CHECK(NumberField(Snapshot,TEXT("accounts"))==3);CHECK(NumberField(Snapshot,TEXT("uptime"))==100);
    CHECK(ArrayField(Snapshot,TEXT("players")).Num()==2);CHECK(NumberField(Snapshot,TEXT("bots"))==1000);
    const FString Payload=F.Server.GetHostAdminSnapshot(&F.Host);CHECK(!Payload.Contains(TEXT("PRIVATE-SALT-SENTINEL")));CHECK(!Payload.Contains(TEXT("PRIVATE-HASH-SENTINEL")));CHECK(!Payload.Contains(TEXT("host-connection")));CHECK(!Payload.Contains(TEXT("remote-connection")));
    const auto Players=ArrayField(Snapshot,TEXT("players"));for(const auto& Value:Players)CHECK(NumberField(Value->AsObject(),TEXT("connectedSeconds"))==30);
    F.Server.Disconnect(F.Remote.ConnectionKey,F.Remote.AccountId);CHECK(NumberField(Decode(F.Server.GetHostAdminSnapshot(&F.Host)),TEXT("online"))==1);CHECK(F.Server.Simulation->Yards.Contains(F.Remote.AccountId));
    CHECK(Succeeded(F.Command(TEXT("players"))));CHECK(Succeeded(F.Command(TEXT("status"))));CHECK(Succeeded(F.Command(TEXT("help"))));
    Settings.MaxPlayers=5000;CHECK(NumberField(Decode(F.Server.GetHostAdminSnapshot(&F.Host)),TEXT("maxPlayers"))==1000);CHECK(TextField(Decode(F.Command(TEXT("status"))),TEXT("message")).Contains(TEXT("1 / 1000")));Settings.MaxPlayers=100;
}

void TestModerationTransactions()
{
    FFixture F;
    for(const FString& Text:TArray<FString>{TEXT("ban HOST"),TEXT("tempban host 1"),TEXT("kick Host")}){CHECK(!Succeeded(F.Command(Text)));CHECK(FixtureSaveAccountsCalls==0);CHECK(F.Host.Kicks==0);}
    CHECK(!Succeeded(F.Command(TEXT("ban missing"))));CHECK(!Succeeded(F.Command(TEXT("tempban Visitor 0"))));CHECK(!Succeeded(F.Command(TEXT("tempban Visitor 525601"))));CHECK(!Succeeded(F.Command(TEXT("tempban Visitor 1.5"))));CHECK(!Succeeded(F.Command(TEXT("ban Visitor ")+FString::ChrN(201,'x'))));CHECK(FixtureSaveAccountsCalls==0);
    FixtureSaveAccountsSuccess=false;CHECK(!Succeeded(F.Command(TEXT("ban Visitor harassment"))));CHECK(FixtureSaveAccountsCalls==1);CHECK(!F.Server.Accounts.FindChecked(F.Remote.AccountId).bBanned);CHECK(F.Remote.Kicks==0);CHECK(F.Server.AccountToConnection.Contains(F.Remote.AccountId));
    FixtureSaveAccountsSuccess=true;CHECK(Succeeded(F.Command(TEXT("ban Visitor \"Repeated harassment\""))));CHECK(FixtureSaveAccountsCalls==2);CHECK(FixtureLifecycleCalls.Num()==2);CHECK(FixtureLifecycleCalls[0]==TEXT("account commit"));CHECK(FixtureLifecycleCalls[1]==TEXT("kick"));CHECK(F.Server.Accounts.FindChecked(F.Remote.AccountId).bBanned);CHECK(FixtureCommittedAccounts.FindChecked(F.Remote.AccountId).bBanned);CHECK(F.Remote.Kicks==1);CHECK(!F.Server.AccountToConnection.Contains(F.Remote.AccountId));CHECK(!F.Server.ConnectionToAccount.Contains(F.Remote.ConnectionKey));CHECK(F.Server.Simulation->Yards.Contains(F.Remote.AccountId));
    auto Banned=F.Server.Accounts.FindChecked(F.Remote.AccountId);CHECK(Banned.BanUntilUnix==0);CHECK(Banned.BannedAtUnix==FixtureUnix);CHECK(Banned.BanReason==TEXT("Repeated harassment"));CHECK(Banned.BannedBy==TEXT("Host"));
    CHECK(Succeeded(F.Command(TEXT("bans"))));CHECK(Succeeded(F.Command(TEXT("account vISItor"))));
    FixtureSaveAccountsSuccess=false;CHECK(!Succeeded(F.Command(TEXT("unban visitor"))));CHECK(F.Server.Accounts.FindChecked(F.Remote.AccountId).bBanned);CHECK(FixtureCommittedAccounts.FindChecked(F.Remote.AccountId).bBanned);
    FixtureSaveAccountsSuccess=true;CHECK(Succeeded(F.Command(TEXT("unban VISITOR"))));const auto& Clear=F.Server.Accounts.FindChecked(F.Remote.AccountId);CHECK(!Clear.bBanned);CHECK(Clear.BanUntilUnix==0);CHECK(Clear.BannedAtUnix==0);CHECK(Clear.BanReason.IsEmpty());CHECK(Clear.BannedBy.IsEmpty());
    CHECK(Succeeded(F.Command(TEXT("tempban Offline 2 maintenance"))));const auto& Temporary=F.Server.Accounts.FindChecked(TEXT("offline-id"));CHECK(Temporary.BanUntilUnix==FixtureUnix+120);CHECK(BYMHostAdmin::IsBanned(Temporary.bBanned,Temporary.BanUntilUnix,FixtureUnix));FixtureUnix+=120;CHECK(!BYMHostAdmin::IsBanned(Temporary.bBanned,Temporary.BanUntilUnix,FixtureUnix));
    F.Connect(F.Remote);CHECK(Succeeded(F.Command(TEXT("kick Visitor test reason"))));CHECK(F.Remote.Kicks==2);CHECK(!F.Server.AccountToConnection.Contains(F.Remote.AccountId));CHECK(!F.Server.Accounts.FindChecked(F.Remote.AccountId).bBanned);CHECK(F.Server.Simulation->Yards.Contains(F.Remote.AccountId));
}

void TestHostCommandsAndLog()
{
    FFixture F;CHECK(Succeeded(F.Command(TEXT("accounts"))));CHECK(Succeeded(F.Command(TEXT("accounts off"))));CHECK(Succeeded(F.Command(TEXT("accounts * 1"))));CHECK(!Succeeded(F.Command(TEXT("accounts * 0"))));CHECK(!Succeeded(F.Command(TEXT("bans 0"))));
    CHECK(!Succeeded(F.Command(TEXT("unknown Password-Should-Not-Be-Logged"))));for(const auto& Event:F.Server.AdminEvents)CHECK(!Event.Message.Contains(TEXT("Password-Should-Not-Be-Logged")));
    CHECK(Succeeded(F.Command(TEXT("announce Maintenance in five minutes"))));CHECK(F.Host.Announcements==1);CHECK(F.Remote.Announcements==1);CHECK(F.Unauthenticated.Announcements==0);CHECK(F.Remote.Status.Contains(TEXT("Maintenance in five minutes")));
    CHECK(!Succeeded(F.Command(TEXT("announce \"   \""))));CHECK(!Succeeded(F.Command(TEXT("announce ")+FString::ChrN(201,'x'))));CHECK(F.Remote.Announcements==1);
    CHECK(Succeeded(F.Command(TEXT("lock"))));CHECK(F.Server.bAdminJoinsLocked);CHECK(F.Server.AccountToConnection.Num()==2);CHECK(Succeeded(F.Command(TEXT("unlock"))));CHECK(!F.Server.bAdminJoinsLocked);
    FixtureWorldSaveSuccess=false;CHECK(!Succeeded(F.Command(TEXT("save"))));CHECK(FixtureWorldSaveCalls==1);CHECK(!Succeeded(F.Command(TEXT("shutdown confirm"))));CHECK(FixtureWorldSaveCalls==2);CHECK(F.Server.IsAuthorityRunning());
    FixtureWorldSaveSuccess=true;CHECK(Succeeded(F.Command(TEXT("save"))));CHECK(FixtureWorldSaveCalls==3);CHECK(F.Server.LastAutosaveMonotonic==FixtureMonotonic);
    CHECK(!Succeeded(F.Command(TEXT("shutdown"))));CHECK(FixtureWorldSaveCalls==3);auto Shutdown=Decode(F.Command(TEXT("shutdown confirm")));bool Success=false;CHECK(Shutdown->TryGetBoolField(TEXT("ok"),Success)&&Success);CHECK(TextField(Shutdown,TEXT("action"))==TEXT("shutdown"));CHECK(FixtureWorldSaveCalls==4);
    const int32 BeforeDrain=F.Server.AdminEvents.Num();
    F.Server.Simulation->Activity.Add({static_cast<double>(FixtureUnix-20),TEXT("bots"),TEXT("Rivals"),TEXT("Three rival actions completed.")});
    F.Server.Simulation->Activity.Add({static_cast<double>(FixtureUnix),TEXT("account"),TEXT("Visitor"),TEXT("Training completed.")});
    F.Server.DrainSimulationActivity();CHECK(F.Server.Simulation->Activity.IsEmpty());CHECK(F.Server.AdminEvents.Num()==BeforeDrain+2);CHECK(F.Server.AdminEvents[BeforeDrain].Category==TEXT("bot"));CHECK(F.Server.AdminEvents[BeforeDrain].Time==FixtureUnix-20);CHECK(F.Server.AdminEvents.Last().Category==TEXT("player"));
    F.Server.DrainSimulationActivity();CHECK(F.Server.AdminEvents.Num()==BeforeDrain+2);
    for(int32 Index=0;Index<1200;++Index)F.Server.AddAdminEvent(TEXT("gameplay"),TEXT("Visitor"),FString::Printf(TEXT("Event %d"),Index));
    CHECK(F.Server.AdminEvents.Num()==BYMHostAdmin::MaximumEvents);for(int32 Index=1;Index<F.Server.AdminEvents.Num();++Index)CHECK(F.Server.AdminEvents[Index].Sequence>F.Server.AdminEvents[Index-1].Sequence);
    auto Snapshot=Decode(F.Server.GetHostAdminSnapshot(&F.Host));CHECK(ArrayField(Snapshot,TEXT("events")).Num()==BYMHostAdmin::SnapshotEvents);CHECK(NumberField(Snapshot,TEXT("latestSequence"))==F.Server.AdminEvents.Last().Sequence);
    F.Server.AddAdminEvent(TEXT("gameplay\n"),TEXT("Visitor\r"),TEXT("line1\nline2\t\x7f"));const auto& Event=F.Server.AdminEvents.Last();CHECK(!Event.Category.Contains(TEXT("\n")));CHECK(!Event.Actor.Contains(TEXT("\r")));CHECK(!Event.Message.Contains(TEXT("\n")));CHECK(!Event.Message.Contains(TEXT("\t")));
}
