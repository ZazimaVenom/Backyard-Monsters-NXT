void TestAuthenticationRevalidation()
{
    FFixture F;FString Error,Id;
    F.Server.Disconnect(F.Remote.ConnectionKey,F.Remote.AccountId);
    auto Request=F.Server.PrepareAuthentication(F.Remote.ConnectionKey,TEXT("Visitor"),TEXT("fixture-password"),false,Error);
    CHECK(Request.IsValid());CHECK(Error.IsEmpty());Request->bWorkSucceeded=true;
    CHECK(Succeeded(F.Command(TEXT("ban Visitor banned-during-auth"))));
    CHECK(!F.Server.FinishAuthentication(Request.ToSharedRef(),Id,Error));CHECK(Id.IsEmpty());CHECK(Error.Contains(TEXT("banned")));CHECK(!F.Server.AccountToConnection.Contains(F.Remote.AccountId));CHECK(!F.Server.PendingAuthenticationTickets.Contains(F.Remote.ConnectionKey));
    CHECK(!F.Server.PrepareAuthentication(F.Remote.ConnectionKey,TEXT("Visitor"),TEXT("fixture-password"),false,Error).IsValid());CHECK(Error.Contains(TEXT("banned")));
    CHECK(Succeeded(F.Command(TEXT("unban Visitor"))));
    Request=F.Server.PrepareAuthentication(F.Remote.ConnectionKey,TEXT("Visitor"),TEXT("fixture-password"),false,Error);CHECK(Request.IsValid());Request->bWorkSucceeded=true;
    CHECK(Succeeded(F.Command(TEXT("lock"))));CHECK(!F.Server.FinishAuthentication(Request.ToSharedRef(),Id,Error));CHECK(Id.IsEmpty());CHECK(!F.Server.AccountToConnection.Contains(F.Remote.AccountId));
    CHECK(!F.Server.PrepareAuthentication(F.Remote.ConnectionKey,TEXT("Visitor"),TEXT("fixture-password"),false,Error,true).IsValid());
    CHECK(Succeeded(F.Command(TEXT("unlock"))));
    Request=F.Server.PrepareAuthentication(F.Remote.ConnectionKey,TEXT("Visitor"),TEXT("fixture-password"),false,Error);CHECK(Request.IsValid());Request->bWorkSucceeded=true;
    CHECK(F.Server.FinishAuthentication(Request.ToSharedRef(),Id,Error));CHECK(Id==F.Remote.AccountId);CHECK(F.Server.AccountToConnection.Contains(F.Remote.AccountId));CHECK(F.Server.AccountConnectedAt.FindChecked(Id)==FixtureMonotonic);
    CHECK(F.Server.AdminEvents.Last().Message.Contains(TEXT("Signed in")));CHECK(!F.Server.AdminEvents.Last().Message.Contains(TEXT("fixture-password")));
    CHECK(F.Server.IsAccountOnline(F.Remote.AccountId));auto& Account=F.Server.Accounts.FindChecked(F.Remote.AccountId);Account.bBanned=true;Account.BanUntilUnix=FixtureUnix+60;CHECK(!F.Server.IsAccountOnline(F.Remote.AccountId));FixtureUnix+=60;CHECK(F.Server.IsAccountOnline(F.Remote.AccountId));
    F.Server.Disconnect(F.Remote.ConnectionKey,F.Remote.AccountId);FixtureMonotonic+=301;
    Request=F.Server.PrepareAuthentication(F.Remote.ConnectionKey,TEXT("Visitor"),TEXT("fixture-password"),false,Error);CHECK(Request.IsValid());Request->bWorkSucceeded=true;
    F.Server.PendingAuthenticationTickets.Remove(Request->ConnectionKey);CHECK(!F.Server.FinishAuthentication(Request.ToSharedRef(),Id,Error));CHECK(Id.IsEmpty());
    Request=F.Server.PrepareAuthentication(F.Remote.ConnectionKey,TEXT("Visitor"),TEXT("fixture-password"),false,Error);CHECK(Request.IsValid());Request->bWorkSucceeded=true;F.Server.Accounts.FindChecked(F.Remote.AccountId).PasswordHash=TEXT("changed");CHECK(!F.Server.FinishAuthentication(Request.ToSharedRef(),Id,Error));CHECK(Id.IsEmpty());
    CHECK(Succeeded(F.Command(TEXT("lock"))));F.Server.Disconnect(F.Host.ConnectionKey,F.Host.AccountId);
    Request=F.Server.PrepareAuthentication(F.Host.ConnectionKey,TEXT("Host"),TEXT("fixture-password"),false,Error,true);CHECK(Request.IsValid());CHECK(Request->bLocalHost);Request->bWorkSucceeded=true;CHECK(F.Server.FinishAuthentication(Request.ToSharedRef(),Id,Error));CHECK(F.Server.CanUseHostAdmin(&F.Host));
}

void TestRegistrationCommitFailure()
{
    FFixture F;FString Error,Id;
    auto Request=F.Server.PrepareAuthentication(TEXT("new-connection"),TEXT("NewPlayer"),TEXT("fixture-password"),true,Error);
    CHECK(Request.IsValid());Request->bWorkSucceeded=true;
    FixtureSaveAccountsSuccess=false;CHECK(!F.Server.FinishAuthentication(Request.ToSharedRef(),Id,Error));CHECK(Id.IsEmpty());CHECK(FixtureWorldSaveCalls==1);CHECK(FixtureSaveAccountsCalls==1);CHECK(!F.Server.Accounts.Contains(Request->Account.Id));CHECK(!F.Server.UsernameToId.Contains(TEXT("newplayer")));CHECK(!F.Server.Simulation->Yards.Contains(Request->Account.Id));CHECK(!F.Server.AccountToConnection.Contains(Request->Account.Id));
    FixtureSaveAccountsSuccess=true;
    Request=F.Server.PrepareAuthentication(TEXT("new-connection"),TEXT("NewPlayer"),TEXT("fixture-password"),true,Error);CHECK(Request.IsValid());Request->bWorkSucceeded=true;CHECK(F.Server.FinishAuthentication(Request.ToSharedRef(),Id,Error));CHECK(F.Server.Accounts.Contains(Id));CHECK(FixtureCommittedAccounts.Contains(Id));CHECK(F.Server.Simulation->Yards.Contains(Id));CHECK(F.Server.AccountToConnection.Contains(Id));CHECK(!F.Server.Accounts.FindChecked(Id).bBanned);
}
