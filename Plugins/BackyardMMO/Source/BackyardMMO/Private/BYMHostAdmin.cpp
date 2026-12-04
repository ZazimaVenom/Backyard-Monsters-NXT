#include "BYMHostAdmin.h"

namespace BYMHostAdmin
{
    bool Parse(const FString& Text, FCommand& Out, FString& Error)
    {
        Out = FCommand(); Error.Reset();
        if (Text.IsEmpty() || Text.Len() > MaximumCommandCharacters)
        { Error = TEXT("Enter one command of at most 512 characters. Type help for commands."); return false; }
        FString Token;
        bool bQuoted = false, bStarted = false, bClosedQuote = false;
        TArray<FString> Tokens;
        for (int32 Index = 0; Index < Text.Len(); ++Index)
        {
            const TCHAR Character = Text[Index];
            if (Character < 32 || (Character >= 127 && Character < 160) || Character == 0x2028 || Character == 0x2029)
            { Error = TEXT("Commands must be a single line without control characters."); return false; }
            if (Character == TEXT('"'))
            {
                if (bQuoted) { bQuoted = false; bClosedQuote = true; }
                else if (bStarted) { Error = TEXT("Quote an entire argument, not part of a word."); return false; }
                else { bQuoted = true; bStarted = true; }
                continue;
            }
            if (!bQuoted && Character == TEXT(' '))
            {
                if (bStarted) { Tokens.Add(Token); Token.Reset(); bStarted = false; bClosedQuote = false; }
                continue;
            }
            if (bClosedQuote) { Error = TEXT("Separate quoted arguments with a space."); return false; }
            Token.AppendChar(Character); bStarted = true;
        }
        if (bQuoted) { Error = TEXT("Close the quotation mark before running the command."); return false; }
        if (bStarted) Tokens.Add(Token);
        if (Tokens.IsEmpty() || Tokens[0].IsEmpty()) { Error = TEXT("Type help for available commands."); return false; }
        Out.Verb = Tokens[0].ToLower();
        for (int32 Index = 1; Index < Tokens.Num(); ++Index) Out.Arguments.Add(Tokens[Index]);
        const int32 Count = Out.Arguments.Num();
        bool bValid = false;
        if (Out.Verb == TEXT("help") || Out.Verb == TEXT("status") || Out.Verb == TEXT("players")
            || Out.Verb == TEXT("save") || Out.Verb == TEXT("lock") || Out.Verb == TEXT("unlock")) bValid = Count == 0;
        else if (Out.Verb == TEXT("accounts")) bValid = Count <= 2;
        else if (Out.Verb == TEXT("bans")) bValid = Count <= 1;
        else if (Out.Verb == TEXT("account") || Out.Verb == TEXT("unban")) bValid = Count == 1;
        else if (Out.Verb == TEXT("giveshiny") || Out.Verb == TEXT("giveresources")
            || Out.Verb == TEXT("givexp") || Out.Verb == TEXT("giverp")) bValid = Count == 2;
        else if (Out.Verb == TEXT("giveresource") || Out.Verb == TEXT("givemonster")) bValid = Count == 3;
        else if (Out.Verb == TEXT("kick") || Out.Verb == TEXT("ban")) bValid = Count >= 1;
        else if (Out.Verb == TEXT("tempban")) bValid = Count >= 2;
        else if (Out.Verb == TEXT("announce")) bValid = Count >= 1;
        else if (Out.Verb == TEXT("shutdown")) bValid = Count == 1 && Out.Arguments[0] == TEXT("confirm");
        else { Error = TEXT("Unknown command. Type help for the supported server commands."); return false; }
        if (!bValid) { Error = TEXT("Incorrect arguments. Type help for command syntax. To stop the host, type shutdown confirm."); return false; }
        for (const FString& Argument : Out.Arguments)
            if (Argument.TrimStartAndEnd().IsEmpty()) { Error = TEXT("Arguments cannot be empty."); return false; }
        return true;
    }

    bool PositiveInteger(const FString& Text, int32 Maximum, int32& Out)
    {
        Out = 0;
        if (Text.IsEmpty() || Text.Len() > 10 || Maximum < 1) return false;
        int64 Number = 0;
        for (TCHAR Character : Text)
        {
            if (Character < TEXT('0') || Character > TEXT('9')) return false;
            Number = Number * 10 + Character - TEXT('0');
            if (Number > Maximum) return false;
        }
        if (Number < 1) return false;
        Out = static_cast<int32>(Number); return true;
    }

    FString JoinArguments(const FCommand& Command, int32 Start)
    {
        FString Result;
        for (int32 Index = FMath::Max(0, Start); Index < Command.Arguments.Num(); ++Index)
        { if (!Result.IsEmpty()) Result += TEXT(" "); Result += Command.Arguments[Index]; }
        return Result;
    }

    FString CleanText(const FString& Text, int32 Maximum)
    {
        FString Result;
        for (TCHAR Character : Text)
        {
            if (Result.Len() >= FMath::Max(0, Maximum)) break;
            if (Character >= 32 && !(Character >= 127 && Character < 160) && Character != 0x2028 && Character != 0x2029) Result.AppendChar(Character);
            else Result.AppendChar(TEXT(' '));
        }
        return Result.TrimStartAndEnd();
    }

    bool IsBanned(bool bBanned, double UntilUnix, double NowUnix)
    { return bBanned && (UntilUnix == 0 || UntilUnix > NowUnix); }

    bool ValidBanRecord(bool bBanned, double UntilUnix, double AtUnix, const FString& Reason, const FString& By)
    {
        if (!FMath::IsFinite(UntilUnix) || !FMath::IsFinite(AtUnix) || UntilUnix < 0 || AtUnix < 0
            || UntilUnix > 253402300799.0 || AtUnix > 253402300799.0
            || UntilUnix != FMath::FloorToDouble(UntilUnix) || AtUnix != FMath::FloorToDouble(AtUnix)
            || Reason.Len() > MaximumReasonCharacters || By.Len() > 24
            || CleanText(Reason, MaximumReasonCharacters) != Reason || CleanText(By, 24) != By) return false;
        if (!bBanned) return UntilUnix == 0 && AtUnix == 0 && Reason.IsEmpty() && By.IsEmpty();
        return AtUnix > 0 && (UntilUnix == 0 || UntilUnix > AtUnix) && !Reason.IsEmpty() && !By.IsEmpty();
    }

    FString Help()
    {
        return TEXT("help — show commands\nstatus — live host status\nplayers — authenticated online players (host included; bots excluded)\n")
            TEXT("accounts [search] [page] — list 25 accounts; use accounts * 2 for page 2\naccount <username> — account and ban status\nbans [page] — active bans\n")
            TEXT("kick <username> [reason] — disconnect a remote player\nban <username> [reason] — permanent account ban\n")
            TEXT("tempban <username> <minutes> [reason] — ban for 1–525600 minutes\nunban <username> — clear a ban\n")
            TEXT("giveshiny <username> <amount> — grant Shiny\ngiveresource <username> <twigs|pebbles|putty|goo> <amount> — grant one resource\n")
            TEXT("giveresources <username> <amount> — grant that amount of each of all four resources\ngivemonster <username> <C1–C16> <count> — grant unlocked monsters into free Housing (Vorg needs earned availability)\n")
            TEXT("givexp <username> <amount> — grant earned player experience\ngiverp <username> <amount> — grant ranking points\n")
            TEXT("Grants: positive whole amounts up to 1000000000; exact online/offline accounts, including the host. Entire grants must fit existing storage/Housing/save limits. Each success is saved immediately.\n")
            TEXT("save — commit the current world now\nannounce <message> — message online players (200 characters)\n")
            TEXT("lock / unlock — close/reopen remote sign-ins for this host session\nshutdown confirm — save, stop hosting and return to the main menu\n")
            TEXT("Account names are case-insensitive. Reasons may be quoted. Host accounts cannot be kicked or banned. No shell or Unreal console commands are executed.");
    }
}
