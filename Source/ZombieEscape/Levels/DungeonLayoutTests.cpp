// Copyright Epic Games, Inc. All Rights Reserved.

#include "Levels/DungeonLayout.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDungeonLayoutTest, "ZombieEscape.Dungeon.Layout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FDungeonLayoutTest::RunTest(const FString& Parameters)
{
	const FDungeonGenerationParams Params;

	for (int32 Seed = 1; Seed <= 300; ++Seed)
	{
		const FDungeonLayout Layout = FDungeonLayoutGenerator::Generate(Seed, Params);
		const FString Ctx = FString::Printf(TEXT("seed %d"), Seed);

		// Room count.
		if (!TestTrue(Ctx + TEXT(": room count in range"), Layout.Rooms.Num() >= Params.MinRooms && Layout.Rooms.Num() <= Params.MaxRooms))
		{
			return false;
		}

		// Determinism.
		const FDungeonLayout Again = FDungeonLayoutGenerator::Generate(Seed, Params);
		bool bSame = Again.Rooms.Num() == Layout.Rooms.Num();
		for (int32 Index = 0; bSame && Index < Layout.Rooms.Num(); ++Index)
		{
			bSame = Again.Rooms[Index].Cell == Layout.Rooms[Index].Cell && Again.Rooms[Index].Type == Layout.Rooms[Index].Type
				&& Again.Rooms[Index].DoorMask == Layout.Rooms[Index].DoorMask;
		}
		TestTrue(Ctx + TEXT(": same seed, same dungeon"), bSame);

		// Start in the centre.
		TestEqual(Ctx + TEXT(": start at origin"), Layout.Rooms[0].Cell, FIntPoint::ZeroValue);
		TestEqual(Ctx + TEXT(": start type"), Layout.Rooms[0].Type, EDungeonRoomType::Start);

		// Doors are symmetric and only between adjacent rooms.
		for (const FDungeonRoomData& Room : Layout.Rooms)
		{
			for (int32 Dir = 0; Dir < DungeonDirection::Count; ++Dir)
			{
				const EDungeonDirection Direction = EDungeonDirection(Dir);
				if (!Room.HasDoor(Direction))
				{
					continue;
				}
				const FDungeonRoomData* Neighbour = Layout.FindRoom(Room.Cell + DungeonDirection::ToOffset(Direction));
				TestTrue(Ctx + TEXT(": door leads to a room"), Neighbour != nullptr);
				TestTrue(Ctx + TEXT(": door is symmetric"), Neighbour && Neighbour->HasDoor(DungeonDirection::Opposite(Direction)));
			}
		}

		// Every room reachable from the start through doors, and distances match BFS.
		TMap<FIntPoint, int32> Bfs;
		TArray<FIntPoint> Queue = { FIntPoint::ZeroValue };
		Bfs.Add(FIntPoint::ZeroValue, 0);
		for (int32 Head = 0; Head < Queue.Num(); ++Head)
		{
			const FDungeonRoomData* Room = Layout.FindRoom(Queue[Head]);
			for (int32 Dir = 0; Dir < DungeonDirection::Count; ++Dir)
			{
				const FIntPoint Next = Room->Cell + DungeonDirection::ToOffset(EDungeonDirection(Dir));
				if (Room->HasDoor(EDungeonDirection(Dir)) && !Bfs.Contains(Next))
				{
					Bfs.Add(Next, Bfs[Room->Cell] + 1);
					Queue.Add(Next);
				}
			}
		}
		TestEqual(Ctx + TEXT(": all rooms reachable"), Bfs.Num(), Layout.Rooms.Num());
		for (const FDungeonRoomData& Room : Layout.Rooms)
		{
			TestEqual(Ctx + TEXT(": distance matches BFS"), Room.Distance, Bfs.FindRef(Room.Cell));
		}

		// Exactly one boss, the farthest room.
		int32 BossCount = 0;
		int32 MaxDistance = 0;
		int32 BossDistance = -1;
		for (const FDungeonRoomData& Room : Layout.Rooms)
		{
			MaxDistance = FMath::Max(MaxDistance, Room.Distance);
			if (Room.Type == EDungeonRoomType::Boss)
			{
				++BossCount;
				BossDistance = Room.Distance;
			}
		}
		TestEqual(Ctx + TEXT(": one boss"), BossCount, 1);
		TestEqual(Ctx + TEXT(": boss is farthest"), BossDistance, MaxDistance);

		// Special rooms: each present once, on a dead end.
		for (EDungeonRoomType Special : Params.SpecialRooms)
		{
			int32 Count = 0;
			for (const FDungeonRoomData& Room : Layout.Rooms)
			{
				if (Room.Type == Special)
				{
					++Count;
					TestEqual(Ctx + TEXT(": special room is a dead end"), Room.GetDoorCount(), 1);
				}
			}
			TestEqual(Ctx + TEXT(": special room present once"), Count, 1);
		}
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
