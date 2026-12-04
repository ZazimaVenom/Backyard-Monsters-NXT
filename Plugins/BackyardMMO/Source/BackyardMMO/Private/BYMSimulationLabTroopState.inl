// Optional captured Lab effects; ordinary monster research is independent.
int32 LabLevel = 0, LabComponentTicks = 0, LabSearchTicks = 0, BlinkPoints = 0;
int32 VenomStacks = 0, VenomTicks = 0;
double BlinkDistancePixels = 0, CloakRevealAt = 0, VenomInitialDamage = 0, VenomStartedAt = 0, WormRechargedAt = 0, AirburstAt = 0, LabSpinDegrees = 0;
double VenomMultiplier = 1, VenomMapBonus = 1;
bool bCloaked = false, bLabDeathHandled = false, bAirburstResolved = false, bLabDefending = false;
FVector2D BlinkDestination = FVector2D::ZeroVector;
FString VenomSource, WormLastTarget, AirburstTarget;
