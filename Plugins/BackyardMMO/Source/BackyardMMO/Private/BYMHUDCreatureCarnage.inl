// Creature Carnage uses only the host's calendar/quotes. Monotonic elapsed
// seconds animate the countdown locally; the client never reads its wall clock.
TSharedPtr<FJsonObject> CarnageEvent()const{return BYMUI::Object(Snapshot,TEXT("events"));}
TSharedPtr<FJsonObject> CarnageStage(int32 Stage)const
{
    for(const auto& Value:BYMUI::Array(CarnageEvent(),TEXT("entries")))
        if(Value&&Value->Type==EJson::Object&&BYMUI::Number(Value->AsObject(),TEXT("stage"))==Stage)return Value->AsObject();
    return nullptr;
}
int32 ViewedCarnageStage()const
{
    const FString Viewed=BYMUI::String(Yard(),TEXT("id"));
    for(int32 Stage=1;Stage<=10;++Stage)if(BYMUI::String(CarnageStage(Stage),TEXT("target"))==Viewed&&!Viewed.IsEmpty())return Stage;
    return 0;
}
double CarnageNow()const
{return BYMUI::Number(CarnageEvent(),TEXT("now"))+FMath::Max(0.,FPlatformTime::Seconds()-SampleClock);}
bool CarnageWindowActive()const
{
    using namespace BYMUI;const auto Event=CarnageEvent();const double At=CarnageNow();
    return Event&&Bool(Event,TEXT("calendarEnabled"))&&Bool(Event,TEXT("active"))
        &&At>=Number(Event,TEXT("start"))&&At<Number(Event,TEXT("end"));
}
FString CarnageArtwork(const TCHAR* Role)const
{return BYMUI::String(BYMUI::Object(BYMUI::Object(CarnageEvent(),TEXT("presentation")),Role),TEXT("texture"));}
FString CarnageCalendarText()const
{
    using namespace BYMUI;const auto Event=CarnageEvent();if(!Event)return TEXT("Waiting for the host's event schedule.");
    if(!Bool(Event,TEXT("calendarEnabled")))return TEXT("The host has disabled scheduled events.");
    if(CarnageWindowActive())return TEXT("Event ends in ")+Duration(Number(Event,TEXT("end"))-CarnageNow());
    const double Wait=Number(Event,TEXT("nextStart"))-CarnageNow();
    return Wait>0?TEXT("Next event in ")+Duration(Wait):FString(TEXT("This event is closed. Waiting for the host's next schedule."));
}
FString CarnageProgressText()const
{
    using namespace BYMUI;const auto Event=CarnageEvent();
    return Count(Number(Event,TEXT("completedStages")))+TEXT(" / 10 yards defeated")
        +(Bool(Event,TEXT("vorgUnlocked"))?TEXT("\nVorg unlocked in your Monster Locker.")
            :Bool(Event,TEXT("vorgAvailable"))&&!Bool(Event,TEXT("enrolled"))?TEXT("\nVorg is available to unlock in your Monster Locker.")
            :TEXT("\nDefeat all ten yards to unlock Vorg."));
}
FString CarnageScheduleText()const
{
    using namespace BYMUI;const auto Event=CarnageEvent();if(!Bool(Event,TEXT("calendarEnabled")))return FString();
    return CarnageWindowActive()?TEXT("Host time: ")+String(Event,TEXT("startLabel"))+TEXT(" to ")+String(Event,TEXT("endLabel"))
        :TEXT("Next start, host time: ")+String(Event,TEXT("nextStartLabel"));
}
FString CarnageStageText(int32 Stage)const
{
    using namespace BYMUI;const auto Entry=CarnageStage(Stage);
    return TEXT("Yard ")+Count(Stage)+(Bool(Entry,TEXT("cleared"))?TEXT(" · defeated"):Bool(Entry,TEXT("current"))?TEXT(" · next battle"):TEXT(" · locked"));
}
bool CarnageActionAvailable(int32 Stage,bool Attack)const
{
    return Idle()&&!Battle()&&CarnageWindowActive()&&Stage>=1&&Stage<=10
        &&BYMUI::Bool(CarnageStage(Stage),Attack?TEXT("canInvade"):TEXT("canScout"));
}
TSharedRef<FJsonObject> CarnageStageRequest(int32 Stage)const
{
    using namespace BYMUI;const auto Entry=CarnageStage(Stage);const auto Request=MakeShared<FJsonObject>();
    Request->SetStringField(TEXT("event"),TEXT("creatureCarnage"));Request->SetNumberField(TEXT("stage"),Stage);
    Request->SetStringField(TEXT("target"),String(Entry,TEXT("target")));
    Request->SetNumberField(TEXT("runStart"),Number(Entry,TEXT("runStart")));
    Request->SetNumberField(TEXT("generation"),Number(Entry,TEXT("generation")));return Request;
}
void OpenCarnage()
{
    if(!Idle()||Battle()||!CarnageEvent())return;
    SelectedCarnageStage=FMath::Clamp(static_cast<int32>(BYMUI::Number(CarnageEvent(),TEXT("completedStages")))+1,1,10);
    CarnageAttackQuote.Reset();ShowPopup(TEXT("Events"));
}
void ScoutCarnage(int32 Stage)
{
    if(!CarnageActionAvailable(Stage,false))return;
    SelectedCarnageStage=Stage;Command(TEXT("eventScout"),CarnageStageRequest(Stage));
}
void PrepareCarnageAttack(int32 Stage)
{
    if(!CarnageActionAvailable(Stage,true))return;
    SelectedCarnageStage=Stage;CarnageAttackQuote=CarnageStageRequest(Stage);
    CarnageAttackQuote->SetNumberField(TEXT("acceptedShieldUntil"),BYMUI::Number(CarnageStage(Stage),TEXT("attackerShieldUntil")));
    ShowPopup(TEXT("EventsAttack"));
}
bool CarnageAttackCurrent()const
{
    using namespace BYMUI;if(Popup!=TEXT("EventsAttack")||!CarnageAttackQuote||!CarnageActionAvailable(SelectedCarnageStage,true))return false;
    const auto Current=CarnageStageRequest(SelectedCarnageStage);
    Current->SetNumberField(TEXT("acceptedShieldUntil"),Number(CarnageStage(SelectedCarnageStage),TEXT("attackerShieldUntil")));
    return EqualQuoteObjects(Current,CarnageAttackQuote);
}
FString CarnageShieldWarning()const
{
    // Existing protection uses the host simulation clock, which is monotonic
    // across a host wall-clock correction. Event scheduling uses CarnageNow.
    return BYMUI::Number(CarnageAttackQuote,TEXT("acceptedShieldUntil"))>ServerNow()
        ?FString(TEXT("Attacking removes your remaining backyard damage protection. Your unexpired protection will be lost.")):FString();
}
void ConfirmCarnageAttack()
{
    if(!CarnageAttackCurrent())return;
    Command(TEXT("eventInvade"),CarnageAttackQuote.ToSharedRef());
}
void ReceiveCarnageCommandResult(const FString& Operation,bool Success)
{
    if(Success&&(Operation==TEXT("eventScout")||Operation==TEXT("eventInvade"))&&Popup.StartsWith(TEXT("Events")))ClosePopup();
}
TSharedRef<SWidget> CarnageDialog()
{
    using namespace BYMUI;const auto Body=DialogBody(TEXT("Creature Carnage"));
    const auto Calendar=LiveText([this](){return CarnageCalendarText();},14,Ink,true,690);
    Body->AddSlot().AutoHeight().Padding(5,1)[Calendar];RecordLayoutProbe(TEXT("CarnageCalendar"),Calendar);
    Body->AddSlot().AutoHeight().Padding(5,0,5,8)[Text(TEXT("Event schedule follows the host server's date and time."),10,Muted,false,690)];
    Body->AddSlot().AutoHeight().Padding(5,0,5,8)[LiveText([this](){return CarnageScheduleText();},10,Muted,false,690)];
    const auto Stages=SNew(SVerticalBox);
    for(int32 Stage=1;Stage<=10;++Stage)
    {
        const auto Row=SNew(SButton).ButtonStyle(&CardStyle).IsFocusable(false).ContentPadding(7)
            .IsEnabled_Lambda([this](){return Idle()&&!Battle();})
            .OnClicked_Lambda([this,Stage](){SelectedCarnageStage=Stage;bRefreshPopup=true;return FReply::Handled();})
            [SNew(SBox).WidthOverride(195).HeightOverride(43)[SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight()[LiveText([this,Stage](){return CarnageStageText(Stage);},12,Ink,true,190)]
                +SVerticalBox::Slot().AutoHeight().Padding(0,3)[LiveText([this,Stage]()
                    {return Stage==SelectedCarnageStage?FString(TEXT("Selected")):FString();},10,Muted,false,190)]]];
        Stages->AddSlot().AutoHeight().Padding(0,0,0,4)[Row];RecordLayoutProbe(FName(*(TEXT("CarnageStage_")+FString::FromInt(Stage))),Row);
    }
    const auto List=SNew(SScrollBox).ConsumeMouseWheel(EConsumeMouseWheel::Always)+SScrollBox::Slot()[Stages];
    const auto Details=SNew(SVerticalBox);
    Details->AddSlot().AutoHeight().HAlign(HAlign_Center)[Image(CarnageArtwork(TEXT("start")),400,219.35f)];
    Details->AddSlot().AutoHeight().Padding(5,8)[LiveText([this](){return CarnageStageText(SelectedCarnageStage);},16,Ink,true,420)];
    Details->AddSlot().AutoHeight().Padding(5,3)[LiveText([this](){const auto Entry=CarnageStage(SelectedCarnageStage);return Entry?TEXT("Yard level ")+Count(Number(Entry,TEXT("level"))):FString(TEXT("This yard is not available yet."));},12,Muted,false,420)];
    Details->AddSlot().AutoHeight().Padding(5,5)[Text(TEXT("Scout each yard, deploy your trained monsters and destroy its Town Hall to advance. Your progress belongs to this event run."),12,Ink,false,420)];
    Details->AddSlot().AutoHeight().Padding(5,8)[SNew(SHorizontalBox)
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Image(CarnageArtwork(TEXT("rewardPortrait")),120,100)]
        +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(8,0)
            [LiveText([this](){return CarnageProgressText();},12,Ink,true,270)]];
    Details->AddSlot().AutoHeight().Padding(5,4)[SNew(SBox)
        .Visibility_Lambda([this](){return Bool(CarnageEvent(),TEXT("vorgAvailable"))||Bool(CarnageEvent(),TEXT("vorgUnlocked"))?EVisibility::Visible:EVisibility::Collapsed;})
        [Button(TEXT("Open Monster Locker"),[this](){if(ViewingHome()&&!Battle())ShowArmy(1,TEXT("C16"));},[this](){return ViewingHome()&&!Battle();})]];
    const auto DetailScroll=SNew(SScrollBox).ConsumeMouseWheel(EConsumeMouseWheel::Always)+SScrollBox::Slot()[Details];
    const auto Content=SNew(SHorizontalBox)
        +SHorizontalBox::Slot().AutoWidth().Padding(0,0,14,0)[SNew(SBox).WidthOverride(220)[List]]
        +SHorizontalBox::Slot().FillWidth(1)[DetailScroll];
    Body->AddSlot().FillHeight(1)[Content];RecordLayoutProbe(TEXT("CarnageContent"),Content);RecordLayoutProbe(TEXT("CarnageStageList"),List);
    const auto Status=LiveText([this]()
    {
        const auto Entry=CarnageStage(SelectedCarnageStage);const FString Reason=String(Entry,TEXT("invadeReason"),String(CarnageEvent(),TEXT("reason")));
        return !Reason.IsEmpty()?Reason:StatusText();
    },11,Red,false,690);
    Body->AddSlot().AutoHeight().Padding(5,8)[SNew(SBox).MaxDesiredHeight(44)[SNew(SScrollBox)+SScrollBox::Slot()[Status]]];RecordLayoutProbe(TEXT("CarnageStatus"),Status);
    const auto Scout=Button(TEXT("Scout yard"),[this](){ScoutCarnage(SelectedCarnageStage);},[this](){return CarnageActionAvailable(SelectedCarnageStage,false);});
    const auto Attack=Button(TEXT("Attack yard"),[this](){PrepareCarnageAttack(SelectedCarnageStage);},[this](){return CarnageActionAvailable(SelectedCarnageStage,true);});
    const auto Actions=SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,4,0)[Button(TEXT("Back"),[this](){ShowPopup(TEXT("Menu"));})]
        +SHorizontalBox::Slot().FillWidth(1).Padding(4,0)[Scout]
        +SHorizontalBox::Slot().FillWidth(1).Padding(4,0,0,0)[Attack];
    Body->AddSlot().AutoHeight()[Actions];RecordLayoutProbe(TEXT("CarnageActions"),Actions);RecordLayoutProbe(TEXT("CarnageScout"),Scout);RecordLayoutProbe(TEXT("CarnageAttack"),Attack);
    return Frame(Body,780,680);
}
TSharedRef<SWidget> CarnageAttackDialog()
{
    using namespace BYMUI;const auto Body=DialogBody(TEXT("Attack Creature Carnage yard?"));const auto Details=SNew(SVerticalBox);
    Details->AddSlot().AutoHeight().Padding(5,8)[Text(TEXT("Yard ")+Count(SelectedCarnageStage)+TEXT(" / 10"),17,Ink,true,510)];
    Details->AddSlot().AutoHeight().Padding(5,7)[Text(TEXT("Deploy your trained army and destroy the Town Hall to advance. The event must still be active on the host when this attack is accepted."),13,Ink,false,510)];
    Details->AddSlot().AutoHeight().Padding(5,10)[SNew(SBox)
        .Visibility_Lambda([this](){return CarnageShieldWarning().IsEmpty()?EVisibility::Collapsed:EVisibility::Visible;})
        [LiveText([this](){return CarnageShieldWarning();},13,Red,true,510)]];
    Details->AddSlot().AutoHeight().Padding(5,8)[LiveText([this](){return CarnageCalendarText();},12,Muted,false,510)];
    const auto Scroll=SNew(SScrollBox).ConsumeMouseWheel(EConsumeMouseWheel::Always)+SScrollBox::Slot()[Details];
    Body->AddSlot().FillHeight(1)[Scroll];RecordLayoutProbe(TEXT("CarnageContent"),Scroll);
    Body->AddSlot().AutoHeight().Padding(5,7)[SNew(SBox).MaxDesiredHeight(42)[LiveText([this]()
        {return CarnageAttackCurrent()?FString():FString(TEXT("The event, yard or protection changed. Go back and review the current event."));},11,Red,false,510)]];
    const auto Confirm=Button(TEXT("Attack"),[this](){ConfirmCarnageAttack();},[this](){return CarnageAttackCurrent();});
    const auto Actions=SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)[Button(TEXT("Go back"),[this](){CarnageAttackQuote.Reset();ShowPopup(TEXT("Events"));})]
        +SHorizontalBox::Slot().FillWidth(1).Padding(5,0,0,0)[Confirm];
    Body->AddSlot().AutoHeight()[Actions];RecordLayoutProbe(TEXT("CarnageActions"),Actions);RecordLayoutProbe(TEXT("CarnageConfirm"),Confirm);
    return Frame(Body,570,430);
}
