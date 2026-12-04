#include "BYMBuildingAnimation.h"
#include <cmath>

namespace BYMBuildingAnimation
{
    double BunkerDoorPhase(double Phase, double Elapsed, bool bOpening, bool bMoving)
    {
        if (!FMath::IsFinite(Phase)) Phase = 0.;
        Phase = FMath::Clamp(Phase, 0., 15.);
        if (!bMoving || !FMath::IsFinite(Elapsed) || Elapsed <= 0.) return Phase;
        const double Steps = FMath::Min(Elapsed, 1.) * 40.;
        return FMath::Clamp(Phase + (bOpening ? Steps : -Steps), 0., 15.);
    }

    int32 BunkerDoorFrame(double Phase, int32 AvailableFrames)
    {
        if (!FMath::IsFinite(Phase) || AvailableFrames < 1) return 0;
        // DeltaSeconds arrives as a float. Tolerate its sub-microtick boundary
        // error so closing at exactly eight source ticks cannot skip a cell.
        return FMath::Clamp(FMath::FloorToInt(FMath::Clamp(Phase, 0., 15.) + 1.e-6), 0, AvailableFrames - 1);
    }

    void AdvanceJuicer(FJuicerClock& Clock, double Seconds)
    {
        if (!FMath::IsFinite(Seconds) || Seconds < 0. || Seconds * 20. > 1.e12
            || Clock.NextFrame < 0 || Clock.NextFrame >= 52
            || Clock.DisplayedFrame < 0 || Clock.DisplayedFrame >= 52
            || Clock.PendingBlend < 0 || Clock.PendingBlend > 70) return;
        const int64 Tick = static_cast<int64>(std::floor(Seconds * 20. + 1.e-6));
        if (Clock.DisplayTick < 0) { Clock.DisplayTick = Tick; return; }
        if (Tick <= Clock.DisplayTick) return;
        int64 Steps = Tick - Clock.DisplayTick;
        while (Steps > 0 && (Clock.PendingBlend > 0 || Clock.NextFrame > 2))
        {
            --Steps;
            Clock.DisplayedFrame = Clock.NextFrame;
            ++Clock.NextFrame;
            if (Clock.NextFrame == 1) ++Clock.SoundSequence;
            if (Clock.NextFrame == 15)
            {
                Clock.LastGibCount = Clock.PendingBlend;
                Clock.PendingBlend = 0;
                ++Clock.GibSequence;
            }
            if (Clock.NextFrame == 52) Clock.NextFrame = 0;
        }
        Clock.DisplayTick = Tick;
    }

    void QueueJuicer(FJuicerClock& Clock, double At, int32 BlendAmount)
    {
        if (!FMath::IsFinite(At) || At < 0. || At * 20. > 1.e12 || BlendAmount < 1
            || Clock.NextFrame < 0 || Clock.NextFrame >= 52
            || Clock.DisplayedFrame < 0 || Clock.DisplayedFrame >= 52
            || Clock.PendingBlend < 0 || Clock.PendingBlend > 70
            || (Clock.DisplayTick >= 0 && std::floor(At * 20. + 1.e-6) < Clock.DisplayTick)) return;
        AdvanceJuicer(Clock, At);
        Clock.PendingBlend = FMath::Min(70, Clock.PendingBlend + FMath::Min(70, BlendAmount));
    }

    int32 JuicerFrame(const FJuicerClock& Clock, int32 AvailableFrames)
    {
        return AvailableFrames > 0 ? FMath::Clamp(Clock.DisplayedFrame, 0, AvailableFrames - 1) : 0;
    }

    int32 SelectFrame(FClock& Clock, double Seconds, double DisplayHz, int32 FastDivisor,
        int32 SlowDivisor, int32 CycleLength, bool bWorking, bool bSlow,
        bool bResetWhenPaused, int32 InitialOrdinal, int32 Phase, int32 FrameStep)
    {
        if (!FMath::IsFinite(Seconds) || !FMath::IsFinite(DisplayHz) || Seconds < 0.
            || DisplayHz <= 0. || DisplayHz > 120. || Seconds * DisplayHz > 1.e12
            || FastDivisor < 1 || FastDivisor > 1000 || SlowDivisor < 1 || SlowDivisor > 1000
            || CycleLength < 1 || CycleLength > 65536 || Phase < 0 || Phase > 1000
            || FrameStep < 1 || FrameStep > 2) return Clock.DisplayedOrdinal;
        const int64 Tick = static_cast<int64>(std::floor(Seconds * DisplayHz)) + Phase;
        if (!Clock.bInitialized)
        {
            Clock.DisplayedOrdinal = FMath::Clamp(InitialOrdinal, 0, CycleLength - 1);
            Clock.NextOrdinal = Clock.DisplayedOrdinal;
            Clock.DisplayTick = Tick - 1;
            Clock.bInitialized = true;
        }
        if (Tick < Clock.DisplayTick) return Clock.DisplayedOrdinal; // no clock rewind
        Clock.DisplayedOrdinal = FMath::Clamp(Clock.DisplayedOrdinal, 0, CycleLength - 1);
        Clock.NextOrdinal = FMath::Clamp(Clock.NextOrdinal, 0, CycleLength - 1);
        if (bWorking)
        {
            const auto Multiples = [](int64 Last, int64 Current, int32 Divisor)
            {
                // Tick zero is the first source TickFast call and qualifies.
                return Current / Divisor - (Last < 0 ? -1 : Last / Divisor);
            };
            int64 Steps = Multiples(Clock.DisplayTick, Tick, SlowDivisor);
            if (!bSlow)
            {
                int32 A = FastDivisor, B = SlowDivisor;
                while (B != 0) { const int32 Remainder = A % B; A = B; B = Remainder; }
                const int32 Common = FastDivisor / A * SlowDivisor;
                Steps += Multiples(Clock.DisplayTick, Tick, FastDivisor)
                    - Multiples(Clock.DisplayTick, Tick, Common);
            }
            if (Steps > 0)
            {
                // BFOUNDATION resets overshoot to zero rather than carrying a
                // modulo remainder. This matters for POD and odd frame counts.
                const int64 UntilWrap = (CycleLength - Clock.NextOrdinal + FrameStep - 1) / FrameStep;
                if (Steps <= UntilWrap)
                {
                    Clock.DisplayedOrdinal = static_cast<int32>(Clock.NextOrdinal + (Steps - 1) * FrameStep);
                    Clock.NextOrdinal = Steps == UntilWrap ? 0 : static_cast<int32>(Clock.NextOrdinal + Steps * FrameStep);
                }
                else
                {
                    Steps -= UntilWrap;
                    const int64 SourceCycle = (CycleLength + FrameStep - 1) / FrameStep;
                    Clock.DisplayedOrdinal = static_cast<int32>(((Steps - 1) % SourceCycle) * FrameStep);
                    Clock.NextOrdinal = static_cast<int32>((Steps % SourceCycle) * FrameStep);
                }
            }
        }
        else if (bResetWhenPaused) { Clock.DisplayedOrdinal = 0; Clock.NextOrdinal = 0; }
        Clock.DisplayTick = Tick;
        return Clock.DisplayedOrdinal;
    }
}
