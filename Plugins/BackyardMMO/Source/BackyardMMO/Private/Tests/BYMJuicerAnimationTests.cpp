#include "BYMBuildingAnimation.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include <limits>

namespace BYMJuicerAnimationTests
{
    using namespace BYMBuildingAnimation;

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMJuicerSourceClockTest, "BackyardMMO.Presentation.JuicerSourceClock",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

    bool FBYMJuicerSourceClockTest::RunTest(const FString& Parameters)
    {
        FJuicerClock Clock;
        AdvanceJuicer(Clock, 0.);
        int32 Next = 2, Display = 0, Blend = 0, LastGibs = 0;
        int64 Sounds = 0, Gibs = 0;
        for (int32 Tick = 0; Tick < 2000; ++Tick)
        {
            // Independent transcription of BUILDING9.TickFast/AnimFrame.
            if (Tick > 0 && (Blend > 0 || Next > 2))
            {
                Display = Next;
                ++Next;
                if (Next == 1) ++Sounds;
                if (Next == 15) { LastGibs = Blend; Blend = 0; ++Gibs; }
                if (Next == 52) Next = 0;
            }
            const double At = Tick / 20.;
            AdvanceJuicer(Clock, At);
            if (Tick % 13 == 0 || Tick % 97 == 11)
            {
                const int32 Amount = Tick % 97 + 1;
                QueueJuicer(Clock, At, Amount);
                Blend = FMath::Min(70, Blend + Amount);
            }
            TestEqual(TEXT("Copy-before-increment source pose"), Clock.DisplayedFrame, Display);
            TestEqual(TEXT("Source counter wraps at52 and pauses below3"), Clock.NextFrame, Next);
            TestEqual(TEXT("Only arrivals before frame15 contribute to current blend"), Clock.PendingBlend, Blend);
            TestEqual(TEXT("Original sound cue sequence"), Clock.SoundSequence, Sounds);
            TestEqual(TEXT("Original gib cue sequence"), Clock.GibSequence, Gibs);
            TestEqual(TEXT("Original seventy-gib cap"), Clock.LastGibCount, LastGibs);
            TestTrue(TEXT("Every logical frame samples a complete cell"), JuicerFrame(Clock) >= 0 && JuicerFrame(Clock) < 51);
            const FJuicerClock Saved = Clock;
            AdvanceJuicer(Clock, At);
            TestEqual(TEXT("Repeated snapshots cannot consume another source tick"), Clock.DisplayTick, Saved.DisplayTick);
            TestEqual(TEXT("Repeated snapshots cannot replay a sound"), Clock.SoundSequence, Saved.SoundSequence);
            TestEqual(TEXT("Repeated snapshots cannot replay gibs"), Clock.GibSequence, Saved.GibSequence);
        }
        AdvanceJuicer(Clock, 1000000.);
        TestEqual(TEXT("Long idle catch-up settles on logical last frame"), Clock.DisplayedFrame, 51);
        TestEqual(TEXT("Missing last source cell holds last intact image"), JuicerFrame(Clock), 50);
        TestEqual(TEXT("Idle state does not invent a tail or restart"), Clock.NextFrame, 0);
        TestEqual(TEXT("Pending blend clears at source frame15"), Clock.PendingBlend, 0);
        const int64 Before = Clock.SoundSequence;
        QueueJuicer(Clock, 1000000., 1);
        AdvanceJuicer(Clock, 1000000.05);
        TestEqual(TEXT("Next blend resumes frame0 and plays juice sound once"), Clock.SoundSequence, Before + static_cast<int64>(1));
        TestEqual(TEXT("Resume draws frame0 before increment"), Clock.DisplayedFrame, 0);
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMJuicerPredictionTest, "BackyardMMO.Presentation.JuicerPredictionAndValidation",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

    bool FBYMJuicerPredictionTest::RunTest(const FString& Parameters)
    {
        FJuicerClock Authority;
        QueueJuicer(Authority, 1700000000., 5);
        AdvanceJuicer(Authority, 1700000000.5);
        for (int32 Hz : {30,40,60,120})
        {
            FJuicerClock Predicted = Authority;
            for (int32 Frame = 1; Frame <= Hz * 10; ++Frame)
                AdvanceJuicer(Predicted, 1700000000.5 + static_cast<double>(Frame) / Hz);
            FJuicerClock Bulk = Authority;
            AdvanceJuicer(Bulk, 1700000010.5);
            TestEqual(TEXT("Render rate leaves source clock unchanged"), Predicted.DisplayedFrame, Bulk.DisplayedFrame);
            TestEqual(TEXT("Render rate leaves logical phase unchanged"), Predicted.NextFrame, Bulk.NextFrame);
            TestEqual(TEXT("Render rate leaves cue count unchanged"), Predicted.GibSequence, Bulk.GibSequence);
        }
        const FJuicerClock Saved = Authority;
        for (double Bad : {-1., 0., std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(), 1.e100})
        {
            AdvanceJuicer(Authority, Bad);
            QueueJuicer(Authority, Bad, 1);
            TestEqual(TEXT("Invalid or rewound times preserve source tick"), Authority.DisplayTick, Saved.DisplayTick);
            TestEqual(TEXT("Invalid or rewound times do not create blends"), Authority.PendingBlend, Saved.PendingBlend);
            TestEqual(TEXT("Invalid or rewound times do not move animation"), Authority.NextFrame, Saved.NextFrame);
        }
        QueueJuicer(Authority, 1700000000.5, -1);
        TestEqual(TEXT("Invalid blend counts cannot subtract pending arrivals"), Authority.PendingBlend, Saved.PendingBlend);
        TestEqual(TEXT("Missing atlas is bounded"), JuicerFrame(Authority, 0), 0);
        TestEqual(TEXT("Partial atlas is bounded"), JuicerFrame(Authority, 1), 0);
        return true;
    }
}
#endif
