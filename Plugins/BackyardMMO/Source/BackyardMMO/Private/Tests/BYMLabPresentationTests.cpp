#include "BYMLabPresentation.h"
#include "BYMBuildingAnimation.h"
#include "BYMSpriteAtlas.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include <limits>

namespace BYMLabPresentationTests
{
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabIndependentLayersTest, "BackyardMMO.Presentation.LabIndependentLayerClocks",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

    bool FBYMLabIndependentLayersTest::RunTest(const FString& Parameters)
    {
        const int32 Counts[] = {32,5,5}, Starts[] = {17,1,2};
        const int32 Widths[] = {54,33,33}, Heights[] = {48,31,31};
        BYMBuildingAnimation::FClock Clocks[3];
        int32 Next[] = {17,1,2}, Expected[] = {17,1,2};
        BYMSpriteAtlas::FLayout Layouts[3];
        for(int32 Layer=0;Layer<3;++Layer)
            if(!TestTrue(TEXT("Each original Lab strip has safe authored UV geometry"),
                BYMSpriteAtlas::MakeLayout(Widths[Layer],Heights[Layer],Widths[Layer]*Counts[Layer],Heights[Layer],
                    Counts[Layer],1,Counts[Layer],Layouts[Layer])))return false;
        for(int32 Tick=0;Tick<2400;++Tick)
        {
            const bool Working=(Tick/149)%3!=1, Slow=(Tick/97)%2!=0;
            for(int32 Layer=0;Layer<3;++Layer)
            {
                if(Working&&(Tick%10==0||(!Slow&&Tick%3==0)))
                {Expected[Layer]=Next[Layer];Next[Layer]=(Next[Layer]+1)%Counts[Layer];}
                const double At=Tick/40.+1.e-10;
                const int32 Actual=BYMBuildingAnimation::SelectFrame(Clocks[Layer],At,40,3,10,Counts[Layer],
                    Working,Slow,false,Starts[Layer]);
                if(!TestEqual(TEXT("Independent source32/5/5 counters retain cadence, pause and starting phase"),Actual,Expected[Layer]))return false;
                if(!TestEqual(TEXT("Repeated snapshots cannot advance a Lab layer"),
                    BYMBuildingAnimation::SelectFrame(Clocks[Layer],At,40,3,10,Counts[Layer],Working,Slow,false,Starts[Layer]),Actual))return false;
                const FVector2D Offset=BYMSpriteAtlas::FrameOffset(Layouts[Layer],Actual,0);
                if(!TestTrue(TEXT("Every selected source cell excludes neighboring texels"),
                    Offset.X>static_cast<double>(Actual)/Counts[Layer]
                    &&Offset.X+Layouts[Layer].Scale.X<static_cast<double>(Actual+1)/Counts[Layer]
                    &&Offset.Y>0.&&Offset.Y+Layouts[Layer].Scale.Y<1.))return false;
            }
        }
        TestTrue(TEXT("The independent secondary source phases remain distinct"),Clocks[1].NextOrdinal!=Clocks[2].NextOrdinal);
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabMonsterPresentationTest, "BackyardMMO.Presentation.LabMonsterAndProjectileSelectors",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

    bool FBYMLabMonsterPresentationTest::RunTest(const FString& Parameters)
    {
        using namespace BYMLabPresentation;
        for(int32 Direction=0;Direction<32;++Direction)
        {
            const double Angle=(Direction+.5)*PI/16.;
            const double X=FMath::Cos(Angle),Y=FMath::Sin(Angle);
            const FVector2D Grid(Y+X*.5,Y-X*.5);
            TestEqual(TEXT("Rocket selects the original32-way cell in every projected quadrant"),
                RocketFrame(FVector2D::ZeroVector,Grid),Direction);
        }
        TestEqual(TEXT("A stationary rocket has a bounded original pose"),RocketFrame(FVector2D(4,8),FVector2D(4,8)),0);
        TestEqual(TEXT("Nonfinite directions cannot become an invalid rocket UV cell"),
            RocketFrame(FVector2D::ZeroVector,FVector2D(std::numeric_limits<double>::infinity(),0)),0);
        for(const FString& Pose : {FString(TEXT("idle")),FString(TEXT("walk")),FString(TEXT("attack"))})
            for(bool Travelling : {false,true})
                TestEqual(TEXT("Cloaked Brain retains its source invisible row while moving or attacking"),
                    MonsterPose(Pose,true,Travelling),FString(TEXT("invisible")));
        TestEqual(TEXT("Ordinary walking interpolation remains unchanged"),MonsterPose(TEXT("attack"),false,true),FString(TEXT("walk")));
        TestEqual(TEXT("Stopped ordinary walkers return to idle"),MonsterPose(TEXT("walk"),false,false),FString(TEXT("idle")));
        for(float Height : {40.f,60.f,80.f})
        {
            TestEqual(TEXT("Airburst starts on the ground"),AirburstHeight(0.,.4,Height),0.f);
            TestTrue(TEXT("Airburst follows source Sine.easeOut at halfway"),FMath::Abs(AirburstHeight(.2,.4,Height)-Height*.7071067811865475f)<.0001f);
            TestEqual(TEXT("Airburst reaches its exact source height"),AirburstHeight(.4,.4,Height),Height);
            TestEqual(TEXT("An awaiting death snapshot holds the summit instead of inventing a landing"),AirburstHeight(2.,.4,Height),Height);
        }
        TestEqual(TEXT("Clock-before-start cannot draw a negative jump"),AirburstHeight(-1.,.4,80.f),0.f);
        TestEqual(TEXT("Malformed timing cannot generate a nonfinite sprite position"),
            AirburstHeight(std::numeric_limits<double>::quiet_NaN(),.4,80.f),0.f);
        TestEqual(TEXT("Invalid duration cannot generate a nonfinite sprite position"),AirburstHeight(.1,0.,80.f),0.f);
        const FVector2D From(2,3),Target(10,7),Velocity(4,2);
        const auto Ahead=ProjectileDisplayTarget(From,Target,Velocity,.2);
        TestTrue(TEXT("A new live projectile moves from its authoritative pose on the first rendered update"),
            FMath::Abs(Ahead.X-2.8)<.000001&&FMath::Abs(Ahead.Y-3.4)<.000001);
        const auto Limited=ProjectileDisplayTarget(From,Target,Velocity,100.);
        TestTrue(TEXT("Stale presentation cannot predict more than a quarter second"),Limited.X==3.&&Limited.Y==3.5);
        const auto Arrived=ProjectileDisplayTarget(From,FVector2D(2.1,3.05),Velocity,.2);
        TestTrue(TEXT("Display prediction cannot fly past an authoritative target plane"),Arrived.X==2.1&&Arrived.Y==3.05);
        const auto Invalid=ProjectileDisplayTarget(From,Target,FVector2D(std::numeric_limits<double>::quiet_NaN(),0),.2);
        TestTrue(TEXT("Invalid projectile velocity leaves its last finite pose intact"),Invalid.X==From.X&&Invalid.Y==From.Y);
        return true;
    }
}
#endif
