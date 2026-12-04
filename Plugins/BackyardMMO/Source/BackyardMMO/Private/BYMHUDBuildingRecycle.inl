// Original completed-building recycling, with all host-quoted losses reviewed
// before removal. No local mutation of wallet, queues or buildings takes place.
TSharedPtr<FJsonObject> BuildingRecycleState(const FString& Id)const
{return BYMUI::Object(Building(Id),TEXT("recycle"));}
void BeginBuildingRecycling(const FString& Id)
{
    using namespace BYMUI;const auto State=BuildingRecycleState(Id),Quote=Object(State,TEXT("quote"));
    if(!Idle()||!ViewingOwnYard()||Battle()||!Bool(State,TEXT("canRecycle"))||!Quote)return;
    RecycleBuildingId=Id;RecycleBuildingQuote=Parse(Json(Quote.ToSharedRef()));
    ShowPopup(TEXT("RecycleBuilding"));
}
bool BuildingRecycleQuoteCurrent()const
{
    using namespace BYMUI;const auto State=BuildingRecycleState(RecycleBuildingId),Quote=Object(State,TEXT("quote"));
    return Popup==TEXT("RecycleBuilding")&&ViewingOwnYard()&&!Battle()&&RecycleBuildingQuote&&Quote
        &&Bool(State,TEXT("canRecycle"))&&String(Quote,TEXT("building"))==RecycleBuildingId
        &&Number(State,TEXT("storedLost"))>=0&&Number(State,TEXT("storedLost"))<=Number(Quote,TEXT("storedLossLimit"))
        &&EqualQuoteObjects(Quote,RecycleBuildingQuote);
}
FString RecycleResourceText(const TSharedPtr<FJsonObject>& Resources,const FString& Domain)const
{
    using namespace BYMUI;
    const TCHAR* Keys[]={TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")};
    const TCHAR* Surface[]={TEXT("Twigs"),TEXT("Pebbles"),TEXT("Putty"),TEXT("Goo")};
    const TCHAR* InfernoNames[]={TEXT("Bones"),TEXT("Coal"),TEXT("Sulfur"),TEXT("Magma")};TArray<FString> Parts;
    for(int32 I=0;I<4;++I)if(Number(Resources,Keys[I])>0)
        Parts.Add(Count(Number(Resources,Keys[I]))+TEXT(" ")+(Domain==TEXT("inferno")?InfernoNames[I]:Surface[I]));
    return Parts.IsEmpty()?FString(TEXT("0 resources")):FString::Join(Parts,TEXT(" / "));
}
FString BuildingRecycleRefundText()const
{
    using namespace BYMUI;if(!RecycleBuildingQuote)return FString();
    const auto Quote=RecycleBuildingQuote;const FString Domain=String(Quote,TEXT("resourceDomain"));
    FString Result=TEXT("Building refund: ")+RecycleResourceText(Object(Quote,TEXT("refund")),Domain)
        +TEXT(".\nRecycling returns 50% of the resource costs of all completed levels, limited by available storage. No Shiny is refunded.");
    if(!String(Quote,TEXT("unlockType")).IsEmpty())
        Result+=TEXT("\n\nThe current unlock of ")+MonsterName(String(Quote,TEXT("unlockType")))
            +TEXT(" is cancelled. Unlock refund: ")+RecycleResourceText(Object(Quote,TEXT("unlockRefund")),Domain)+TEXT(".");
    bool Overflow=false;
    for(const TCHAR* Key:{TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")})
        Overflow|=Number(Object(Quote,TEXT("refund")),Key)<Number(Object(Quote,TEXT("nominalRefund")),Key)
            ||Number(Object(Quote,TEXT("unlockRefund")),Key)<Number(Object(Quote,TEXT("unlockNominalRefund")),Key);
    if(Overflow)Result+=TEXT("\n\nStorage cannot hold the full refund. The excess will be lost.");
    return Result;
}
FString BuildingRecycleLossText()const
{
    using namespace BYMUI;if(!RecycleBuildingQuote)return FString();
    const auto Quote=RecycleBuildingQuote;TArray<FString> Queue,Garrison;
    for(const auto& Value:Array(Quote,TEXT("queueLost")))
    {
        if(!Value||Value->Type!=EJson::Object)continue;const auto Entry=Value->AsObject();
        if(Number(Entry,TEXT("count"))>0)Queue.Add(Count(Number(Entry,TEXT("count")))+TEXT(" × ")+MonsterName(String(Entry,TEXT("type"))));
    }
    const auto Lost=Object(Quote,TEXT("garrisonLost"));
    if(Lost)for(const auto& Pair:Lost->Values)
        if(Pair.Value&&Pair.Value->Type==EJson::Number&&Pair.Value->AsNumber()>0)
            Garrison.Add(Count(Pair.Value->AsNumber())+TEXT(" × ")+MonsterName(FString(*Pair.Key)));
    FString Result;
    if(!Queue.IsEmpty())Result+=TEXT("Training permanently lost: ")+FString::Join(Queue,TEXT(", "))
        +TEXT(".\nPaid training resources are not refunded. Cancel training first if you want its normal cancellation refund.\n\n");
    if(!Garrison.IsEmpty())Result+=TEXT("Garrison permanently lost: ")+FString::Join(Garrison,TEXT(", "))
        +TEXT(".\nThese defenders are removed without a resource refund.\n\n");
    if(Number(Quote,TEXT("storedLossLimit"))>0)Result+=TEXT("All uncollected production is discarded, including anything produced while you review this window. Maximum loss: ")
        +Count(Number(Quote,TEXT("storedLossLimit")))+TEXT(" resources.\nCurrently stored: ")+Count(Number(BuildingRecycleState(RecycleBuildingId),TEXT("storedLost")))
        +TEXT(". Collect from this building first to keep its current production.\n\n");
    Result+=TEXT("After recycling:\nStorage capacity: ")+Count(Number(Quote,TEXT("storageAfter")))+TEXT(" per resource\n")
        +(ViewingOwnInferno()?TEXT("Inferno Compound capacity: "):TEXT("Housing capacity: "))
        +Count(Number(Quote,TEXT("housingAfter")))+TEXT("\nThis building and any listed contents are permanently removed.");
    return Result;
}
void ConfirmBuildingRecycling()
{
    if(!Idle()||!BuildingRecycleQuoteCurrent())return;
    const auto Request=MakeShared<FJsonObject>();Request->SetStringField(TEXT("building"),RecycleBuildingId);
    Request->SetObjectField(TEXT("expectedQuote"),RecycleBuildingQuote);
    Command(TEXT("recycleBuilding"),Request);ShowPopup(TEXT("Building"));
}
TSharedRef<SWidget> RecycleBuildingDialog()
{
    using namespace BYMUI;const auto Body=DialogBody(TEXT("Recycle building?"));const auto Details=SNew(SVerticalBox);
    Details->AddSlot().AutoHeight().HAlign(HAlign_Center)[Image(String(Building(RecycleBuildingId),TEXT("texture")),150,110)];
    Details->AddSlot().AutoHeight().Padding(4,6)[Text(String(Building(RecycleBuildingId),TEXT("name"))+TEXT(" — Level ")
        +Count(Number(RecycleBuildingQuote,TEXT("level"))),14,Ink,true,492)];
    const auto Refund=Text(BuildingRecycleRefundText(),12,Ink,true,492);
    const auto Loss=LiveText([this](){return BuildingRecycleLossText();},12,Red,false,492);
    Details->AddSlot().AutoHeight().Padding(4,8)[Refund];Details->AddSlot().AutoHeight().Padding(4,8)[Loss];
    const auto Scroll=SNew(SScrollBox).ConsumeMouseWheel(EConsumeMouseWheel::Always)+SScrollBox::Slot()[Details];
    Body->AddSlot().FillHeight(1)[Scroll];
    const auto Status=LiveText([this](){return BuildingRecycleQuoteCurrent()?FString():FString(TEXT("The building, its contents or the refund changed. Go back and review the new quote."));},11,Red,false,492);
    Body->AddSlot().AutoHeight().Padding(4,6)[SNew(SBox).MaxDesiredHeight(48)[Status]];
    const auto Confirm=Button(TEXT("Recycle building"),[this](){ConfirmBuildingRecycling();},[this](){return Idle()&&BuildingRecycleQuoteCurrent();});
    const auto Back=Button(TEXT("Go back"),[this](){ShowPopup(TEXT("Building"));});
    const auto Actions=SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)[Back]
        +SHorizontalBox::Slot().FillWidth(1).Padding(5,0,0,0)[Confirm];Body->AddSlot().AutoHeight().Padding(0,8)[Actions];
    RecordLayoutProbe(TEXT("BuildingRecycleRefund"),Refund);RecordLayoutProbe(TEXT("BuildingRecycleLoss"),Loss);
    RecordLayoutProbe(TEXT("BuildingRecycleScroll"),Scroll);RecordLayoutProbe(TEXT("BuildingRecycleStatus"),Status);
    RecordLayoutProbe(TEXT("BuildingRecycleActions"),Actions);RecordLayoutProbe(TEXT("BuildingRecycleConfirm"),Confirm);RecordLayoutProbe(TEXT("BuildingRecycleBack"),Back);
    return Frame(Body,560,570);
}
