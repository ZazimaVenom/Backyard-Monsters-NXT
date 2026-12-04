#include "BYMChaosPresentation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include <limits>

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChaosSourcePresentationClock,
    "BackyardMMO.Chaos.SourcePresentationClocksAndFrameBounds",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChaosSourcePresentationClock::RunTest(const FString& Parameters)
{
    using namespace BYMChaosPresentation;
    TestEqual(TEXT("Original drop starts300px above ground"),DropOffset(0.),-300.);
    TestEqual(TEXT("Original drop lands after0.6seconds"),DropOffset(.6),0.);
    TestTrue(TEXT("Source exponential drop stays above ground"),DropOffset(.3)>-300.&&DropOffset(.3)<0.);
    TestEqual(TEXT("Decoy repeats its extra zero pose at tick45"),WaveFrame(45./40.),0);
    TestEqual(TEXT("Decoy source counter restarts at tick46"),WaveFrame(46./40.),0);
    TestEqual(TEXT("Decoy reaches frame1 at tick47"),WaveFrame(47./40.),1);
    TestEqual(TEXT("Jars break from their current cracked pose"),OneShotFrame(0.,23,72.,2),2);
    TestEqual(TEXT("Jars present the last authored pose"),OneShotFrame(20./72.,23,72.,2),22);
    TestEqual(TEXT("Jars remove after source frame23"),OneShotFrame(21./72.,23,72.,2),-1);
    TestEqual(TEXT("Decoy explosion finishes without atlas wrapping"),OneShotFrame(33./40.,33,40.),-1);
    TestEqual(TEXT("Hose first source update is frame1"),HoseFrame(0.),1);
    TestEqual(TEXT("Hose repeats its15frame strip"),HoseFrame(14./40.),0);
    TestEqual(TEXT("Hose starts400px above target"),HoseY(0.,-117.),-400.);
    TestEqual(TEXT("Hose reaches original Town Hall spout offset"),HoseY(2.,-117.),-117.);
    TestEqual(TEXT("Hose leaves over two seconds"),HoseReturnY(2.,-117.),-400.);
    const double NaN=std::numeric_limits<double>::quiet_NaN();
    TestEqual(TEXT("Invalid display clock does not index the atlas"),OneShotFrame(NaN,23,72.),-1);
    TestEqual(TEXT("Invalid repeating clock uses frame zero"),WaveFrame(NaN),0);
    for(int32 Tick=0;Tick<2400;++Tick)
    {
        const double Age=Tick/120.;
        TestTrue(TEXT("Wave stays within45 authored cells at120Hz rendering"),WaveFrame(Age)>=0&&WaveFrame(Age)<45);
        TestTrue(TEXT("Hose stays within15 authored cells at120Hz rendering"),HoseFrame(Age)>=0&&HoseFrame(Age)<15);
        TestTrue(TEXT("Drop never falls below its landing plane"),DropOffset(Age)<=0.&&DropOffset(Age)>=-300.);
    }
    return true;
}
#endif
