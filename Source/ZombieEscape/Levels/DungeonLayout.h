// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DungeonLayout.generated.h"

UENUM(BlueprintType)
enum class EDungeonRoomType : uint8
{
	Start,
	Combat,
	Boss,
	Treasure,
	Shop,
	Secret
};

/** Grid directions. North is +X (screen up with the fixed camera), East is +Y (screen right). */
UENUM(BlueprintType)
enum class EDungeonDirection : uint8
{
	North,
	East,
	South,
	West
};

namespace DungeonDirection
{
	constexpr int32 Count = 4;

	ZOMBIEESCAPE_API FIntPoint ToOffset(EDungeonDirection Direction);
	ZOMBIEESCAPE_API EDungeonDirection Opposite(EDungeonDirection Direction);
	ZOMBIEESCAPE_API FVector ToVector(EDungeonDirection Direction);
	inline uint8 ToBit(EDungeonDirection Direction) { return uint8(1u << uint8(Direction)); }
}

/** One room of the grid. */
USTRUCT(BlueprintType)
struct ZOMBIEESCAPE_API FDungeonRoomData
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dungeon")
	FIntPoint Cell = FIntPoint::ZeroValue;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dungeon")
	EDungeonRoomType Type = EDungeonRoomType::Combat;

	/** Number of doors to cross from the start room. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dungeon")
	int32 Distance = 0;

	/** Bit per EDungeonDirection: set when that side has a door to a neighbour. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dungeon")
	uint8 DoorMask = 0;

	bool HasDoor(EDungeonDirection Direction) const { return (DoorMask & DungeonDirection::ToBit(Direction)) != 0; }
	int32 GetDoorCount() const;
};

USTRUCT(BlueprintType)
struct ZOMBIEESCAPE_API FDungeonGenerationParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "2"))
	int32 MinRooms = 8;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "2"))
	int32 MaxRooms = 12;

	/** Rooms never go further than this many cells from the start (keeps the map compact). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "2"))
	int32 MaxGridRadius = 5;

	/** Treasure, shop and secret rooms, in priority order, placed on dead ends. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	TArray<EDungeonRoomType> SpecialRooms = { EDungeonRoomType::Treasure, EDungeonRoomType::Shop, EDungeonRoomType::Secret };
};

/** Result of a generation: rooms on a grid plus their connections. */
USTRUCT(BlueprintType)
struct ZOMBIEESCAPE_API FDungeonLayout
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dungeon")
	TArray<FDungeonRoomData> Rooms;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dungeon")
	int32 Seed = 0;

	const FDungeonRoomData* FindRoom(const FIntPoint& Cell) const;
	int32 IndexOf(const FIntPoint& Cell) const;
	const FDungeonRoomData* FindRoomOfType(EDungeonRoomType Type) const;
	void Reset() { Rooms.Reset(); CellToIndex.Reset(); }

	TMap<FIntPoint, int32> CellToIndex;
};

/**
 * Grid dungeon generator (pure logic, deterministic for a given seed):
 *  1. Start room in the centre of the grid.
 *  2. Random neighbours are added to random existing rooms until reaching MinRooms..MaxRooms.
 *     A cell is rejected if it would touch more than one room, which keeps the map a tree of branches
 *     (no loops, no blobs) and produces dead ends.
 *  3. Distance to the start is the depth in that tree.
 *  4. The farthest room becomes the boss room, then special rooms take the remaining dead ends.
 *  5. Everything else is a combat room.
 * If a layout can't host all the special rooms it is regenerated (same seed stream, so still deterministic).
 */
class ZOMBIEESCAPE_API FDungeonLayoutGenerator
{
public:
	static FDungeonLayout Generate(int32 Seed, const FDungeonGenerationParams& Params);

private:
	static bool TryGenerate(FRandomStream& Stream, const FDungeonGenerationParams& Params, FDungeonLayout& OutLayout, bool bRequireAllSpecials);
	static int32 CountOccupiedNeighbours(const FDungeonLayout& Layout, const FIntPoint& Cell);
};
