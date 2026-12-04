struct FLabProjectile
{
    FString Id, Source, Target, PreviousTarget, Kind;
    bool bDefending = false, bBuilding = false;
    FVector2D ScreenPosition = FVector2D::ZeroVector, ScreenVelocity = FVector2D::ZeroVector, TargetPoint = FVector2D::ZeroVector;
    double Multiplier = 1, MapBonus = 1;
    double CreatedAt = 0, Damage = 0, Distance = 0, MaxSpeed = 10;
    int32 Frame = 4, Bounces = 0;
};
