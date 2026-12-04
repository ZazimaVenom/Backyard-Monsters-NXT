void TestPolicy()
{
    using namespace BYMHostAdmin;
    FCommand Command;FString Error;int32 Number=-1;
    CHECK(Parse(TEXT("  HeLp  "),Command,Error));CHECK(Command.Verb==TEXT("help"));CHECK(Command.Arguments.IsEmpty());CHECK(Error.IsEmpty());
    const TArray<FString> Good={TEXT("status"),TEXT("players"),TEXT("accounts"),TEXT("accounts * 2"),TEXT("accounts player"),TEXT("account Hero"),TEXT("bans"),TEXT("bans 2"),TEXT("kick Hero"),TEXT("ban Hero"),TEXT("tempban Hero 60"),TEXT("unban Hero"),TEXT("save"),TEXT("announce Server maintenance soon"),TEXT("lock"),TEXT("unlock"),TEXT("shutdown confirm")};
    for(const FString& Text:Good){CHECK(Parse(Text,Command,Error));CHECK(Error.IsEmpty());}
    CHECK(Parse(TEXT("ban Hero \"Repeated harassment\""),Command,Error));CHECK(Command.Arguments.Num()==2);CHECK(Command.Arguments[1]==TEXT("Repeated harassment"));CHECK(JoinArguments(Command,1)==TEXT("Repeated harassment"));
    CHECK(Parse(TEXT("announce a short server message"),Command,Error));CHECK(JoinArguments(Command,0)==TEXT("a short server message"));CHECK(JoinArguments(Command,99).IsEmpty());
    const TArray<FString> Bad={TEXT(""),TEXT("   "),TEXT("\"\""),TEXT("help more"),TEXT("save now"),TEXT("status now"),TEXT("account"),TEXT("account Hero another"),TEXT("ban"),TEXT("tempban Hero"),TEXT("unban"),TEXT("unban Hero reason"),TEXT("bans 1 2"),TEXT("accounts a 1 2"),TEXT("announce"),TEXT("shutdown"),TEXT("shutdown Confirm"),TEXT("shutdown confirm now"),TEXT("quit"),TEXT("exit"),TEXT("exec shell"),TEXT("ServerCommand ban Hero"),TEXT("ban \"\""),TEXT("ban \"Hero"),TEXT("ban He\"ro\""),TEXT("ban \"Hero\"x"),TEXT("ban Hero\nshutdown confirm"),TEXT("help\r"),TEXT("help\t"),TEXT("help\x7f")};
    for(const FString& Text:Bad){CHECK(!Parse(Text,Command,Error));CHECK(!Error.IsEmpty());}
    CHECK(Parse(TEXT("announce ")+FString::ChrN(503,'x'),Command,Error));CHECK(!Parse(TEXT("announce ")+FString::ChrN(504,'x'),Command,Error));
    CHECK(Parse(TEXT("ban Hero reason; save"),Command,Error));CHECK(Command.Verb==TEXT("ban"));CHECK(JoinArguments(Command,1)==TEXT("reason; save"));
    CHECK(!Parse(TEXT("help; save"),Command,Error));
    CHECK(PositiveInteger(TEXT("1"),525600,Number));CHECK(Number==1);
    CHECK(PositiveInteger(TEXT("525600"),525600,Number));CHECK(Number==525600);
    CHECK(PositiveInteger(TEXT("00012"),525600,Number));CHECK(Number==12);
    for(const FString& Text:TArray<FString>{TEXT(""),TEXT("0"),TEXT("-1"),TEXT("+1"),TEXT("1.5"),TEXT("1e2"),TEXT(" 1"),TEXT("1 "),TEXT("525601"),TEXT("9999999999999999999999")}){CHECK(!PositiveInteger(Text,525600,Number));CHECK(Number==0);}
    CHECK(!PositiveInteger(TEXT("1"),0,Number));
    CHECK(CleanText(TEXT("  a\nb\rc\td\x7f e  "),200)==TEXT("a b c d  e"));CHECK(CleanText(TEXT("long"),2)==TEXT("lo"));CHECK(CleanText(TEXT("long"),0).IsEmpty());CHECK(CleanText(TEXT("long"),-1).IsEmpty());
    CHECK(!IsBanned(false,0,100));CHECK(IsBanned(true,0,100));CHECK(IsBanned(true,101,100));CHECK(!IsBanned(true,100,100));CHECK(!IsBanned(true,99,100));
    CHECK(ValidBanRecord(false,0,0,TEXT(""),TEXT("")));
    CHECK(ValidBanRecord(true,0,100,TEXT("Reason"),TEXT("Host")));
    CHECK(ValidBanRecord(true,200,100,TEXT("Reason"),TEXT("Host")));
    CHECK(!ValidBanRecord(false,200,100,TEXT("Reason"),TEXT("Host")));
    CHECK(!ValidBanRecord(true,99,100,TEXT("Reason"),TEXT("Host")));
    CHECK(!ValidBanRecord(true,100,100,TEXT("Reason"),TEXT("Host")));
    CHECK(!ValidBanRecord(true,0,0,TEXT("Reason"),TEXT("Host")));
    CHECK(!ValidBanRecord(true,0,100,TEXT(""),TEXT("Host")));
    CHECK(!ValidBanRecord(true,0,100,TEXT("Reason"),TEXT("")));
    CHECK(!ValidBanRecord(true,-1,100,TEXT("Reason"),TEXT("Host")));
    CHECK(!ValidBanRecord(true,200.5,100,TEXT("Reason"),TEXT("Host")));
    CHECK(!ValidBanRecord(true,200,100.5,TEXT("Reason"),TEXT("Host")));
    CHECK(!ValidBanRecord(true,std::numeric_limits<double>::infinity(),100,TEXT("Reason"),TEXT("Host")));
    CHECK(!ValidBanRecord(true,0,std::numeric_limits<double>::quiet_NaN(),TEXT("Reason"),TEXT("Host")));
    CHECK(!ValidBanRecord(true,0,100,FString::ChrN(201,'x'),TEXT("Host")));
    CHECK(!ValidBanRecord(true,0,100,TEXT("Reason"),FString::ChrN(25,'x')));
    CHECK(!ValidBanRecord(true,0,100,TEXT("Reason\nInjected"),TEXT("Host")));
    CHECK(!ValidBanRecord(true,0,100,TEXT(" Reason "),TEXT("Host")));
    CHECK(Help().Contains(TEXT("bots excluded")));CHECK(Help().Contains(TEXT("shutdown confirm")));CHECK(Help().Contains(TEXT("tempban")));
}
