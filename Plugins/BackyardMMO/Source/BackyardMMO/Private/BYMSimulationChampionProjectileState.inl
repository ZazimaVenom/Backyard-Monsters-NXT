struct FChampionProjectile
{
    FString Id, Source, Target;
    bool bDefending = false, bBuilding = false;
    FVector2D ScreenPosition = FVector2D::ZeroVector, ScreenVelocity = FVector2D::ZeroVector, TargetPoint = FVector2D::ZeroVector;
    double Damage = 0, CreatedAt = 0;
    int32 Frame = 4;
};
