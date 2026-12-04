// Original QUESTS.Check/CollectB/CollectSpecial and UI_MISSIONMENU prerequisite rules.
bool FBYMSimulation::FImpl::LoadMissionRules(FString& Error)
{
    const auto Plugin=IPluginManager::Get().FindPlugin(TEXT("BackyardMMO"));FString Text;FObject Root;
    auto Fail=[&](const TCHAR* Detail){Error=FString(TEXT("Original mission rules are invalid: "))+Detail;return false;};
    if(!Plugin||!FFileHelper::LoadFileToString(Text,*FPaths::Combine(Plugin->GetContentDir(),TEXT("Data/missions-rules.json")))||!Decode(Text,Root))return Fail(TEXT("missing data"));
    int32 Schema=0;const FArray* Entries=nullptr;
    if(!Integer(Root,TEXT("schema"),1,1,Schema)||!Root->TryGetArrayField(TEXT("missions"),Entries)||!Entries||Entries->Num()!=58)return Fail(TEXT("schema or mission count"));
    TArray<FString> Expected{TEXT("WM1"),TEXT("WM2"),TEXT("WM3"),TEXT("WM4"),TEXT("C51"),TEXT("U1"),TEXT("T1"),TEXT("CR3"),TEXT("C18"),TEXT("C17"),TEXT("CR2"),TEXT("S1"),TEXT("M1"),TEXT("CR1"),TEXT("C3"),TEXT("C13"),TEXT("T2"),TEXT("T3"),TEXT("C9"),TEXT("C10"),TEXT("C11"),TEXT("C12"),TEXT("S2"),TEXT("C4"),TEXT("M4"),TEXT("C5"),TEXT("C6"),TEXT("C7"),TEXT("C14"),TEXT("S3"),TEXT("S4"),TEXT("S5"),TEXT("M2"),TEXT("M5"),TEXT("M6"),TEXT("M3"),TEXT("BK1"),TEXT("BK2"),TEXT("BK3"),TEXT("BK4"),TEXT("C15"),TEXT("C16"),TEXT("UC2"),TEXT("UC3"),TEXT("UC4"),TEXT("UC5"),TEXT("UC6"),TEXT("UC7"),TEXT("UC8"),TEXT("UC9"),TEXT("UC10"),TEXT("UC11"),TEXT("UC12"),TEXT("UC13"),TEXT("BL1"),TEXT("BL2"),TEXT("BL3"),TEXT("BL4")};
    const TArray<FString> InfernoExpected{TEXT("IT1"),TEXT("ICR3"),TEXT("ICR2"),TEXT("IC3"),TEXT("IT2"),TEXT("IC13"),TEXT("ICR1"),TEXT("IUC2"),TEXT("IUC3"),TEXT("IC9"),TEXT("IC10"),TEXT("IC11"),TEXT("IC12"),TEXT("IBK1"),TEXT("IC4"),TEXT("IC5"),TEXT("IC6"),TEXT("IC7"),TEXT("IC14"),TEXT("IC17"),TEXT("IUC5"),TEXT("IUC6"),TEXT("IT3"),TEXT("IQT1"),TEXT("IBK2"),TEXT("IC15"),TEXT("IUT3"),TEXT("IQT3"),TEXT("IC16"),TEXT("IBK3"),TEXT("IBK4")};
    FArray AllEntries=*Entries;FObject InfernoRoot;const FArray* InfernoEntries=nullptr;
    if(!FFileHelper::LoadFileToString(Text,*FPaths::Combine(Plugin->GetContentDir(),TEXT("Data/inferno-missions-rules.json")))||!Decode(Text,InfernoRoot)
        ||!Integer(InfernoRoot,TEXT("schema"),1,1,Schema)||Str(InfernoRoot,TEXT("resourceDomain"))!=TEXT("inferno")
        ||!InfernoRoot->TryGetArrayField(TEXT("missions"),InfernoEntries)||!InfernoEntries||InfernoEntries->Num()!=31)return Fail(TEXT("Inferno schema or mission count"));
    for(const auto& Entry:*InfernoEntries)
    {if(!Entry||Entry->Type!=EJson::Object||!InfernoExpected.Contains(Str(Entry->AsObject(),TEXT("id")))||Str(Entry->AsObject(),TEXT("resourceDomain"))!=TEXT("inferno"))return Fail(TEXT("Inferno identity or domain"));AllEntries.Add(Entry);}
    for(const FString& Identity:InfernoExpected)Expected.Add(Identity);
    const TArray<FString> ChaosExpected{TEXT("SW4"),TEXT("SW5"),TEXT("SW6"),TEXT("SW7"),TEXT("SW8"),TEXT("SW9"),TEXT("SW10"),TEXT("SW11"),TEXT("SW12")};
    const TCHAR* ChaosTypes[3]={TEXT("decoy"),TEXT("vacuum"),TEXT("jars")};
    FObject ChaosRoot;const FArray* ChaosEntries=nullptr;
    if(!FFileHelper::LoadFileToString(Text,*FPaths::Combine(Plugin->GetContentDir(),TEXT("Data/chaos-missions-rules.json")))||!Decode(Text,ChaosRoot)
        ||!Integer(ChaosRoot,TEXT("schema"),1,1,Schema)||Str(ChaosRoot,TEXT("resourceDomain"))!=TEXT("surface")
        ||!ChaosRoot->TryGetArrayField(TEXT("missions"),ChaosEntries)||!ChaosEntries||ChaosEntries->Num()!=9)return Fail(TEXT("Chaos schema or mission count"));
    for(const auto& Entry:*ChaosEntries)
    {if(!Entry||Entry->Type!=EJson::Object||!ChaosExpected.Contains(Str(Entry->AsObject(),TEXT("id")))||Str(Entry->AsObject(),TEXT("resourceDomain"))!=TEXT("surface"))return Fail(TEXT("Chaos identity or domain"));AllEntries.Add(Entry);}
    for(const FString& Identity:ChaosExpected)Expected.Add(Identity);
    for(const TCHAR* Key:{TEXT("blvl"),TEXT("brlvl"),TEXT("singleclickbank"),TEXT("mushroomspicked"),TEXT("goldmushroomspicked"),TEXT("monstersblended"),TEXT("monstersblendedgoo"),TEXT("destroy_tribe1"),TEXT("destroy_tribe2"),TEXT("destroy_tribe3"),TEXT("destroy_tribe4")})MissionStatKeys.Add(Key);
    for(const auto& Building:Buildings)MissionStatKeys.Add(TEXT("b")+FString::FromInt(Building.Key)+TEXT("lvl"));
    for(const auto& Building:InfernoBuildings)MissionStatKeys.Add(TEXT("b")+FString::FromInt(Building.Key)+TEXT("lvl"));
    for(const auto& Value:AllEntries)
    {
        if(!Value||Value->Type!=EJson::Object)return Fail(TEXT("mission object"));
        const FObject O=Value->AsObject(),Rules=Child(O,TEXT("rules")),Rewards=Child(O,TEXT("rewards"));FMissionDefinition D;D.Id=Str(O,TEXT("id"));D.bInferno=InfernoExpected.Contains(D.Id);
        if(!Expected.Contains(D.Id)||MissionIndices.Contains(D.Id)||!Integer(O,TEXT("order"),0,1000,D.Order)||!Rules||Rules->Values.IsEmpty()||Rules->Values.Num()>10||!Rewards)return Fail(TEXT("identity or rules"));
        const int32 ChaosIndex=ChaosExpected.Find(D.Id);
        if(ChaosIndex!=INDEX_NONE)
        {
            D.WeaponType=ChaosTypes[ChaosIndex%3];const int32 RequiredLevel=ChaosIndex<3?1:(ChaosIndex<6?5:10);
            const FString Rule=TEXT("siege_")+D.WeaponType+TEXT("_level");int32 Count=0;
            if(D.Order!=59+ChaosIndex||Rules->Values.Num()!=1||!Integer(Rules,*Rule,RequiredLevel,RequiredLevel,D.WeaponLevel)
                ||Str(Rewards,TEXT("weaponType"))!=D.WeaponType||!Integer(Rewards,TEXT("weaponCount"),1,1,Count))return Fail(TEXT("original Chaos reward or milestone"));
        }
        else if(Rewards->HasField(TEXT("weaponType"))||Rewards->HasField(TEXT("weaponCount")))return Fail(TEXT("unexpected Chaos reward"));
        for(const TPair<FString,TSharedPtr<FJsonValue>>& Rule:Rules->Values)
        {
            if(ChaosIndex!=INDEX_NONE)continue;
            else if(Rule.Key==TEXT("UNLOCK"))
            {D.Unlock=Str(Rules,TEXT("UNLOCK"));if(!IsOperationalMonster(D.Unlock)||!Monsters.Contains(D.Unlock)||D.Unlock.StartsWith(TEXT("IC"))!=D.bInferno)return Fail(TEXT("unlock rule"));}
            else
            {int32 Amount=0;if(!MissionStatKeys.Contains(Rule.Key)||!Integer(Rules,*Rule.Key,1,1000000000,Amount))return Fail(TEXT("stat rule"));D.Rules.Add(Rule.Key,Amount);}
        }
        const FArray* Prereq=nullptr;if(!O->TryGetArrayField(TEXT("prereq"),Prereq)||!Prereq||Prereq->Num()>10)return Fail(TEXT("prerequisite list"));
        for(const auto& P:*Prereq)
        {if(!P||P->Type!=EJson::String||!Expected.Contains(P->AsString())||P->AsString()==D.Id||InfernoExpected.Contains(P->AsString())!=D.bInferno||D.Prerequisites.Contains(P->AsString()))return Fail(TEXT("prerequisite identity"));D.Prerequisites.Add(P->AsString());}
        if(ChaosIndex!=INDEX_NONE&&(D.Prerequisites.Num()!=1||D.Prerequisites[0]!=(ChaosIndex<3?FString(TEXT("C16")):ChaosExpected[ChaosIndex-3])))return Fail(TEXT("original Chaos prerequisite"));
        for(int32 Index=0;Index<4;++Index){int32 Amount=0;if(!Integer(Rewards,Resources[Index],0,1000000000,Amount))return Fail(TEXT("resource reward"));D.Reward[Index]=Amount;}
        int32 Shiny=0;if(!Integer(Rewards,TEXT("shiny"),0,0,Shiny)||!Integer(Rewards,TEXT("monsterCount"),0,100,D.MonsterCount))return Fail(TEXT("unsupported reward"));
        D.MonsterType=Str(Rewards,TEXT("monsterType"));
        if((D.MonsterCount>0&&(!Monsters.Contains(D.MonsterType)||!IsOperationalMonster(D.MonsterType)||D.MonsterType.StartsWith(TEXT("IC"))!=D.bInferno))||(D.MonsterCount==0&&!D.MonsterType.IsEmpty()))return Fail(TEXT("monster reward"));
        if(ChaosIndex!=INDEX_NONE&&(D.MonsterCount!=0||D.Reward[0]!=0||D.Reward[1]!=0||D.Reward[2]!=0||D.Reward[3]!=0))return Fail(TEXT("Chaos quests grant only one weapon"));
        MissionIndices.Add(D.Id,Missions.Num());Missions.Add(MoveTemp(D));
    }
    // Detect cycles without recursion; no claimed dependency may become unreachable.
    TSet<FString> Resolved;
    for(int32 Pass=0;Pass<Missions.Num();++Pass)for(const auto& D:Missions)
    {bool Ready=true;for(const FString& P:D.Prerequisites)if(!Resolved.Contains(P))Ready=false;if(Ready)Resolved.Add(D.Id);}
    if(Resolved.Num()!=Missions.Num())return Fail(TEXT("cyclic prerequisites"));
    Missions.Sort([](const FMissionDefinition& A,const FMissionDefinition& B){return A.Order==B.Order?A.Id<B.Id:A.Order<B.Order;});
    MissionIndices.Empty();for(int32 I=0;I<Missions.Num();++I)MissionIndices.Add(Missions[I].Id,I);
    return true;
}
int32 FBYMSimulation::FImpl::OwnedMonsterLevel(const FYard& Y,const FString& Type) const
{return FMath::Max(MonsterLevel(Y,Type),Y.MissionGiftTotals.FindRef(Type)>0?1:0);}
bool FBYMSimulation::FImpl::MissionRequirementsMet(const FYard& Y,const FMissionDefinition& D) const
{
    if(D.bInferno!=Y.bInferno)return false;
    if(!D.Unlock.IsEmpty()&&MonsterLevel(Y,D.Unlock)<1)return false;
    if(!D.WeaponType.IsEmpty()&&ChaosLevel(Y,D.WeaponType)<D.WeaponLevel)return false;
    for(const auto& Rule:D.Rules)if(Y.MissionStats.FindRef(Rule.Key)<Rule.Value)return false;
    return true;
}
bool FBYMSimulation::FImpl::MissionVisible(const FYard& Y,const FMissionDefinition& D) const
{
    if(D.bInferno!=Y.bInferno||Y.MissionStates.FindRef(D.Id)==2)return false;
    for(const FString& Id:D.Prerequisites)if(Y.MissionStates.FindRef(Id)!=2)return false;
    return true;
}
void FBYMSimulation::FImpl::RefreshMissions(FYard& Y) const
{
    if(!Y.bMissionsDirty||IsMapSite(Y.Id)||(Y.bInferno&&!Y.Id.StartsWith(TEXT("inferno:"))))return;
    auto Retain=[&](const FString& Key,int64 Value){int64& Existing=Y.MissionStats.FindOrAdd(Key);Existing=FMath::Max(Existing,Value);};
    for(const FBuilding& B:Y.Buildings)if(B.Level>0)
    {Retain(TEXT("blvl"),B.Level);Retain(TEXT("b")+FString::FromInt(B.Type)+TEXT("lvl"),B.Level);if(B.Type>=1&&B.Type<=4)Retain(TEXT("brlvl"),B.Level);}
    Retain(TEXT("mushroomspicked"),Y.MushroomsPicked);Retain(TEXT("goldmushroomspicked"),Y.GoldenMushroomsPicked);
    for(const auto& D:Missions)if(Y.MissionStates.FindRef(D.Id)==0&&MissionRequirementsMet(Y,D))Y.MissionStates.Add(D.Id,1);
    Y.bMissionsDirty=false;
}
void FBYMSimulation::FImpl::RecordMissionBank(FYard& Y,double Attempted) const
{
    if(Y.bInferno&&!Y.Id.StartsWith(TEXT("inferno:")))return;
    const int64 Value=static_cast<int64>(FMath::Clamp(std::floor(Attempted),0.,ResourceLimit));
    if(Value>Y.MissionStats.FindRef(TEXT("singleclickbank")))
    {Y.MissionStats.Add(TEXT("singleclickbank"),Value);Y.bMissionsDirty=true;}
}
void FBYMSimulation::FImpl::RecordMissionJuice(FYard& Y,const TMap<FString,int32>& Counts) const
{
    if(Y.bInferno)return;
    for(const auto& Pair:Counts)
    {
        const FMonsterDef* D=Monsters.Find(Pair.Key);if(!D)continue;
        int64& Count=Y.MissionStats.FindOrAdd(TEXT("monstersblended"));Count=BYMExperience::Add(Count,Pair.Value);
        int64& Goo=Y.MissionStats.FindOrAdd(TEXT("monstersblendedgoo"));
        Goo=BYMExperience::Add(Goo,((MonsterStats(Y,*D).Goo*7+9)/10)*Pair.Value);
    }
    Y.bMissionsDirty=true;RefreshMissions(Y);
}
FString FBYMSimulation::FImpl::MissionWeaponReason(const FYard& Y,const FMissionDefinition& D) const
{
    if(D.WeaponType.IsEmpty())return FString();
    if(Y.bInferno||IsMapSite(Y.Id)||IsBeginnerRival(Y))return TEXT("Chaos weapon rewards belong to an eligible surface backyard.");
    if(InfernoAccountBusy(Y.Id))return TEXT("Collect the Chaos weapon after all of your account's battles finish.");
    if(!InfernoUnlocked(Y)||UnderHallLevel(Y)<1||ChaosLevel(Y,D.WeaponType)<D.WeaponLevel)return TEXT("Complete the original Chaos weapon research first.");
    const FBuilding* Factory=ChaosBuilding(Y,false);
    if(!Factory||HasWork(*Factory))return TEXT("Complete a Chaos Factory to receive this weapon.");
    if(!Y.ChaosProduction.Type.IsEmpty())return TEXT("Finish or cancel the current Factory production before collecting this weapon.");
    if(!Y.ChaosStock.IsEmpty())return TEXT("Use your stocked Chaos weapon in an invasion before collecting this reward.");
    if(Y.ChaosRevision>=1000000000)return TEXT("This yard cannot accept another Chaos action.");
    // Original QUESTS.CollectB checks Factory existence, production and stock.
    // Damaged completed factories and unrelated Lab research do not block gifts.
    return FString();
}
FObject FBYMSimulation::FImpl::MissionQuote(const FYard& Y,const FMissionDefinition& D) const
{
    FObject O=Obj();const int32 State=Y.MissionStates.FindRef(D.Id);int64 Nominal=0;
    for(const int64 Reward:D.Reward)Nominal+=Reward;
    const FMonsterDef* Monster=Monsters.Find(D.MonsterType);int32 Accepted=0,HousingEach=0,Level=0;
    if(Monster&&D.MonsterCount>0)
    {
        const FMonsterStats& S=MonsterStats(Y,*Monster);HousingEach=S.Housing;Level=FMath::Max(1,MonsterLevel(Y,D.MonsterType));
        Accepted=FMath::Min(D.MonsterCount,FMath::Max(0,Housing(Y)-UsedHousing(Y))/HousingEach);
        Nominal+=S.Goo*D.MonsterCount;
    }
    const int64 XP=(Nominal+49)/50;FString Reason;
    if(!MissionVisible(Y,D))Reason=State==2?TEXT("This mission has already been collected."):TEXT("Collect the prerequisite mission first.");
    else if(State!=1)Reason=TEXT("Complete this mission before collecting its reward.");
    else if(Busy(Y.Id))Reason=TEXT("Collect missions after the current battle.");
    for(int32 I=0;I<4&&Reason.IsEmpty();++I)if(Y.Resource[I]>static_cast<int64>(ResourceLimit)-D.Reward[I])Reason=TEXT("Spend resources before collecting: this reward exceeds the host's numeric wallet limit.");
    if(Reason.IsEmpty()&&Monster&&Y.Army.FindRef(D.MonsterType)>100000-Accepted)Reason=TEXT("This reward exceeds the host's monster count limit.");
    const FString WeaponReason=MissionWeaponReason(Y,D);
    if(Reason.IsEmpty()&&!WeaponReason.IsEmpty())Reason=WeaponReason;
    FString Token=Y.Id+TEXT("|")+D.Id+TEXT("|")+FString::FromInt(State)+TEXT("|")+FString::FromInt(Level)+TEXT("|")+FString::FromInt(Accepted)
        +TEXT("|")+FString::FromInt(Housing(Y))+TEXT("|")+FString::FromInt(UsedHousing(Y))+TEXT("|")+FString::Printf(TEXT("%lld"),static_cast<long long>(XP));
    for(const FString& P:D.Prerequisites)Token+=TEXT("|")+P+TEXT(":")+FString::FromInt(Y.MissionStates.FindRef(P));
    if(!D.WeaponType.IsEmpty())
    {
        const FBuilding* Factory=ChaosBuilding(Y,false);const FBuilding* Lab=ChaosBuilding(Y,true);const int32 WeaponLevel=ChaosLevel(Y,D.WeaponType);
        Token+=TEXT("|chaos|")+D.WeaponType+TEXT("|")+FString::FromInt(WeaponLevel)+TEXT("|")+FString::FromInt(Y.ChaosRevision)
            +TEXT("|")+(Factory?Factory->Id:FString())+TEXT("|")+Y.ChaosStockId+TEXT("|")+Y.ChaosProduction.Id;
        O->SetStringField(TEXT("weaponType"),D.WeaponType);O->SetNumberField(TEXT("nominalWeapons"),1);O->SetNumberField(TEXT("acceptedWeapons"),WeaponReason.IsEmpty()?1:0);
        O->SetNumberField(TEXT("weaponLevel"),WeaponLevel);O->SetStringField(TEXT("weaponReason"),WeaponReason);
        O->SetStringField(TEXT("chaosFactory"),Factory?Factory->Id:FString());O->SetStringField(TEXT("chaosLab"),Lab?Lab->Id:FString());
    }
    O->SetStringField(TEXT("yardId"),Y.Id);O->SetStringField(TEXT("resourceDomain"),Y.bInferno?TEXT("inferno"):TEXT("surface"));
    O->SetStringField(TEXT("id"),D.Id);O->SetNumberField(TEXT("state"),State);O->SetBoolField(TEXT("visible"),MissionVisible(Y,D));
    O->SetBoolField(TEXT("canClaim"),Reason.IsEmpty());O->SetStringField(TEXT("reason"),Reason);O->SetStringField(TEXT("token"),Token);
    O->SetNumberField(TEXT("xp"),static_cast<double>(XP));O->SetNumberField(TEXT("nominalMonsters"),D.MonsterCount);O->SetNumberField(TEXT("acceptedMonsters"),Accepted);
    O->SetNumberField(TEXT("lostMonsters"),D.MonsterCount-Accepted);O->SetBoolField(TEXT("requiresPartial"),Accepted<D.MonsterCount);
    O->SetStringField(TEXT("monsterType"),D.MonsterType);O->SetNumberField(TEXT("monsterLevel"),Level);O->SetNumberField(TEXT("housingPerMonster"),HousingEach);
    FObject Progress=Obj();for(const auto& Rule:D.Rules)Progress->SetNumberField(Rule.Key,static_cast<double>(Y.MissionStats.FindRef(Rule.Key)));
    if(!D.Unlock.IsEmpty())Progress->SetNumberField(TEXT("UNLOCK"),MonsterLevel(Y,D.Unlock)>0?1:0);
    if(!D.WeaponType.IsEmpty())Progress->SetNumberField(TEXT("siege_")+D.WeaponType+TEXT("_level"),ChaosLevel(Y,D.WeaponType));
    O->SetObjectField(TEXT("progress"),Progress);return O;
}
FObject FBYMSimulation::FImpl::MissionsJSON(const FYard& Y) const
{
    FObject O=Obj();FArray Entries;int32 Ready=0;
    for(const int32 State:{1,0})for(const auto& D:Missions)if(Y.MissionStates.FindRef(D.Id)==State&&MissionVisible(Y,D))
    {Entries.Add(MakeShared<FJsonValueObject>(MissionQuote(Y,D)));if(State==1)++Ready;}
    O->SetStringField(TEXT("yardId"),Y.Id);O->SetStringField(TEXT("resourceDomain"),Y.bInferno?TEXT("inferno"):TEXT("surface"));
    O->SetBoolField(TEXT("available"),!Busy(Y.Id));O->SetStringField(TEXT("reason"),Busy(Y.Id)?TEXT("Missions are available in your peaceful home yard."):TEXT(""));
    O->SetNumberField(TEXT("readyCount"),Ready);O->SetArrayField(TEXT("entries"),Entries);return O;
}
FString FBYMSimulation::FImpl::ClaimMission(FYard& Y,const FObject& P)
{
    RefreshMissions(Y);const FString Id=Str(P,TEXT("id"));const int32* Index=MissionIndices.Find(Id);
    if(!Index||Missions[*Index].bInferno!=Y.bInferno)return Reply(false,TEXT("Choose an available original mission in this yard."));
    const FMissionDefinition& D=Missions[*Index];const FObject Quote=MissionQuote(Y,D);
    if(!Flag(Quote,TEXT("canClaim")))return Reply(false,Str(Quote,TEXT("reason")));
    bool AcceptPartial=false;
    if(!P->TryGetBoolField(TEXT("acceptPartial"),AcceptPartial)||Str(P,TEXT("token"))!=Str(Quote,TEXT("token")))return Reply(false,TEXT("This mission reward or housing has changed. Review its current reward before collecting."));
    if(Flag(Quote,TEXT("requiresPartial"))&&!AcceptPartial)return Reply(false,TEXT("Confirm the exact monsters received and permanently lost before collecting this partial reward."));
    const int32 Accepted=static_cast<int32>(Number(Quote,TEXT("acceptedMonsters")));
    // All checks precede one host mutation. Normal storage capacity does not cap quest rewards.
    for(int32 I=0;I<4;++I)Y.Resource[I]+=D.Reward[I];
    if(D.MonsterCount>0)
    {
        Y.MissionGrants.Add(D.Id,Accepted);
        if(Accepted>0){Y.Army.FindOrAdd(D.MonsterType)+=Accepted;Y.MissionGiftTotals.FindOrAdd(D.MonsterType)+=Accepted;}
    }
    if(!D.WeaponType.IsEmpty())
    {Y.ChaosStock=D.WeaponType;Y.ChaosStockId=NewId();++Y.ChaosRevision;}
    Y.MissionStates.Add(D.Id,2);Y.EarnedExperience=BYMExperience::Add(Y.EarnedExperience,static_cast<int64>(Number(Quote,TEXT("xp"))));
    return Reply(true,Accepted<D.MonsterCount?FString::Printf(TEXT("Mission collected: received %d monsters; %d did not fit and were permanently lost."),Accepted,D.MonsterCount-Accepted):FString(TEXT("Mission reward collected.")));
}
void FBYMSimulation::FImpl::WriteMissions(const FYard& Y,const FObject& O) const
{
    FObject State=Obj(),Completed=Obj(),Stats=Obj(),Grants=Obj();State->SetNumberField(TEXT("version"),1);
    for(const auto& P:Y.MissionStates)Completed->SetNumberField(P.Key,P.Value);
    for(const auto& P:Y.MissionStats)Stats->SetNumberField(P.Key,static_cast<double>(P.Value));
    for(const auto& P:Y.MissionGrants)Grants->SetNumberField(P.Key,P.Value);
    State->SetObjectField(TEXT("states"),Completed);State->SetObjectField(TEXT("stats"),Stats);State->SetObjectField(TEXT("grants"),Grants);O->SetObjectField(TEXT("missions"),State);
}
bool FBYMSimulation::FImpl::ReadMissions(FYard& Y,const FObject& O,FString& Error) const
{
    if(!O->HasField(TEXT("missions")))return true;
    auto Fail=[&](const TCHAR* Why){Error=FString(TEXT("Invalid saved missions: "))+Why;return false;};
    const FObject State=Child(O,TEXT("missions")),Completed=Child(State,TEXT("states")),Stats=Child(State,TEXT("stats")),Grants=Child(State,TEXT("grants"));int32 Version=0;
    if(!Integer(State,TEXT("version"),1,1,Version)||!Completed||Completed->Values.Num()>(Y.bInferno?31:67)||!Stats||Stats->Values.Num()>MissionStatKeys.Num()||!Grants||Grants->Values.Num()>(Y.bInferno?6:14))return Fail(TEXT("schema or bounded objects"));
    for(const TPair<FString,TSharedPtr<FJsonValue>>& P:Completed->Values){int32 Value=0;const int32* Index=MissionIndices.Find(P.Key);if(!Index||Missions[*Index].bInferno!=Y.bInferno||!Integer(Completed,*P.Key,1,2,Value))return Fail(TEXT("state identity or value"));Y.MissionStates.Add(P.Key,Value);}
    for(const TPair<FString,TSharedPtr<FJsonValue>>& P:Stats->Values)
    {const double V=Number(Stats,*P.Key,-1);if(!MissionStatKeys.Contains(P.Key)||!BYMExperience::IsValidSavedPoints(V)||(P.Key.StartsWith(TEXT("destroy_tribe"))&&V>1))return Fail(TEXT("stat identity or value"));Y.MissionStats.Add(P.Key,static_cast<int64>(V));}
    for(const TPair<FString,TSharedPtr<FJsonValue>>& P:Grants->Values)
    {
        const int32* Index=MissionIndices.Find(P.Key);int32 Count=0;
        if(!Index||Missions[*Index].bInferno!=Y.bInferno||Missions[*Index].MonsterCount<1||Y.MissionStates.FindRef(P.Key)!=2||!Integer(Grants,*P.Key,0,Missions[*Index].MonsterCount,Count))return Fail(TEXT("accepted monster grant"));
        Y.MissionGrants.Add(P.Key,Count);if(Count>0)Y.MissionGiftTotals.FindOrAdd(Missions[*Index].MonsterType)+=Count;
    }
    for(const auto& D:Missions)if(Y.MissionStates.FindRef(D.Id)==2)
    {for(const FString& P:D.Prerequisites)if(Y.MissionStates.FindRef(P)!=2)return Fail(TEXT("claimed prerequisite"));if(D.MonsterCount>0&&!Y.MissionGrants.Contains(D.Id))return Fail(TEXT("missing accepted monster grant"));}
    return true;
}
bool FBYMSimulation::FImpl::ValidateMissions(FYard& Y,FString& Error) const
{
    // Present attained state is provable. Missing bank/Juicer/tribe history starts at zero.
    RefreshMissions(Y);
    for(const auto& D:Missions)if(Y.MissionStates.FindRef(D.Id)>0&&!MissionRequirementsMet(Y,D))
    {Error=TEXT("Invalid saved mission: completed state has no recorded rule evidence.");return false;}
    return true;
}
bool FBYMSimulation::FImpl::ValidateMissionGiftStock(FString& Error) const
{
    auto ValidateOwner=[&](const FYard& Owner)
    {
        for(const auto& Gift:Owner.MissionGiftTotals)if(MonsterLevel(Owner,Gift.Key)==0)
        {
            int64 Count=Owner.Army.FindRef(Gift.Key);
            for(const FBuilding& B:Owner.Buildings)Count+=B.Garrison.FindRef(Gift.Key);
            for(const auto& J:Owner.JuicerJourneys)if(J.Type==Gift.Key)++Count;
            if(const FBattle* Battle=Battles.Find(Owner.Id))for(const FTroop& T:Battle->Troops)if(T.Type==Gift.Key)++Count;
            if(Count>Gift.Value){Error=TEXT("Invalid saved mission stock: locked owned/deployed monsters exceed accepted mission grants.");return false;}
        }
        return true;
    };
    for(const auto& Owner:Yards)if(!IsMapSite(Owner.Key)&&!ValidateOwner(Owner.Value))return false;
    for(const auto& Owner:InfernoYards)if(!ValidateOwner(Owner.Value))return false;
    return true;
}
bool FBYMSimulation::FImpl::ClaimBotMission(FYard& Y)
{
    RefreshMissions(Y);
    for(const auto& D:Missions)if(Y.MissionStates.FindRef(D.Id)==1&&MissionVisible(Y,D))
    {
        const FObject Quote=MissionQuote(Y,D);if(!Flag(Quote,TEXT("canClaim"))||Flag(Quote,TEXT("requiresPartial")))continue;
        FObject P=Obj();P->SetStringField(TEXT("id"),D.Id);P->SetStringField(TEXT("token"),Str(Quote,TEXT("token")));P->SetBoolField(TEXT("acceptPartial"),false);
        return Flag([&](){FObject Result;Decode(ClaimMission(Y,P),Result);return Result;}(),TEXT("ok"));
    }
    return false;
}
