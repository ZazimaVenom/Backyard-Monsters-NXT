// Host-derived population policy. None of these sets comes from client input.
TSet<FString> BeginnerRivals, PendingBeginnerRivals;
int32 BeginnerPopulation = -1, BeginnerPercent = -1;
double BeginnerMigrationCheckAt = 0.;
bool IsBeginnerRival(const FYard& Y) const
{ return Y.bBot && Y.BeginnerVersion == 1 && BeginnerRivals.Contains(Y.Id) && !PendingBeginnerRivals.Contains(Y.Id); }
int64 BeginnerBaseValue() const;
bool ValidBeginnerProfile(const FYard& Y) const;
bool BeginnerMigrationBusy(const FString& Id) const;
void NormalizeBeginnerRival(FYard& Y);
void RefreshBeginnerRivals(bool bForce);
void FinishPendingBeginnerMigrations();
FString BeginnerCommandReason(const FYard& Y, const FString& Op, const FObject& Params) const;
void BeginnerBotAction(FYard& Y);
