// Copyright Epic Games, Inc. All Rights Reserved.

#include "Levels/DungeonLayout.h"
#include "Levels/RoomBoundaryLayout.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoomBoundaryLayoutTest, "ZombieEscape.Dungeon.BoundaryLayout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRoomBoundaryLayoutTest::RunTest(const FString& Parameters)
{
	const FRoomBoundaryLayoutParams Params;
	const float Half = Params.RoomSize * 0.5f;
	const float Gap = FRoomBoundaryLayout::GetDoorGapHalfWidth(Params);

	// Camera yaw 45 looks towards +X +Y: those two edges are far (tall pieces), the other two near (low pieces).
	int32 FarSides = 0;
	for (int32 Side = 0; Side < DungeonDirection::Count; ++Side)
	{
		const FVector Normal = DungeonDirection::ToVector(EDungeonDirection(Side));
		const bool bExpectedFar = Normal.X + Normal.Y > 0.f;
		TestEqual(FString::Printf(TEXT("Side %d far/near"), Side), FRoomBoundaryLayout::IsFarSide(Params, Side), bExpectedFar);
		FarSides += FRoomBoundaryLayout::IsFarSide(Params, Side) ? 1 : 0;
	}
	TestEqual(TEXT("Two far sides"), FarSides, 2);

	// Like the forest and cemetery themes (cm): trees and a fence; logs, rocks and graves.
	TArray<FRoomBoundaryCandidate> Tall;
	Tall.Add({ 3.f, 130.f, 130.f, FVector2D(0.9f, 1.2f), false });
	Tall.Add({ 2.f, 70.f, 70.f, FVector2D(1.f, 1.3f), false });
	Tall.Add({ 1.f, 130.f, 28.f, FVector2D(1.f, 1.f), true });
	TArray<FRoomBoundaryCandidate> Low;
	Low.Add({ 2.f, 125.f, 40.f, FVector2D(0.9f, 1.1f), true });
	Low.Add({ 2.f, 50.f, 50.f, FVector2D(0.8f, 1.2f), false });
	Low.Add({ 1.f, 35.f, 20.f, FVector2D(1.f, 1.2f), true, 60.f });

	float MaxPieceLength = 0.f;
	for (const FRoomBoundaryCandidate& Candidate : Low)
	{
		MaxPieceLength = FMath::Max(MaxPieceLength, 2.f * Candidate.HalfLength * Candidate.ScaleRange.Y);
	}
	for (const FRoomBoundaryCandidate& Candidate : Tall)
	{
		MaxPieceLength = FMath::Max(MaxPieceLength, 2.f * Candidate.HalfLength * Candidate.ScaleRange.Y);
	}
	// Biggest hole allowed along an edge: one piece that did not fit before a doorway, or a random loose gap.
	const float MaxHole = MaxPieceLength + FMath::Max(Params.MaxLooseGap, 60.f);
	// Corners are shared by two edges: coverage is only measured away from them.
	const float CornerSkip = 250.f;

	for (int32 Seed = 1; Seed <= 200; ++Seed)
	{
		const uint8 DoorMask = uint8(Seed % 16);
		const FString Ctx = FString::Printf(TEXT("seed %d"), Seed);

		FRandomStream StreamA(Seed);
		FRandomStream StreamB(Seed);
		const TArray<FRoomBoundaryPlacement> Pieces = FRoomBoundaryLayout::Generate(StreamA, Params, Tall, Low, DoorMask);
		const TArray<FRoomBoundaryPlacement> Again = FRoomBoundaryLayout::Generate(StreamB, Params, Tall, Low, DoorMask);
		if (!TestEqual(Ctx + TEXT(": same seed, same layout"), Again.Num(), Pieces.Num()))
		{
			return false;
		}

		TArray<TArray<FVector2D>> Covered;
		Covered.SetNum(DungeonDirection::Count);
		for (int32 Index = 0; Index < Pieces.Num(); ++Index)
		{
			const FRoomBoundaryPlacement& Piece = Pieces[Index];
			if (!TestTrue(Ctx + TEXT(": deterministic"), Piece.Location.Equals(Again[Index].Location) && Piece.CandidateIndex == Again[Index].CandidateIndex))
			{
				return false;
			}

			const FVector Normal3 = DungeonDirection::ToVector(EDungeonDirection(Piece.Side));
			const FVector2D Normal(Normal3.X, Normal3.Y);
			const FVector2D Tangent(-Normal.Y, Normal.X);
			const float Across = FVector2D::DotProduct(Piece.Location, Normal);
			const float Along = FVector2D::DotProduct(Piece.Location, Tangent);

			if (!TestEqual(Ctx + TEXT(": tall pieces on far sides, low ones on near sides"), Piece.bTall,
				FRoomBoundaryLayout::IsFarSide(Params, Piece.Side)))
			{
				return false;
			}
			if (!TestTrue(Ctx + TEXT(": pieces stand on the edge, not in the room"), Across >= Half - Params.LooseEdgeJitter - 1.f))
			{
				return false;
			}
			const bool bHasDoor = (DoorMask & DungeonDirection::ToBit(EDungeonDirection(Piece.Side))) != 0;
			if (bHasDoor && !TestTrue(Ctx + TEXT(": doorway gap stays clear"),
				Along + Piece.HalfLength <= -Gap + 0.1f || Along - Piece.HalfLength >= Gap - 0.1f))
			{
				return false;
			}
			if (!Piece.bBackRow)
			{
				Covered[Piece.Side].Add(FVector2D(Along - Piece.HalfLength, Along + Piece.HalfLength));
			}
		}

		// Each edge is lined: no hole bigger than one piece between the corners (doorway excepted).
		for (int32 Side = 0; Side < DungeonDirection::Count; ++Side)
		{
			const bool bHasDoor = (DoorMask & DungeonDirection::ToBit(EDungeonDirection(Side))) != 0;
			TArray<FVector2D>& Spans = Covered[Side];
			if (bHasDoor)
			{
				Spans.Add(FVector2D(-Gap, Gap));
			}
			Spans.Sort([](const FVector2D& A, const FVector2D& B) { return A.X < B.X; });
			float Reached = -Half + CornerSkip;
			float BiggestHole = 0.f;
			for (const FVector2D& Span : Spans)
			{
				if (Span.X > Reached)
				{
					BiggestHole = FMath::Max(BiggestHole, FMath::Min(Span.X, Half - CornerSkip) - Reached);
				}
				Reached = FMath::Max(Reached, Span.Y);
			}
			BiggestHole = FMath::Max(BiggestHole, Half - CornerSkip - Reached);
			if (!TestTrue(FString::Printf(TEXT("%s: side %d is lined (hole %.0f cm)"), *Ctx, Side, BiggestHole), BiggestHole <= MaxHole))
			{
				return false;
			}
		}

		// Scenery outside: beyond the edge rows, within reach, off the door paths, only low pieces beyond near edges.
		FRandomStream OutsideStream(Seed);
		const TArray<FRoomBoundaryPlacement> Outside = FRoomBoundaryLayout::GenerateOutside(OutsideStream, Params, Tall, Low, DoorMask);
		if (!TestTrue(Ctx + TEXT(": the outside is populated"), Outside.Num() > 20))
		{
			return false;
		}
		for (const FRoomBoundaryPlacement& Piece : Outside)
		{
			const float BeyondX = FMath::Abs(Piece.Location.X) - Half;
			const float BeyondY = FMath::Abs(Piece.Location.Y) - Half;
			const float Beyond = FMath::Max(BeyondX, BeyondY);
			const bool bNearZone = (BeyondX > 0.f && Piece.Location.X < 0.f) || (BeyondY > 0.f && Piece.Location.Y < 0.f);
			if (!TestTrue(Ctx + TEXT(": outside pieces stay out of the room and its edge rows"), Beyond >= Params.OutsideNearInnerDistance)
				|| !TestTrue(Ctx + TEXT(": outside pieces within reach"), Beyond <= Params.OutsideReach)
				|| !TestFalse(Ctx + TEXT(": door paths stay clear"), FRoomBoundaryLayout::IsOnDoorPath(Params, DoorMask, Piece.Location,
					FMath::Max(Piece.HalfLength, Piece.HalfDepth) - 0.1f))
				|| !TestFalse(Ctx + TEXT(": nothing tall between the camera and the room"), bNearZone && Piece.bTall))
			{
				return false;
			}
		}
	}
	return true;
}

#endif
