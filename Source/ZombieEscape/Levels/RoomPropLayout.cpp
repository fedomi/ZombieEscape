// Copyright Epic Games, Inc. All Rights Reserved.

#include "Levels/RoomPropLayout.h"

#include "Levels/DungeonLayout.h"

namespace
{
	constexpr int32 AttemptsPerProp = 30;

	FVector2D SideNormal(int32 Side)
	{
		const FVector Normal = DungeonDirection::ToVector(EDungeonDirection(Side));
		return FVector2D(Normal.X, Normal.Y);
	}

	/** Distance from a point to an axis-aligned rectangle (0 inside). */
	float DistanceToRect(const FVector2D& Point, const FVector2D& Min, const FVector2D& Max)
	{
		const FVector2D Closest(FMath::Clamp(Point.X, Min.X, Max.X), FMath::Clamp(Point.Y, Min.Y, Max.Y));
		return FVector2D::Distance(Point, Closest);
	}

	int32 PickWeighted(FRandomStream& Stream, TArrayView<const FRoomPropCandidate> Candidates, float TotalWeight)
	{
		float Roll = Stream.FRand() * TotalWeight;
		int32 Last = INDEX_NONE;
		for (int32 Index = 0; Index < Candidates.Num(); ++Index)
		{
			if (Candidates[Index].Weight <= 0.f)
			{
				continue;
			}
			Last = Index;
			if (Roll < Candidates[Index].Weight)
			{
				return Index;
			}
			Roll -= Candidates[Index].Weight;
		}
		return Last;
	}
}

bool FRoomPropLayout::IsLocationAllowed(const FRoomPropLayoutParams& Params, uint8 DoorMask, const FVector2D& Location, float Radius)
{
	const float Half = Params.RoomSize * 0.5f;

	// Inside the walls.
	const float Limit = Half - Params.WallInset - Radius;
	if (FMath::Abs(Location.X) > Limit || FMath::Abs(Location.Y) > Limit)
	{
		return false;
	}

	// Clear centre.
	if (Location.Size() < Params.CenterClearRadius + Radius)
	{
		return false;
	}

	// Clear lanes in front of every opening.
	const float LaneHalfWidth = Params.DoorWidth * 0.5f + Params.DoorLaneMargin;
	for (int32 Side = 0; Side < DungeonDirection::Count; ++Side)
	{
		if ((DoorMask & DungeonDirection::ToBit(EDungeonDirection(Side))) == 0)
		{
			continue;
		}
		const FVector2D Normal = SideNormal(Side);
		const FVector2D Tangent(-Normal.Y, Normal.X);
		const FVector2D A = Normal * Half + Tangent * LaneHalfWidth;
		const FVector2D B = Normal * (Half - Params.DoorLaneDepth) - Tangent * LaneHalfWidth;
		const FVector2D Min(FMath::Min(A.X, B.X), FMath::Min(A.Y, B.Y));
		const FVector2D Max(FMath::Max(A.X, B.X), FMath::Max(A.Y, B.Y));
		if (DistanceToRect(Location, Min, Max) < Radius)
		{
			return false;
		}
	}
	return true;
}

TArray<FRoomPropPlacement> FRoomPropLayout::Generate(FRandomStream& Stream, const FRoomPropLayoutParams& Params,
	TArrayView<const FRoomPropCandidate> Candidates, int32 Count, uint8 DoorMask, bool bEdgesOnly)
{
	TArray<FRoomPropPlacement> Placements;
	float TotalWeight = 0.f;
	for (const FRoomPropCandidate& Candidate : Candidates)
	{
		TotalWeight += FMath::Max(0.f, Candidate.Weight);
	}
	if (TotalWeight <= 0.f || Count <= 0)
	{
		return Placements;
	}

	const float Half = Params.RoomSize * 0.5f;
	for (int32 PropIndex = 0; PropIndex < Count; ++PropIndex)
	{
		const int32 CandidateIndex = PickWeighted(Stream, Candidates, TotalWeight);
		const FRoomPropCandidate& Candidate = Candidates[CandidateIndex];
		const float Scale = Stream.FRandRange(Candidate.ScaleRange.X, FMath::Max(Candidate.ScaleRange.X, Candidate.ScaleRange.Y));
		const float Radius = Candidate.BaseRadius * Scale;
		const bool bInterior = !bEdgesOnly && Stream.FRand() < Params.InteriorFraction;

		for (int32 Attempt = 0; Attempt < AttemptsPerProp; ++Attempt)
		{
			FVector2D Location;
			float Yaw;
			if (bInterior)
			{
				Location = FVector2D(Stream.FRandRange(-Half, Half), Stream.FRandRange(-Half, Half));
				Yaw = Stream.FRandRange(0.f, 360.f);
			}
			else
			{
				// Along a random wall: random position along it, random depth inside the band.
				const int32 Side = Stream.RandRange(0, DungeonDirection::Count - 1);
				const FVector2D Normal = SideNormal(Side);
				const FVector2D Tangent(-Normal.Y, Normal.X);
				const float Depth = Params.WallInset + Radius + Stream.FRandRange(0.f, FMath::Max(0.f, Params.EdgeBandWidth - 2.f * Radius));
				Location = Normal * (Half - Depth) + Tangent * Stream.FRandRange(-Half, Half);
				// Parallel to the wall, either way round.
				Yaw = FMath::RadiansToDegrees(FMath::Atan2(Tangent.Y, Tangent.X)) + (Stream.FRand() < 0.5f ? 0.f : 180.f);
			}

			if (!IsLocationAllowed(Params, DoorMask, Location, Radius))
			{
				continue;
			}
			const bool bOverlaps = Placements.ContainsByPredicate([&](const FRoomPropPlacement& Other)
			{
				return FVector2D::Distance(Other.Location, Location) < Other.Radius + Radius + Params.MinGap;
			});
			if (bOverlaps)
			{
				continue;
			}

			FRoomPropPlacement& Placement = Placements.AddDefaulted_GetRef();
			Placement.CandidateIndex = CandidateIndex;
			Placement.Location = Location;
			Placement.Yaw = Yaw;
			Placement.Scale = Scale;
			Placement.Radius = Radius;
			break;
		}
	}
	return Placements;
}
