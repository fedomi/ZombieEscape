// Copyright Epic Games, Inc. All Rights Reserved.

#include "Levels/DungeonRoom.h"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/CombatLibrary.h"
#include "Core/HealthComponent.h"
#include "Enemies/ZombieEscapeEnemyBase.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Core/GameFeedback.h"
#include "Items/PassiveItemData.h"
#include "Items/Pickups.h"
#include "Core/ZombieEscapeGameMode.h"
#include "Kismet/GameplayStatics.h"
#include "Levels/DungeonGenerator.h"
#include "Levels/RoomThemeData.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/ZombieEscapeCharacter.h"
#include "UObject/ConstructorHelpers.h"
#include "ZombieEscape.h"

ADungeonRoom::ADungeonRoom()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	RootComponent = Root;

	InteriorTrigger = CreateDefaultSubobject<UBoxComponent>(TEXT("InteriorTrigger"));
	InteriorTrigger->SetupAttachment(RootComponent);
	InteriorTrigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteriorTrigger->SetCollisionObjectType(ECC_WorldDynamic);
	InteriorTrigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteriorTrigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	InteriorTrigger->SetGenerateOverlapEvents(true);
	InteriorTrigger->SetCanEverAffectNavigation(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	CubeMesh = Cube.Object;

	// Created by Tools/Python/setup_toon_style.py.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FloorMat(TEXT("/Game/Art/Materials/M_RoomFloor.M_RoomFloor"));
	// Created by Tools/Python/setup_level_style.py.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FloorTilesMat(TEXT("/Game/Art/Materials/M_RoomFloorTiles.M_RoomFloorTiles"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> WallTintMat(TEXT("/Game/Art/Materials/M_ThemeWallTint.M_ThemeWallTint"));
	FloorMaterial = FloorTilesMat.Succeeded() ? FloorTilesMat.Object : FloorMat.Object;
	WallTintMaterial = WallTintMat.Object;

	// Created by Tools/Python/setup_door_light.py.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> LightMat(TEXT("/Game/Art/Materials/M_DoorLight.M_DoorLight"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> SpillMat(TEXT("/Game/Art/Materials/M_DoorLightSpill.M_DoorLightSpill"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	DoorLightMaterial = LightMat.Object;
	DoorSpillMaterial = SpillMat.Object;
	DoorLightPlane = Plane.Object;

	// Lit "Color" material (Tools/Python/setup_toon_style.py) and padlock model (Tools/Python/setup_item_meshes.py).
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Padlock(TEXT("/Game/Art/Padlock/SM_Padlock.SM_Padlock"));
	TreasureArchMaterial = FloorMat.Object;
	PadlockMaterial = FloorMat.Object;
	BoundaryGroundMaterial = FloorMat.Object;
	PadlockMesh = Padlock.Object;
	PadlockColors = {
		FLinearColor(0.95f, 0.62f, 0.08f),
		FLinearColor(0.7f, 0.72f, 0.75f),
		FLinearColor(0.02f, 0.02f, 0.02f)
	};

	Doors.SetNum(DungeonDirection::Count);
	DoorClosedVisuals.SetNum(DungeonDirection::Count);
	DoorLights.SetNum(DungeonDirection::Count);
	DoorSpills.SetNum(DungeonDirection::Count);
	Padlocks.SetNum(DungeonDirection::Count);
}

FLinearColor ADungeonRoom::GetRoomTypeColor(EDungeonRoomType Type)
{
	switch (Type)
	{
	case EDungeonRoomType::Start:    return FLinearColor(0.20f, 0.30f, 0.45f);
	case EDungeonRoomType::Combat:   return FLinearColor(0.32f, 0.30f, 0.27f);
	case EDungeonRoomType::Boss:     return FLinearColor(0.45f, 0.08f, 0.06f);
	case EDungeonRoomType::Treasure: return FLinearColor(0.60f, 0.45f, 0.08f);
	case EDungeonRoomType::Shop:     return FLinearColor(0.12f, 0.40f, 0.18f);
	case EDungeonRoomType::Secret:   return FLinearColor(0.30f, 0.12f, 0.40f);
	}
	return FLinearColor::Gray;
}

void ADungeonRoom::InitializeRoom(ADungeonGenerator* InGenerator, const FDungeonRoomData& InData, int32 InLevelIndex, float InRoomSize,
	URoomThemeData* InTheme, const FLinearColor* InLevelColor)
{
	Generator = InGenerator;
	RoomData = InData;
	LevelIndex = InLevelIndex;
	RoomSize = InRoomSize;
	Theme = InTheme;
	bHasLevelColor = InLevelColor != nullptr;
	LevelColor = bHasLevelColor ? *InLevelColor : FLinearColor::White;
	if (UMaterialInterface* DioramaWall = DioramaWallMaterial.LoadSynchronous())
	{
		WallTintMaterial = DioramaWall;
	}
	if (UMaterialInterface* DioramaFloor = DioramaFloorMaterial.LoadSynchronous())
	{
		FloorMaterial = DioramaFloor;
	}
	if (bHasLevelColor && WallTintMaterial != nullptr)
	{
		LevelWallMaterial = UMaterialInstanceDynamic::Create(WallTintMaterial, this);
		LevelWallMaterial->SetVectorParameterValue(TEXT("Color"), LevelColor);
		LevelWallMaterial->SetScalarParameterValue(TEXT("LevelTint"), LevelWallStoneTint);
		LevelWallMaterial->SetScalarParameterValue(TEXT("TintAmount"), LevelWallTintAmount);
		LevelWallMaterial->SetScalarParameterValue(TEXT("Brightness"), LevelWallBrightness);
	}
	if (bHasLevelColor)
	{
		WallColor = LevelColor * LevelCubeWallBrightness;
	}
	BuildGeometry();
}

UStaticMeshComponent* ADungeonRoom::AddBox(const FName& Name, const FVector& Center, const FVector& Size,
	const FLinearColor& Color, bool bAffectsNavigation, bool bCollision)
{
	UStaticMeshComponent* Box = NewObject<UStaticMeshComponent>(this, Name);
	Box->SetMobility(EComponentMobility::Movable);
	Box->SetStaticMesh(CubeMesh);
	Box->SetupAttachment(Root);
	Box->SetRelativeLocation(Center);
	Box->SetRelativeScale3D(Size / 100.f); // Engine cube is 100 cm, pivot in the centre.
	Box->SetCollisionProfileName(bCollision ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
	Box->SetCanEverAffectNavigation(bAffectsNavigation && bCollision);
	Box->RegisterComponent();
	AddInstanceComponent(Box);
	UCombatLibrary::TintMesh(Box, Color);
	return Box;
}

void ADungeonRoom::BuildGeometry()
{
	if (bGeometryBuilt || CubeMesh == nullptr)
	{
		return;
	}
	bGeometryBuilt = true;

	const float Half = RoomSize * 0.5f;

	// Floor: top face at Z = 0.
	// Combat rooms take the theme's floor colour; special rooms show their type colour.
	// With a level colour, combat rooms take it instead (muted, so enemies and props stand out).
	FLinearColor FloorColor = GetRoomTypeColor(RoomData.Type).Desaturate(SpecialFloorDesaturation) * SpecialFloorBrightness;
	if (RoomData.Type == EDungeonRoomType::Combat)
	{
		if (bHasLevelColor)
		{
			FloorColor = FMath::Lerp(FloorStoneColor, LevelColor.Desaturate(LevelFloorDesaturation), LevelFloorTint) * LevelFloorBrightness;
		}
		else if (Theme != nullptr)
		{
			FloorColor = Theme->FloorColor;
		}
	}
	const bool bNaturalGround = Theme != nullptr && Theme->UsesNaturalGround();
	if (bNaturalGround)
	{
		// Open-air levels: the clearing is the same ground as the outside; special rooms only lean towards their colour.
		FloorColor = RoomData.Type == EDungeonRoomType::Combat || RoomData.Type == EDungeonRoomType::Start
			? Theme->FloorColor
			: FMath::Lerp(Theme->FloorColor, GetRoomTypeColor(RoomData.Type), Theme->SpecialRoomGroundTint);
	}
	UStaticMeshComponent* Floor = AddBox(TEXT("Floor"), FVector(0.f, 0.f, -10.f), FVector(RoomSize, RoomSize, 20.f), FloorColor);
	if (bNaturalGround)
	{
		Floor->SetMaterial(0, Theme->GroundMaterial);
		UCombatLibrary::TintMesh(Floor, FloorColor);
	}
	else if (FloorMaterial != nullptr)
	{
		Floor->SetMaterial(0, FloorMaterial);
		if (UMaterialInstanceDynamic* FloorInstance = UCombatLibrary::TintMesh(Floor, FloorColor))
		{
			FloorInstance->SetScalarParameterValue(TEXT("TileWorldSize"), FloorTileWorldSize);
			FloorInstance->SetScalarParameterValue(TEXT("Brightness"), FloorTextureBrightness);
		}
	}

	const float SegmentLength = (RoomSize - DoorWidth) * 0.5f;
	const float WallZ = WallHeight * 0.5f;
	const bool bNatural = HasNaturalBoundary();
	const bool bThemed = !bNatural && HasThemedArchitecture();
	// Themed walls and open-air edges draw their own look: the cubes only collide.
	const bool bShowCubes = !bThemed && !bNatural;

	for (int32 DirIndex = 0; DirIndex < DungeonDirection::Count; ++DirIndex)
	{
		const EDungeonDirection Direction = EDungeonDirection(DirIndex);
		const FVector Normal = DungeonDirection::ToVector(Direction);
		const FVector Tangent(-Normal.Y, Normal.X, 0.f);
		const bool bAlongX = FMath::Abs(Normal.X) > 0.5f;
		const FVector WallCenter = Normal * (Half - WallThickness * 0.5f) + FVector(0.f, 0.f, WallZ);

		auto SizeFor = [&](float Length)
		{
			return bAlongX ? FVector(WallThickness, Length, WallHeight) : FVector(Length, WallThickness, WallHeight);
		};

		// Two wall segments leaving a gap in the middle of the side.
		const float SegmentOffset = DoorWidth * 0.5f + SegmentLength * 0.5f;
		AddBox(*FString::Printf(TEXT("Wall_%d_A"), DirIndex), WallCenter + Tangent * SegmentOffset, SizeFor(SegmentLength), WallColor)
			->SetVisibility(bShowCubes);
		AddBox(*FString::Printf(TEXT("Wall_%d_B"), DirIndex), WallCenter - Tangent * SegmentOffset, SizeFor(SegmentLength), WallColor)
			->SetVisibility(bShowCubes);

		const FName GapName = *FString::Printf(TEXT("Gap_%d"), DirIndex);
		if (!RoomData.HasDoor(Direction))
		{
			// No neighbour: seal the gap.
			AddBox(GapName, WallCenter, SizeFor(DoorWidth), WallColor)->SetVisibility(bShowCubes);
			if (bThemed)
			{
				BuildThemedSide(Direction, false, false);
			}
			continue;
		}

		const ADungeonGenerator* Gen = Generator.Get();
		const FDungeonRoomData* Neighbour = Gen ? Gen->GetLayout().FindRoom(RoomData.Cell + DungeonDirection::ToOffset(Direction)) : nullptr;
		const bool bSecretPassage = RoomData.Type == EDungeonRoomType::Secret
			|| (Neighbour != nullptr && Neighbour->Type == EDungeonRoomType::Secret);
		if (bSecretPassage)
		{
			// Fake wall: looks like the rest (slightly lighter, the only hint) but can be walked through.
			// Themed: a regular wall piece without collision.
			AddBox(GapName, WallCenter, SizeFor(DoorWidth), WallColor * 1.35f, false, false)->SetVisibility(bShowCubes);
			if (bThemed)
			{
				BuildThemedSide(Direction, false, false);
			}
			continue;
		}

		// Real door: hidden while open, shown and blocking while the room is being fought.
		UStaticMeshComponent* Door = AddBox(GapName, WallCenter, SizeFor(DoorWidth) * FVector(1.f, 1.f, 0.9f), DoorColor);
		Doors[DirIndex] = Door;
		const bool bTreasureDoor = RoomData.Type == EDungeonRoomType::Treasure
			|| (Neighbour != nullptr && Neighbour->Type == EDungeonRoomType::Treasure);
		AddDoorLight(DirIndex, bNatural, bTreasureDoor);
		if (bNatural)
		{
			AddDoorBarrier(DirIndex);
		}
		if (bThemed)
		{
			BuildThemedSide(Direction, true, true, bTreasureDoor);
		}
		if (bTreasureDoor)
		{
			AddPadlock(DirIndex);
		}
	}

	InteriorTrigger->SetBoxExtent(FVector(Half - TriggerInset, Half - TriggerInset, 150.f));
	InteriorTrigger->SetRelativeLocation(FVector(0.f, 0.f, 150.f));

	if (bNatural)
	{
		BuildNaturalBoundary();
	}
	SpawnProps();
	SetDoorsClosed(false);
}

bool ADungeonRoom::HasNaturalBoundary() const
{
	return Theme != nullptr && Theme->bNaturalBoundary
		&& (Theme->TallBoundaryProps.Num() > 0 || Theme->LowBoundaryProps.Num() > 0);
}

void ADungeonRoom::AddDoorBarrier(int32 DirIndex)
{
	UStaticMesh* Mesh = Theme != nullptr ? Theme->BoundaryDoorBarrierMesh.Get() : nullptr;
	if (Mesh == nullptr)
	{
		return; // The door cube shows instead (SetDoorsClosed).
	}
	FRoomBoundaryLayoutParams Params = BoundaryLayout;
	Params.DoorWidth = DoorWidth;
	const FVector Normal = DungeonDirection::ToVector(EDungeonDirection(DirIndex));
	// Front (-Y) towards the room, stretched over the whole gap between the obstacles.
	const FRotator Rotation = FRotationMatrix::MakeFromXY(FVector(Normal.Y, -Normal.X, 0.f), Normal).Rotator();
	const FVector Extent = Mesh->GetBoundingBox().GetExtent();
	const float LengthScale = FRoomBoundaryLayout::GetDoorGapHalfWidth(Params) / FMath::Max(Extent.X, 1.f);
	// Its room-side face lines up with the door's collision box, so the player never walks into it.
	const float Outward = FMath::Max(0.f, Extent.Y - WallThickness);
	DoorClosedVisuals[DirIndex] = AddMeshPiece(*FString::Printf(TEXT("DoorBarrier_%d"), DirIndex), Mesh,
		Normal * (RoomSize * 0.5f + Outward), Rotation, FVector(LengthScale, 1.f, 1.f), false);
}

void ADungeonRoom::BuildNaturalBoundary()
{
	// Ground under the obstacles: a frame of four slabs around the floor (never under it, or the outside blur would
	// see it through the floor), a little lower so their seam with the floor never flickers.
	const float Half = RoomSize * 0.5f;
	const float Margin = BoundaryGroundMargin;
	const float GroundThickness = 20.f;
	const float GroundZ = -BoundaryGroundDrop - GroundThickness * 0.5f;
	const struct { FVector Center; FVector Size; } Slabs[] = {
		{ FVector(0.f, Half + Margin * 0.5f, GroundZ), FVector(RoomSize + 2.f * Margin, Margin, GroundThickness) },
		{ FVector(0.f, -Half - Margin * 0.5f, GroundZ), FVector(RoomSize + 2.f * Margin, Margin, GroundThickness) },
		{ FVector(Half + Margin * 0.5f, 0.f, GroundZ), FVector(Margin, RoomSize, GroundThickness) },
		{ FVector(-Half - Margin * 0.5f, 0.f, GroundZ), FVector(Margin, RoomSize, GroundThickness) },
	};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Slabs); ++Index)
	{
		UStaticMeshComponent* Ground = AddBox(*FString::Printf(TEXT("BoundaryGround_%d"), Index), Slabs[Index].Center,
			Slabs[Index].Size, Theme->BoundaryGroundColor, false, false);
		UMaterialInterface* GroundMaterial = Theme->UsesNaturalGround() ? Theme->GroundMaterial.Get() : BoundaryGroundMaterial.Get();
		if (GroundMaterial != nullptr)
		{
			Ground->SetMaterial(0, GroundMaterial);
			UCombatLibrary::TintMesh(Ground, Theme->BoundaryGroundColor);
		}
		MarkAsOutside(Ground);
	}

	auto MakeCandidates = [](const TArray<FRoomPropEntry>& Entries)
	{
		TArray<FRoomBoundaryCandidate> Candidates;
		for (const FRoomPropEntry& Entry : Entries)
		{
			FRoomBoundaryCandidate& Candidate = Candidates.AddDefaulted_GetRef();
			Candidate.Weight = Entry.Mesh != nullptr ? Entry.Weight : 0.f;
			Candidate.ScaleRange = Entry.ScaleRange;
			Candidate.bAlignToEdge = Entry.bAlignToEdge;
			Candidate.EdgeGap = Entry.EdgeGap;
			if (Entry.Mesh != nullptr)
			{
				// Edge pieces lie along X; loose ones turn at random, so their footprint is their widest extent.
				const FVector Extent = Entry.Mesh->GetBoundingBox().GetExtent();
				Candidate.HalfLength = Entry.bAlignToEdge ? Extent.X : FMath::Max(Extent.X, Extent.Y);
				Candidate.HalfDepth = Entry.bAlignToEdge ? Extent.Y : Candidate.HalfLength;
			}
		}
		return Candidates;
	};
	const TArray<FRoomBoundaryCandidate> Tall = MakeCandidates(Theme->TallBoundaryProps);
	const TArray<FRoomBoundaryCandidate> Low = MakeCandidates(Theme->LowBoundaryProps);

	FRoomBoundaryLayoutParams Params = BoundaryLayout;
	Params.RoomSize = RoomSize;
	Params.DoorWidth = DoorWidth;
	if (const AZombieEscapeCharacter* Player = Cast<AZombieEscapeCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		Params.ViewYaw = Player->GetCameraYaw();
	}

	// Gaps only where a real door opens; secret passages stay hidden behind the obstacles.
	uint8 DoorMask = 0;
	for (int32 DirIndex = 0; DirIndex < DungeonDirection::Count; ++DirIndex)
	{
		if (Doors[DirIndex] != nullptr)
		{
			DoorMask |= DungeonDirection::ToBit(EDungeonDirection(DirIndex));
		}
	}

	const ADungeonGenerator* Gen = Generator.Get();
	const int32 LevelSeed = Gen ? Gen->GetLevelSeed(LevelIndex) : LevelIndex;
	constexpr uint32 BoundarySeedSalt = 0x45444745; // "EDGE"
	FRandomStream Stream(HashCombine(HashCombine(GetTypeHash(LevelSeed), GetTypeHash(RoomData.Cell)), BoundarySeedSalt));
	const TArray<FRoomBoundaryPlacement> Placements = FRoomBoundaryLayout::Generate(Stream, Params, Tall, Low, DoorMask);

	for (int32 Index = 0; Index < Placements.Num(); ++Index)
	{
		const FRoomBoundaryPlacement& Placement = Placements[Index];
		const FRoomPropEntry& Entry = (Placement.bTall ? Theme->TallBoundaryProps : Theme->LowBoundaryProps)[Placement.CandidateIndex];
		// No collision: the invisible wall boxes keep the player in, the pieces stand on or beyond them.
		UStaticMeshComponent* Piece = AddMeshPiece(*FString::Printf(TEXT("Boundary_%d"), Index), Entry.Mesh,
			FVector(Placement.Location, 0.f), FRotator(0.f, Placement.Yaw, 0.f), FVector(Placement.Scale), false);
		// Only the row right on the edge stays sharp; the back row belongs to the blurred outside.
		if (Placement.bBackRow)
		{
			MarkAsOutside(Piece);
		}
	}

	BuildOutsideScenery(Tall, Low, Params, DoorMask);
}

void ADungeonRoom::MarkAsOutside(UPrimitiveComponent* Component) const
{
	if (Component == nullptr)
	{
		return;
	}
	const ADungeonGenerator* Gen = Generator.Get();
	Component->SetRenderCustomDepth(true);
	Component->SetCustomDepthStencilValue(Gen ? Gen->GetOutsideStencilValue() : ADungeonGenerator::DefaultOutsideStencilValue);
}

void ADungeonRoom::BuildOutsideScenery(TArrayView<const FRoomBoundaryCandidate> Tall, TArrayView<const FRoomBoundaryCandidate> Low,
	const FRoomBoundaryLayoutParams& Params, uint8 DoorMask)
{
	const ADungeonGenerator* Gen = Generator.Get();
	const int32 LevelSeed = Gen ? Gen->GetLevelSeed(LevelIndex) : LevelIndex;
	constexpr uint32 OutsideSeedSalt = 0x4F555453; // "OUTS"
	FRandomStream Stream(HashCombine(HashCombine(GetTypeHash(LevelSeed), GetTypeHash(RoomData.Cell)), OutsideSeedSalt));
	const TArray<FRoomBoundaryPlacement> Placements = FRoomBoundaryLayout::GenerateOutside(Stream, Params, Tall, Low, DoorMask);

	// One instanced component per mesh: hundreds of pieces in a handful of draw calls, no collision.
	TMap<UStaticMesh*, UInstancedStaticMeshComponent*> Instancers;
	for (const FRoomBoundaryPlacement& Placement : Placements)
	{
		const FRoomPropEntry& Entry = (Placement.bTall ? Theme->TallBoundaryProps : Theme->LowBoundaryProps)[Placement.CandidateIndex];
		if (Entry.Mesh == nullptr)
		{
			continue;
		}
		UInstancedStaticMeshComponent*& Instancer = Instancers.FindOrAdd(Entry.Mesh);
		if (Instancer == nullptr)
		{
			Instancer = NewObject<UInstancedStaticMeshComponent>(this, *FString::Printf(TEXT("Outside_%s"), *Entry.Mesh->GetName()));
			Instancer->SetMobility(EComponentMobility::Movable);
			Instancer->SetStaticMesh(Entry.Mesh);
			Instancer->SetupAttachment(Root);
			Instancer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Instancer->SetCanEverAffectNavigation(false);
			Instancer->SetCastShadow(bOutsideSceneryCastsShadows);
			if (OutsideSceneryCullDistance > 0.f)
			{
				Instancer->SetCullDistances(0, FMath::RoundToInt(OutsideSceneryCullDistance));
			}
			MarkAsOutside(Instancer);
			Instancer->RegisterComponent();
			AddInstanceComponent(Instancer);
		}
		Instancer->AddInstance(FTransform(FRotator(0.f, Placement.Yaw, 0.f), FVector(Placement.Location, 0.f), FVector(Placement.Scale)));
	}
}

void ADungeonRoom::AddDoorLight(int32 DirIndex, bool bOpenAir, bool bTreasureDoor)
{
	if (DoorLightPlane == nullptr)
	{
		return;
	}
	const FVector Normal = DungeonDirection::ToVector(EDungeonDirection(DirIndex));
	const float Half = RoomSize * 0.5f;
	// The plane's U runs along its X axis and the materials are brightest at U = 0, so X points away from the door.
	auto AddPlane = [&](const TCHAR* Prefix, UMaterialInterface* Material, const FLinearColor& Color, float Length, float Z, bool bOutward)
	{
		if (Material == nullptr || Length <= 0.f)
		{
			return static_cast<UStaticMeshComponent*>(nullptr);
		}
		const FVector Away = bOutward ? Normal : -Normal;
		const FVector Center = Normal * Half + Away * (Length * 0.5f) + FVector(0.f, 0.f, Z);
		UStaticMeshComponent* Plane = AddMeshPiece(*FString::Printf(TEXT("%s_%d"), Prefix, DirIndex), DoorLightPlane, Center,
			FRotator(0.f, Away.Rotation().Yaw, 0.f), FVector(Length / 100.f, DoorWidth / 100.f, 1.f), false);
		Plane->SetCastShadow(false);
		Plane->SetCanEverAffectNavigation(false);
		Plane->SetMaterial(0, Material);
		UCombatLibrary::TintMesh(Plane, Color);
		return Plane;
	};
	const FLinearColor LightColor = bTreasureDoor ? TreasureDoorLightColor : DoorLightColor;
	const FLinearColor SpillColor = bTreasureDoor ? TreasureDoorSpillColor : DoorSpillColor;
	// Open air: the opaque strip would fade into black over the ground outside, so the additive glow goes there too.
	DoorLights[DirIndex] = bOpenAir
		? AddPlane(TEXT("DoorLight"), DoorSpillMaterial, LightColor * OpenAirDoorLightBrightness, DoorLightLength, 0.5f, true)
		: AddPlane(TEXT("DoorLight"), DoorLightMaterial, LightColor, DoorLightLength, 0.5f, true);
	DoorSpills[DirIndex] = AddPlane(TEXT("DoorSpill"), DoorSpillMaterial, SpillColor, DoorSpillLength, 1.f, false);
}

void ADungeonRoom::ApplyLevelWallTint(UStaticMeshComponent* Piece)
{
	if (Piece == nullptr || LevelWallMaterial == nullptr)
	{
		return;
	}
	for (int32 Slot = 0; Slot < Piece->GetNumMaterials(); ++Slot)
	{
		Piece->SetMaterial(Slot, LevelWallMaterial);
	}
}

bool ADungeonRoom::HasThemedArchitecture() const
{
	return Theme != nullptr && Theme->WallMeshes.ContainsByPredicate([](const UStaticMesh* Mesh) { return Mesh != nullptr; });
}

UStaticMeshComponent* ADungeonRoom::AddMeshPiece(const FName& Name, UStaticMesh* Mesh, const FVector& Location,
	const FRotator& Rotation, const FVector& Scale, bool bCollision)
{
	UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this, Name);
	Piece->SetMobility(EComponentMobility::Movable);
	Piece->SetStaticMesh(Mesh);
	Piece->SetupAttachment(Root);
	Piece->SetRelativeLocationAndRotation(Location, Rotation);
	Piece->SetRelativeScale3D(Scale);
	Piece->SetCollisionProfileName(bCollision ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
	Piece->SetCanEverAffectNavigation(bCollision);
	Piece->RegisterComponent();
	AddInstanceComponent(Piece);
	return Piece;
}

void ADungeonRoom::AddPadlock(int32 DirIndex)
{
	if (PadlockMesh == nullptr)
	{
		return;
	}
	const FVector Normal = DungeonDirection::ToVector(EDungeonDirection(DirIndex));
	const FVector Location = Normal * (RoomSize * 0.5f - PadlockInset) + FVector(0.f, 0.f, PadlockHeight);
	// Keyhole faces (model +-Y) towards the room, shackle spanning the doorway.
	const FRotator Rotation = FRotationMatrix::MakeFromYZ(-Normal, FVector::UpVector).Rotator();
	UStaticMeshComponent* Padlock = AddMeshPiece(*FString::Printf(TEXT("Padlock_%d"), DirIndex), PadlockMesh, Location, Rotation,
		FVector(PadlockScale), false);
	Padlock->SetCanEverAffectNavigation(false);
	if (PadlockMaterial != nullptr)
	{
		for (int32 Slot = 0; Slot < Padlock->GetNumMaterials(); ++Slot)
		{
			Padlock->SetMaterial(Slot, PadlockMaterial);
		}
	}
	UCombatLibrary::TintMeshSlots(Padlock, PadlockColors, FLinearColor(0.95f, 0.62f, 0.08f));
	Padlock->SetVisibility(false);
	Padlocks[DirIndex] = Padlock;
}

void ADungeonRoom::BuildThemedSide(EDungeonDirection Direction, bool bDoorway, bool bRealDoor, bool bTreasureDoor)
{
	const int32 DirIndex = int32(Direction);
	const float Half = RoomSize * 0.5f;
	const FVector Normal = DungeonDirection::ToVector(Direction);
	const FVector Tangent(-Normal.Y, Normal.X, 0.f);
	// Wall meshes face -Y with their back on Y = 0: local +Y points out of the room.
	const FRotator Rotation = FRotationMatrix::MakeFromXY(FVector(Normal.Y, -Normal.X, 0.f), Normal).Rotator();

	TArray<UStaticMesh*, TInlineAllocator<4>> WallMeshes;
	for (UStaticMesh* Mesh : Theme->WallMeshes)
	{
		if (Mesh != nullptr)
		{
			WallMeshes.Add(Mesh);
		}
	}
	const FVector WallMeshSize = WallMeshes[0]->GetBoundingBox().GetSize();
	const float HeightScale = WallHeight / FMath::Max(WallMeshSize.Z, 1.f);

	// Same pieces on every visit: the random choice is seeded by the room and the side.
	FRandomStream Stream(HashCombine(GetTypeHash(RoomData.Cell), GetTypeHash(DirIndex)));
	int32 PieceIndex = 0;
	auto AddWall = [&](float From, float To)
	{
		UStaticMesh* Mesh = WallMeshes[Stream.RandRange(0, WallMeshes.Num() - 1)];
		const FVector Size = Mesh->GetBoundingBox().GetSize();
		const float LengthScale = (To - From) / FMath::Max(Size.X, 1.f);
		ApplyLevelWallTint(AddMeshPiece(*FString::Printf(TEXT("ThemeWall_%d_%d"), DirIndex, PieceIndex++), Mesh,
			Normal * Half + Tangent * ((From + To) * 0.5f), Rotation, FVector(LengthScale, LengthScale, HeightScale), false));
	};

	// Each half of the side (outside the doorway) in pieces about one doorway long.
	const float DoorHalf = DoorWidth * 0.5f;
	const int32 PiecesPerHalf = FMath::Max(1, FMath::CeilToInt((Half - DoorHalf) / DoorWidth - KINDA_SMALL_NUMBER));
	const float PieceLength = (Half - DoorHalf) / PiecesPerHalf;
	for (int32 Index = 0; Index < PiecesPerHalf; ++Index)
	{
		AddWall(-Half + Index * PieceLength, -Half + (Index + 1) * PieceLength);
		AddWall(DoorHalf + Index * PieceLength, DoorHalf + (Index + 1) * PieceLength);
	}

	if (!bDoorway)
	{
		AddWall(-DoorHalf, DoorHalf);
		return;
	}

	// Doorway centred on the shared edge. Both rooms have a door there: only one draws the arch,
	// each draws its own bars (shown while it fights), in the same place.
	// Treasure doorways are drawn by both rooms (same place, same colour), so the yellow arch shows from
	// either side even while the other room is hidden.
	const FVector DoorLocation = Normal * Half;
	const bool bOwnsArch = Normal.X > 0.5f || Normal.Y > 0.5f;
	if ((bOwnsArch || bTreasureDoor) && Theme->DoorFrameMesh != nullptr)
	{
		UStaticMeshComponent* Arch = AddMeshPiece(*FString::Printf(TEXT("ThemeDoorFrame_%d"), DirIndex), Theme->DoorFrameMesh,
			DoorLocation, Rotation, FVector(1.f, 1.f, HeightScale), false);
		if (bTreasureDoor && TreasureArchMaterial != nullptr)
		{
			for (int32 Slot = 0; Slot < Arch->GetNumMaterials(); ++Slot)
			{
				Arch->SetMaterial(Slot, TreasureArchMaterial);
				UCombatLibrary::TintMesh(Arch, TreasureArchColor, Slot);
			}
		}
		else
		{
			ApplyLevelWallTint(Arch);
		}
	}
	if (bRealDoor && Theme->DoorClosedMesh != nullptr)
	{
		DoorClosedVisuals[DirIndex] = AddMeshPiece(*FString::Printf(TEXT("ThemeDoorClosed_%d"), DirIndex), Theme->DoorClosedMesh,
			DoorLocation, Rotation, FVector(1.f, 1.f, HeightScale), false);
	}
}

void ADungeonRoom::SpawnProps()
{
	PropBlockers.Reset();
	if (Theme == nullptr || Theme->Props.Num() == 0)
	{
		return;
	}

	TArray<FRoomPropCandidate> Candidates;
	for (const FRoomPropEntry& Entry : Theme->Props)
	{
		FRoomPropCandidate& Candidate = Candidates.AddDefaulted_GetRef();
		Candidate.Weight = Entry.Mesh != nullptr ? Entry.Weight : 0.f;
		Candidate.BaseRadius = Entry.Mesh != nullptr ? FVector2D(Entry.Mesh->GetBounds().BoxExtent).Size() : 0.f;
		Candidate.ScaleRange = Entry.ScaleRange;
	}

	// Deeper levels get busier rooms; open rooms (boss, shop, treasure) keep their floor free.
	const bool bOpenRoom = RoomData.Type == EDungeonRoomType::Boss || RoomData.Type == EDungeonRoomType::Shop
		|| RoomData.Type == EDungeonRoomType::Treasure;
	float Count = BasePropCount + PropsPerLevel * FMath::Max(0, LevelIndex - 1);
	if (bOpenRoom)
	{
		Count *= OpenRoomPropFactor;
	}

	FRoomPropLayoutParams Params = PropLayout;
	Params.RoomSize = RoomSize;
	Params.DoorWidth = DoorWidth;

	const ADungeonGenerator* Gen = Generator.Get();
	const int32 LevelSeed = Gen ? Gen->GetLevelSeed(LevelIndex) : LevelIndex;
	// Salted so props don't follow the same random sequence as the room's enemies.
	constexpr uint32 PropSeedSalt = 0x50524F50; // "PROP"
	FRandomStream Stream(HashCombine(HashCombine(GetTypeHash(LevelSeed), GetTypeHash(RoomData.Cell)), PropSeedSalt));
	const TArray<FRoomPropPlacement> Placements = FRoomPropLayout::Generate(Stream, Params, Candidates,
		FMath::RoundToInt(Count), RoomData.DoorMask, bOpenRoom);

	for (int32 Index = 0; Index < Placements.Num(); ++Index)
	{
		const FRoomPropPlacement& Placement = Placements[Index];
		const FRoomPropEntry& Entry = Theme->Props[Placement.CandidateIndex];
		AddMeshPiece(*FString::Printf(TEXT("Prop_%d"), Index), Entry.Mesh, FVector(Placement.Location, 0.f),
			FRotator(0.f, Placement.Yaw, 0.f), FVector(Placement.Scale), Entry.bBlocksMovement);
		if (Entry.bBlocksMovement)
		{
			PropBlockers.Add(FVector(Placement.Location, Placement.Radius));
		}
	}
}

bool ADungeonRoom::IsBlockedByProp(const FVector& WorldLocation) const
{
	const FVector Local = WorldLocation - GetActorLocation();
	for (const FVector& Blocker : PropBlockers)
	{
		if (FVector2D::Distance(FVector2D(Local), FVector2D(Blocker)) < Blocker.Z + SpawnPropClearance)
		{
			return true;
		}
	}
	return false;
}

void ADungeonRoom::BeginPlay()
{
	Super::BeginPlay();

	BuildGeometry();
	InteriorTrigger->OnComponentBeginOverlap.AddDynamic(this, &ADungeonRoom::OnInteriorBeginOverlap);
	SpawnRoomContent();

	// The player may already be inside (start room).
	TArray<AActor*> Overlapping;
	InteriorTrigger->GetOverlappingActors(Overlapping, AZombieEscapeCharacter::StaticClass());
	if (Overlapping.Num() > 0)
	{
		OnPlayerEntered(Cast<APawn>(Overlapping[0]));
	}
}

void ADungeonRoom::RefreshDoors()
{
	SetDoorsClosed(State == EDungeonRoomState::Fighting);
}

void ADungeonRoom::SetDoorsClosed(bool bClosedForFight)
{
	const ADungeonGenerator* Gen = Generator.Get();
	for (int32 Index = 0; Index < Doors.Num(); ++Index)
	{
		// Doors into a locked treasure room (and its own doors) stay shut until a key opens them.
		const bool bClosed = bClosedForFight || (Gen != nullptr && Gen->IsDoorLocked(RoomData.Cell, EDungeonDirection(Index)));
		if (UStaticMeshComponent* Door = Doors[Index])
		{
			Door->SetVisibility(bClosed && DoorClosedVisuals[Index] == nullptr);
			Door->SetCollisionEnabled(bClosed ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		}
		if (UStaticMeshComponent* Visual = DoorClosedVisuals[Index])
		{
			Visual->SetVisibility(bClosed);
		}
		if (UStaticMeshComponent* Padlock = Padlocks[Index])
		{
			Padlock->SetVisibility(Gen != nullptr && Gen->IsDoorLocked(RoomData.Cell, EDungeonDirection(Index)));
		}
		// Light comes in through open doors. The strip beyond lies over the neighbour room, so it is only drawn
		// while that room is hidden.
		if (UStaticMeshComponent* Light = DoorLights[Index])
		{
			Light->SetVisibility(!bClosed && Gen != nullptr && Gen->IsShowingOnlyCurrentRoom());
		}
		if (UStaticMeshComponent* Spill = DoorSpills[Index])
		{
			Spill->SetVisibility(!bClosed);
		}
	}
}

void ADungeonRoom::OnInteriorBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	AZombieEscapeCharacter* Player = Cast<AZombieEscapeCharacter>(OtherActor);
	if (Player != nullptr && !Player->IsDead())
	{
		OnPlayerEntered(Player);
	}
}

void ADungeonRoom::OnPlayerEntered(APawn* Player)
{
	if (ADungeonGenerator* Gen = Generator.Get())
	{
		Gen->NotifyPlayerEnteredRoom(this);
	}

	if (State != EDungeonRoomState::Dormant)
	{
		return;
	}

	if (RoomData.Type == EDungeonRoomType::Combat || RoomData.Type == EDungeonRoomType::Boss)
	{
		StartFight(Player);
	}
	else
	{
		State = EDungeonRoomState::Cleared;
	}
}

void ADungeonRoom::StartFight(APawn* Player)
{
	ADungeonGenerator* Gen = Generator.Get();
	if (Gen == nullptr)
	{
		OnRoomCleared();
		return;
	}

	TArray<FEnemySpawnRequest> Requests;
	Gen->GetEnemiesForRoom(RoomData, Requests);

	for (const FEnemySpawnRequest& Request : Requests)
	{
		if (Request.EnemyClass == nullptr)
		{
			continue;
		}

		const bool bBossSpawn = RoomData.Type == EDungeonRoomType::Boss && &Request == &Requests[0];
		FVector Location = bBossSpawn ? GetActorLocation() : GetRandomSpawnPoint(Player, 550.f);
		// Feet on the floor: half height of the class's capsule including its built-in scale (bosses are big).
		const UCapsuleComponent* DefaultCapsule = Request.EnemyClass->GetDefaultObject<ACharacter>()->GetCapsuleComponent();
		const float HalfHeight = DefaultCapsule->GetUnscaledCapsuleHalfHeight() * DefaultCapsule->GetRelativeScale3D().Z * Request.Scale;
		Location.Z = GetActorLocation().Z + HalfHeight + 15.f;

		const FTransform SpawnTransform(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Location, FVector(Request.Scale));
		AZombieEscapeEnemyBase* Enemy = GetWorld()->SpawnActorDeferred<AZombieEscapeEnemyBase>(Request.EnemyClass, SpawnTransform,
			nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (Enemy == nullptr)
		{
			continue;
		}
		Enemy->ApplyDifficulty(Request.HealthMultiplier, Request.DamageMultiplier);
		UGameplayStatics::FinishSpawningActor(Enemy, SpawnTransform);

		Enemy->OnEnemyDied.AddDynamic(this, &ADungeonRoom::HandleEnemyDied);
		AliveEnemies.Add(Enemy);
	}

	if (AliveEnemies.Num() == 0)
	{
		OnRoomCleared();
		return;
	}

	State = EDungeonRoomState::Fighting;
	SetDoorsClosed(true);
	UGameFeedback::PlaySound2D(this, EFeedbackSound::DoorClose);
	UE_LOG(LogZombieEscape, Log, TEXT("Room %s (%s): %d enemies."), *RoomData.Cell.ToString(),
		*UEnum::GetValueAsString(RoomData.Type), AliveEnemies.Num());
}

void ADungeonRoom::HandleEnemyDied(AZombieEscapeEnemyBase* Enemy, AActor* Killer)
{
	AliveEnemies.Remove(Enemy);
	if (State == EDungeonRoomState::Fighting && AliveEnemies.Num() == 0)
	{
		OnRoomCleared();
	}
}

void ADungeonRoom::OnRoomCleared()
{
	const bool bWasFighting = State == EDungeonRoomState::Fighting;
	State = EDungeonRoomState::Cleared;
	SetDoorsClosed(false);
	if (bWasFighting)
	{
		UGameFeedback::PlaySound2D(this, EFeedbackSound::DoorOpen);
	}
	UE_LOG(LogZombieEscape, Log, TEXT("Room %s cleared."), *RoomData.Cell.ToString());

	if (RoomData.Type == EDungeonRoomType::Boss)
	{
		if (ADungeonGenerator* Gen = Generator.Get())
		{
			Gen->NotifyBossRoomCleared(this);
		}
		return;
	}

	if (RoomData.Type == EDungeonRoomType::Combat && FMath::FRand() < ClearRewardChance)
	{
		static const TSubclassOf<AActor> Rewards[] = { AAmmoPickup::StaticClass(), AHealthPickup::StaticClass(), ACoinPickup::StaticClass() };
		SpawnPickup(Rewards[FMath::RandRange(0, UE_ARRAY_COUNT(Rewards) - 1)], GetActorLocation());
	}
}

void ADungeonRoom::SpawnRoomContent()
{
	const FVector Center = GetActorLocation();
	switch (RoomData.Type)
	{
	case EDungeonRoomType::Treasure:
		// An empty PassiveItemPickup rolls an item the player doesn't own yet.
		SpawnPickup(APassiveItemPickup::StaticClass(), Center);
		break;

	case EDungeonRoomType::Secret:
		for (int32 Index = 0; Index < 5; ++Index)
		{
			SpawnPickup(ACoinPickup::StaticClass(), Center + FVector(FMath::RandPointInCircle(150.f), 0.f));
		}
		SpawnPickup(AHealthPickup::StaticClass(), Center + FVector(0.f, 200.f, 0.f));
		SpawnPickup(AAmmoPickup::StaticClass(), Center + FVector(0.f, -200.f, 0.f));
		break;

	case EDungeonRoomType::Shop:
		SpawnShop();
		break;

	default:
		break;
	}
}

void ADungeonRoom::SpawnShop()
{
	const AZombieEscapeGameMode* GameMode = GetWorld()->GetAuthGameMode<AZombieEscapeGameMode>();
	if (GameMode == nullptr)
	{
		return;
	}

	// Two different passive items and one consumable or weapon, side by side.
	UPassiveItemData* FirstItem = GameMode->GetRandomPassiveItem();
	UPassiveItemData* SecondItem = GameMode->GetRandomPassiveItem();
	for (int32 Retry = 0; Retry < 6 && SecondItem == FirstItem; ++Retry)
	{
		SecondItem = GameMode->GetRandomPassiveItem();
	}

	const FVector Center = GetActorLocation();
	const float Spacing = 260.f;
	auto SpawnArticle = [this](TSubclassOf<APickupBase> Class, const FVector& Location, TFunctionRef<void(APickupBase*)> Configure)
	{
		const FTransform Transform(FVector(Location.X, Location.Y, GetActorLocation().Z + 50.f));
		APickupBase* Article = GetWorld()->SpawnActorDeferred<APickupBase>(Class, Transform, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Article == nullptr)
		{
			return;
		}
		Configure(Article);
		Article->SetShopPrice(Article->GetDefaultShopPrice());
		Article->SetOnPedestal(true);
		UGameplayStatics::FinishSpawningActor(Article, Transform);
		SpawnedActors.Add(Article);
	};

	SpawnArticle(APassiveItemPickup::StaticClass(), Center + FVector(0.f, -Spacing, 0.f),
		[FirstItem](APickupBase* Article) { Cast<APassiveItemPickup>(Article)->SetItemData(FirstItem); });
	SpawnArticle(APassiveItemPickup::StaticClass(), Center,
		[SecondItem](APickupBase* Article) { Cast<APassiveItemPickup>(Article)->SetItemData(SecondItem); });

	const int32 Roll = FMath::RandRange(0, 2);
	if (Roll == 0)
	{
		UWeaponData* Weapon = GameMode->GetRandomLootWeapon();
		SpawnArticle(AWeaponPickup::StaticClass(), Center + FVector(0.f, Spacing, 0.f),
			[Weapon](APickupBase* Article) { Cast<AWeaponPickup>(Article)->SetWeaponData(Weapon); });
	}
	else
	{
		SpawnArticle(Roll == 1 ? TSubclassOf<APickupBase>(AHealthPickup::StaticClass()) : TSubclassOf<APickupBase>(AAmmoPickup::StaticClass()),
			Center + FVector(0.f, Spacing, 0.f), [](APickupBase*) {});
	}
}

AActor* ADungeonRoom::SpawnPickup(TSubclassOf<AActor> PickupClass, const FVector& Location)
{
	if (PickupClass == nullptr)
	{
		return nullptr;
	}
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector SpawnLocation(Location.X, Location.Y, GetActorLocation().Z + 50.f);
	AActor* Pickup = GetWorld()->SpawnActor<AActor>(PickupClass, SpawnLocation, FRotator::ZeroRotator, SpawnParams);
	if (Pickup != nullptr)
	{
		SpawnedActors.Add(Pickup);
	}
	return Pickup;
}

FVector ADungeonRoom::GetRandomSpawnPoint(const APawn* Player, float MinDistanceFromPlayer) const
{
	const float Margin = WallThickness + 150.f;
	const float Extent = RoomSize * 0.5f - Margin;
	const FVector Center = GetActorLocation();

	FVector Best = Center;
	float BestDistSq = -1.f;
	for (int32 Try = 0; Try < 12; ++Try)
	{
		const FVector Candidate = Center + FVector(FMath::FRandRange(-Extent, Extent), FMath::FRandRange(-Extent, Extent), 0.f);
		if (IsBlockedByProp(Candidate))
		{
			continue;
		}
		const float DistSq = Player ? FVector::DistSquared2D(Candidate, Player->GetActorLocation()) : MAX_flt;
		if (DistSq >= FMath::Square(MinDistanceFromPlayer))
		{
			return Candidate;
		}
		if (DistSq > BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Candidate;
		}
	}
	return Best;
}

void ADungeonRoom::CleanupSpawnedActors()
{
	for (AZombieEscapeEnemyBase* Enemy : AliveEnemies)
	{
		if (IsValid(Enemy))
		{
			Enemy->Destroy();
		}
	}
	AliveEnemies.Reset();

	for (AActor* Actor : SpawnedActors)
	{
		if (IsValid(Actor))
		{
			Actor->Destroy();
		}
	}
	SpawnedActors.Reset();
}
