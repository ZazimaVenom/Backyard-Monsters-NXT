// Included inside SBYMRoot. Weapon rewards use the current host research level
// and stock quote; visiting a building never spends resources or grants stock.
FString MissionWeaponType(const FString& Id)const
{
    const FString Type=BYMUI::String(Mission(Id),TEXT("weaponType"));
    return Type==TEXT("decoy")||Type==TEXT("vacuum")||Type==TEXT("jars")?Type:FString();
}
FString MissionWeaponRewardText(const FString& Id)const
{
    using namespace BYMUI;const FString Type=MissionWeaponType(Id);if(Type.IsEmpty())return FString();
    const auto Entry=Mission(Id);const int32 Level=static_cast<int32>(Number(Entry,TEXT("weaponLevel")));
    return Count(Number(Entry,TEXT("nominalWeapons")))+TEXT(" × ")+ChaosName(Type)
        +(Level>0?TEXT("\nLevel ")+Count(Level)+TEXT(" · ready to deploy")
            :FString(TEXT("\nUses your researched level when collected.")));
}
FString MissionWeaponProgressText(const FString& Id)const
{
    using namespace BYMUI;const FString Type=MissionWeaponType(Id);if(Type.IsEmpty())return FString();
    const auto Entry=Mission(Id);const FString Rule=TEXT("siege_")+Type+TEXT("_level");
    const double Required=Number(Object(Entry,TEXT("rules")),*Rule);
    if(Required<1)return TEXT("Current research level: ")+Count(Number(Entry,TEXT("weaponLevel")))+TEXT(".");
    return TEXT("Research ")+ChaosName(Type)+TEXT(" to Level ")+Count(Required)
        +TEXT(". Current level: ")+Count(Number(Entry,TEXT("weaponLevel")))+TEXT(".");
}
bool MissionWeaponNavigationAvailable(const FString& Id)const
{
    return Idle()&&MissionUIVisible()&&ViewingHome()&&!InfernoMission(Id)&&!MissionWeaponType(Id).IsEmpty();
}
void OpenMissionWeaponBuilding(const FString& Id,bool Research)
{
    if(!MissionWeaponNavigationAvailable(Id))return;
    ChaosResearchTab=Research;SelectedChaosWeapon=MissionWeaponType(Id);
    // Keep this quest's weapon selected even when another weapon is researched.
    ShowPopup(TEXT("Chaos"));
}
TSharedRef<SWidget> MissionWeaponRewards(const FString& Id)
{
    using namespace BYMUI;const auto Entry=Mission(Id);const FString Type=MissionWeaponType(Id);
    const FString Portrait=ChaosPortrait(Type),Texture=Portrait.IsEmpty()?String(Entry,TEXT("imageTexture")):Portrait;
    const auto Reward=SNew(SHorizontalBox)
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,10,0)[Image(Texture,68,68)]
        +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
            [LiveText([this,Id](){return MissionWeaponRewardText(Id);},13,Ink,true,330)];
    RecordLayoutProbe(TEXT("MissionWeaponReward"),Reward);return Reward;
}
void AddMissionWeaponDetails(const FString& Id,const TSharedRef<SVerticalBox>& Details)
{
    using namespace BYMUI;if(MissionWeaponType(Id).IsEmpty())return;
    const auto Progress=LiveText([this,Id](){return MissionWeaponProgressText(Id);},12,Ink,true,400);
    Details->AddSlot().AutoHeight().Padding(5,6)[Progress];RecordLayoutProbe(TEXT("MissionWeaponProgress"),Progress);
    Details->AddSlot().AutoHeight().Padding(5,4)[Text(TEXT("Collect one finished weapon into your Chaos Factory. The Factory must be empty with no weapon under construction. Other Chaos Lab research may continue."),11,Muted,false,400)];
    const auto FactoryStatus=LiveText([this,Id](){return String(Mission(Id),TEXT("weaponReason"));},11,Red,false,400);
    Details->AddSlot().AutoHeight().Padding(5,4)[FactoryStatus];RecordLayoutProbe(TEXT("MissionWeaponFactoryStatus"),FactoryStatus);
    const auto Lab=Button(TEXT("Chaos Lab"),[this,Id](){OpenMissionWeaponBuilding(Id,true);},[this,Id](){return MissionWeaponNavigationAvailable(Id);});
    const auto Factory=Button(TEXT("Chaos Factory"),[this,Id](){OpenMissionWeaponBuilding(Id,false);},[this,Id](){return MissionWeaponNavigationAvailable(Id);});
    Details->AddSlot().AutoHeight().Padding(5,8)[SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,4,0)[Lab]
        +SHorizontalBox::Slot().FillWidth(1).Padding(4,0,0,0)[Factory]];
    RecordLayoutProbe(TEXT("MissionWeaponLab"),Lab);RecordLayoutProbe(TEXT("MissionWeaponFactory"),Factory);
}
