// Included inside SBYMRoot. Original Chaos artwork is local; every action,
// price, timer, level and stocked weapon is quoted by the authenticated host.
TSharedPtr<FJsonObject> Chaos()const{return BYMUI::Object(Home(),TEXT("chaos"));}
TSharedPtr<FJsonObject> ChaosBuilding()const{return BYMUI::Object(Chaos(),ChaosResearchTab?TEXT("lab"):TEXT("factory"));}
TSharedPtr<FJsonObject> ChaosJob()const{return BYMUI::Object(ChaosBuilding(),TEXT("job"));}
TSharedPtr<FJsonObject> ChaosWeapon(const FString& Type)const
{
    for(const auto& Value:BYMUI::Array(Chaos(),TEXT("weapons")))
        if(Value&&Value->Type==EJson::Object&&BYMUI::String(Value->AsObject(),TEXT("type"))==Type)return Value->AsObject();
    return nullptr;
}
TSharedPtr<FJsonObject> ChaosDefinition(const FString& Type)const
{return BYMUI::Object(BYMUI::Object(Chaos(),TEXT("definitions")),*Type);}
TSharedPtr<FJsonObject> ChaosOffer(const FString& Type)const
{return BYMUI::Object(ChaosWeapon(Type),ChaosResearchTab?TEXT("research"):TEXT("production"));}
FString ChaosName(const FString& Type)const
{return BYMUI::PlainText(BYMUI::String(ChaosDefinition(Type),TEXT("name"),Type));}
FString ChaosArtwork(const TCHAR* Role)const
{return BYMUI::String(BYMUI::Object(BYMUI::Object(BYMUI::Object(Chaos(),TEXT("presentation")),TEXT("ui")),Role),TEXT("texture"));}
FString ChaosPortrait(const FString& Type)const
{return BYMUI::String(BYMUI::Object(BYMUI::Object(BYMUI::Object(BYMUI::Object(Chaos(),TEXT("presentation")),TEXT("weaponCards")),*Type),TEXT("portrait")),TEXT("texture"));}
FString ChaosButtonArt(const FString& Type)const
{return BYMUI::String(BYMUI::Object(BYMUI::Object(BYMUI::Object(BYMUI::Object(Chaos(),TEXT("presentation")),TEXT("weaponCards")),*Type),TEXT("button")),TEXT("texture"));}
FString InfernoCost(const TSharedPtr<FJsonObject>& Cost)const
{
    TArray<FString> Parts;const TCHAR* Keys[]={TEXT("bones"),TEXT("coal"),TEXT("sulfur"),TEXT("magma")};
    const TCHAR* Names[]={TEXT("Bones"),TEXT("Coal"),TEXT("Sulfur"),TEXT("Magma")};
    for(int32 I=0;I<4;++I)if(BYMUI::Number(Cost,Keys[I])>0)Parts.Add(BYMUI::Count(BYMUI::Number(Cost,Keys[I]))+TEXT(" ")+Names[I]);
    return Parts.IsEmpty()?TEXT("No resource cost"):FString::Join(Parts,TEXT(" / "));
}
bool ChaosAtOwnYard()const
{
    return !Battle()&&ViewingHome();
}
void ShowChaos(bool Research)
{
    if(!ChaosAtOwnYard())return;
    ChaosResearchTab=Research;
    const FString Active=BYMUI::String(ChaosJob(),TEXT("type"));if(!Active.IsEmpty())SelectedChaosWeapon=Active;
    ShowPopup(TEXT("Chaos"));
}
bool ChaosActionAvailable(const FString& Operation)const
{
    using namespace BYMUI;if(!Idle()||!ChaosAtOwnYard()||!Bool(ChaosBuilding(),TEXT("canOpen")))return false;
    if(Operation==TEXT("chaosCancel"))return !String(ChaosJob(),TEXT("id")).IsEmpty()&&Bool(ChaosJob(),TEXT("canCancel"));
    if(Operation==TEXT("chaosFinish"))return !String(ChaosJob(),TEXT("id")).IsEmpty()&&Bool(ChaosJob(),TEXT("canFinish"));
    const FString Prefix=ChaosResearchTab?TEXT("chaosResearch"):TEXT("chaosProduce");
    if(!String(ChaosJob(),TEXT("id")).IsEmpty())return false;
    const auto Offer=ChaosOffer(SelectedChaosWeapon);
    return Operation==Prefix?Bool(Offer,TEXT("canStart")):Operation==Prefix+TEXT("Instant")?Bool(Offer,TEXT("canInstant")):
        Operation==Prefix+TEXT("Missing")&&Bool(Offer,TEXT("canBuyMissing"));
}
void PrepareChaosAction(const FString& Operation)
{
    using namespace BYMUI;if(!ChaosActionAvailable(Operation))return;
    const auto Job=ChaosJob(),Offer=ChaosOffer(SelectedChaosWeapon);
    ChaosQuote=MakeShared<FJsonObject>();ChaosQuote->SetStringField(TEXT("operation"),Operation);
    ChaosQuote->SetStringField(TEXT("kind"),ChaosResearchTab?TEXT("research"):TEXT("production"));
    ChaosQuote->SetStringField(TEXT("building"),String(ChaosBuilding(),TEXT("building")));
    ChaosQuote->SetNumberField(TEXT("revision"),Number(Chaos(),TEXT("revision")));
    if(Operation==TEXT("chaosCancel")||Operation==TEXT("chaosFinish"))
    {
        ChaosQuote->SetStringField(TEXT("job"),String(Job,TEXT("id")));ChaosQuote->SetStringField(TEXT("type"),String(Job,TEXT("type")));
        ChaosQuote->SetNumberField(TEXT("targetLevel"),Number(Job,TEXT("targetLevel")));
        if(Operation==TEXT("chaosCancel"))
        {ChaosQuote->SetObjectField(TEXT("minRefund"),Object(Job,TEXT("refund")));ChaosQuote->SetObjectField(TEXT("lost"),Object(Job,TEXT("lost")));}
        else ChaosQuote->SetNumberField(TEXT("maxPrice"),Number(Job,TEXT("finishPrice")));
    }
    else
    {
        ChaosQuote->SetStringField(TEXT("type"),SelectedChaosWeapon);ChaosQuote->SetNumberField(TEXT("targetLevel"),Number(Offer,TEXT("targetLevel")));
        ChaosQuote->SetNumberField(TEXT("seconds"),Number(Offer,TEXT("seconds")));
        if(!Operation.EndsWith(TEXT("Instant")))ChaosQuote->SetObjectField(TEXT("maxCost"),Object(Offer,TEXT("cost")));
        if(Operation.EndsWith(TEXT("Instant"))||Operation.EndsWith(TEXT("Missing")))
            ChaosQuote->SetNumberField(TEXT("maxPrice"),Number(Offer,Operation.EndsWith(TEXT("Instant"))?TEXT("instantPrice"):TEXT("missingPrice")));
    }
    ShowPopup(TEXT("ChaosConfirm"));
}
bool ChaosQuoteCurrent()const
{
    using namespace BYMUI;if(!ChaosQuote||!ChaosActionAvailable(String(ChaosQuote,TEXT("operation"))))return false;
    if(Number(ChaosQuote,TEXT("revision"))!=Number(Chaos(),TEXT("revision"))||String(ChaosQuote,TEXT("building"))!=String(ChaosBuilding(),TEXT("building")))return false;
    const FString Operation=String(ChaosQuote,TEXT("operation"));
    if(Operation==TEXT("chaosCancel")||Operation==TEXT("chaosFinish"))
    {
        const auto Job=ChaosJob();if(String(Job,TEXT("id"))!=String(ChaosQuote,TEXT("job"))||String(Job,TEXT("type"))!=String(ChaosQuote,TEXT("type")))return false;
        if(Operation==TEXT("chaosFinish"))return Number(Job,TEXT("finishPrice"))<=Number(ChaosQuote,TEXT("maxPrice"));
        for(const TCHAR* Key:{TEXT("bones"),TEXT("coal"),TEXT("sulfur"),TEXT("magma")})
            if(Number(Object(Job,TEXT("refund")),Key)<Number(Object(ChaosQuote,TEXT("minRefund")),Key))return false;
        return true;
    }
    const auto Offer=ChaosOffer(String(ChaosQuote,TEXT("type")));
    if(String(ChaosQuote,TEXT("type"))!=SelectedChaosWeapon||Number(Offer,TEXT("targetLevel"))!=Number(ChaosQuote,TEXT("targetLevel")))return false;
    if(!Operation.EndsWith(TEXT("Instant")))for(const TCHAR* Key:{TEXT("bones"),TEXT("coal"),TEXT("sulfur"),TEXT("magma")})
        if(Number(Object(Offer,TEXT("cost")),Key)>Number(Object(ChaosQuote,TEXT("maxCost")),Key))return false;
    return !ChaosQuote->HasField(TEXT("maxPrice"))||Number(Offer,Operation.EndsWith(TEXT("Instant"))?TEXT("instantPrice"):TEXT("missingPrice"))<=Number(ChaosQuote,TEXT("maxPrice"));
}
void ConfirmChaosAction()
{
    if(!ChaosQuoteCurrent())return;
    const auto Request=MakeShared<FJsonObject>();
    for(const auto& Pair:ChaosQuote->Values)
    {
        const FString Key(*Pair.Key);
        if(Key!=TEXT("operation")&&Key!=TEXT("lost")&&Key!=TEXT("seconds"))Request->SetField(Key,Pair.Value);
    }
    Command(BYMUI::String(ChaosQuote,TEXT("operation")),Request);
}
FString ChaosClock()const
{
    using namespace BYMUI;const auto Job=ChaosJob();
    if(String(Job,TEXT("id")).IsEmpty())
    {
        const auto Stock=Object(Chaos(),TEXT("stock"));
        return String(Stock,TEXT("id")).IsEmpty()?TEXT("One Chaos weapon can be stocked at a time."):TEXT("Ready: ")+ChaosName(String(Stock,TEXT("type")))+TEXT(" — level ")+Count(Number(Stock,TEXT("level")));
    }
    const double Remaining=FMath::Max(0.,Number(Job,TEXT("remaining"))-(Bool(Job,TEXT("paused"))?0.:FMath::Max(0.,ServerNow()-SampleTime)));
    return ChaosName(String(Job,TEXT("type")))+TEXT(" — ")+Duration(Remaining)+(Bool(Job,TEXT("paused"))?TEXT(" (paused: building destroyed)"):FString());
}
TSharedRef<SWidget> ChaosResourceRow(const TSharedPtr<FJsonObject>& Cost)
{
    using namespace BYMUI;const auto Row=SNew(SHorizontalBox);
    const TCHAR* Keys[]={TEXT("bones"),TEXT("coal"),TEXT("sulfur"),TEXT("magma")};
    const TCHAR* Icons[]={TEXT("source_client/shapes/682.png"),TEXT("source_client/shapes/685.png"),TEXT("source_client/shapes/688.png"),TEXT("source_client/shapes/691.png")};
    for(int32 I=0;I<4;++I)Row->AddSlot().FillWidth(1).Padding(2,0)
        [SNew(SVerticalBox)+SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Image(Icons[I],30,30)]
            +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Text(Count(Number(Cost,Keys[I])),10,Ink,true)]];
    return Row;
}
TSharedRef<SWidget> ChaosWeaponPreview(const FString& Type)
{
    using namespace BYMUI;const TCHAR* Effect=Type==TEXT("decoy")?TEXT("decoyWave"):Type==TEXT("jars")?TEXT("jars"):TEXT("vacuumEnd");
    const auto Atlas=Object(Object(Object(Chaos(),TEXT("presentation")),TEXT("effects")),Effect);
    const FString Texture=String(Atlas,TEXT("texture"));
    if(Texture.IsEmpty())return Image(ChaosPortrait(Type),120,120);
    const TSharedPtr<FSlateBrush> Brush=MakeShared<FSlateBrush>(*ImageBrush(Texture));
    const int32 Columns=FMath::Max(1,static_cast<int32>(Number(Atlas,TEXT("columns"),1)));
    const auto Cycle=Array(Atlas,TEXT("sourceFrameCycle"));
    const double Started=FPlatformTime::Seconds();const double Hz=Number(Atlas,TEXT("fps"),40);
    return SNew(SBox).WidthOverride(Number(Atlas,TEXT("frameWidth"),120)).HeightOverride(Number(Atlas,TEXT("frameHeight"),120))
        [SAssignNew(ChaosPreviewImage,SImage).Image_Lambda([Brush,Cycle,Columns,Started,Hz,Type]() -> const FSlateBrush*
        {
            const int32 Index=Type==TEXT("jars")||Cycle.IsEmpty()?0:static_cast<int32>((FPlatformTime::Seconds()-Started)*Hz)%Cycle.Num();
            const int32 Frame=Cycle.IsEmpty()?0:FMath::Clamp(static_cast<int32>(Cycle[Index]->AsNumber()),0,Columns-1);
            Brush->SetUVRegion(FBox2f(FVector2f(static_cast<float>(Frame)/Columns,0.f),FVector2f(static_cast<float>(Frame+1)/Columns,1.f)));
            return Brush.Get();
        }).Visibility(EVisibility::HitTestInvisible)];
}
TSharedRef<SWidget> ChaosDialog()
{
    using namespace BYMUI;const auto Body=DialogBody(ChaosResearchTab?TEXT("Chaos Lab"):TEXT("Chaos Factory"));
    const auto Tabs=SNew(SHorizontalBox);
    for(int32 I=0;I<2;++I)
    {
        const bool Research=I==0;const auto Tab=SNew(SButton).ButtonStyle(&WorkerStyle).ContentPadding(0).IsFocusable(false)
            .OnClicked_Lambda([this,Research](){ShowChaos(Research);return FReply::Handled();})
            [SNew(SBox).HeightOverride(44)[SNew(SOverlay)+SOverlay::Slot()[SNew(SImage).Image(ImageBrush(ChaosArtwork(TEXT("tab"))))]
                +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Text(Research?TEXT("Chaos Lab"):TEXT("Chaos Factory"),16,ChaosResearchTab==Research?Gold:White,true)]]];
        Tabs->AddSlot().FillWidth(1).Padding(3,0)[Tab];RecordLayoutProbe(Research?TEXT("ChaosLabTab"):TEXT("ChaosFactoryTab"),Tab);
    }
    Body->AddSlot().AutoHeight().Padding(0,0,0,10)[Tabs];
    const auto Rows=SNew(SVerticalBox);
    for(const TCHAR* TypeValue:{TEXT("decoy"),TEXT("jars"),TEXT("vacuum")})
    {
        const FString Type=TypeValue;const auto Stars=SNew(SHorizontalBox);
        for(int32 Star=0;Star<10;++Star)Stars->AddSlot().AutoWidth()[SNew(SBox).WidthOverride(12).HeightOverride(12)
            [SNew(SImage).Image_Lambda([this,Type,Star](){return ImageBrush(ChaosArtwork(Number(ChaosWeapon(Type),TEXT("level"))>Star?TEXT("starOn"):TEXT("starOff")));})]];
        const auto Row=SNew(SButton).ButtonStyle(&CardStyle).ContentPadding(4).IsFocusable(false)
            .OnClicked_Lambda([this,Type](){SelectedChaosWeapon=Type;bRefreshPopup=true;return FReply::Handled();})
            [SNew(SBox).WidthOverride(202).HeightOverride(60)[SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Image(ChaosButtonArt(Type),50,50)]
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(5,0)
                    [SNew(SVerticalBox)+SVerticalBox::Slot().AutoHeight()[Text(ChaosName(Type),11,Type==SelectedChaosWeapon?Gold:Ink,true,137)]
                        +SVerticalBox::Slot().AutoHeight().Padding(0,5)[Stars]]]];
        Rows->AddSlot().AutoHeight().Padding(0,0,0,4)[Row];RecordLayoutProbe(FName(*(TEXT("ChaosWeapon_")+Type)),Row);
    }
    Rows->AddSlot().AutoHeight().Padding(5,12)[LiveText([this](){return ChaosClock();},11,Ink,true,200)];
    Rows->AddSlot().AutoHeight().Padding(5,6)[LiveText([this](){return String(ChaosBuilding(),TEXT("reason"));},11,Red,false,200)];
    const auto Details=SNew(SVerticalBox);
    const auto Preview=SNew(SBox).WidthOverride(400).HeightOverride(175)
        [SNew(SOverlay)+SOverlay::Slot()[SNew(SImage).Image(ImageBrush(ChaosArtwork(TEXT("previewBorder"))))]
            +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[ChaosWeaponPreview(SelectedChaosWeapon)]];
    Details->AddSlot().AutoHeight().HAlign(HAlign_Center)[Preview];RecordLayoutProbe(TEXT("ChaosPreview"),Preview);
    Details->AddSlot().AutoHeight().Padding(5,8)[Text(ChaosName(SelectedChaosWeapon),17,Ink,true,390)];
    Details->AddSlot().AutoHeight().Padding(5,0,5,8)[Text(PlainText(String(ChaosDefinition(SelectedChaosWeapon),TEXT("description"))),11,Ink,false,390)];
    for(const auto& Value:Array(ChaosDefinition(SelectedChaosWeapon),TEXT("stats")))
    {
        if(!Value||Value->Type!=EJson::Object)continue;const auto Stat=Value->AsObject();const FString Key=String(Stat,TEXT("key"));
        Details->AddSlot().AutoHeight().Padding(5,2)[LiveText([this,Stat,Key]()
        {
            const auto Weapon=ChaosWeapon(SelectedChaosWeapon);const double Current=Number(Object(Weapon,TEXT("stats")),*Key),Next=Number(Object(Weapon,TEXT("nextStats")),*Key);
            return PlainText(String(Stat,TEXT("label")))+TEXT(" ")+Count(Current)+(ChaosResearchTab&&Number(Weapon,TEXT("level"))<10?TEXT(" → ")+Count(Next):FString());
        },11,Ink,false,390)];
    }
    Details->AddSlot().AutoHeight().Padding(0,8)[ChaosResourceRow(Object(ChaosOffer(SelectedChaosWeapon),TEXT("cost")))];
    Details->AddSlot().AutoHeight().Padding(5,4)[LiveText([this](){return TEXT("Time: ")+Duration(Number(ChaosOffer(SelectedChaosWeapon),TEXT("seconds")));},11,Muted)];
    const auto Content=SNew(SHorizontalBox)+SHorizontalBox::Slot().AutoWidth().Padding(0,0,12,0)[SNew(SBox).WidthOverride(210)[SNew(SScrollBox)+SScrollBox::Slot()[Rows]]]
        +SHorizontalBox::Slot().FillWidth(1)[SNew(SScrollBox).ConsumeMouseWheel(EConsumeMouseWheel::Always)+SScrollBox::Slot()[Details]];
    Body->AddSlot().FillHeight(1)[Content];RecordLayoutProbe(TEXT("ChaosContent"),Content);
    Body->AddSlot().AutoHeight().Padding(5,6)[SNew(SBox).MaxDesiredHeight(42)[SNew(SScrollBox)+SScrollBox::Slot()[LiveText([this]()
    {const FString Error=String(Chaos(),TEXT("assetError"));return !Error.IsEmpty()?Error:!String(ChaosJob(),TEXT("id")).IsEmpty()?String(ChaosJob(),TEXT("finishReason")):String(ChaosOffer(SelectedChaosWeapon),TEXT("startReason"));},11,Red,false,620)]]];
    const auto Actions=SNew(SHorizontalBox);const FString Prefix=ChaosResearchTab?TEXT("chaosResearch"):TEXT("chaosProduce");
    if(!String(ChaosJob(),TEXT("id")).IsEmpty())
    {
        Actions->AddSlot().FillWidth(1).Padding(3,0)[Button(TEXT("Cancel job"),[this](){PrepareChaosAction(TEXT("chaosCancel"));},[this](){return ChaosActionAvailable(TEXT("chaosCancel"));})];
        Actions->AddSlot().FillWidth(1).Padding(3,0)[Button(TEXT("Finish now"),[this](){PrepareChaosAction(TEXT("chaosFinish"));},[this](){return ChaosActionAvailable(TEXT("chaosFinish"));})];
    }
    else
    {
        Actions->AddSlot().FillWidth(1).Padding(3,0)[Button(ChaosResearchTab?TEXT("Research"):TEXT("Construct"),[this,Prefix](){PrepareChaosAction(Prefix);},[this,Prefix](){return ChaosActionAvailable(Prefix);})];
        Actions->AddSlot().FillWidth(1).Padding(3,0)[Button(TEXT("Get missing resources"),[this,Prefix](){PrepareChaosAction(Prefix+TEXT("Missing"));},[this,Prefix](){return ChaosActionAvailable(Prefix+TEXT("Missing"));})];
        Actions->AddSlot().FillWidth(1).Padding(3,0)[Button(TEXT("Instant"),[this,Prefix](){PrepareChaosAction(Prefix+TEXT("Instant"));},[this,Prefix](){return ChaosActionAvailable(Prefix+TEXT("Instant"));})];
    }
    Body->AddSlot().AutoHeight()[Actions];RecordLayoutProbe(TEXT("ChaosActions"),Actions);return Frame(Body,720,660);
}
TSharedRef<SWidget> ChaosConfirmationDialog()
{
    using namespace BYMUI;const FString Operation=String(ChaosQuote,TEXT("operation"));
    const bool Cancel=Operation==TEXT("chaosCancel"),Finish=Operation==TEXT("chaosFinish"),Instant=Operation.EndsWith(TEXT("Instant")),Missing=Operation.EndsWith(TEXT("Missing"));
    const auto Body=DialogBody(Cancel?TEXT("Cancel Chaos job?"):Finish?TEXT("Finish now?"):Instant?TEXT("Complete instantly?"):Missing?TEXT("Buy missing resources?"):TEXT("Start Chaos job?"));
    const auto Details=SNew(SVerticalBox);
    Details->AddSlot().AutoHeight().Padding(5,10)[Text(ChaosName(String(ChaosQuote,TEXT("type")))+TEXT(" — level ")+Count(Number(ChaosQuote,TEXT("targetLevel"))),17,Ink,true,500)];
    if(Cancel)
    {
        Details->AddSlot().AutoHeight().Padding(5,8)[Text(TEXT("Refund: ")+InfernoCost(Object(ChaosQuote,TEXT("minRefund"))),12,Ink,false,500)];
        if(InfernoCost(Object(ChaosQuote,TEXT("lost")))!=TEXT("No resource cost"))Details->AddSlot().AutoHeight().Padding(5,8)[Text(TEXT("Storage is full. These resources will be lost: ")+InfernoCost(Object(ChaosQuote,TEXT("lost"))),12,Red,false,500)];
        Details->AddSlot().AutoHeight().Padding(5,8)[Text(TEXT("Shiny already spent is not refunded."),12,Muted,false,500)];
    }
    else
    {
        if(ChaosQuote&&ChaosQuote->HasField(TEXT("maxCost")))Details->AddSlot().AutoHeight().Padding(5,8)[Text(TEXT("Resource cost: ")+InfernoCost(Object(ChaosQuote,TEXT("maxCost"))),12,Ink,false,500)];
        if(ChaosQuote&&ChaosQuote->HasField(TEXT("maxPrice")))Details->AddSlot().AutoHeight().Padding(5,8)[Text(TEXT("Shiny cost: ")+Count(Number(ChaosQuote,TEXT("maxPrice"))),14,Ink,true,500)];
        if(!Finish&&!Instant)Details->AddSlot().AutoHeight().Padding(5,8)[Text(TEXT("Time: ")+Duration(Number(ChaosQuote,TEXT("seconds"))),12,Muted,false,500)];
        if(Missing)Details->AddSlot().AutoHeight().Padding(5,8)[Text(TEXT("Shiny buys only the missing resources; the normal job timer then starts."),12,Muted,false,500)];
    }
    Details->AddSlot().AutoHeight().Padding(5,10)[LiveText([this](){return ChaosQuoteCurrent()?StatusText():TEXT("The job, stock, building or price changed. Go back and review the current offer.");},11,Red,false,500)];
    Body->AddSlot().FillHeight(1)[SNew(SScrollBox)+SScrollBox::Slot()[Details]];
    const auto Actions=SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)[Button(TEXT("Go back"),[this](){ShowChaos(ChaosResearchTab);})]
        +SHorizontalBox::Slot().FillWidth(1).Padding(5,0,0,0)[Button(Cancel?TEXT("Cancel job"):TEXT("Confirm"),[this](){ConfirmChaosAction();},[this](){return ChaosQuoteCurrent();})];
    Body->AddSlot().AutoHeight()[Actions];RecordLayoutProbe(TEXT("ChaosConfirmActions"),Actions);return Frame(Body,560,440);
}
TSharedRef<SWidget> ChaosDeploymentEntry()
{
    using namespace BYMUI;
    const auto Entry=SNew(SButton).ButtonStyle(&StoneStyle).IsFocusable(false)
        .Visibility_Lambda([this](){return Object(Battle(),TEXT("chaosLaunch"))?EVisibility::Visible:EVisibility::Collapsed;})
        .IsEnabled_Lambda([this](){return Idle()&&IsAttacking()&&PC.IsValid()&&(PC->IsChaosDeploymentSelected()||Bool(Object(Battle(),TEXT("chaosLaunch")),TEXT("available")));})
        .ToolTipText_Lambda([this](){const auto Quote=Object(Battle(),TEXT("chaosLaunch"));return FText::FromString(Bool(Quote,TEXT("available"))?PlainText(String(ChaosDefinition(String(Quote,TEXT("type"))),TEXT("tooltip"))):String(Quote,TEXT("reason")));})
        .OnClicked_Lambda([this]()
        {
            if(PC.IsValid())
            {
                if(PC->IsChaosDeploymentSelected())PC->CancelPlacement();
                else PC->SelectChaosWeapon(String(Object(Battle(),TEXT("chaosLaunch")),TEXT("type")));
            }
            return FReply::Handled();
        })
        [SNew(SHorizontalBox)+SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(40).HeightOverride(40)
            [SNew(SImage).Image_Lambda([this](){return ImageBrush(ChaosButtonArt(String(Object(Battle(),TEXT("chaosLaunch")),TEXT("type"))));})]]
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                [LiveText([this](){const auto Quote=Object(Battle(),TEXT("chaosLaunch"));return PC.IsValid()&&PC->IsChaosDeploymentSelected()?FString(TEXT("Cancel Chaos weapon")):ChaosName(String(Quote,TEXT("type")))+(Bool(Quote,TEXT("used"))?TEXT(" — used"):TEXT(" L")+Count(Number(Quote,TEXT("level"))));},11,White,true,130)]];
    RecordLayoutProbe(TEXT("ChaosDeployment"),Entry);return Entry;
}
