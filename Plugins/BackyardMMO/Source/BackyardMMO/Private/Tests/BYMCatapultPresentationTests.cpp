#include "BYMCatapultPresentation.h"
#include "BYMCatapultRules.h"
#include "BYMSpriteAtlas.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include <limits>

namespace BYMCatapultPresentationTests
{
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCatapultSourceCropsTest,"BackyardMMO.Presentation.CatapultSourceAtlasCrops",
        EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
    bool FBYMCatapultSourceCropsTest::RunTest(const FString& Parameters)
    {
        using namespace BYMCatapultPresentation;
        const int32 Widths[]={240,486,1600,1215},Heights[]={60,17,340,208};
        const int32 CellWidths[]={24,27,80,81},CellHeights[]={30,17,85,52};
        BYMSpriteAtlas::FLayout Layouts[4];
        for(int32 Index=0;Index<4;++Index)
        {
            const auto& Art=Sheet(Index);
            TestEqual(TEXT("Exact original PNG width"),Art.Width,Widths[Index]);
            TestEqual(TEXT("Exact original PNG height"),Art.Height,Heights[Index]);
            TestEqual(TEXT("Exact original cell width"),Art.FrameWidth,CellWidths[Index]);
            TestEqual(TEXT("Exact original cell height, including corrected putty stride"),Art.FrameHeight,CellHeights[Index]);
            if(!TestTrue(TEXT("Source atlas accepts every complete original cell"),BYMSpriteAtlas::MakeLayout(
                Art.FrameWidth,Art.FrameHeight,Art.Width,Art.Height,Art.Columns,Art.Rows,Art.Columns*Art.Rows,Layouts[Index])))return false;
        }
        for(int32 Resource=1;Resource<=3;++Resource)
            for(int32 Variant=0;Variant<18;++Variant)
                for(int32 ImpactVariant=0;ImpactVariant<4;++ImpactVariant)
                    for(int32 Tick=0;Tick<280;++Tick)
                    {
                        const auto Pose=Sample(Resource,Variant,ImpactVariant,Tick/40.,1.,.5,720.);
                        if(!Pose.bVisible)continue;
                        const auto& Art=Sheet(Pose.SheetIndex);const auto& Layout=Layouts[Pose.SheetIndex];
                        const auto UV=BYMSpriteAtlas::FrameOffset(Layout,Pose.Column,Pose.Row);
                        if(!TestTrue(TEXT("Every fly/impact/debris selection remains inside its intended source cell"),
                            Pose.Column>=0&&Pose.Column<Art.Columns&&Pose.Row>=0&&Pose.Row<Art.Rows
                            &&UV.X>static_cast<double>(Pose.Column)/Art.Columns&&UV.X+Layout.Scale.X<static_cast<double>(Pose.Column+1)/Art.Columns
                            &&UV.Y>static_cast<double>(Pose.Row)/Art.Rows&&UV.Y+Layout.Scale.Y<static_cast<double>(Pose.Row+1)/Art.Rows))return false;
                    }
        const auto Twig=Sample(1,4,3,7.,1.,.5,720.);
        TestEqual(TEXT("Original Twig disposal crop retains flight variant"),Twig.Column,4);
        TestEqual(TEXT("Original Twig disposal crop uses the second row"),Twig.Row,1);
        TestFalse(TEXT("Original Twig bitmap is disposed immediately at impact"),Twig.bVisible);
        const auto Pebble=Sample(2,17,3,7.,1.,.5,720.);
        TestEqual(TEXT("Pebble completes twenty source frames"),Pebble.Column,19);
        TestEqual(TEXT("Pebble impact row is independent of its flight variant"),Pebble.Row,3);
        const auto Putty=Sample(3,3,3,7.,1.,.5,720.);
        TestEqual(TEXT("Putty plays fourteen frames, not the unused fifteenth cell"),Putty.Column,13);
        TestEqual(TEXT("Last putty row starts at 156px instead of invalid243px"),Putty.Row*Sheet(Putty.SheetIndex).FrameHeight,156);
        TestEqual(TEXT("Hit immediately shows impact frame zero"),Sample(2,0,0,1.5,1.,.5,720.).Column,0);
        TestEqual(TEXT("First ENTER_FRAME repeats source frame zero"),Sample(2,0,0,1.526,1.,.5,720.).Column,0);
        TestEqual(TEXT("Second ENTER_FRAME advances the source sequence"),Sample(2,0,0,1.551,1.,.5,720.).Column,1);
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCatapultFallTest,"BackyardMMO.Presentation.CatapultSeededFallAndCatchup",
        EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
    bool FBYMCatapultFallTest::RunTest(const FString& Parameters)
    {
        using namespace BYMCatapultPresentation;
        TestTrue(TEXT("Source Sine.easeIn halfway is not linear"),FMath::Abs(EaseIn(.5)-.2928932188134524)<1.e-12);
        TestEqual(TEXT("Source easing starts exactly"),EaseIn(0.),0.);
        TestTrue(TEXT("Source easing ends exactly within roundoff"),FMath::Abs(EaseIn(1.)-1.)<1.e-12);
        const FVector2D Origins[]={FVector2D(100,-720),FVector2D(73.5,-753.5),FVector2D(100.5,-720)};
        const FVector2D Destinations[]={FVector2D(12,15),FVector2D(13.5,8.5),FVector2D(40.5,26)};
        for(int32 Resource=1;Resource<=3;++Resource)
        {
            const auto Start=Sample(Resource,0,0,1.,1.,.5,720.);
            TestTrue(TEXT("Source bitmap top-left pivot becomes the correct plane centre"),(Start.CenterOffset-Origins[Resource-1]).Size()<1.e-9);
            const auto Half=Sample(Resource,0,0,1.25,1.,.5,720.);
            const auto Expected=Origins[Resource-1]+(Destinations[Resource-1]-Origins[Resource-1])*.2928932188134524;
            TestTrue(TEXT("Halfway falling pose follows exact original tween and pivot"),(Half.CenterOffset-Expected).Size()<1.e-9);
            TestFalse(TEXT("No fall appears before its authored delay"),Sample(Resource,0,0,.9999,1.,.5,720.).bVisible);
            TestFalse(TEXT("Arrival changes from airborne to ground artwork"),Sample(Resource,0,0,1.5,1.,.5,720.).bAirborne);
            TestTrue(TEXT("Every particle completes without extending its active phase"),Sample(Resource,0,0,60.,1.,.5,720.).bSettled);
            TestEqual(TEXT("Only Pebble and Putty keep final original ground bitmaps"),Sample(Resource,0,0,60.,1.,.5,720.).bVisible,Resource!=1);
        }
        int32 MaximumConcurrent=0;
        for(int32 AmmoIndex=0;AmmoIndex<BYMCatapultRules::AmmoCount;++AmmoIndex)
        {
            const auto& Ammo=BYMCatapultRules::All()[AmmoIndex];
            for(int32 Index=0;Index<Ammo.Particles;++Index)
            {
                const auto Particle=BYMCatapultRules::Particle(0xf1234567u,Ammo,Index);
                if(!TestFalse(TEXT("Shared host schedule keeps unlaunched particles invisible"),Sample(Ammo.Resource,Particle.Variant,Particle.ImpactVariant,
                    Particle.Delay-.00001,Particle.Delay,Particle.Duration,720.).bVisible))return false;
                if(!TestTrue(TEXT("Late snapshot can reconstruct an airborne pose without replaying launch"),Sample(Ammo.Resource,Particle.Variant,Particle.ImpactVariant,
                    Particle.Delay+Particle.Duration*.6,Particle.Delay,Particle.Duration,720.).bAirborne))return false;
                if(!TestFalse(TEXT("Visual landing coincides with authoritative per-particle impact time"),Sample(Ammo.Resource,Particle.Variant,Particle.ImpactVariant,
                    Particle.Delay+Particle.Duration,Particle.Delay,Particle.Duration,720.).bAirborne))return false;
                if(!TestTrue(TEXT("Every scheduled particle is settled inside retained seven-second public window"),Sample(Ammo.Resource,Particle.Variant,Particle.ImpactVariant,
                    7.,Particle.Delay,Particle.Duration,720.).bSettled))return false;
            }
            if(AmmoIndex==2||AmmoIndex==6||AmmoIndex==10)MaximumConcurrent+=Ammo.Particles;
        }
        TestEqual(TEXT("Three once-per-family source salvos stay within local component bound"),MaximumConcurrent,MaximumParticles);
        for(double Bad:{std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::infinity(),-1.})
        {
            TestFalse(TEXT("Invalid timing cannot create a visible nonfinite particle"),Sample(1,0,0,Bad,1.,.5,720.).bVisible);
            TestFalse(TEXT("Invalid fall height cannot create a visible nonfinite particle"),Sample(1,0,0,1.,1.,.5,Bad).bVisible);
        }
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCatapultTargetShapeTest,"BackyardMMO.Presentation.CatapultOriginalTargetEllipse",
        EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
    bool FBYMCatapultTargetShapeTest::RunTest(const FString& Parameters)
    {
        using namespace BYMCatapultPresentation;
        for(double Radius:{150.,200.,300.,350.,400.,500.})
        {
            const auto Size=TargetSize(Radius);
            TestEqual(TEXT("Original DROPZONE horizontal diameter"),Size.X,Radius*1.2);
            TestEqual(TEXT("Original DROPZONE vertical diameter"),Size.Y,Radius*.6);
            TestEqual(TEXT("Original target indicator has exact2:1 screen aspect"),Size.X,Size.Y*2.);
        }
        for(double Bad:{0.,-1.,501.,std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()})
            TestEqual(TEXT("Malformed target radius yields no marker"),TargetSize(Bad).X,0.);
        return true;
    }
}
#endif
