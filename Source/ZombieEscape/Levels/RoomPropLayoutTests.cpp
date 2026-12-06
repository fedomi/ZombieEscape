// Copyright Epic Games, Inc. All Rights Reserved.

#include "Levels/DungeonLayout.h"
#include "Levels/RoomPropLayout.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoomPropLayoutTest, "ZombieEscape.Dungeon.PropLayout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRoomPropLayoutTest::RunTest(const FString& Parameters)
{
	const FRoomPropLayoutParams Params;
	const float Half = Params.RoomSize * 0.5f;

	// Doorway lanes: a spot just inside a door is forbidden only when that side has a door.
	const FVector2D InFrontOfEastDoor = FVector2D(DungeonDirection::ToVector(EDungeonDirection::East)) * (Half - 250.f);
	const uint8 EastDoor = DungeonDirection::ToBit(EDungeonDirection::East);
	TestFalse(TEXT("Door lane is kept clear"), FRoomPropLayout::IsLocationAllowed(Params, EastDoor, InFrontOfEastDoor, 40.f));
	TestTrue(TEXT("Same spot is free without a door"), FRoomPropLayout::IsLocationAllowed(Params, 0, InFrontOfEastDoor, 40.f));
	TestFalse(TEXT("Centre is kept clear"), FRoomPropLayout::IsLocationAllowed(Params, 0, FVector2D(100.f, 50.f), 40.f));
	TestFalse(TEXT("Never inside the wall"), FRoomPropLayout::IsLocationAllowed(Params, 0, FVector2D(Half - 20.f, 500.f), 40.f));

	// Small, medium and big props, like the Kenney themes.
	TArray<FRoomPropCandidate> Candidates;
	Candidates.Add({ 3.f, 30.f, FVector2D(1.2f, 2.f) });
	Candidates.Add({ 2.f, 60.f, FVector2D(1.f, 1.5f) });
	Candidates.Add({ 1.f, 90.f, FVector2D(1.f, 1.3f) });

	for (int32 Seed = 1; Seed <= 300; ++Seed)
	{
		const uint8 DoorMask = uint8(Seed % 16);
		const bool bEdgesOnly = (Seed % 5) == 0;
		const int32 Count = 8 + (Seed % 5) * 2; // Levels 1 to 5.
		const FString Ctx = FString::Printf(TEXT("seed %d"), Seed);

		FRandomStream Stream(Seed);
		const TArray<FRoomPropPlacement> Props = FRoomPropLayout::Generate(Stream, Params, Candidates, Count, DoorMask, bEdgesOnly);

		if (!TestTrue(Ctx + TEXT(": never more than requested"), Props.Num() <= Count)
			|| !TestTrue(Ctx + TEXT(": room is not left empty"), Props.Num() >= Count / 2))
		{
			return false;
		}

		for (int32 I = 0; I < Props.Num(); ++I)
		{
			const FRoomPropPlacement& Prop = Props[I];
			if (!TestTrue(Ctx + TEXT(": prop respects walls, doors and centre"),
				FRoomPropLayout::IsLocationAllowed(Params, DoorMask, Prop.Location, Prop.Radius)))
			{
				return false;
			}
			if (bEdgesOnly)
			{
				const float DistanceToWall = Half - FMath::Max(FMath::Abs(Prop.Location.X), FMath::Abs(Prop.Location.Y));
				if (!TestTrue(Ctx + TEXT(": open room keeps props along the walls"),
					DistanceToWall <= Params.WallInset + Params.EdgeBandWidth + 1.f))
				{
					return false;
				}
			}
			for (int32 J = I + 1; J < Props.Num(); ++J)
			{
				const float Gap = FVector2D::Distance(Prop.Location, Props[J].Location) - Prop.Radius - Props[J].Radius;
				if (!TestTrue(Ctx + TEXT(": props don't overlap"), Gap >= Params.MinGap - 0.01f))
				{
					return false;
				}
			}
		}

		// Determinism: the same seed gives the same room.
		FRandomStream Again(Seed);
		const TArray<FRoomPropPlacement> Repeat = FRoomPropLayout::Generate(Again, Params, Candidates, Count, DoorMask, bEdgesOnly);
		bool bSame = Repeat.Num() == Props.Num();
		for (int32 I = 0; bSame && I < Props.Num(); ++I)
		{
			bSame = Repeat[I].CandidateIndex == Props[I].CandidateIndex && Repeat[I].Location.Equals(Props[I].Location);
		}
		if (!TestTrue(Ctx + TEXT(": deterministic"), bSame))
		{
			return false;
		}
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
