#include "BYMUILayoutTestFixture.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "BYMPlayerController.h"
#include "BYMSettings.h"
#include "BYMSimulation.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Input/HittestGrid.h"
#include "Layout/ArrangedChildren.h"
#include "Layout/Geometry.h"
#include "Misc/AutomationTest.h"
#include "Rendering/DrawElements.h"
#include "Styling/WidgetStyle.h"
#include "Types/PaintArgs.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"

// Requires the real Slate renderer/font service in an Unreal Editor automation
// session. These tests intentionally are not part of the non-Unreal adapters.
// Manual Paint updates layout caches and draw elements; it is not a GPU image
// comparison or a substitute for the final interactive visual review.
namespace BYMUILayoutTests
{
    using FGeometryMap = TMap<const SWidget*, FGeometry>;

    bool Ready(FAutomationTestBase& Test, const BYMUIAutomation::FFixture& Fixture)
    {
        return Test.TestTrue(TEXT("An initialized Unreal Slate application is required"), FSlateApplication::IsInitialized())
            && Test.TestTrue(TEXT("The fixture retains its actual production widget owner"), Fixture.OwnerLifetime.IsValid())
            && Test.TestTrue(TEXT("The fixture supplies an actual production root"), Fixture.Root.IsValid());
    }

    void Arrange(const TSharedRef<SWidget>& Widget, const FGeometry& Geometry, double Time, FGeometryMap& Result, int32 Depth = 0)
    {
        if (Depth > 128) return;
        Widget->Tick(Geometry, Time, 1.f / 60.f);
        Result.Add(&Widget.Get(), Geometry);
        FArrangedChildren Children(EVisibility::Visible);
        Widget->ArrangeChildren(Geometry, Children, true);
        for (int32 Index = 0; Index < Children.Num(); ++Index)
            Arrange(Children[Index].Widget, Children[Index].Geometry, Time, Result, Depth + 1);
    }

    FGeometryMap Layout(const BYMUIAutomation::FFixture& Fixture, const FVector2D& ViewportPixels, float DPI, double& Time)
    {
        const FVector2D LocalSize = ViewportPixels / DPI;
        const FGeometry Geometry = FGeometry::MakeRoot(LocalSize, FSlateLayoutTransform(DPI));
        TSharedPtr<SWindow> Window = SNew(SWindow).ClientSize(ViewportPixels);
        Window->SetContent(Fixture.Root.ToSharedRef());
        FHittestGrid HitTestGrid;
        HitTestGrid.SetOwner(Window.Get());
        HitTestGrid.SetHittestArea(FVector2D::ZeroVector, ViewportPixels, FVector2D::ZeroVector);
        FGeometryMap Result;
        // Multiple paints are essential: auto-wrap regressions can appear only
        // after the previous frame's allotted width enters the text cache.
        for (int32 Frame = 0; Frame < 4; ++Frame)
        {
            Time += 1. / 60.;
            Fixture.OwnerLifetime->Tick(Geometry, Time, 1.f / 60.f);
            Fixture.Root->Invalidate(EInvalidateWidgetReason::Layout);
            Fixture.Root->SlatePrepass(DPI);
            Result.Reset(); Arrange(Fixture.Root.ToSharedRef(), Geometry, Time, Result);
            HitTestGrid.Clear();
            FSlateWindowElementList DrawElements(Window);
            const FPaintArgs PaintArgs(Window.Get(), HitTestGrid, FVector2D::ZeroVector, Time, 1.f / 60.f);
            Fixture.Root->Paint(PaintArgs, Geometry, FSlateRect(0, 0, ViewportPixels.X, ViewportPixels.Y),
                DrawElements, 0, FWidgetStyle(), true);
        }
        return Result;
    }

    const FGeometry* ProbeGeometry(FAutomationTestBase& Test, const BYMUIAutomation::FFixture& Fixture,
        const FGeometryMap& Geometry, const TCHAR* Name)
    {
        const TSharedPtr<SWidget>* Widget = Fixture.Probes.Find(FName(Name));
        if (!Test.TestTrue(FString(TEXT("Production probe exists: ")) + Name, Widget && Widget->IsValid())) return nullptr;
        const FGeometry* Found = Geometry.Find(Widget->Get());
        Test.TestTrue(FString(TEXT("Production probe is visibly arranged: ")) + Name, Found != nullptr);
        return Found;
    }

    bool Inside(const FGeometry& Child, const FGeometry& Parent, double Tolerance = 2.)
    {
        const FVector2D ChildMin = Child.LocalToAbsolute(FVector2D::ZeroVector);
        const FVector2D ChildMax = Child.LocalToAbsolute(Child.GetLocalSize());
        const FVector2D ParentMin = Parent.LocalToAbsolute(FVector2D::ZeroVector);
        const FVector2D ParentMax = Parent.LocalToAbsolute(Parent.GetLocalSize());
        return ChildMin.X >= ParentMin.X - Tolerance && ChildMin.Y >= ParentMin.Y - Tolerance
            && ChildMax.X <= ParentMax.X + Tolerance && ChildMax.Y <= ParentMax.Y + Tolerance;
    }

    void SingleLine(FAutomationTestBase& Test, const BYMUIAutomation::FFixture& Fixture,
        const FGeometryMap& Geometry, const TCHAR* Name, float DPI)
    {
        const FGeometry* Allotted = ProbeGeometry(Test, Fixture, Geometry, Name); if (!Allotted) return;
        const TSharedPtr<SWidget> Widget = Fixture.Probes.FindChecked(FName(Name));
        if (!Test.TestEqual(FString(Name) + TEXT(" is the actual text leaf"), Widget->GetType(), FName(TEXT("STextBlock")))) return;
        const TSharedPtr<STextBlock> Label = StaticCastSharedPtr<STextBlock>(Widget);
        const TSharedRef<STextBlock> Reference = SNew(STextBlock).Text(Label->GetText()).Font(Label->GetFont()).AutoWrapText(false);
        Reference->SlatePrepass(DPI);
        const FVector2D Expected = Reference->GetDesiredSize(), Actual = Label->GetDesiredSize();
        Test.TestTrue(FString(Name) + TEXT(" keeps its natural single-line width"), Actual.X >= Expected.X - 1.);
        Test.TestTrue(FString(Name) + TEXT(" never wraps into a tall narrow column"), Actual.Y <= Expected.Y + 2.);
        Test.TestTrue(FString(Name) + TEXT(" is allotted enough local width for the label"), Allotted->GetLocalSize().X >= Expected.X - 2.);
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMConstructionDiscoveryTest, "BackyardMMO.UI.FreshHostCatalogConstructionDiscovery",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMConstructionDiscoveryTest::RunTest(const FString& Parameters)
    {
        if (!TestTrue(TEXT("An initialized Slate application is required"), FSlateApplication::IsInitialized())) return false;
        UBYMSettings* Settings = GetMutableDefault<UBYMSettings>();
        const int32 PreviousBots = Settings->RivalBotCount;
        Settings->RivalBotCount = 0;
        ON_SCOPE_EXIT { Settings->RivalBotCount = PreviousBots; };
        // Use the real fresh-account simulation and its private owner snapshot.
        // No manually seeded building catalog or hand-picked host allowlist.
        FBYMSimulation Simulation; FString Error;
        if (!TestTrue(TEXT("Initialize the actual simulation"), Simulation.Initialize(nullptr, Error))) { AddError(Error); return false; }
        const FString Account = TEXT("construction-discovery");
        if (!TestTrue(TEXT("Create a fresh test account"), Simulation.AddPlayer(Account, TEXT("Construction discovery"), Error))) { AddError(Error); return false; }
        const FName Name = MakeUniqueObjectName(GetTransientPackage(), UWorld::StaticClass(), TEXT("BYMConstructionDiscoveryWorld"));
        UWorld* World = UWorld::CreateWorld(EWorldType::Editor, false, Name, GetTransientPackage(), true);
        if (!TestNotNull(TEXT("Create an isolated editor world"), World)) return false;
        ON_SCOPE_EXIT { World->DestroyWorld(false); if (World->IsRooted()) World->RemoveFromRoot(); };
        FActorSpawnParameters Spawn; Spawn.ObjectFlags = RF_Transient;
        ABYMPlayerController* Controller = World->SpawnActor<ABYMPlayerController>(ABYMPlayerController::StaticClass(), FTransform::Identity, Spawn);
        if (!TestNotNull(TEXT("Spawn the actual client controller"), Controller)) return false;
        // This calls the same loader/enrichment used by received network state.
        const FString Enriched = Controller->EnrichSnapshotForAutomation(Simulation.Snapshot(Account, FString()));
        TSharedPtr<FJsonObject> Snapshot;
        if (!TestTrue(TEXT("Decode actual enriched snapshot"), FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Enriched), Snapshot) && Snapshot.IsValid())) return false;
        const TSharedPtr<FJsonObject>* Options = nullptr;
        if (!TestTrue(TEXT("Actual host build options survive enrichment"), Snapshot->TryGetObjectField(TEXT("buildOptions"), Options) && Options && Options->IsValid())) return false;
        const TSharedPtr<FJsonObject>* HCC = nullptr;
        if (!TestTrue(TEXT("The host exposes the HCC option even while locked"), (*Options)->TryGetObjectField(TEXT("16"), HCC) && HCC && HCC->IsValid())) return false;
        bool CanBuild = true; (*HCC)->TryGetBoolField(TEXT("canBuild"), CanBuild);
        TestFalse(TEXT("A fresh account retains the original HCC prerequisite/resource gate"), CanBuild);
        FString Reason; (*HCC)->TryGetStringField(TEXT("reason"), Reason);
        TestFalse(TEXT("The host supplies the reason for the locked HCC"), Reason.IsEmpty());
        // Retain the reported single-card regression explicitly even though
        // the real current page two includes Catapult and Monster Lab.
        TSharedPtr<FJsonObject> SparseSnapshot;
        if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Enriched), SparseSnapshot)) return false;
        const TSharedPtr<FJsonObject> SparseCatalog = SparseSnapshot->GetObjectField(TEXT("catalog"));
        TArray<TSharedPtr<FJsonValue>> SparseBuildings;
        for (const auto& Value : SparseCatalog->GetArrayField(TEXT("buildings")))
            if (Value->AsObject()->GetNumberField(TEXT("id")) != 116. && Value->AsObject()->GetNumberField(TEXT("id")) != 51.) SparseBuildings.Add(Value);
        SparseCatalog->SetArrayField(TEXT("buildings"), SparseBuildings);
        FString SparseEnriched; FJsonSerializer::Serialize(SparseSnapshot.ToSharedRef(), TJsonWriterFactory<>::Create(&SparseEnriched));
        TSet<int32> SeenTypes;
        TMap<FString,FVector2D> FirstPageCardSizes,FirstPageOrigins,FirstPagePagerOrigins;
        for (int32 Page = 0; Page < 3; ++Page)
        {
            const BYMUIAutomation::FFixture Fixture = BYMUIAutomation::BuildConstructionFixture(Page == 2 ? SparseEnriched : Enriched, 2, Page == 2 ? 1 : Page);
            if (!Ready(*this, Fixture)) return false;
            int32 CardCount = 0;
            for (const auto& Probe : Fixture.Probes) if (Probe.Key.ToString().StartsWith(TEXT("BuildCard"))) ++CardCount;
            TestEqual(TEXT("Real pages contain ten/three cards; the retained sparse fixture contains one"), CardCount, Page == 0 ? 10 : Page == 1 ? 3 : 1);
            const TArray<int32> PageTypes = Page == 0 ? TArray<int32>{5,8,9,10,11,12,13,14,15,16} : Page == 1 ? TArray<int32>{26,51,116} : TArray<int32>{26};
            for (const float DPI : {1.f,1.25f,1.5f,2.f})
            for (const FVector2D Viewport : {FVector2D(1920,1080),FVector2D(800,600),FVector2D(640,360),FVector2D(720,1280)})
            {
                double Time = 0.; const FGeometryMap Geometry = Layout(Fixture, Viewport, DPI, Time);
                const FGeometry* Frame = ProbeGeometry(*this, Fixture, Geometry, TEXT("Frame"));
                const FGeometry* Grid = ProbeGeometry(*this, Fixture, Geometry, TEXT("BuildGrid"));
                const FGeometry* GridViewport = ProbeGeometry(*this, Fixture, Geometry, TEXT("BuildGridViewport"));
                const FGeometry* Pager = ProbeGeometry(*this, Fixture, Geometry, TEXT("BuildPager"));
                if (!Frame || !Grid || !GridViewport || !Pager) return false;
                TestTrue(TEXT("The complete five-column grid fits its responsive viewport"),Inside(*Grid,*GridViewport));
                TestTrue(TEXT("The grid retains all five source columns on either page"),FMath::IsNearlyEqual(static_cast<double>(Grid->GetLocalSize().X),650.,.01));
                TestTrue(TEXT("The grid retains both source rows on either page"),FMath::IsNearlyEqual(static_cast<double>(Grid->GetLocalSize().Y),340.,.01));
                const FString LayoutKey=FString::Printf(TEXT("%.2f:%d:%d"),DPI,static_cast<int32>(Viewport.X),static_cast<int32>(Viewport.Y));
                for (int32 Index=0;Index<PageTypes.Num();++Index)
                {
                    const int32 Type=PageTypes[Index];SeenTypes.Add(Type);
                    const FString ProbeName = FString::Printf(TEXT("BuildCard%d"), Type);
                    const FString ArtProbe = FString::Printf(TEXT("BuildArt%d"), Type);
                    const FGeometry* Card = ProbeGeometry(*this, Fixture, Geometry, *ProbeName);
                    const FGeometry* Art = ProbeGeometry(*this, Fixture, Geometry, *ArtProbe);
                    if (!Card || !Art) return false;
                    TestTrue(ProbeName+TEXT(" is visible inside the actual dialog"),Inside(*Card,*Frame));
                    TestTrue(ProbeName+TEXT(" retains source card width instead of filling a sparse page"),FMath::IsNearlyEqual(static_cast<double>(Card->GetLocalSize().X),120.,.01));
                    TestTrue(ProbeName+TEXT(" retains source card height instead of filling a sparse page"),FMath::IsNearlyEqual(static_cast<double>(Card->GetLocalSize().Y),160.,.01));
                    const FVector2D CardOrigin=Grid->AbsoluteToLocal(Card->LocalToAbsolute(FVector2D::ZeroVector));
                    const FVector2D ExpectedOrigin((Index%5)*130.+5.,(Index/5)*170.+5.);
                    TestTrue(ProbeName+TEXT(" occupies its original row/column position"),(CardOrigin-ExpectedOrigin).Size()<.1);
                    const TSharedPtr<SWidget> Button=Fixture.Probes.FindChecked(FName(*ProbeName));
                    TestTrue(ProbeName+TEXT(" remains inspectable even when construction is locked"),Button->IsEnabled());
                    const FVector2D OriginalArtSize=Fixture.Probes.FindChecked(FName(*ArtProbe))->GetDesiredSize();
                    TestTrue(ArtProbe+TEXT(" retains the original 120x160 menu image dimensions"),(OriginalArtSize-FVector2D(120,160)).Size()<.01);
                    const FVector2D VisibleArtSize=Art->LocalToAbsolute(Art->GetLocalSize())-Art->LocalToAbsolute(FVector2D::ZeroVector);
                    TestTrue(ArtProbe+TEXT(" remains inside its card"),Inside(*Art,*Card));
                    if (TestTrue(ArtProbe+TEXT(" has positive original/rendered dimensions"),OriginalArtSize.X>0&&OriginalArtSize.Y>0&&VisibleArtSize.X>0&&VisibleArtSize.Y>0))
                        TestTrue(ArtProbe+TEXT(" preserves the original image aspect on every page"),FMath::IsNearlyEqual(VisibleArtSize.X/VisibleArtSize.Y,OriginalArtSize.X/OriginalArtSize.Y,.001));
                    if(Index==0)
                    {
                        const FVector2D AbsoluteSize=Card->LocalToAbsolute(Card->GetLocalSize())-Card->LocalToAbsolute(FVector2D::ZeroVector);
                        const FVector2D Origin=Card->LocalToAbsolute(FVector2D::ZeroVector)-Frame->LocalToAbsolute(FVector2D::ZeroVector);
                        const FVector2D PagerOrigin=Pager->LocalToAbsolute(FVector2D::ZeroVector)-Frame->LocalToAbsolute(FVector2D::ZeroVector);
                        if(Page==0){FirstPageCardSizes.Add(LayoutKey,AbsoluteSize);FirstPageOrigins.Add(LayoutKey,Origin);FirstPagePagerOrigins.Add(LayoutKey,PagerOrigin);}
                        else
                        {
                            TestTrue(TEXT("Page-two Academy is exactly the same rendered card size as page one"),(AbsoluteSize-FirstPageCardSizes.FindChecked(LayoutKey)).Size()<.1);
                            TestTrue(TEXT("Page-two Academy stays in the first source grid position"),(Origin-FirstPageOrigins.FindChecked(LayoutKey)).Size()<.1);
                            TestTrue(TEXT("Page-two footer stays fixed for either sparse layout"),(PagerOrigin-FirstPagePagerOrigins.FindChecked(LayoutKey)).Size()<.1);
                        }
                    }
                }
            }
        }
        TestEqual(TEXT("All thirteen original Buildings cards remain reachable across both real pages"), SeenTypes.Num(), 13);
        for (int32 Type : {9,10,16,26,51,116}) TestTrue(TEXT("Juicer, Planner, HCC, Academy, Catapult and Monster Lab remain discoverable"), SeenTypes.Contains(Type));
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMPlannerNativeLayoutInputTest, "BackyardMMO.UI.YardPlannerActualSnapshotLayoutAndPointerMoves",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMPlannerNativeLayoutInputTest::RunTest(const FString& Parameters)
    {
        if (!TestTrue(TEXT("The native Slate application is initialized"), FSlateApplication::IsInitialized())) return false;
        UBYMSettings* Settings = GetMutableDefault<UBYMSettings>();
        const int32 OldBots=Settings->RivalBotCount,OldCells=Settings->YardCells,OldResources=Settings->StartingResources,OldFloor=Settings->ResourceStorageFloor;
        const float OldConstruction=Settings->ConstructionTimeMultiplier;
        Settings->RivalBotCount=0;Settings->YardCells=100;Settings->StartingResources=1000000;Settings->ResourceStorageFloor=1000000;Settings->ConstructionTimeMultiplier=1;
        ON_SCOPE_EXIT {Settings->RivalBotCount=OldBots;Settings->YardCells=OldCells;Settings->StartingResources=OldResources;Settings->ResourceStorageFloor=OldFloor;Settings->ConstructionTimeMultiplier=OldConstruction;};
        auto Parse=[](const FString& Text){TSharedPtr<FJsonObject> O;FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),O);return O;};
        auto Object=[](const TSharedPtr<FJsonObject>& O,const TCHAR* Key){const TSharedPtr<FJsonObject>* V=nullptr;return O&&O->TryGetObjectField(Key,V)&&V?*V:TSharedPtr<FJsonObject>();};
        auto Number=[](const TSharedPtr<FJsonObject>& O,const TCHAR* Key){double V=0.;if(O)O->TryGetNumberField(Key,V);return V;};
        auto Flag=[](const TSharedPtr<FJsonObject>& O,const TCHAR* Key){bool V=false;return O&&O->TryGetBoolField(Key,V)&&V;};
        const FString Account(TEXT("native-planner"));FString Error;FBYMSimulation Seed;
        if(!TestTrue(TEXT("Initialize native planner world"),Seed.Initialize(nullptr,Error))||!TestTrue(TEXT("Add native planner owner"),Seed.AddPlayer(Account,Account,Error)))return false;
        const auto Save=Seed.Serialize();const auto Owner=Save->GetArrayField(TEXT("yards"))[0]->AsObject();
        Object(Owner,TEXT("economy"))->SetArrayField(TEXT("mushrooms"),TArray<TSharedPtr<FJsonValue>>());
        for(const auto& Value:Owner->GetArrayField(TEXT("buildings")))if(Number(Value->AsObject(),TEXT("type"))==14)
        {Value->AsObject()->SetNumberField(TEXT("level"),3);Value->AsObject()->SetNumberField(TEXT("targetLevel"),3);Value->AsObject()->SetNumberField(TEXT("hp"),20000);}
        FBYMSimulation Simulation;if(!TestTrue(TEXT("Load source Town Hall3 prerequisites"),Simulation.Initialize(Save,Error))){AddError(Error);return false;}
        if(!TestTrue(TEXT("Construct actual Planner through host command"),Flag(Parse(Simulation.Execute(Account,TEXT("build"),TEXT("{\"type\":10,\"x\":80,\"y\":80}"))),TEXT("ok"))))return false;
        Simulation.Tick(Number(Parse(Simulation.Snapshot(Account,FString())),TEXT("now"))+86400.,0.f);
        const FName Name=MakeUniqueObjectName(GetTransientPackage(),UWorld::StaticClass(),TEXT("BYMNativePlannerWorld"));
        UWorld* World=UWorld::CreateWorld(EWorldType::Editor,false,Name,GetTransientPackage(),true);
        if(!TestNotNull(TEXT("Create native controller world"),World))return false;
        ON_SCOPE_EXIT{World->DestroyWorld(false);if(World->IsRooted())World->RemoveFromRoot();};
        FActorSpawnParameters Spawn;Spawn.ObjectFlags=RF_Transient;
        ABYMPlayerController* Controller=World->SpawnActor<ABYMPlayerController>(ABYMPlayerController::StaticClass(),FTransform::Identity,Spawn);
        if(!TestNotNull(TEXT("Spawn actual enrichment controller"),Controller))return false;
        const FString Enriched=Controller->EnrichSnapshotForAutomation(Simulation.Snapshot(Account,FString()));const auto Snapshot=Parse(Enriched);
        if(!TestTrue(TEXT("Completed Planner is available after real host construction"),Flag(Object(Object(Snapshot,TEXT("home")),TEXT("planner")),TEXT("available"))))return false;
        TestFalse(TEXT("The home summary deliberately has no building array"),Object(Snapshot,TEXT("home"))->HasField(TEXT("buildings")));
        const auto Yard=Object(Snapshot,TEXT("yard"));TSharedPtr<FJsonObject> Collector,Town;
        for(const auto& Value:Yard->GetArrayField(TEXT("buildings")))
        {if(Number(Value->AsObject(),TEXT("type"))==1)Collector=Value->AsObject();if(Number(Value->AsObject(),TEXT("type"))==14)Town=Value->AsObject();}
        if(!TestTrue(TEXT("Displayed yard contains the actual selectable structures"),Collector.IsValid()&&Town.IsValid()))return false;
        for(const float DPI:{1.f,1.25f,1.5f,2.f})for(const FVector2D Viewport:{FVector2D(640,360),FVector2D(800,600),FVector2D(1920,1080),FVector2D(720,1280)})
        {
            const auto Fixture=BYMUIAutomation::BuildPlannerFixture(Enriched);if(!Ready(*this,Fixture))return false;
            double Time=0.;const auto Geometry=Layout(Fixture,Viewport,DPI,Time);const FGeometry Root=FGeometry::MakeRoot(Viewport/DPI,FSlateLayoutTransform(DPI));
            const FGeometry* Frame=ProbeGeometry(*this,Fixture,Geometry,TEXT("Frame"));const FGeometry* Body=ProbeGeometry(*this,Fixture,Geometry,TEXT("Body"));
            if(Frame)TestTrue(TEXT("Planner frame fits small screens and high DPI"),Inside(*Frame,Root));
            for(const TCHAR* Region:{TEXT("PlannerCanvas"),TEXT("PlannerTools"),TEXT("PlannerStatus"),TEXT("PlannerZoomIn"),TEXT("PlannerZoomOut"),TEXT("PlannerRanges"),TEXT("PlannerExpand")})
            {
                const FGeometry* G=ProbeGeometry(*this,Fixture,Geometry,Region);
                if(G&&Body){TestTrue(FString(Region)+TEXT(" stays inside the native form"),Inside(*G,*Body));TestTrue(FString(Region)+TEXT(" has usable area"),G->GetLocalSize().X>0&&G->GetLocalSize().Y>0);}
            }
        }
        for(const float DPI:{1.f,1.5f,2.f})for(const FVector2D Viewport:{FVector2D(640,360),FVector2D(1920,1080)})
        {
            const auto StoreFixture=BYMUIAutomation::BuildPlannerFixture(Enriched,TEXT("Store"));if(!Ready(*this,StoreFixture))return false;
            double StoreTime=0.;const auto StoreGeometry=Layout(StoreFixture,Viewport,DPI,StoreTime);
            const FGeometry* StoreBody=ProbeGeometry(*this,StoreFixture,StoreGeometry,TEXT("Body"));
            const FGeometry* StoreActions=ProbeGeometry(*this,StoreFixture,StoreGeometry,TEXT("Actions"));
            if(StoreBody&&StoreActions)TestTrue(TEXT("Back-to-Planner, Decorations and Buy remain inside the store"),Inside(*StoreActions,*StoreBody));
        }
        const auto Fixture=BYMUIAutomation::BuildPlannerFixture(Enriched,TEXT("Canvas"));if(!Ready(*this,Fixture))return false;
        double Time=0.;const FVector2D Viewport(565,425);auto Geometry=Layout(Fixture,Viewport,1.f,Time);
        const FGeometry* G=ProbeGeometry(*this,Fixture,Geometry,TEXT("PlannerCanvas"));if(!G||!Fixture.ObservedAction||!Fixture.ReadState)return false;
        const auto Canvas=Fixture.Probes.FindChecked(FName(TEXT("PlannerCanvas")));
        const FVector2D Center(Number(Yard,TEXT("minX"))+Number(Yard,TEXT("width"))*.5,Number(Yard,TEXT("minY"))+Number(Yard,TEXT("height"))*.5);
        auto Screen=[&](const FVector2D& Cell){return G->LocalToAbsolute((Cell-Center)*6.+Viewport*.5);};
        auto Click=[&](const FVector2D& Position)
        {
            TSet<FKey> Pressed;Pressed.Add(EKeys::LeftMouseButton);
            const FPointerEvent Down(0,Position,Position,Pressed,EKeys::LeftMouseButton,0.f,FModifierKeysState());
            TestTrue(TEXT("Planner handles pointer down before the yard"),Canvas->OnMouseButtonDown(*G,Down).IsEventHandled());
            const FPointerEvent Up(0,Position,Position,TSet<FKey>(),EKeys::LeftMouseButton,0.f,FModifierKeysState());
            TestTrue(TEXT("Planner handles pointer release before the yard"),Canvas->OnMouseButtonUp(*G,Up).IsEventHandled());
        };
        const double Half=Number(Collector,TEXT("size"))*.5;const FVector2D Original(Number(Collector,TEXT("x")),Number(Collector,TEXT("y")));
        FVector2D Target=FVector2D::ZeroVector;bool FoundTarget=false;
        for(int32 Y=60;Y<75&&!FoundTarget;++Y)for(int32 X=70;X<90&&!FoundTarget;++X)
        {
            const double Footprint=Half*2.;bool Clear=true;
            auto Overlaps=[&](const TSharedPtr<FJsonObject>& Item,double OtherSize)
            {const double IX=Number(Item,TEXT("x")),IY=Number(Item,TEXT("y"));return X<IX+OtherSize&&X+Footprint>IX&&Y<IY+OtherSize&&Y+Footprint>IY;};
            for(const auto& Value:Yard->GetArrayField(TEXT("buildings")))if(Value->AsObject()!=Collector&&Overlaps(Value->AsObject(),Number(Value->AsObject(),TEXT("size"))))Clear=false;
            for(const auto& Value:Object(Yard,TEXT("economy"))->GetArrayField(TEXT("mushrooms")))if(Overlaps(Value->AsObject(),1.5))Clear=false;
            if(Clear){FoundTarget=true;Target=FVector2D(X,Y);}
        }
        if(!TestTrue(TEXT("Find an actual free visible cell after mushroom growth"),FoundTarget))return false;
        Click(Screen(Original+FVector2D(Half,Half)));
        TestTrue(TEXT("First click picks up the real displayed-yard building"),Flag(Parse(Fixture.ReadState()),TEXT("selected")));
        TestTrue(TEXT("Picking up sends no host command"),Fixture.ObservedAction->IsEmpty());
        Click(Screen(Target+FVector2D(.01+Half,.01+Half)));
        TestFalse(TEXT("Second click ends the local preview"),Flag(Parse(Fixture.ReadState()),TEXT("selected")));
        const auto Request=Parse(*Fixture.ObservedAction);if(!TestTrue(TEXT("Actual pointer interaction emits a move request"),Request.IsValid()))return false;
        TestEqual(TEXT("Move uses snapped existing host grid X"),Number(Request,TEXT("x")),Target.X);TestEqual(TEXT("Move uses snapped existing host grid Y"),Number(Request,TEXT("y")),Target.Y);
        TestEqual(TEXT("Move keeps original expectedX for stale protection"),Number(Request,TEXT("expectedX")),Original.X);
        TestTrue(TEXT("Real server accepts the actual native widget's move payload"),Flag(Parse(Simulation.Execute(Account,TEXT("plannerMove"),*Fixture.ObservedAction)),TEXT("ok")));
        Fixture.ObservedAction->Empty();
        Click(Screen(Original+FVector2D(Half,Half)));
        Click(Screen(FVector2D(Number(Town,TEXT("x"))+Half+.01,Number(Town,TEXT("y"))+Half+.01)));
        TestFalse(TEXT("Invalid drop cancels and restores the original display"),Flag(Parse(Fixture.ReadState()),TEXT("selected")));
        TestTrue(TEXT("Blocked drop sends no move command"),Fixture.ObservedAction->IsEmpty());
        Click(Screen(Original+FVector2D(Half,Half)));
        const FKeyEvent Escape(EKeys::Escape,FModifierKeysState(),0,false,0,0);
        TestTrue(TEXT("Escape is consumed by the planner"),Canvas->OnKeyDown(*G,Escape).IsEventHandled());
        TestFalse(TEXT("Escape cancels a picked building"),Flag(Parse(Fixture.ReadState()),TEXT("selected")));
        const FVector2D Pointer=G->LocalToAbsolute(Viewport*.5);
        const FPointerEvent Wheel(0,Pointer,Pointer,TSet<FKey>(),FKey(),1.f,FModifierKeysState());
        TestTrue(TEXT("Wheel zoom is consumed before the yard camera"),Canvas->OnMouseWheel(*G,Wheel).IsEventHandled());
        TestTrue(TEXT("Wheel uses original .75 zoom step"),FMath::IsNearlyEqual(Number(Parse(Fixture.ReadState()),TEXT("zoom")),.75,1e-6));
        Canvas->OnMouseWheel(*G,Wheel);TestTrue(TEXT("Wheel uses original1.2 maximum"),FMath::IsNearlyEqual(Number(Parse(Fixture.ReadState()),TEXT("zoom")),1.2,1e-6));
        Canvas->OnMouseWheel(*G,Wheel);TestTrue(TEXT("Zoom cannot scroll beyond the source maximum"),FMath::IsNearlyEqual(Number(Parse(Fixture.ReadState()),TEXT("zoom")),1.2,1e-6));
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMMissionDiscoveryTest, "BackyardMMO.UI.FreshHostMissionDiscoveryAndHomeVisibility",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMMissionDiscoveryTest::RunTest(const FString& Parameters)
    {
        if (!TestTrue(TEXT("An initialized Slate application is required"), FSlateApplication::IsInitialized())) return false;
        UBYMSettings* Settings = GetMutableDefault<UBYMSettings>();
        const int32 PreviousBots = Settings->RivalBotCount; Settings->RivalBotCount = 0;
        ON_SCOPE_EXIT { Settings->RivalBotCount = PreviousBots; };
        FBYMSimulation Simulation; FString Error;
        if (!TestTrue(TEXT("Initialize the actual host simulation"), Simulation.Initialize(nullptr, Error))) { AddError(Error); return false; }
        const FString Account = TEXT("mission-discovery"), Rival = TEXT("mission-discovery-rival");
        if (!TestTrue(TEXT("Create the actual owner yard"), Simulation.AddPlayer(Account, Account, Error))
            || !TestTrue(TEXT("Create a yard to scout"), Simulation.AddPlayer(Rival, Rival, Error))) { AddError(Error); return false; }
        const FName Name = MakeUniqueObjectName(GetTransientPackage(), UWorld::StaticClass(), TEXT("BYMMissionDiscoveryWorld"));
        UWorld* World = UWorld::CreateWorld(EWorldType::Editor, false, Name, GetTransientPackage(), true);
        if (!TestNotNull(TEXT("Create an isolated editor world"), World)) return false;
        ON_SCOPE_EXIT { World->DestroyWorld(false); if (World->IsRooted()) World->RemoveFromRoot(); };
        FActorSpawnParameters Spawn; Spawn.ObjectFlags = RF_Transient;
        ABYMPlayerController* Controller = World->SpawnActor<ABYMPlayerController>(ABYMPlayerController::StaticClass(), FTransform::Identity, Spawn);
        if (!TestNotNull(TEXT("Spawn the actual controller for its catalog loader"), Controller)) return false;
        const FString Enriched = Controller->EnrichSnapshotForAutomation(Simulation.Snapshot(Account, FString()));
        for (const FVector2D Viewport : {FVector2D(1920,1080), FVector2D(640,360)})
        {
            // No synthetic catalog or mission states: this enters through the
            // actual home HUD builder, including the newly visible entry point.
            const BYMUIAutomation::FFixture Fixture = BYMUIAutomation::BuildMissionFixture(Enriched, TEXT("HUD"), FString(), Viewport);
            if (!Ready(*this, Fixture)) return false;
            double Time = 0.; const FGeometryMap Geometry = Layout(Fixture, Viewport, 1.f, Time);
            const FGeometry* Dock = ProbeGeometry(*this, Fixture, Geometry, TEXT("MissionDock"));
            const FGeometry* Entry = ProbeGeometry(*this, Fixture, Geometry, TEXT("MissionEntry"));
            if (Dock && Entry) TestTrue(TEXT("The mission entry remains inside its visible home HUD dock"), Inside(*Entry, *Dock));
            TestTrue(TEXT("The actual home dock is visible"), Fixture.Probes.FindChecked(FName(TEXT("MissionDock")))->GetVisibility().IsVisible());
            if (Viewport.Y >= 600.)
            {
                // Existing completed starter structures legitimately satisfy
                // these exact source IDs when the extension is introduced.
                for (const TCHAR* Id : {TEXT("MissionRow_CR3"),TEXT("MissionRow_CR2"),TEXT("MissionRow_S1")})
                    TestTrue(FString(TEXT("Original ready quest enters the actual menu: ")) + Id, Fixture.Probes.Contains(FName(Id)));
            }
        }
        const BYMUIAutomation::FFixture Info = BYMUIAutomation::BuildMissionFixture(Enriched, TEXT("Info"), TEXT("CR3"));
        if (!Ready(*this, Info)) return false;
        const TSharedPtr<SWidget>* Title = Info.Probes.Find(FName(TEXT("Title")));
        if (TestTrue(TEXT("The real mission detail has its title leaf"), Title && Title->IsValid()))
            TestEqual(TEXT("The controller resolves the original source mission name"), StaticCastSharedPtr<STextBlock>(*Title)->GetText().ToString(), FString(TEXT("Home Sweet Home")));
        const TSharedPtr<SWidget>* Hint = Info.Probes.Find(FName(TEXT("MissionHint")));
        if (TestTrue(TEXT("The detail has a live hint leaf"), Hint && Hint->IsValid()))
            TestTrue(TEXT("A ready source mission hides its pending hint"), StaticCastSharedPtr<STextBlock>(*Hint)->GetText().IsEmpty());
        const FString Scouting = Controller->EnrichSnapshotForAutomation(Simulation.Snapshot(Account, Rival));
        for (const BYMUIAutomation::FFixture& Hidden : {
            BYMUIAutomation::BuildMissionFixture(Scouting, TEXT("HUD")),
            BYMUIAutomation::BuildMissionFixture(Enriched, TEXT("HUDMap"))})
        {
            if (!Ready(*this, Hidden)) return false;
            TestFalse(TEXT("The mission dock hides while scouting or using the Map Room"), Hidden.Probes.FindChecked(FName(TEXT("MissionDock")))->GetVisibility().IsVisible());
            TestFalse(TEXT("The input blocker itself hides, so cached bounds cannot block the yard"), Hidden.Probes.FindChecked(FName(TEXT("MissionPanel")))->GetVisibility().IsVisible());
        }
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMMissionLayoutTest, "BackyardMMO.UI.MissionDockDetailsAndPartialClaimContainment",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMMissionLayoutTest::RunTest(const FString& Parameters)
    {
        for (const TCHAR* Variant : {TEXT("MissionsDock"),TEXT("MissionsPinned"),TEXT("MissionsMinimized"),TEXT("MissionsMaximized"),
            TEXT("MissionInfo"),TEXT("MissionLongInfo"),TEXT("MissionPartial"),TEXT("MissionNoHousing"),TEXT("MissionStalePartial")})
        {
            for (float DPI : {1.f,1.25f,1.5f,2.f})
            {
                for (const FVector2D Viewport : {FVector2D(640,360),FVector2D(1920,1080),FVector2D(800,600),FVector2D(720,1280)})
                {
                    const BYMUIAutomation::FFixture Fixture = BYMUIAutomation::BuildLayoutFixture(FName(Variant));
                    if (!Ready(*this, Fixture)) return false;
                    double Time = 0.; const FGeometryMap Geometry = Layout(Fixture, Viewport, DPI, Time);
                    const bool Dock = FString(Variant).StartsWith(TEXT("Missions"));
                    const FGeometry* Panel = ProbeGeometry(*this, Fixture, Geometry, Dock ? TEXT("MissionPanel") : TEXT("Frame"));
                    if (Dock)
                    {
                        const FGeometry* Entry = ProbeGeometry(*this, Fixture, Geometry, TEXT("MissionEntry"));
                        if (Panel && Entry) TestTrue(TEXT("Source header entry remains inside the panel"), Inside(*Entry, *Panel));
                        if (FString(Variant) != TEXT("MissionsMinimized"))
                        {
                            const FGeometry* List = ProbeGeometry(*this, Fixture, Geometry, TEXT("MissionList"));
                            if (Panel && List) TestTrue(TEXT("The scrolling source rows stay inside the panel"), Inside(*List, *Panel));
                        }
                        int32 Rows = 0;
                        for (const auto& Probe : Fixture.Probes) if (Probe.Key.ToString().StartsWith(TEXT("MissionRow_"))) ++Rows;
                        const int32 ExpectedRows = FString(Variant) == TEXT("MissionsMinimized") ? 0 : FString(Variant) == TEXT("MissionsPinned") ? 16 : 15;
                        TestEqual(TEXT("All five ready rows plus ten pending, with a separate optional pin"), Rows, ExpectedRows);
                    }
                    else
                    {
                        const FGeometry* Body = ProbeGeometry(*this, Fixture, Geometry, TEXT("Body"));
                        const FGeometry* Content = ProbeGeometry(*this, Fixture, Geometry, TEXT("MissionContent"));
                        const FGeometry* Actions = ProbeGeometry(*this, Fixture, Geometry, TEXT("Actions"));
                        const FGeometry* Collect = ProbeGeometry(*this, Fixture, Geometry, TEXT("MissionCollect"));
                        if (Panel && Body) TestTrue(TEXT("Mission detail body stays inside its source paper frame"), Inside(*Body, *Panel));
                        if (Body && Content) TestTrue(TEXT("Long mission content remains in the scroll region"), Inside(*Content, *Body));
                        if (Body && Actions) TestTrue(TEXT("Mission confirmation actions stay visible below scrolling text"), Inside(*Actions, *Body));
                        if (Actions && Collect)
                        {
                            TestTrue(TEXT("Collect retains a nonzero click target"), Collect->GetLocalSize().X > 0. && Collect->GetLocalSize().Y > 0.);
                            TestTrue(TEXT("Collect stays inside the footer"), Inside(*Collect, *Actions));
                        }
                        if (FString(Variant) == TEXT("MissionPartial") || FString(Variant) == TEXT("MissionNoHousing"))
                        {
                            const TSharedPtr<SWidget>* Loss = Fixture.Probes.Find(FName(TEXT("MissionLoss")));
                            if (TestTrue(TEXT("Partial reward warning is an actual text leaf"), Loss && Loss->IsValid()))
                            {
                                const FString Message = StaticCastSharedPtr<STextBlock>(*Loss)->GetText().ToString();
                                TestTrue(TEXT("Partial collection explicitly names permanent reward loss"), Message.Contains(TEXT("Permanently lose:")));
                                TestTrue(TEXT("Partial collection explicitly marks the quest collected"), Message.Contains(TEXT("cannot be collected again")));
                                if (FString(Variant) == TEXT("MissionNoHousing")) TestTrue(TEXT("No-room collection visibly grants zero monsters"), Message.Contains(TEXT("Receive: 0")));
                            }
                        }
                        if (FString(Variant) == TEXT("MissionStalePartial"))
                        {
                            const TSharedPtr<STextBlock> Status = StaticCastSharedPtr<STextBlock>(Fixture.Probes.FindChecked(FName(TEXT("Status"))));
                            TestTrue(TEXT("An expired partial quote asks the player to review again"), Status->GetText().ToString().Contains(TEXT("changed")));
                        }
                    }
                }
            }
        }
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLoginLayoutTest, "BackyardMMO.UI.LoginLayoutAcrossResizeAndDPI",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMLoginLayoutTest::RunTest(const FString& Parameters)
    {
        if (!TestTrue(TEXT("Slate must be initialized before constructing UI fixtures"), FSlateApplication::IsInitialized())) return false;
        for (const TCHAR* Variant : {TEXT("Login"), TEXT("LoginLongStatus")})
        {
            for (const float DPI : {1.f, 1.25f, 1.5f})
            {
                const BYMUIAutomation::FFixture Fixture = BYMUIAutomation::BuildLayoutFixture(FName(Variant));
                if (!Ready(*this, Fixture)) return false;
                double Time = 1.;
                // Reuse the same widgets while resizing, including narrow -> wide.
                for (const FVector2D Viewport : {FVector2D(800, 600), FVector2D(1920, 1080), FVector2D(1280, 720), FVector2D(2560, 1440)})
                {
                    const FGeometryMap Geometry = Layout(Fixture, Viewport, DPI, Time);
                    const FGeometry Root = FGeometry::MakeRoot(Viewport / DPI, FSlateLayoutTransform(DPI));
                    const FGeometry* Frame = ProbeGeometry(*this, Fixture, Geometry, TEXT("Frame"));
                    const FGeometry* Body = ProbeGeometry(*this, Fixture, Geometry, TEXT("Body"));
                    const FGeometry* Actions = ProbeGeometry(*this, Fixture, Geometry, TEXT("Actions"));
                    const FGeometry* Status = ProbeGeometry(*this, Fixture, Geometry, TEXT("Status"));
                    if (Frame) TestTrue(TEXT("The entire login frame fits the viewport"), Inside(*Frame, Root));
                    if (Body && Frame) TestTrue(TEXT("The login form remains inside its frame"), Inside(*Body, *Frame));
                    if (Actions && Body) TestTrue(TEXT("Login actions remain inside the form"), Inside(*Actions, *Body));
                    if (Status && Body) TestTrue(TEXT("Long host status stays in its bounded region inside the form"), Inside(*Status, *Body));
                    if (FString(Variant) == TEXT("LoginLongStatus"))
                    {
                        const FGeometry* Paragraph = ProbeGeometry(*this, Fixture, Geometry, TEXT("Paragraph"));
                        const TSharedPtr<SWidget>* ParagraphWidget = Fixture.Probes.Find(FName(TEXT("Paragraph")));
                        if (Paragraph && ParagraphWidget && (*ParagraphWidget)->GetType() == FName(TEXT("STextBlock")))
                        {
                            const TSharedPtr<STextBlock> Message = StaticCastSharedPtr<STextBlock>(*ParagraphWidget);
                            TestTrue(TEXT("The actual long-status fixture includes an unbroken host-error token"), Message->GetText().ToString().Contains(FString::ChrN(80, TEXT('W'))));
                            if (Status) TestTrue(TEXT("An unbroken host-error token wraps within the status width"), Message->GetDesiredSize().X <= Status->GetLocalSize().X + 2.);
                        }
                    }
                    SingleLine(*this, Fixture, Geometry, TEXT("Title"), DPI);
                    SingleLine(*this, Fixture, Geometry, TEXT("Caption"), DPI);
                }
            }
        }
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMSharedDialogLayoutTest, "BackyardMMO.UI.SharedDialogAndHUDContainment",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMSharedDialogLayoutTest::RunTest(const FString& Parameters)
    {
        if (!TestTrue(TEXT("Slate must be initialized before constructing UI fixtures"), FSlateApplication::IsInitialized())) return false;
        for (const TCHAR* Variant : {TEXT("SharedDialog"), TEXT("HUD")})
        {
            for (const float DPI : {1.f, 1.25f, 1.5f})
            {
                const BYMUIAutomation::FFixture Fixture = BYMUIAutomation::BuildLayoutFixture(FName(Variant));
                if (!Ready(*this, Fixture)) return false;
                double Time = 1.;
                for (const FVector2D Viewport : {FVector2D(800, 600), FVector2D(1920, 1080), FVector2D(1280, 720)})
                {
                    const FGeometryMap Geometry = Layout(Fixture, Viewport, DPI, Time);
                    const FGeometry Root = FGeometry::MakeRoot(Viewport / DPI, FSlateLayoutTransform(DPI));
                    SingleLine(*this, Fixture, Geometry, TEXT("Title"), DPI);
                    SingleLine(*this, Fixture, Geometry, TEXT("Caption"), DPI);
                    const bool bHUD = FString(Variant) == TEXT("HUD");
                    for (const TCHAR* Name : {bHUD ? TEXT("StatusPanel") : TEXT("Frame"), TEXT("Actions"), TEXT("Status")})
                    {
                        const FGeometry* Item = ProbeGeometry(*this, Fixture, Geometry, Name);
                        if (Item) TestTrue(FString(Variant) + TEXT(" keeps ") + Name + TEXT(" within the viewport"), Inside(*Item, Root));
                    }
                    const FGeometry* Paragraph = ProbeGeometry(*this, Fixture, Geometry, TEXT("Paragraph"));
                    const FGeometry* Body = ProbeGeometry(*this, Fixture, Geometry, bHUD ? TEXT("StatusPanel") : TEXT("Body"));
                    if (Paragraph && Body) TestTrue(TEXT("Wrapped explanatory text stays inside its allotted body"), Inside(*Paragraph, *Body));
                }
            }
        }
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCanonicalUIImageLayoutTest, "BackyardMMO.UI.CanonicalImageAspectDuringTextureReadiness",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMCanonicalUIImageLayoutTest::RunTest(const FString& Parameters)
    {
        if (!TestTrue(TEXT("Slate must be initialized before constructing UI fixtures"), FSlateApplication::IsInitialized())) return false;
        for (const TCHAR* Variant : {TEXT("Login"), TEXT("ColdAssets")})
        {
            const BYMUIAutomation::FFixture Fixture = BYMUIAutomation::BuildLayoutFixture(FName(Variant));
            if (!Ready(*this, Fixture)) return false;
            double Time = 1.;
            for (const FVector2D Viewport : {FVector2D(800, 600), FVector2D(1920, 1080)})
            {
                const FGeometryMap Geometry = Layout(Fixture, Viewport, 1.25f, Time);
                const FGeometry* Logo = ProbeGeometry(*this, Fixture, Geometry, TEXT("Logo"));
                const FGeometry* Body = ProbeGeometry(*this, Fixture, Geometry, TEXT("Body"));
                if (!Logo) continue;
                const FVector2D Desired = Fixture.Probes.FindChecked(FName(TEXT("Logo")))->GetDesiredSize();
                TestEqual(TEXT("Logo desired width comes from its original PNG"), Desired.X, 518.);
                TestEqual(TEXT("Logo desired height comes from its original PNG"), Desired.Y, 160.);
                const FVector2D Min = Logo->LocalToAbsolute(FVector2D::ZeroVector), Max = Logo->LocalToAbsolute(Logo->GetLocalSize());
                const FVector2D Size = Max - Min;
                TestTrue(TEXT("The arranged logo preserves the original 518:160 aspect"), Size.Y > 0 && FMath::IsNearlyEqual(Size.X / Size.Y, 518. / 160., .001));
                if (Body) TestTrue(TEXT("The original-aspect logo fits inside its login body"), Inside(*Logo, *Body));
            }
        }
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMEconomyDialogLayoutTest, "BackyardMMO.UI.StoreMushroomAndDecorationContainment",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMEconomyDialogLayoutTest::RunTest(const FString& Parameters)
    {
        if (!TestTrue(TEXT("Slate must be initialized before constructing UI fixtures"), FSlateApplication::IsInitialized())) return false;
        for (const TCHAR* Variant : {TEXT("Store"), TEXT("StoreLongText"), TEXT("StoreSpeedups"), TEXT("Mushroom"), TEXT("Decoration")})
        {
            for (const float DPI : {1.f, 1.25f, 1.5f, 2.f})
            {
                const BYMUIAutomation::FFixture Fixture = BYMUIAutomation::BuildLayoutFixture(FName(Variant));
                if (!Ready(*this, Fixture)) return false;
                double Time = 1.;
                for (const FVector2D Viewport : {FVector2D(800, 600), FVector2D(1920, 1080), FVector2D(1024, 768), FVector2D(2560, 1440)})
                {
                    const FGeometryMap Geometry = Layout(Fixture, Viewport, DPI, Time);
                    const FGeometry Root = FGeometry::MakeRoot(Viewport / DPI, FSlateLayoutTransform(DPI));
                    const FGeometry* Frame = ProbeGeometry(*this, Fixture, Geometry, TEXT("Frame"));
                    const FGeometry* Body = ProbeGeometry(*this, Fixture, Geometry, TEXT("Body"));
                    const FGeometry* Actions = ProbeGeometry(*this, Fixture, Geometry, TEXT("Actions"));
                    const FGeometry* Status = ProbeGeometry(*this, Fixture, Geometry, TEXT("Status"));
                    if (Frame) TestTrue(FString(Variant) + TEXT(" keeps its full original frame in the viewport"), Inside(*Frame, Root));
                    if (Body && Frame) TestTrue(FString(Variant) + TEXT(" keeps its form inside the frame"), Inside(*Body, *Frame));
                    if (Actions && Body)
                    {
                        TestTrue(FString(Variant) + TEXT(" retains usable actions inside the form"), Inside(*Actions, *Body));
                        TestTrue(TEXT("Purchase and pick actions retain a positive arranged area"), Actions->GetLocalSize().X > 0 && Actions->GetLocalSize().Y > 0);
                    }
                    if (Status && Body) TestTrue(FString(Variant) + TEXT(" bounds status text within the form"), Inside(*Status, *Body));
                    SingleLine(*this, Fixture, Geometry, TEXT("Title"), DPI);
                }
            }
        }
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMWorkerStripLayoutTest, "BackyardMMO.UI.WorkerStripAcrossResizeAndDPI",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMWorkerStripLayoutTest::RunTest(const FString& Parameters)
    {
        if (!TestTrue(TEXT("Slate must be initialized before constructing UI fixtures"), FSlateApplication::IsInitialized())) return false;
        for (const float DPI : {1.f, 1.25f, 1.5f, 2.f})
        {
          for (const TCHAR* Variant : {TEXT("Workers"), TEXT("HUDWorkers")})
          {
            const BYMUIAutomation::FFixture Fixture = BYMUIAutomation::BuildLayoutFixture(FName(Variant));
            if (!Ready(*this, Fixture)) return false;
            double Time = 1.;
            for (const FVector2D Viewport : {FVector2D(640, 360), FVector2D(800, 450), FVector2D(800, 600), FVector2D(1920, 1080), FVector2D(600, 900)})
            {
                const FGeometryMap Geometry = Layout(Fixture, Viewport, DPI, Time);
                const FGeometry Root = FGeometry::MakeRoot(Viewport / DPI, FSlateLayoutTransform(DPI));
                const FGeometry* Strip = ProbeGeometry(*this, Fixture, Geometry, TEXT("Strip"));
                if (Strip) TestTrue(TEXT("All five worker slots fit the viewport"), Inside(*Strip, Root));
                double PreviousBottom = -1.e9;
                for (int32 Index = 0; Index < 5; ++Index)
                {
                    const FString Name = TEXT("Worker") + FString::FromInt(Index);
                    const FGeometry* Worker = ProbeGeometry(*this, Fixture, Geometry, *Name);
                    if (!Worker) continue;
                    if (Strip) TestTrue(TEXT("Worker button stays inside its actual strip"), Inside(*Worker, *Strip));
                    const FVector2D Minimum = Worker->LocalToAbsolute(FVector2D::ZeroVector);
                    const FVector2D Maximum = Worker->LocalToAbsolute(Worker->GetLocalSize());
                    TestTrue(TEXT("Worker buttons have visible nonzero clickable dimensions"), Maximum.X > Minimum.X && Maximum.Y > Minimum.Y);
                    TestTrue(TEXT("Worker slots remain vertically ordered without overlap"), Minimum.Y >= PreviousBottom - 1.);
                    PreviousBottom = Maximum.Y;
                }
                if (FString(Variant) == TEXT("HUDWorkers"))
                {
                    const FGeometry* Dock = ProbeGeometry(*this, Fixture, Geometry, TEXT("Actions"));
                    if (Strip && Dock)
                    {
                        const double WorkerBottom = Strip->LocalToAbsolute(Strip->GetLocalSize()).Y;
                        const double DockTop = Dock->LocalToAbsolute(FVector2D::ZeroVector).Y;
                        TestTrue(TEXT("Worker strip stays above the real gameplay dock at small sizes"), WorkerBottom <= DockTop + 1.);
                    }
                }
            }
          }
        }
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMMapRoomLayoutTest, "BackyardMMO.UI.MapRoomCanvasActionsAndDetailsAcrossResizeAndDPI",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMMapRoomLayoutTest::RunTest(const FString& Parameters)
    {
        if (!TestTrue(TEXT("Slate must be initialized before constructing the real map UI"), FSlateApplication::IsInitialized())) return false;
        for (const TCHAR* Variant : {TEXT("MapRoom"), TEXT("MapRoomLongText"), TEXT("MapRoomLocked"), TEXT("MapRoomPaged"), TEXT("MapRoomGlobe"), TEXT("MapAttack")})
        {
            for (const float DPI : {1.f, 1.25f, 1.5f, 2.f})
            {
                const BYMUIAutomation::FFixture Fixture = BYMUIAutomation::BuildLayoutFixture(FName(Variant));
                if (!Ready(*this, Fixture)) return false;
                double Time = 1.;
                for (const FVector2D Viewport : {FVector2D(640, 360), FVector2D(1920, 1080), FVector2D(800, 600), FVector2D(2560, 1440)})
                {
                    const FGeometryMap Geometry = Layout(Fixture, Viewport, DPI, Time);
                    const FGeometry Root = FGeometry::MakeRoot(Viewport / DPI, FSlateLayoutTransform(DPI));
                    const FGeometry* Frame = ProbeGeometry(*this, Fixture, Geometry, TEXT("Frame"));
                    const FGeometry* Body = ProbeGeometry(*this, Fixture, Geometry, TEXT("Body"));
                    const FGeometry* Actions = ProbeGeometry(*this, Fixture, Geometry, TEXT("Actions"));
                    if (Frame) TestTrue(FString(Variant) + TEXT(" keeps the complete map frame on-screen"), Inside(*Frame, Root));
                    if (Frame && Body) TestTrue(TEXT("The map body remains inside its source frame"), Inside(*Body, *Frame));
                    if (Actions && Body)
                    {
                        TestTrue(TEXT("Navigation and attack confirmation actions remain inside the form"), Inside(*Actions, *Body));
                        TestTrue(TEXT("Actions retain nonzero clickable dimensions"), Actions->GetLocalSize().X > 0 && Actions->GetLocalSize().Y > 0);
                    }
                    SingleLine(*this, Fixture, Geometry, TEXT("Title"), DPI);
                    const FGeometry* Screen = ProbeGeometry(*this, Fixture, Geometry, TEXT("PlanetScreen"));
                    if (Screen) TestTrue(TEXT("Planet fills the complete viewport without the yard popup margins"),
                        Inside(*Screen, Root) && Inside(Root, *Screen));
                    const FGeometry* Canvas = ProbeGeometry(*this, Fixture, Geometry, TEXT("MapCanvas"));
                    const bool bGlobeOnly = FString(Variant) == TEXT("MapRoomGlobe");
                    if (Canvas)
                    {
                        const FVector2D Extent = Canvas->LocalToAbsolute(Canvas->GetLocalSize()) - Canvas->LocalToAbsolute(FVector2D::ZeroVector);
                        TestTrue(TEXT("Planet uses the available horizontal area"), Extent.X + 2. >= Viewport.X * (bGlobeOnly ? 1. : .68));
                        TestTrue(TEXT("Planet retains at least 79 percent of the height at high DPI"), Extent.Y + 2. >= Viewport.Y * .79);
                    }
                    if (FString(Variant) == TEXT("MapAttack"))
                    {
                        const FGeometry* Modal = ProbeGeometry(*this, Fixture, Geometry, TEXT("PlanetModal"));
                        if (Modal && Frame) TestTrue(TEXT("The attack dialog stays inside a viewport-sized input blocker"),
                            Inside(*Frame, *Modal) && Inside(Root, *Modal) && Inside(*Modal, Root));
                        continue;
                    }
                    for (const TCHAR* Name : {TEXT("MapNavigation"), TEXT("MapDetails"), TEXT("MapPlaces")})
                    {
                        if (bGlobeOnly && FString(Name) != TEXT("MapNavigation"))
                        {
                            const TSharedPtr<SWidget>* Panel = Fixture.Probes.Find(FName(Name));
                            TestTrue(FString(Name) + TEXT(" leaves the hit-test layout when hidden"),
                                Panel && Panel->IsValid() && !Geometry.Contains(Panel->Get()));
                            continue;
                        }
                        const FGeometry* Region = ProbeGeometry(*this, Fixture, Geometry, Name);
                        if (Region && Body)
                        {
                            TestTrue(FString(Name) + TEXT(" stays inside the resized map form"), Inside(*Region, *Body));
                            TestTrue(FString(Name) + TEXT(" retains positive usable area"), Region->GetLocalSize().X > 0 && Region->GetLocalSize().Y > 0);
                        }
                    }
                    if (Canvas && Body) TestTrue(TEXT("The planet stays inside the screen body"), Inside(*Canvas, *Body));
                    if (bGlobeOnly) continue;
                    const FGeometry* Details = ProbeGeometry(*this, Fixture, Geometry, TEXT("MapDetails"));
                    if (Canvas && Details)
                    {
                        const double CanvasRight = Canvas->LocalToAbsolute(Canvas->GetLocalSize()).X;
                        const double DetailsLeft = Details->LocalToAbsolute(FVector2D::ZeroVector).X;
                        TestTrue(TEXT("The map and selected-cell details do not overlap"), CanvasRight <= DetailsLeft + 2.);
                    }
                }
            }
        }
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMMonsterManagementLayoutTest, "BackyardMMO.UI.HatcheryControlJuicerAndConfirmationContainment",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMMonsterManagementLayoutTest::RunTest(const FString& Parameters)
    {
        if (!TestTrue(TEXT("Slate must be initialized before constructing monster management UI"), FSlateApplication::IsInitialized())) return false;
        for (const TCHAR* Variant : {TEXT("HCC"), TEXT("HCCLongText"), TEXT("HCCDamaged"), TEXT("FinishHCC"),
            TEXT("Juicer"), TEXT("JuicerLongText"), TEXT("JuicerEmpty"), TEXT("ConfirmJuice"), TEXT("BunkerJuice")})
        {
            for (const float DPI : {1.f, 1.25f, 1.5f, 2.f})
            {
                const BYMUIAutomation::FFixture Fixture = BYMUIAutomation::BuildLayoutFixture(FName(Variant));
                if (!Ready(*this, Fixture)) return false;
                double Time = 1.;
                for (const FVector2D Viewport : {FVector2D(640, 360), FVector2D(1920, 1080), FVector2D(800, 600), FVector2D(720, 1280), FVector2D(2560, 1440)})
                {
                    const FGeometryMap Geometry = Layout(Fixture, Viewport, DPI, Time);
                    const FGeometry Root = FGeometry::MakeRoot(Viewport / DPI, FSlateLayoutTransform(DPI));
                    const FGeometry* Frame = ProbeGeometry(*this, Fixture, Geometry, TEXT("Frame"));
                    const FGeometry* Body = ProbeGeometry(*this, Fixture, Geometry, TEXT("Body"));
                    const FGeometry* Actions = ProbeGeometry(*this, Fixture, Geometry, TEXT("Actions"));
                    const FGeometry* Content = ProbeGeometry(*this, Fixture, Geometry, TEXT("ManagementContent"));
                    if (Frame) TestTrue(FString(Variant) + TEXT(" retains its entire original frame in the viewport"), Inside(*Frame, Root));
                    if (Body && Frame) TestTrue(TEXT("The management form stays inside its frame"), Inside(*Body, *Frame));
                    if (Actions && Body)
                    {
                        TestTrue(TEXT("Irreversible-action confirmations stay inside the form"), Inside(*Actions, *Body));
                        TestTrue(TEXT("Actions retain nonzero pointer targets"), Actions->GetLocalSize().X > 0 && Actions->GetLocalSize().Y > 0);
                    }
                    if (Content && Body)
                    {
                        TestTrue(TEXT("Full queues and long rosters stay within their scrolling region"), Inside(*Content, *Body));
                        TestTrue(TEXT("The scrolling roster remains usable at every viewport size"), Content->GetLocalSize().X > 0 && Content->GetLocalSize().Y > 0);
                    }
                    if (Content && Actions)
                    {
                        const double ContentBottom = Content->LocalToAbsolute(Content->GetLocalSize()).Y;
                        const double ActionsTop = Actions->LocalToAbsolute(FVector2D::ZeroVector).Y;
                        TestTrue(TEXT("The scroll region never covers the fixed bottom actions"), ContentBottom <= ActionsTop + 2.);
                    }
                    SingleLine(*this, Fixture, Geometry, TEXT("Title"), DPI);
                    if (FString(Variant).StartsWith(TEXT("HCC")))
                    {
                        const FGeometry* Label = ProbeGeometry(*this, Fixture, Geometry, TEXT("HealingLabel"));
                        const FGeometry* Value = ProbeGeometry(*this, Fixture, Geometry, TEXT("HealingValue"));
                        if (Label && Value)
                        {
                            const TSharedPtr<STextBlock> HealingLabel = StaticCastSharedPtr<STextBlock>(Fixture.Probes.FindChecked(FName(TEXT("HealingLabel"))));
                            const TSharedPtr<STextBlock> HealingValue = StaticCastSharedPtr<STextBlock>(Fixture.Probes.FindChecked(FName(TEXT("HealingValue"))));
                            TestEqual(TEXT("Zafreeti's negative source damage is labeled Healing"), HealingLabel->GetText().ToString(), FString(TEXT("Healing")));
                            TestEqual(TEXT("Zafreeti displays a positive healing amount"), HealingValue->GetText().ToString(), FString(TEXT("400")));
                        }
                    }
                }
            }
        }
        return true;
    }
}
#endif
