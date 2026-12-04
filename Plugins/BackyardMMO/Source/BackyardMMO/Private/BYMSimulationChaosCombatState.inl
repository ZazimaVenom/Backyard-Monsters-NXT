struct FChaosJar
{
    FString Building;
    double HP=0, BreakAt=0;
    int32 BreakFrame=0;
};
struct FChaosProjectile
{
    FString Id, Source;
    FVector2D Position=FVector2D::ZeroVector, Velocity=FVector2D::ZeroVector;
    double Damage=0, Speed=10, CreatedAt=0;
    int32 Frame=4;
};
struct FChaosAerialState
{
    int32 Level=0,Frame=0,FireTicks=0,Shots=0;
    bool bBurst=false;
    double Accumulator=0;
};
struct FChaosBattle
{
    FString Id, Type, StockId, Target;
    int32 Level=0, Revision=0;
    bool bFinished=false, bExploded=false;
    FVector2D Position=FVector2D::ZeroVector;
    double StartedAt=0, FinishedAt=0, HP=0, Multiplier=1, Accumulator=0, Elapsed=0;
    int64 LootCap=0, Looted=0, LootProduced=0, Loot[4]={0,0,0,0}, Debited[4]={0,0,0,0};
    uint32 Seed=1;
    TArray<FChaosJar> Jars;
    TArray<FChaosProjectile> Projectiles;
    TSet<FString> HoseTowers;
    TSet<FString> Lured;
    TMap<FString,FChaosAerialState> AerialTowers;
};
