// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "RoomBoundaryLayout.generated.h"

/** How the natural obstacles of an open-air room (forest, cemetery) line its edges. Room-local cm, room centred on the origin. */
USTRUCT(BlueprintType)
struct ZOMBIEESCAPE_API FRoomBoundaryLayoutParams
{
	GENERATED_BODY()

	float RoomSize = 1600.f;
	float DoorWidth = 320.f;

	/**
	 * Ground direction the camera looks along, in degrees. The room overrides it with the player's camera yaw;
	 * this is the fallback (AZombieEscapeCharacter::CameraYaw).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boundary")
	float ViewYaw = 45.f;

	/** A side is "far" (tall pieces) when its outward normal points along the view this much (dot product). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boundary", meta = (ClampMin = "-1", ClampMax = "1"))
	float FarSideMinDot = 0.1f;

	/** Free space on each side of a doorway, beyond the door width, so the gap reads as a path. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boundary", meta = (ClampMin = "0"))
	float DoorGapMargin = 40.f;

	/** Pieces may run past the room corners by this much, so the corners are closed too. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boundary", meta = (ClampMin = "0"))
	float CornerOverhang = 120.f;

	/** Loose pieces (trees, rocks) advance this fraction of their footprint: below 1 they overlap a little. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boundary", meta = (ClampMin = "0.2"))
	float LooseSpacing = 0.8f;

	/** Random extra gap after a loose piece, 0 to this. Edge-aligned pieces (fences, walls) always go end to end. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boundary", meta = (ClampMin = "0"))
	float MaxLooseGap = 50.f;

	/** Each piece is pushed out of the room by this fraction of its footprint depth (canopies don't cover the floor). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boundary", meta = (ClampMin = "0"))
	float OutwardFactor = 0.5f;

	/** Loose pieces move up to this much in or out of the edge line, at random. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boundary", meta = (ClampMin = "0"))
	float LooseEdgeJitter = 40.f;

	/** A second row of loose tall pieces this far behind the far edges, for a denser forest. 0 = no back row. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boundary", meta = (ClampMin = "0"))
	float BackRowDistance = 330.f;

	/** The back row is sparser: its pieces advance this fraction of their footprint. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boundary", meta = (ClampMin = "0.2"))
	float BackRowSpacing = 1.1f;

	/** A piece is skipped when its centre is closer than this fraction of both footprints to another one (corners). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boundary", meta = (ClampMin = "0", ClampMax = "2"))
	float MinOverlapFactor = 0.55f;

	/** Edge-aligned pieces get up to this much random yaw (degrees) so the lines are not perfectly straight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boundary", meta = (ClampMin = "0"))
	float AlignedYawJitter = 3.f;
};

/** One kind of boundary piece. Footprint at scale 1: half its length along the edge and half its depth across it. */
struct FRoomBoundaryCandidate
{
	float Weight = 1.f;
	float HalfLength = 50.f;
	float HalfDepth = 50.f;
	FVector2D ScaleRange = FVector2D(1.f, 1.f);
	bool bAlignToEdge = false;
	/** Edge-aligned pieces: free space after each one along the edge. */
	float EdgeGap = 0.f;
};

struct FRoomBoundaryPlacement
{
	/** Index into the tall candidates when bTall, otherwise into the low ones. */
	int32 CandidateIndex = INDEX_NONE;
	bool bTall = false;
	bool bBackRow = false;
	/** EDungeonDirection of the edge it lines. */
	int32 Side = 0;
	FVector2D Location = FVector2D::ZeroVector;
	float Yaw = 0.f;
	float Scale = 1.f;
	/** Scaled footprint: half length along the edge, half depth across it. */
	float HalfLength = 0.f;
	float HalfDepth = 0.f;
};

/** Pure layout of the obstacles along the edges of an open-air room, deterministic for a given random stream. */
struct ZOMBIEESCAPE_API FRoomBoundaryLayout
{
	/** Whether side (EDungeonDirection) is away from the camera, so it takes the tall pieces. */
	static bool IsFarSide(const FRoomBoundaryLayoutParams& Params, int32 Side);

	/** Half the free gap left at a doorway, measured along the edge from its middle. */
	static float GetDoorGapHalfWidth(const FRoomBoundaryLayoutParams& Params);

	/**
	 * Lines every edge: tall candidates on the far sides (plus a sparser back row of loose ones behind them), low
	 * candidates on the near sides. DoorMask has bit i set when side i has a doorway, which stays clear.
	 * Edge-aligned pieces face the room (their -Y towards the inside).
	 */
	static TArray<FRoomBoundaryPlacement> Generate(FRandomStream& Stream, const FRoomBoundaryLayoutParams& Params,
		TArrayView<const FRoomBoundaryCandidate> TallCandidates, TArrayView<const FRoomBoundaryCandidate> LowCandidates, uint8 DoorMask);
};
