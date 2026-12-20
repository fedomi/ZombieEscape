// Copyright Epic Games, Inc. All Rights Reserved.

#include "Levels/RoomBoundaryLayout.h"

#include "Levels/DungeonLayout.h"

namespace
{
	/** Safety net for the walk along an edge (a 16 m edge takes about 20 pieces). */
	constexpr int32 MaxStepsPerRow = 200;
	/** Tries to find a piece short enough for the space left before a doorway. */
	constexpr int32 FitAttemptsBeforeDoor = 4;

	FVector2D BoundarySideNormal(int32 Side)
	{
		const FVector Normal = DungeonDirection::ToVector(EDungeonDirection(Side));
		return FVector2D(Normal.X, Normal.Y);
	}

	int32 PickBoundaryCandidate(FRandomStream& Stream, TArrayView<const FRoomBoundaryCandidate> Candidates, bool bLooseOnly)
	{
		auto WeightOf = [bLooseOnly](const FRoomBoundaryCandidate& Candidate)
		{
			return (bLooseOnly && Candidate.bAlignToEdge) ? 0.f : FMath::Max(0.f, Candidate.Weight);
		};
		float Total = 0.f;
		for (const FRoomBoundaryCandidate& Candidate : Candidates)
		{
			Total += WeightOf(Candidate);
		}
		if (Total <= 0.f)
		{
			return INDEX_NONE;
		}
		float Roll = Stream.FRand() * Total;
		int32 Last = INDEX_NONE;
		for (int32 Index = 0; Index < Candidates.Num(); ++Index)
		{
			const float Weight = WeightOf(Candidates[Index]);
			if (Weight <= 0.f)
			{
				continue;
			}
			Last = Index;
			if (Roll < Weight)
			{
				return Index;
			}
			Roll -= Weight;
		}
		return Last;
	}

	struct FRowContext
	{
		const FRoomBoundaryLayoutParams& Params;
		FRandomStream& Stream;
		TArray<FRoomBoundaryPlacement>& Placements;
	};

	/** Walks one edge from corner to corner, dropping pieces and skipping the doorway. */
	void LineRow(FRowContext& Ctx, TArrayView<const FRoomBoundaryCandidate> Candidates, int32 Side, bool bTall, bool bBackRow,
		bool bHasDoor)
	{
		const FRoomBoundaryLayoutParams& Params = Ctx.Params;
		FRandomStream& Stream = Ctx.Stream;
		const float Half = Params.RoomSize * 0.5f;
		const float Gap = FRoomBoundaryLayout::GetDoorGapHalfWidth(Params);
		const float RowDepth = bBackRow ? Params.BackRowDistance : 0.f;
		const float End = Half + Params.CornerOverhang + RowDepth;
		const float Spacing = bBackRow ? Params.BackRowSpacing : Params.LooseSpacing;
		const FVector2D Normal = BoundarySideNormal(Side);
		const FVector2D Tangent(-Normal.Y, Normal.X);
		// Edge-aligned meshes face -Y: local +Y along the outward normal, local X along the edge.
		const float AlignedYaw = FMath::RadiansToDegrees(FMath::Atan2(-Normal.X, Normal.Y));

		float Cursor = -End;
		for (int32 Step = 0; Step < MaxStepsPerRow && Cursor < End; ++Step)
		{
			int32 Index = INDEX_NONE;
			float Scale = 1.f;
			float HalfLength = 0.f;
			float HalfDepth = 0.f;
			float Along = 0.f;
			bool bBlockedByDoor = false;
			for (int32 Attempt = 0; Attempt < FitAttemptsBeforeDoor; ++Attempt)
			{
				Index = PickBoundaryCandidate(Stream, Candidates, bBackRow);
				if (Index == INDEX_NONE)
				{
					return;
				}
				const FRoomBoundaryCandidate& Candidate = Candidates[Index];
				Scale = Stream.FRandRange(Candidate.ScaleRange.X, FMath::Max(Candidate.ScaleRange.X, Candidate.ScaleRange.Y));
				HalfLength = FMath::Max(1.f, Candidate.HalfLength * Scale);
				HalfDepth = Candidate.HalfDepth * Scale;
				Along = Cursor + HalfLength;
				bBlockedByDoor = bHasDoor && Along + HalfLength > -Gap && Along - HalfLength < Gap;
				if (!bBlockedByDoor)
				{
					break;
				}
			}
			if (bBlockedByDoor)
			{
				Cursor = Gap;
				continue;
			}
			if (Along > End)
			{
				break;
			}

			const FRoomBoundaryCandidate& Candidate = Candidates[Index];
			const float Jitter = Candidate.bAlignToEdge ? 0.f : Stream.FRandRange(-Params.LooseEdgeJitter, Params.LooseEdgeJitter);
			const float Depth = Half + RowDepth + HalfDepth * Params.OutwardFactor + Jitter;
			const FVector2D Location = Normal * Depth + Tangent * Along;
			const float Yaw = Candidate.bAlignToEdge
				? AlignedYaw + Stream.FRandRange(-Params.AlignedYawJitter, Params.AlignedYawJitter)
				: Stream.FRandRange(0.f, 360.f);

			// Advance first: a skipped piece (corner already filled by the other edge) still uses its space.
			Cursor = Candidate.bAlignToEdge
				? Along + HalfLength + Candidate.EdgeGap
				: Along - HalfLength + 2.f * HalfLength * Spacing + Stream.FRandRange(0.f, Params.MaxLooseGap);

			const float Reach = FMath::Max(HalfLength, HalfDepth);
			const bool bCrowded = Ctx.Placements.ContainsByPredicate([&](const FRoomBoundaryPlacement& Other)
			{
				const float OtherReach = FMath::Max(Other.HalfLength, Other.HalfDepth);
				return Other.Side != Side && FVector2D::Distance(Other.Location, Location) < (Reach + OtherReach) * Params.MinOverlapFactor;
			});
			if (bCrowded)
			{
				continue;
			}

			FRoomBoundaryPlacement& Placement = Ctx.Placements.AddDefaulted_GetRef();
			Placement.CandidateIndex = Index;
			Placement.bTall = bTall;
			Placement.bBackRow = bBackRow;
			Placement.Side = Side;
			Placement.Location = Location;
			Placement.Yaw = Yaw;
			Placement.Scale = Scale;
			Placement.HalfLength = HalfLength;
			Placement.HalfDepth = HalfDepth;
		}
	}
}

bool FRoomBoundaryLayout::IsFarSide(const FRoomBoundaryLayoutParams& Params, int32 Side)
{
	const float YawRadians = FMath::DegreesToRadians(Params.ViewYaw);
	const FVector2D View(FMath::Cos(YawRadians), FMath::Sin(YawRadians));
	return FVector2D::DotProduct(BoundarySideNormal(Side), View) > Params.FarSideMinDot;
}

float FRoomBoundaryLayout::GetDoorGapHalfWidth(const FRoomBoundaryLayoutParams& Params)
{
	return Params.DoorWidth * 0.5f + Params.DoorGapMargin;
}

TArray<FRoomBoundaryPlacement> FRoomBoundaryLayout::Generate(FRandomStream& Stream, const FRoomBoundaryLayoutParams& Params,
	TArrayView<const FRoomBoundaryCandidate> TallCandidates, TArrayView<const FRoomBoundaryCandidate> LowCandidates, uint8 DoorMask)
{
	TArray<FRoomBoundaryPlacement> Placements;
	FRowContext Ctx{ Params, Stream, Placements };
	auto HasDoor = [DoorMask](int32 Side) { return (DoorMask & DungeonDirection::ToBit(EDungeonDirection(Side))) != 0; };

	// Far edges first, so the corners they share with near edges keep the tall pieces.
	for (int32 Side = 0; Side < DungeonDirection::Count; ++Side)
	{
		if (IsFarSide(Params, Side))
		{
			LineRow(Ctx, TallCandidates, Side, true, false, HasDoor(Side));
		}
	}
	for (int32 Side = 0; Side < DungeonDirection::Count; ++Side)
	{
		if (!IsFarSide(Params, Side))
		{
			LineRow(Ctx, LowCandidates, Side, false, false, HasDoor(Side));
		}
	}
	if (Params.BackRowDistance > 0.f)
	{
		for (int32 Side = 0; Side < DungeonDirection::Count; ++Side)
		{
			if (IsFarSide(Params, Side))
			{
				LineRow(Ctx, TallCandidates, Side, true, true, HasDoor(Side));
			}
		}
	}
	return Placements;
}

bool FRoomBoundaryLayout::IsOnDoorPath(const FRoomBoundaryLayoutParams& Params, uint8 DoorMask, const FVector2D& Location, float Radius)
{
	const float Half = Params.RoomSize * 0.5f;
	const float PathHalfWidth = GetDoorGapHalfWidth(Params) + Params.OutsidePathMargin;
	for (int32 Side = 0; Side < DungeonDirection::Count; ++Side)
	{
		if ((DoorMask & DungeonDirection::ToBit(EDungeonDirection(Side))) == 0)
		{
			continue;
		}
		const FVector2D Normal = BoundarySideNormal(Side);
		const FVector2D Tangent(-Normal.Y, Normal.X);
		const float Across = FVector2D::DotProduct(Location, Normal) - Half;
		const float Along = FVector2D::DotProduct(Location, Tangent);
		if (Across > -Radius && FMath::Abs(Along) < PathHalfWidth + Radius)
		{
			return true;
		}
	}
	return false;
}

TArray<FRoomBoundaryPlacement> FRoomBoundaryLayout::GenerateOutside(FRandomStream& Stream, const FRoomBoundaryLayoutParams& Params,
	TArrayView<const FRoomBoundaryCandidate> TallCandidates, TArrayView<const FRoomBoundaryCandidate> LowCandidates, uint8 DoorMask)
{
	TArray<FRoomBoundaryPlacement> Placements;
	const float Half = Params.RoomSize * 0.5f;
	const float Extent = Half + Params.OutsideReach;
	const float Cell = FMath::Max(50.f, Params.OutsideCellSize);
	const int32 CellsPerSide = FMath::CeilToInt(2.f * Extent / Cell);

	auto SideOf = [](float X, float Y)
	{
		const FVector2D Direction = FMath::Abs(X) >= FMath::Abs(Y) ? FVector2D(FMath::Sign(X), 0.f) : FVector2D(0.f, FMath::Sign(Y));
		for (int32 Side = 0; Side < DungeonDirection::Count; ++Side)
		{
			if (BoundarySideNormal(Side).Equals(Direction, 0.01f))
			{
				return Side;
			}
		}
		return 0;
	};

	for (int32 IX = 0; IX < CellsPerSide; ++IX)
	{
		for (int32 IY = 0; IY < CellsPerSide; ++IY)
		{
			// Same number of draws per cell, so the density does not shift the rest of the layout.
			const float Roll = Stream.FRand();
			const FVector2D Location(-Extent + (IX + Stream.FRand()) * Cell, -Extent + (IY + Stream.FRand()) * Cell);
			const float PieceRoll = Stream.FRand();
			const float ScaleRoll = Stream.FRand();
			const float YawRoll = Stream.FRand();
			if (Roll >= Params.OutsideDensity)
			{
				continue;
			}

			const float BeyondX = FMath::Abs(Location.X) - Half;
			const float BeyondY = FMath::Abs(Location.Y) - Half;
			const float Beyond = FMath::Max(BeyondX, BeyondY);
			if (Beyond > Params.OutsideReach)
			{
				continue;
			}
			// Tall pieces only where every edge the spot lies beyond is a far one.
			const bool bFarX = BeyondX <= 0.f || FRoomBoundaryLayout::IsFarSide(Params, SideOf(Location.X, 0.f));
			const bool bFarY = BeyondY <= 0.f || FRoomBoundaryLayout::IsFarSide(Params, SideOf(0.f, Location.Y));
			const bool bFarZone = bFarX && bFarY;
			if (Beyond < (bFarZone ? Params.OutsideFarInnerDistance : Params.OutsideNearInnerDistance))
			{
				continue;
			}

			const bool bTall = bFarZone && TallCandidates.Num() > 0 && PieceRoll >= Params.OutsideLowShareFar;
			TArrayView<const FRoomBoundaryCandidate> Pool = bTall ? TallCandidates : LowCandidates;
			FRandomStream PickStream(int32(PieceRoll * MAX_int32));
			const int32 Index = PickBoundaryCandidate(PickStream, Pool, false);
			if (Index == INDEX_NONE)
			{
				continue;
			}
			const FRoomBoundaryCandidate& Candidate = Pool[Index];
			const float Scale = FMath::Lerp(Candidate.ScaleRange.X, FMath::Max(Candidate.ScaleRange.X, Candidate.ScaleRange.Y), ScaleRoll);
			const float HalfLength = Candidate.HalfLength * Scale;
			const float HalfDepth = Candidate.HalfDepth * Scale;
			if (IsOnDoorPath(Params, DoorMask, Location, FMath::Max(HalfLength, HalfDepth)))
			{
				continue;
			}

			FRoomBoundaryPlacement& Placement = Placements.AddDefaulted_GetRef();
			Placement.CandidateIndex = Index;
			Placement.bTall = bTall;
			Placement.bOutside = true;
			Placement.Side = SideOf(Location.X, Location.Y);
			Placement.Location = Location;
			// Edge pieces (graves, fences) in rows on a square grid; loose ones at any angle.
			Placement.Yaw = Candidate.bAlignToEdge ? 90.f * FMath::FloorToFloat(YawRoll * 4.f) : 360.f * YawRoll;
			Placement.Scale = Scale;
			Placement.HalfLength = HalfLength;
			Placement.HalfDepth = HalfDepth;
		}
	}
	return Placements;
}
