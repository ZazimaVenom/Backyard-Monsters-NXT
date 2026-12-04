bool TickInfernoTower(FBattle& Battle,FYard& Yard,FBuilding& Building,double Step);
void TickInfernoTowerProjectiles(FBattle& Battle,FYard& Yard,double Step);
void FireInfernoTower(FBattle& Battle,FYard& Yard,FBuilding& Building,FTroop* Target,bool bQuakeImpact);
void WriteInfernoTowerCombat(const FBattle& Battle,const FObject& Out,bool bSave) const;
bool ReadInfernoTowerCombat(FBattle& Battle,const FObject& In,FString& Error) const;
