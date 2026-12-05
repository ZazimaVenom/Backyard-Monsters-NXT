#include "../BYMPlanetProjection.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMPlanetProjectionTest, "BackyardMonstersNXT.MapRoom.PlanetProjection",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBYMPlanetProjectionTest::RunTest(const FString& Parameters)
{
    using namespace BYMPlanet;
    bool bRoundTrip = true, bCoverage = true, bAnchor = true, bScale = true;
    for (const auto& Size : {FVector2D(320,480), FVector2D(960,540), FVector2D(1620,980), FVector2D(3440,1250)})
    {
        double Previous = 0.;
        for (const double Z : {.65, .8, .93, 1., 1.25, 1.6, 1.95, 2.25})
        {
            const FView View(Size, Z);
            bCoverage &= View.Extent.X < 13. * 104. && View.Extent.Y < 13. * 50.;
            bScale &= View.SpriteScale(0.) > Previous && View.SpriteScale(.9) < View.SpriteScale(.1);
            Previous = View.SpriteScale(0.);
            FVector2D Hit;
            TestFalse(TEXT("Space above the horizon has no cell"), View.Unproject(View.Pivot - FVector2D(0., View.Radius.Y + 1.), Hit));
            TestFalse(TEXT("Invisible rim cannot select a site"), View.Unproject(View.Project(FVector2D(.96 * View.Extent.X,0.)), Hit));
            for (int32 Y = -13; Y <= 13; ++Y)
                for (int32 X = -13; X <= 13; ++X)
                {
                    const FVector2D Delta(X * 104. + (Y & 1) * 52., Y * 50.);
                    if (View.Distance(Delta) >= PickLimit) continue;
                    const FVector2D Cursor = View.Project(Delta);
                    bRoundTrip &= View.Unproject(Cursor, Hit) && Hit.Equals(Delta, 1.e-6);
                    const FView Closer(Size, Z + .15);
                    FVector2D Relative;
                    if (Closer.Unproject(Cursor, Relative))
                    {
                        const FVector2D Center(5199952.,24984.);
                        const FVector2D NewCenter = Center + Delta - Relative;
                        bAnchor &= Closer.Project(Center + Delta - NewCenter).Equals(Cursor, 1.e-5);
                    }
                }
        }
    }
    TestTrue(TEXT("Projected odd/even row centers pick their own cells at every zoom"), bRoundTrip);
    TestTrue(TEXT("All visible cells fit the streaming radius"), bCoverage);
    TestTrue(TEXT("Wheel anchor survives zoom at expanded world bounds"), bAnchor);
    TestTrue(TEXT("Increasing zoom enlarges markers, depth foreshortens them"), bScale);
    TestTrue(TEXT("Source center and side belong to the hex"), InsideHex(FVector2D(52.,34.)) && InsideHex(FVector2D(104.,30.)));
    TestFalse(TEXT("Upper corner belongs to the adjacent odd row"), InsideHex(FVector2D(1.,1.)));
    TestFalse(TEXT("Lower corner belongs to the adjacent odd row"), InsideHex(FVector2D(103.,67.)));
    return true;
}
#endif
