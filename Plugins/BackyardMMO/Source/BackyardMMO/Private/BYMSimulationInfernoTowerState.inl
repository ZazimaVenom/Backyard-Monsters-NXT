struct FInfernoTowerState
{
    FString Target;
    int32 Level=0, FireTicks=0, Frame=0, AnimationFrame=0;
    bool bWindup=false;
    double Accumulator=0, WindupStartedAt=0;
};
struct FInfernoTowerProjectile
{
    FString Id, Source, Target;
    int32 Type=0, Frame=4;
    FVector2D Position=FVector2D::ZeroVector, Velocity=FVector2D::ZeroVector;
    double Damage=0, Speed=1, Splash=0, CreatedAt=0;
};
