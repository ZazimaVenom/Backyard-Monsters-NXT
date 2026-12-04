// Source maproom_inferno: neighbour map and seven-row list, not MR3 territory.
    void ReceiveInfernoCommandResult(const FString& Operation,bool Success)
    {
        // Read-only map opening/polling keeps its view, target and input focus.
        // Only accepted travel/battle transitions dismiss an Inferno dialog.
        const bool Transition=Operation==TEXT("infernoEmerge")||Operation==TEXT("infernoScout")||Operation==TEXT("infernoInvade")
            ||Operation==TEXT("infernoEnter")||Operation==TEXT("infernoReturn")||Operation==TEXT("infernoMapScout")||Operation==TEXT("infernoMapInvade");
        if(Success&&Transition&&Popup.StartsWith(TEXT("Inferno")))ClosePopup();
    }
    TSharedPtr<FJsonObject> InfernoMapEntry(const FString& Id)const
    {
        for(const auto& V:BYMUI::Array(InfernoMapData,TEXT("entries")))
            if(V&&V->Type==EJson::Object&&BYMUI::String(V->AsObject(),TEXT("id"))==Id)return V->AsObject();
        return nullptr;
    }
    bool InfernoMapAvailable()const
    {return BYMUI::Bool(Inferno(),TEXT("unlocked"))&&!Battle();}
    FString InfernoMapStatus(const TSharedPtr<FJsonObject>& E)const
    {
        using namespace BYMUI;if(!E)return FString();
        if(String(E,TEXT("kind"))==TEXT("home"))return TEXT("My Yard");
        const double Respawn=Number(E,TEXT("respawnAt"))-ServerNow(),Shield=Number(E,TEXT("shieldUntil"))-ServerNow();
        if(Respawn>0)return TEXT("Rebuilding: ")+Duration(Respawn);
        if(Shield>0)return TEXT("Protected: ")+Duration(Shield);
        if(Bool(E,TEXT("online")))return TEXT("Online");
        if(Bool(E,TEXT("canInvade")))return TEXT("Ready to attack");
        return String(E,TEXT("invadeReason"),String(E,TEXT("scoutReason")));
    }
    TArray<TSharedPtr<FJsonObject>> InfernoMapRows()const
    {
        using namespace BYMUI;TArray<TSharedPtr<FJsonObject>> Rows;
        for(const auto& V:Array(InfernoMapData,TEXT("entries")))if(V&&V->Type==EJson::Object&&String(V->AsObject(),TEXT("kind"))!=TEXT("home"))Rows.Add(V->AsObject());
        Rows.Sort([this](const TSharedPtr<FJsonObject>& A,const TSharedPtr<FJsonObject>& B)
        {
            using namespace BYMUI;const TCHAR* Key=InfernoMapSort==0?TEXT("level"):InfernoMapSort==1?TEXT("name"):InfernoMapSort==2?TEXT("lastSeen"):InfernoMapSort==3?TEXT("battleCount"):TEXT("status");
            int32 Order=0;
            if(InfernoMapSort==1||InfernoMapSort==4)Order=String(A,Key).Compare(String(B,Key),ESearchCase::IgnoreCase);
            else {const double X=Number(A,Key),Y=Number(B,Key);Order=X<Y?-1:X>Y?1:0;}
            if(Order==0)Order=String(A,TEXT("id")).Compare(String(B,TEXT("id")));
            const bool Descending=InfernoMapSort==0||InfernoMapSort==2||InfernoMapSort==3;
            return Descending!=bInfernoMapSortReverse?Order>0:Order<0;
        });return Rows;
    }
    void RequestInfernoMap()
    {if(PC.IsValid()&&Idle()&&!Battle())PC->SendCommand(TEXT("infernoMap"),TEXT("{}"));}
    void OpenMapRoom()
    {if(BYMUI::Bool(Yard(),TEXT("inferno")))OpenInfernoMap();else ShowPopup(TEXT("MapRoom"));}
    void OpenInfernoMap()
    {
        if(Battle())return;
        if(!BYMUI::Bool(Inferno(),TEXT("unlocked"))){ShowPopup(TEXT("Inferno"));return;}
        ShowPopup(TEXT("InfernoMap"));RequestInfernoMap();NextInfernoMapRefresh=FPlatformTime::Seconds()+15.;
    }
    void SelectInfernoMapTarget(const FString& Id,bool Center=true)
    {
        const auto E=InfernoMapEntry(Id);if(!E)return;SelectedInfernoTarget=Id;
        if(Center){InfernoMapCenter=FVector2D(BYMUI::Number(E,TEXT("x")),BYMUI::Number(E,TEXT("y")));if(InfernoMapCanvas)InfernoMapCanvas->CenterOn(InfernoMapCenter);}
        if(InfernoMapCanvas)InfernoMapCanvas->Invalidate(EInvalidateWidgetReason::Paint);
    }
    bool InfernoMapActionAvailable(const FString& Id,bool Attack)const
    {return Idle()&&InfernoMapAvailable()&&BYMUI::Bool(InfernoMapEntry(Id),Attack?TEXT("canInvade"):TEXT("canScout"));}
    void ScoutInfernoMap(const FString& Id)
    {
        if(!InfernoMapActionAvailable(Id,false))return;
        const auto Request=MakeShared<FJsonObject>();Request->SetStringField(TEXT("target"),Id);
        const auto E=InfernoMapEntry(Id);Request->SetNumberField(TEXT("templateId"),BYMUI::Number(E,TEXT("templateId")));
        if(E->HasField(TEXT("generation")))Request->SetNumberField(TEXT("generation"),BYMUI::Number(E,TEXT("generation")));
        Command(TEXT("infernoMapScout"),Request);
    }
    void PrepareInfernoMapAttack(const FString& Id)
    {
        if(!InfernoMapActionAvailable(Id,true))return;
        SelectedInfernoTarget=Id;InfernoConfirmedTarget=Id;InfernoConfirmedOwner=BYMUI::String(InfernoMapEntry(Id),TEXT("ownerId"));
        InfernoConfirmedTemplate=static_cast<int32>(BYMUI::Number(InfernoMapEntry(Id),TEXT("templateId")));
        InfernoConfirmedGeneration=static_cast<int32>(BYMUI::Number(InfernoMapEntry(Id),TEXT("generation")));
        ShowPopup(TEXT("InfernoMapAttack"));
    }
    bool InfernoMapAttackCurrent()const
    {
        const auto E=InfernoMapEntry(InfernoConfirmedTarget);
        return InfernoMapActionAvailable(InfernoConfirmedTarget,true)&&SelectedInfernoTarget==InfernoConfirmedTarget
            &&BYMUI::String(E,TEXT("ownerId"))==InfernoConfirmedOwner
            &&BYMUI::Number(E,TEXT("templateId"))==InfernoConfirmedTemplate
            &&BYMUI::Number(E,TEXT("generation"))==InfernoConfirmedGeneration;
    }
    void ConfirmInfernoMapAttack()
    {
        if(!InfernoMapAttackCurrent())return;
        const auto Request=MakeShared<FJsonObject>();Request->SetStringField(TEXT("target"),InfernoConfirmedTarget);
        Request->SetNumberField(TEXT("templateId"),InfernoConfirmedTemplate);
        if(InfernoConfirmedGeneration>0)Request->SetNumberField(TEXT("generation"),InfernoConfirmedGeneration);
        Command(TEXT("infernoMapInvade"),Request);
    }
    TSharedRef<SWidget> InfernoMapDialog()
    {
        using namespace BYMUI;const TSharedRef<SVerticalBox> Body=DialogBody(TEXT("Inferno Map Room"));
        const TSharedRef<SHorizontalBox> Tabs=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,4,0)[Button(bInfernoMapList?TEXT("Map View"):TEXT("[ Map View ]"),[this](){bInfernoMapList=false;bRefreshPopup=true;})]
            +SHorizontalBox::Slot().FillWidth(1).Padding(4,0,0,0)[Button(bInfernoMapList?TEXT("[ List View ]"):TEXT("List View"),[this](){bInfernoMapList=true;bRefreshPopup=true;})];
        Body->AddSlot().AutoHeight().Padding(0,0,0,7)[Tabs];RecordLayoutProbe(TEXT("InfernoMapTabs"),Tabs);
        TSharedRef<SWidget> Content=SNew(SBox);
        if(!bInfernoMapList)
        {
            Content=SNew(SBox).WidthOverride(700).HeightOverride(385)
                [SAssignNew(InfernoMapCanvas,SBYMInfernoMap).MapData_Lambda([this](){return InfernoMapData;})
                    .SelectedTarget_Lambda([this](){return SelectedInfernoTarget;}).BrushResolver([this](const FString& Path)->const FSlateBrush*{return ImageBrush(Path);})
                    .LabelFont(Font(10)).Center(InfernoMapCenter)
                    .OnTargetSelected_Lambda([this](const FString& Id){SelectInfernoMapTarget(Id,false);})
                    .OnCenterChanged_Lambda([this](const FVector2D& P){InfernoMapCenter=P;})];
        }
        else
        {
            InfernoMapCanvas.Reset();const TSharedRef<SVerticalBox> List=SNew(SVerticalBox);
            const TSharedRef<SHorizontalBox> Head=SNew(SHorizontalBox);
            const TCHAR* Titles[]={TEXT("Level"),TEXT("Name"),TEXT("Last seen"),TEXT("Battles"),TEXT("Status")};
            for(int32 I=0;I<5;++I)Head->AddSlot().FillWidth(I==1?2.f:1.f).Padding(1,0)
                [Button(Titles[I],[this,I](){if(InfernoMapSort==I)bInfernoMapSortReverse=!bInfernoMapSortReverse;else{InfernoMapSort=I;bInfernoMapSortReverse=false;}InfernoMapPage=0;bRefreshPopup=true;})];
            List->AddSlot().AutoHeight()[Head];const auto Rows=InfernoMapRows();
            InfernoMapPage=FMath::Clamp(InfernoMapPage,0,FMath::Max(0,(Rows.Num()-1)/7));
            for(int32 I=InfernoMapPage*7;I<FMath::Min(Rows.Num(),InfernoMapPage*7+7);++I)
            {
                const auto E=Rows[I];const FString Id=String(E,TEXT("id"));
                const TSharedRef<SWidget> Row=SNew(SBox).HeightOverride(38)
                    [SNew(SButton).ButtonStyle(&CardStyle).IsFocusable(false).OnClicked_Lambda([this,Id](){SelectInfernoMapTarget(Id);return FReply::Handled();})
                        [SNew(SHorizontalBox)
                            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Text(Count(Number(E,TEXT("level"))),11)]
                            +SHorizontalBox::Slot().FillWidth(2).VAlign(VAlign_Center)[Text(String(E,TEXT("name")),11,Ink,false,180)]
                            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Text(Bool(E,TEXT("online"))?TEXT("Online"):Number(E,TEXT("lastSeen"))>0?Duration(ServerNow()-Number(E,TEXT("lastSeen"))):TEXT("—"),10)]
                            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Text(E->HasField(TEXT("battleCount"))?Count(Number(E,TEXT("battleCount"))):FString(TEXT("—")),10)]
                            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[LiveText([this,Id](){return InfernoMapStatus(InfernoMapEntry(Id));},10,Muted,false,105)]]];
                List->AddSlot().AutoHeight().Padding(0,1)[Row];RecordLayoutProbe(FName(*(TEXT("InfernoMapRow_")+FString::FromInt(I%7))),Row);
            }
            List->AddSlot().FillHeight(1)[SNew(SBox)];
            const TSharedRef<SHorizontalBox> Pages=SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Previous"),[this](){--InfernoMapPage;bRefreshPopup=true;},[this](){return InfernoMapPage>0;})]
                +SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Center).VAlign(VAlign_Center)[Text(Count(InfernoMapPage+1)+TEXT(" / ")+Count(FMath::Max(1,(Rows.Num()+6)/7)),11)]
                +SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Next"),[this](){++InfernoMapPage;bRefreshPopup=true;},[this](){return (InfernoMapPage+1)*7<InfernoMapRows().Num();})];
            List->AddSlot().AutoHeight()[Pages];RecordLayoutProbe(TEXT("InfernoMapPages"),Pages);
            Content=SNew(SBox).WidthOverride(700).HeightOverride(385)[List];
        }
        Body->AddSlot().FillHeight(1).HAlign(HAlign_Center)[SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)[Content]];
        RecordLayoutProbe(TEXT("InfernoMapContent"),Content);
        const TSharedRef<SWidget> Selection=LiveText([this](){const auto E=InfernoMapEntry(SelectedInfernoTarget);if(!E)return String(InfernoMapData,TEXT("reason"),TEXT("Choose a backyard on the map or list."));
            return String(E,TEXT("name"))+TEXT(" — Level ")+Count(Number(E,TEXT("level")))+TEXT("\n")+InfernoMapStatus(E);},12,Ink,false,700);
        Body->AddSlot().AutoHeight().Padding(0,8)[SNew(SBox).HeightOverride(42)[Selection]];RecordLayoutProbe(TEXT("InfernoMapSelection"),Selection);
        const TSharedRef<SHorizontalBox> Actions=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,4,0)[Button(TEXT("My Yard"),[this](){InfernoCommand(TEXT("infernoEnter"));},[this](){return InfernoMapAvailable()&&Bool(Inferno(),TEXT("canEnter"));})]
            +SHorizontalBox::Slot().FillWidth(1).Padding(4,0)[Button(TEXT("Scout"),[this](){ScoutInfernoMap(SelectedInfernoTarget);},[this](){return InfernoMapActionAvailable(SelectedInfernoTarget,false);})]
            +SHorizontalBox::Slot().FillWidth(1).Padding(4,0)[Button(TEXT("Attack!"),[this](){PrepareInfernoMapAttack(SelectedInfernoTarget);},[this](){return InfernoMapActionAvailable(SelectedInfernoTarget,true);})]
            +SHorizontalBox::Slot().AutoWidth().Padding(4,0,0,0)[Button(TEXT("Refresh"),[this](){RequestInfernoMap();},[this](){return Idle()&&!Battle();})];
        Body->AddSlot().AutoHeight()[Actions];RecordLayoutProbe(TEXT("InfernoMapActions"),Actions);
        return Frame(Body,760,640);
    }
    TSharedRef<SWidget> InfernoMapAttackDialog()
    {
        using namespace BYMUI;const auto E=InfernoMapEntry(InfernoConfirmedTarget);const TSharedRef<SVerticalBox> Body=DialogBody(TEXT("Attack Inferno backyard"));
        const TSharedRef<SVerticalBox> Details=SNew(SVerticalBox);
        Details->AddSlot().AutoHeight().Padding(0,8)[Text(String(E,TEXT("name"))+TEXT(" — Level ")+Count(Number(E,TEXT("level"))),18)];
        Details->AddSlot().AutoHeight().Padding(0,8)[Text(TEXT("Deploy your trained Inferno monsters from the edges of this backyard. Your surface army remains in its own yard."),13,Ink,false,480)];
        if(String(E,TEXT("kind"))==TEXT("wild"))Details->AddSlot().AutoHeight().Padding(0,8)[Text(TEXT("Destroy the Under Hall to defeat this camp. Collected loot is retained if you retreat."),12,Ink,false,480)];
        Details->AddSlot().AutoHeight().Padding(0,8)[LiveText([this](){return String(InfernoMapEntry(InfernoConfirmedTarget),TEXT("warning"));},12,Red,false,480)];
        Details->AddSlot().AutoHeight().Padding(0,8)[LiveText([this](){return InfernoMapAttackCurrent()?FString():TEXT("This target is no longer available. Return to the map and refresh.");},12,Red,false,480)];
        Body->AddSlot().FillHeight(1)[SNew(SScrollBox)+SScrollBox::Slot()[Details]];
        const TSharedRef<SHorizontalBox> Actions=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,4,0)[Button(TEXT("Go back"),[this](){ShowPopup(TEXT("InfernoMap"));})]
            +SHorizontalBox::Slot().FillWidth(1).Padding(4,0,0,0)[Button(TEXT("Attack!"),[this](){ConfirmInfernoMapAttack();},[this](){return InfernoMapAttackCurrent();})];
        Body->AddSlot().AutoHeight()[Actions];RecordLayoutProbe(TEXT("InfernoMapAttackActions"),Actions);return Frame(Body,560,390);
    }
