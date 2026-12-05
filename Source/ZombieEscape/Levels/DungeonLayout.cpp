// Copyright Epic Games, Inc. All Rights Reserved.

#include "Levels/DungeonLayout.h"

#include "ZombieEscape.h"

FIntPoint DungeonDirection::ToOffset(EDungeonDirection Direction)
{
	switch (Direction)
	{
	case EDungeonDirection::North: return FIntPoint(1, 0);
	case EDungeonDirection::East:  return FIntPoint(0, 1);
	case EDungeonDirection::South: return FIntPoint(-1, 0);
	case EDungeonDirection::West:  return FIntPoint(0, -1);
	}
	return FIntPoint::ZeroValue;
}

EDungeonDirection DungeonDirection::Opposite(EDungeonDirection Direction)
{
	return EDungeonDirection((uint8(Direction) + 2) % Count);
}

FVector DungeonDirection::ToVector(EDungeonDirection Direction)
{
	const FIntPoint Offset = ToOffset(Direction);
	return FVector(Offset.X, Offset.Y, 0.f);
}

int32 FDungeonRoomData::GetDoorCount() const
{
	return FMath::CountBits(DoorMask);
}

const FDungeonRoomData* FDungeonLayout::FindRoom(const FIntPoint& Cell) const
{
	const int32 Index = IndexOf(Cell);
	return Index != INDEX_NONE ? &Rooms[Index] : nullptr;
}

int32 FDungeonLayout::IndexOf(const FIntPoint& Cell) const
{
	const int32* Index = CellToIndex.Find(Cell);
	return Index ? *Index : INDEX_NONE;
}

const FDungeonRoomData* FDungeonLayout::FindRoomOfType(EDungeonRoomType Type) const
{
	return Rooms.FindByPredicate([Type](const FDungeonRoomData& Room) { return Room.Type == Type; });
}

int32 FDungeonLayoutGenerator::CountOccupiedNeighbours(const FDungeonLayout& Layout, const FIntPoint& Cell)
{
	int32 Count = 0;
	for (int32 Dir = 0; Dir < DungeonDirection::Count; ++Dir)
	{
		if (Layout.CellToIndex.Contains(Cell + DungeonDirection::ToOffset(EDungeonDirection(Dir))))
		{
			++Count;
		}
	}
	return Count;
}

FDungeonLayout FDungeonLayoutGenerator::Generate(int32 Seed, const FDungeonGenerationParams& Params)
{
	FRandomStream Stream(Seed);
	FDungeonLayout Layout;

	constexpr int32 MaxAttempts = 100;
	for (int32 Attempt = 0; Attempt < MaxAttempts; ++Attempt)
	{
		if (TryGenerate(Stream, Params, Layout, true))
		{
			Layout.Seed = Seed;
			return Layout;
		}
	}

	// Extremely unlikely with sane params; accept a layout missing some special rooms.
	UE_LOG(LogZombieEscape, Warning, TEXT("Dungeon seed %d: could not place every special room."), Seed);
	TryGenerate(Stream, Params, Layout, false);
	Layout.Seed = Seed;
	return Layout;
}

bool FDungeonLayoutGenerator::TryGenerate(FRandomStream& Stream, const FDungeonGenerationParams& Params,
	FDungeonLayout& Layout, bool bRequireAllSpecials)
{
	Layout.Reset();

	const int32 MinRooms = FMath::Max(2, Params.MinRooms);
	const int32 MaxRooms = FMath::Max(MinRooms, Params.MaxRooms);
	const int32 TargetCount = Stream.RandRange(MinRooms, MaxRooms);

	auto AddRoom = [&Layout](const FIntPoint& Cell, int32 Distance)
	{
		FDungeonRoomData& Room = Layout.Rooms.AddDefaulted_GetRef();
		Room.Cell = Cell;
		Room.Distance = Distance;
		Room.Type = EDungeonRoomType::Combat;
		Layout.CellToIndex.Add(Cell, Layout.Rooms.Num() - 1);
	};

	// 1. Start room in the centre.
	AddRoom(FIntPoint::ZeroValue, 0);
	Layout.Rooms[0].Type = EDungeonRoomType::Start;

	// 2. Grow random branches.
	constexpr int32 MaxTries = 2000;
	for (int32 Try = 0; Try < MaxTries && Layout.Rooms.Num() < TargetCount; ++Try)
	{
		const int32 ParentIndex = Stream.RandRange(0, Layout.Rooms.Num() - 1);
		const EDungeonDirection Direction = EDungeonDirection(Stream.RandRange(0, DungeonDirection::Count - 1));
		const FIntPoint Cell = Layout.Rooms[ParentIndex].Cell + DungeonDirection::ToOffset(Direction);

		if (Layout.CellToIndex.Contains(Cell)
			|| FMath::Abs(Cell.X) > Params.MaxGridRadius || FMath::Abs(Cell.Y) > Params.MaxGridRadius
			|| CountOccupiedNeighbours(Layout, Cell) > 1)
		{
			continue;
		}

		// 3. Distance = parent depth + 1 (the layout is a tree, so this is the shortest path).
		AddRoom(Cell, Layout.Rooms[ParentIndex].Distance + 1);
		FDungeonRoomData& Parent = Layout.Rooms[ParentIndex];
		FDungeonRoomData& Child = Layout.Rooms.Last();
		Parent.DoorMask |= DungeonDirection::ToBit(Direction);
		Child.DoorMask |= DungeonDirection::ToBit(DungeonDirection::Opposite(Direction));
	}

	if (Layout.Rooms.Num() < MinRooms)
	{
		return false;
	}

	// Dead ends (one door), never the start room.
	TArray<int32> DeadEnds;
	for (int32 Index = 1; Index < Layout.Rooms.Num(); ++Index)
	{
		if (Layout.Rooms[Index].GetDoorCount() == 1)
		{
			DeadEnds.Add(Index);
		}
	}

	const int32 NeededDeadEnds = 1 + Params.SpecialRooms.Num();
	if (bRequireAllSpecials && DeadEnds.Num() < NeededDeadEnds)
	{
		return false;
	}

	// 4. Boss: farthest room. In a tree the farthest room is always a dead end.
	int32 BossIndex = INDEX_NONE;
	for (int32 Index = 1; Index < Layout.Rooms.Num(); ++Index)
	{
		if (BossIndex == INDEX_NONE || Layout.Rooms[Index].Distance > Layout.Rooms[BossIndex].Distance)
		{
			BossIndex = Index;
		}
	}
	Layout.Rooms[BossIndex].Type = EDungeonRoomType::Boss;
	DeadEnds.Remove(BossIndex);

	// Special rooms on the other dead ends, in random order.
	for (int32 Index = DeadEnds.Num() - 1; Index > 0; --Index)
	{
		DeadEnds.Swap(Index, Stream.RandRange(0, Index));
	}
	for (int32 Special = 0; Special < Params.SpecialRooms.Num() && Special < DeadEnds.Num(); ++Special)
	{
		Layout.Rooms[DeadEnds[Special]].Type = Params.SpecialRooms[Special];
	}

	// 5. The rest stay Combat.
	return true;
}
