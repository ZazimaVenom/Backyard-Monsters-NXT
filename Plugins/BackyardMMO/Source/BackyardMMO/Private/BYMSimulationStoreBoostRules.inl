namespace BYMStoreBoostRules
{
    const TCHAR* Codes[] = {TEXT("PRO1"),TEXT("PRO2"),TEXT("PRO3"),TEXT("MOD"),TEXT("MDOD"),TEXT("MSOD"),TEXT("TOD"),TEXT("BST")};
    constexpr int32 Prices[] = {32,250,1100,500,500,500,600,225};
    constexpr double Durations[] = {86400.,604800.,2419200.,84600.,86400.,86400.,86400.,604800.};
    constexpr double Multipliers[] = {1.,1.,1.,1.25,.7,1.5,1.25,.8};
    int32 Index(const FString& Code) { for (int32 I=0; I<8; ++I) if (Code == Codes[I]) return I; return INDEX_NONE; }
}
