#include "BYMAccountSaveGame.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "BYMPassword.h"
#include "BYMHostAdmin.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMNativeAccountSaveTest, "BackyardMMO.Persistence.NativeAccountSaveGame",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBYMNativeAccountSaveTest::RunTest(const FString& Parameters)
{
    UBYMAccountSaveGame* AccountSave = NewObject<UBYMAccountSaveGame>();
    FBYMAccountSaveRecord Record;
    Record.Id = TEXT("d119e877-512b-4796-8c7d-93c7fc17fa02");
    Record.Username = TEXT("NativeSaveTest");
    FString Error;
    if (!TestTrue(TEXT("Hash fixture password"), BYMPassword::CreatePasswordHash(TEXT("native-save-fixture-password"), Record.Iterations, Record.Salt, Record.PasswordHash, Error))) return false;
    TestFalse(TEXT("Missing schema-1 ban properties default to unbanned"), Record.bBanned);
    TestEqual(TEXT("Missing schema-1 expiry defaults to zero"), Record.BanUntilUnix, 0.0);
    TestTrue(TEXT("Schema-1 defaults are accepted"), BYMHostAdmin::ValidBanRecord(Record.bBanned, Record.BanUntilUnix, Record.BannedAtUnix, Record.BanReason, Record.BannedBy));
    Record.bBanned = true;
    Record.BannedAtUnix = 1800000000.0;
    Record.BanUntilUnix = 1800003600.0;
    Record.BanReason = TEXT("Native moderation roundtrip");
    Record.BannedBy = TEXT("HostFixture");
    AccountSave->Accounts.Add(Record);

    TArray<uint8> Bytes;
    if (!TestTrue(TEXT("Serialize using Unreal's native SaveGame archive"), UGameplayStatics::SaveGameToMemory(AccountSave, Bytes))) return false;
    TestTrue(TEXT("Unreal SaveGame header exists"), Bytes.Num() > 4);
    if (Bytes.Num() >= 4)
    {
        TestTrue(TEXT("Native GVAS file magic, not JSON with a changed extension"),
            Bytes[0] == 'G' && Bytes[1] == 'V' && Bytes[2] == 'A' && Bytes[3] == 'S');
    }
    UBYMAccountSaveGame* Loaded = Cast<UBYMAccountSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
    if (!TestNotNull(TEXT("Native loader restores the custom account SaveGame class"), Loaded)) return false;
    TestEqual(TEXT("Save schema survives native serialization"), Loaded->SchemaVersion, 2);
    if (!TestEqual(TEXT("Exactly one typed account record is restored"), Loaded->Accounts.Num(), 1)) return false;
    const FBYMAccountSaveRecord& Restored = Loaded->Accounts[0];
    TestEqual(TEXT("Account ID remains stable"), Restored.Id, Record.Id);
    TestEqual(TEXT("Username remains stable"), Restored.Username, Record.Username);
    TestEqual(TEXT("Password work factor remains stable"), Restored.Iterations, Record.Iterations);
    TestTrue(TEXT("Ban flag survives native SaveGame"), Restored.bBanned);
    TestEqual(TEXT("Ban expiry survives native SaveGame"), Restored.BanUntilUnix, Record.BanUntilUnix);
    TestEqual(TEXT("Ban start survives native SaveGame"), Restored.BannedAtUnix, Record.BannedAtUnix);
    TestEqual(TEXT("Ban reason survives native SaveGame"), Restored.BanReason, Record.BanReason);
    TestEqual(TEXT("Ban issuer survives native SaveGame"), Restored.BannedBy, Record.BannedBy);
    TestTrue(TEXT("Restored active ban rejects admission"), BYMHostAdmin::IsBanned(Restored.bBanned, Restored.BanUntilUnix, 1800000300.0));
    TestFalse(TEXT("Restored temporary ban expires exactly on its boundary"), BYMHostAdmin::IsBanned(Restored.bBanned, Restored.BanUntilUnix, 1800003600.0));
    TestTrue(TEXT("Correct password still verifies after native account save/load"),
        BYMPassword::VerifyPassword(TEXT("native-save-fixture-password"), Restored.Salt, Restored.PasswordHash, Restored.Iterations));
    TestFalse(TEXT("Different password cannot authenticate the restored account"),
        BYMPassword::VerifyPassword(TEXT("different-fixture-password"), Restored.Salt, Restored.PasswordHash, Restored.Iterations));
    return true;
}
#endif
