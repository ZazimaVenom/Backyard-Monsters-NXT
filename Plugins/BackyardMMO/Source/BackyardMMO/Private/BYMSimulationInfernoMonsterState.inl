// Original Inferno monster movement/component clocks; retained only on the host.
int32 InfernoFrame = 0, InfernoSearchTicks = 150, InfernoTargetGroup = 0;
double InfernoClock = 0, InfernoJumpRemaining = 0, InfernoEmergeRemaining = 0, InfernoKingWait = 0;
double InfernoFlightLift = 76, InfernoFlightAltitude = 40;
bool bInfernoBurrowed = false, bInfernoLowFlight = false, bInfernoDeathHandled = false, bInfernoDefenseBurrow = true;
FString InfernoKingTarget;
FString InfernoWaypointTarget;
FVector2D InfernoWaypoint = FVector2D::ZeroVector;
