// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "RoomPropLayout.generated.h"

/** Distances that keep props out of the way of the gameplay. Room-local cm, room centred on the origin. */
USTRUCT(BlueprintType)
struct ZOMBIEESCAPE_API FRoomPropLayoutParams
{
	GENERATED_BODY()

	float RoomSize = 1600.f;
	float DoorWidth = 320.f;

	/** Free space between the room edge and any prop (wall thickness plus walking room). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Props", meta = (ClampMin = "0"))
	float WallInset = 90.f;

	/** Doorways stay clear on a lane this deep into the room... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Props", meta = (ClampMin = "0"))
	float DoorLaneDepth = 550.f;

	/** ...and this much wider than the door on each side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Props", meta = (ClampMin = "0"))
	float DoorLaneMargin = 120.f;

	/** The centre stays clear (rewards, shop, boss, exit portal). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Props", meta = (ClampMin = "0"))
	float CenterClearRadius = 450.f;

	/** Width of the band along the walls where most props go. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Props", meta = (ClampMin = "1"))
	float EdgeBandWidth = 350.f;

	/** Fraction of props placed anywhere inside instead of along the walls (when allowed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Props", meta = (ClampMin = "0", ClampMax = "1"))
	float InteriorFraction = 0.3f;

	/** Minimum free gap between two props. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Props", meta = (ClampMin = "0"))
	float MinGap = 40.f;
};

/** Input for one kind of prop: how often it appears and how big it is. */
struct FRoomPropCandidate
{
	float Weight = 1.f;
	/** Footprint radius at scale 1. */
	float BaseRadius = 50.f;
	FVector2D ScaleRange = FVector2D(1.f, 1.f);
};

struct FRoomPropPlacement
{
	int32 CandidateIndex = INDEX_NONE;
	FVector2D Location = FVector2D::ZeroVector;
	float Yaw = 0.f;
	float Scale = 1.f;
	/** Footprint radius at Scale. */
	float Radius = 0.f;
};

/** Pure prop scattering for a room, deterministic for a given random stream. */
struct ZOMBIEESCAPE_API FRoomPropLayout
{
	/**
	 * Up to Count props (fewer if the room runs out of space). DoorMask has bit i set when side i
	 * (EDungeonDirection) has an opening. bEdgesOnly keeps every prop in the band along the walls.
	 * Props along a wall are turned parallel to it; inner props get a random yaw.
	 */
	static TArray<FRoomPropPlacement> Generate(FRandomStream& Stream, const FRoomPropLayoutParams& Params,
		TArrayView<const FRoomPropCandidate> Candidates, int32 Count, uint8 DoorMask, bool bEdgesOnly);

	/** Whether a prop footprint (circle) at Location respects walls, doorways and the clear centre. */
	static bool IsLocationAllowed(const FRoomPropLayoutParams& Params, uint8 DoorMask, const FVector2D& Location, float Radius);
};
