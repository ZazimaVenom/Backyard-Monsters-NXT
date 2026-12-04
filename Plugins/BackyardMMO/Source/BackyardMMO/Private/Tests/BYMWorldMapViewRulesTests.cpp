#include "../BYMWorldMapViewRules.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include <limits>

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMWorldMapViewBoundsTest, "BackyardMonstersNXT.MapRoom.ExpandedClientBounds",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBYMWorldMapViewBoundsTest::RunTest(const FString& Parameters)
{
    using namespace BYMWorldMapViewRules;
    TestEqual(TEXT("Missing snapshot retains the original bounds"), Dimension(nullptr, TEXT("width")), 500);
    const TSharedPtr<FJsonObject> Data = MakeShared<FJsonObject>();
    Data->SetNumberField(TEXT("height"), 500);
    for (const int32 Width : {500, 1000, 1500, 50000})
    {
        Data->SetNumberField(TEXT("width"), Width);
        TestEqual(TEXT("Host width is retained"), Dimension(Data, TEXT("width")), Width);
        TestEqual(TEXT("Original height remains independent"), Dimension(Data, TEXT("height")), 500);
        int32 Coordinate = -7;
        TestTrue(TEXT("The final available column parses"), ParseCoordinate(FString::FromInt(Width - 1), Width, Coordinate));
        TestEqual(TEXT("The coordinate is not truncated to the original map"), Coordinate, Width - 1);
        TestFalse(TEXT("The first unavailable column is rejected"), ParseCoordinate(FString::FromInt(Width), Width, Coordinate));
        TestEqual(TEXT("Rejected input leaves the prior output unchanged"), Coordinate, Width - 1);
        TestEqual(TEXT("The request transport retains expanded coordinates"), TransportCoordinate(Width - 1), Width - 1);
    }
    for (const double Invalid : {-1., 0., 50000.5, 50001., 999.5, std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()})
    {
        Data->SetNumberField(TEXT("width"), Invalid);
        TestEqual(TEXT("Malformed host dimension falls back safely"), Dimension(Data, TEXT("width")), 500);
    }
    for (const FString Digits : {TEXT(""), TEXT("-1"), TEXT("1.5"), TEXT("1e2"), TEXT("0x20"), TEXT("50000"), TEXT("999999999999999999")})
    {
        int32 Coordinate = -7;
        TestFalse(TEXT("Non-coordinate input is rejected"), ParseCoordinate(Digits, 50000, Coordinate));
        TestEqual(TEXT("Rejected input does not modify the coordinate"), Coordinate, -7);
    }
    TestEqual(TEXT("Home sentinel passes through"), TransportCoordinate(-1), -1);
    TestEqual(TEXT("Negative request coordinates are bounded"), TransportCoordinate(MIN_int32), -1);
    TestEqual(TEXT("Oversized request coordinates are bounded"), TransportCoordinate(MAX_int32), 49999);
    return true;
}
#endif
