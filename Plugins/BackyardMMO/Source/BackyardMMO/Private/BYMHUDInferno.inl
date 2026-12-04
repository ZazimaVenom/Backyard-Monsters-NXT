TSharedPtr<FJsonObject> Inferno()const{return BYMUI::Object(Snapshot,TEXT("inferno"));}
bool ViewingOwnInferno()const
{
    return BYMUI::Bool(Yard(),TEXT("inferno"))&&BYMUI::String(Yard(),TEXT("ownerId"))==BYMUI::String(Snapshot,TEXT("selfId"))
        &&BYMUI::String(Yard(),TEXT("id"))==BYMUI::String(Snapshot,TEXT("ownYardId"));
}
bool ViewingOwnYard()const{return ViewingHome()||ViewingOwnInferno();}
FString YardCost(const TSharedPtr<FJsonObject>& Value,int32 BuildingType=0)const
{
    if(!ViewingOwnInferno()&&BuildingType!=133&&BuildingType!=134)return BYMUI::Cost(Value);
    const TCHAR* Keys[]={TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")};
    const TCHAR* DomainKeys[]={TEXT("bones"),TEXT("coal"),TEXT("sulfur"),TEXT("magma")};
    const TCHAR* Names[]={TEXT("Bones"),TEXT("Coal"),TEXT("Sulfur"),TEXT("Magma")};TArray<FString> Parts;
    for(int32 I=0;I<4;++I)
    {
        const double Amount=BYMUI::Number(Value,Keys[I],BYMUI::Number(Value,DomainKeys[I]));
        if(Amount>0)Parts.Add(BYMUI::Count(Amount)+TEXT(" ")+Names[I]);
    }
    return Parts.IsEmpty()?TEXT("No resource cost"):FString::Join(Parts,TEXT(" / "));
}
TSharedPtr<FJsonObject> InfernoStage(int32 Stage)const
{
    for(const auto& Value:BYMUI::Array(Inferno(),TEXT("stages")))
        if(Value&&Value->Type==EJson::Object&&BYMUI::Number(Value->AsObject(),TEXT("stage"))==Stage)return Value->AsObject();
    return nullptr;
}
void InfernoCommand(const FString& Operation,int32 Stage=0)
{
    if(!Idle()||Battle())return;
    const auto Request=MakeShared<FJsonObject>();if(Stage>0)Request->SetNumberField(TEXT("stage"),Stage);
    Command(Operation,Request);
}
void PrepareInfernoAttack(int32 Stage)
{
    if(!Idle()||Battle()||!BYMUI::Bool(InfernoStage(Stage),TEXT("canInvade")))return;
    SelectedInfernoStage=Stage;ShowPopup(TEXT("InfernoAttack"));
}
TSharedRef<SWidget> InfernoDialog()
{
    using namespace BYMUI;const auto Body=DialogBody(TEXT("Inferno Cavern"));const auto Details=SNew(SVerticalBox);
    Details->AddSlot().AutoHeight().Padding(5,8)[LiveText([this]()
    {
        if(Bool(Inferno(),TEXT("unlocked")))return TEXT("Your Inferno yard is unlocked. UnderHall level ")+Count(Number(Inferno(),TEXT("underHallLevel")))+TEXT(".");
        if(Number(Inferno(),TEXT("portalLevel"))<5)return TEXT("Cavern emergence: ")+Count(Number(Inferno(),TEXT("portalLevel")))+TEXT(" / 5");
        return TEXT("Moloch's descent: ")+Count(Number(Inferno(),TEXT("descentCompleted")))+TEXT(" / 13");
    },16,Ink,true,620)];
    Details->AddSlot().AutoHeight().Padding(5,4)[LiveText([this]()
    {
        const double Wait=Number(Inferno(),TEXT("portalNextAt"))-ServerNow();
        return Wait>0?TEXT("Next emergence in ")+Duration(Wait):String(Inferno(),TEXT("emergeReason"));
    },12,Muted,false,620)];
    Details->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(5,4)[Image(TEXT("popups/portrait_moloch.png"),109.4f,120)];
    if(Number(Inferno(),TEXT("portalLevel"))<5)
    {
        Details->AddSlot().AutoHeight().Padding(5,8)[Text(TEXT("Reach Town Hall level 5 to uncover the Cavern. Each emergence can bring an attack on your backyard. Complete the five emergence stages, then defeat Moloch's thirteen descent yards to unlock your own Inferno."),12,Ink,false,620)];
        const auto Emerge=Button(TEXT("Investigate the Cavern"),[this](){ShowPopup(TEXT("InfernoEmerge"));},[this](){return !Battle()&&Bool(Inferno(),TEXT("canEmerge"));});
        Details->AddSlot().AutoHeight().Padding(5,8)[Emerge];RecordLayoutProbe(TEXT("InfernoEmerge"),Emerge);
    }
    const auto Stages=SNew(SVerticalBox);
    for(const auto& Value:Array(Inferno(),TEXT("stages")))
    {
        if(!Value||Value->Type!=EJson::Object)continue;const auto State=Value->AsObject();const int32 Stage=static_cast<int32>(Number(State,TEXT("stage")));
        const auto Row=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(5,0)
                [LiveText([this,Stage](){const auto Current=InfernoStage(Stage);return Count(Stage)+TEXT(". ")+String(Current,TEXT("name"),TEXT("Moloch's yard"))+(Bool(Current,TEXT("completed"))?TEXT(" — defeated"):FString());},12,Ink,true,320)]
            +SHorizontalBox::Slot().AutoWidth().Padding(4,0)[Button(TEXT("Scout"),[this,Stage](){InfernoCommand(TEXT("infernoScout"),Stage);},[this,Stage](){return !Battle()&&Bool(InfernoStage(Stage),TEXT("canScout"));})]
            +SHorizontalBox::Slot().AutoWidth().Padding(4,0)[Button(TEXT("Attack"),[this,Stage](){PrepareInfernoAttack(Stage);},[this,Stage](){return !Battle()&&Bool(InfernoStage(Stage),TEXT("canInvade"));})];
        Stages->AddSlot().AutoHeight().Padding(0,3)[Row];RecordLayoutProbe(FName(*(TEXT("InfernoStage_")+FString::FromInt(Stage))),Row);
        if(Bool(State,TEXT("available")))Stages->AddSlot().AutoHeight().Padding(5,2)[LiveText([this,Stage](){const auto Current=InfernoStage(Stage);return String(Current,TEXT("invadeReason"),String(Current,TEXT("reason")));},10,Red,false,600)];
    }
    Details->AddSlot().AutoHeight().Padding(0,6)[Stages];
    if(Bool(Inferno(),TEXT("unlocked")))Details->AddSlot().AutoHeight().Padding(5,10)
        [Text(TEXT("Bones, Coal, Sulfur and Magma stay in Inferno storage. Your Chaos Factory and Chaos Lab remain in your main backyard and spend these Inferno resources."),12,Ink,false,620)];
    if(Bool(Inferno(),TEXT("unlocked")))Details->AddSlot().AutoHeight().Padding(5,8)
        [Button(TEXT("Open Inferno Map Room"),[this](){OpenInfernoMap();},[this](){return InfernoMapAvailable();})];
    const auto Content=SNew(SScrollBox).ConsumeMouseWheel(EConsumeMouseWheel::Always)+SScrollBox::Slot()[Details];
    Body->AddSlot().FillHeight(1)[Content];RecordLayoutProbe(TEXT("InfernoContent"),Content);
    Body->AddSlot().AutoHeight().Padding(5,8)[SNew(SBox).MaxDesiredHeight(42)[SNew(SScrollBox)+SScrollBox::Slot()
        [LiveText([this](){return StatusText();},11,Red,false,620)]]];
    const auto Enter=Button(TEXT("Enter Inferno"),[this](){InfernoCommand(TEXT("infernoEnter"));},[this](){return !Battle()&&Bool(Inferno(),TEXT("canEnter"));});
    const auto Return=Button(TEXT("Return to backyard"),[this](){InfernoCommand(TEXT("infernoReturn"));},[this](){return !Battle()&&Bool(Inferno(),TEXT("canReturn"));});
    const auto Actions=SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)[Return]+SHorizontalBox::Slot().FillWidth(1).Padding(5,0,0,0)[Enter];
    Body->AddSlot().AutoHeight()[Actions];RecordLayoutProbe(TEXT("InfernoActions"),Actions);RecordLayoutProbe(TEXT("InfernoEnter"),Enter);RecordLayoutProbe(TEXT("InfernoReturn"),Return);
    return Frame(Body,690,620);
}
TSharedRef<SWidget> InfernoConfirmationDialog()
{
    using namespace BYMUI;const bool Emerge=Popup==TEXT("InfernoEmerge");
    const auto Body=DialogBody(Emerge?TEXT("Investigate the Cavern?"):TEXT("Invade Moloch's yard?"));
    const auto Details=SNew(SVerticalBox);
    Details->AddSlot().AutoHeight().Padding(5,10)[Text(Emerge
        ?TEXT("Investigating the next emergence can unleash Inferno monsters against your backyard. Prepare your defenses before continuing.")
        :TEXT("Deploy your trained army and destroy this yard's UnderHall to advance through Moloch's descent. Surface monsters take 10 damage every 0.83 seconds in Inferno. You can scout before committing your monsters."),13,Ink,false,500)];
    if(!Emerge)Details->AddSlot().AutoHeight().Padding(5,10)[LiveText([this](){return TEXT("Stage ")+Count(SelectedInfernoStage)+TEXT(": ")+String(InfernoStage(SelectedInfernoStage),TEXT("name"),TEXT("Moloch's yard"));},15,Ink,true,500)];
    Details->AddSlot().AutoHeight().Padding(5,8)[LiveText([this,Emerge]()
    {return Emerge?String(Inferno(),TEXT("emergeReason")):String(InfernoStage(SelectedInfernoStage),TEXT("invadeReason"));},11,Red,false,500)];
    Body->AddSlot().FillHeight(1)[SNew(SScrollBox)+SScrollBox::Slot()[Details]];
    const auto Confirm=Button(Emerge?TEXT("Investigate"):TEXT("Attack"),[this,Emerge](){InfernoCommand(Emerge?TEXT("infernoEmerge"):TEXT("infernoInvade"),Emerge?0:SelectedInfernoStage);},
        [this,Emerge](){return !Battle()&&(Emerge?Bool(Inferno(),TEXT("canEmerge")):Bool(InfernoStage(SelectedInfernoStage),TEXT("canInvade")));});
    const auto Actions=SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)[Button(TEXT("Go back"),[this](){ShowPopup(TEXT("Inferno"));})]
        +SHorizontalBox::Slot().FillWidth(1).Padding(5,0,0,0)[Confirm];
    Body->AddSlot().AutoHeight()[Actions];RecordLayoutProbe(TEXT("InfernoConfirm"),Confirm);return Frame(Body,560,390);
}
