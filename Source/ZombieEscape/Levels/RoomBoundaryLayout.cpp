// Copyright Epic Games, Inc. All Rights Reserved.

#include "Levels/RoomBoundaryLayout.h"

#include "Levels/DungeonLayout.h"

namespace
{
	/** Safety net for the walk along an edge (a 16 m edge takes about 20 pieces). */
	constexpr int32 MaxStepsPerRow = 200;
	/** Tries to find a piece short enough for the space left before a doorway. */
	constexpr int32 FitAttemptsBeforeDoor = 4;

	FVector2D SideNormal(int32 Side)
	{
		const FVector Normal = DungeonDirection::ToVector(EDungeonDirection(Side));
		return FVector2D(Normal.X, Normal.Y);
	}

	int32 PickWeighted(FRandomStream& Stream, TArrayView<const FRoomBoundaryCandidate> Candidates, bool bLooseOnly)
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
		const FVector2D Normal = SideNormal(Side);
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
				Index = PickWeighted(Stream, Candidates, bBackRow);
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
	return FVector2D::DotProduct(SideNormal(Side), View) > Params.FarSideMinDot;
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
