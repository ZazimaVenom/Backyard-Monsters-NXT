// Host-only launch snapshots, at most one salvo per resource family.
struct FCatapultTarget
{
    FString Id;
    FVector2D Position=FVector2D::ZeroVector;
    double Damage=0; // Captured base weapon DPP, before live target modifiers.
};
struct FCatapultSalvo
{
    FString Id, Item;
    FVector2D Position=FVector2D::ZeroVector;
    uint32 Seed=1;
    double LaunchedAt=0, Multiplier=1;
    int32 Processed=0;
    TArray<int32> Order;
    TArray<FCatapultTarget> Targets;
};
