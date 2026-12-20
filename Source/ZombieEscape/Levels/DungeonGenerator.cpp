// Copyright Epic Games, Inc. All Rights Reserved.

#include "Levels/DungeonGenerator.h"

#include "Core/ZombieEscapeGameMode.h"
#include "EngineUtils.h"
#include "Enemies/ZombieEscapeEnemyBase.h"
#include "Enemies/ZombieBosses.h"
#include "Enemies/ZombieTypes.h"
#include "Core/GameFeedback.h"
#include "Engine/World.h"
#include "Items/PickupBase.h"
#include "Items/Pickups.h"
#include "Kismet/GameplayStatics.h"
#include "Levels/DungeonRoom.h"
#include "Levels/LevelExitPortal.h"
#include "Levels/RoomThemeData.h"
#include "Misc/CommandLine.h"
#include "Player/ZombieEscapeCharacter.h"
#include "Misc/Parse.h"
#include "UI/ZombieEscapeHUD.h"
#include "Camera/CameraComponent.h"
#include "Components/BrushComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NavigationSystem.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "PhysicsEngine/BodySetup.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "Weapons/Dynamite.h"
#include "Weapons/ZombieEscapeProjectile.h"
#include "ZombieEscape.h"

bool ADungeonGenerator::GetLevelColor(int32 Level, FLinearColor& OutColor) const
{
	if (LevelColors.Num() == 0)
	{
		return false;
	}
	OutColor = LevelColors[FMath::Clamp(Level - 1, 0, LevelColors.Num() - 1)];
	return true;
}

ADungeonGenerator::ADungeonGenerator()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	DefaultRoomClass = ADungeonRoom::StaticClass();
	ExitPortalClass = ALevelExitPortal::StaticClass();
	BossRewardClass = APassiveItemPickup::StaticClass();

	// Themes created by Tools/Python/setup_kenney_assets.py: forest, graveyard, then the dungeon.
	static ConstructorHelpers::FObjectFinder<URoomThemeData> ForestTheme(TEXT("/Game/Levels/Themes/DA_Theme_Forest.DA_Theme_Forest"));
	static ConstructorHelpers::FObjectFinder<URoomThemeData> GraveyardTheme(TEXT("/Game/Levels/Themes/DA_Theme_Graveyard.DA_Theme_Graveyard"));
	static ConstructorHelpers::FObjectFinder<URoomThemeData> DungeonTheme(TEXT("/Game/Levels/Themes/DA_Theme_Dungeon.DA_Theme_Dungeon"));
	if (ForestTheme.Succeeded() && GraveyardTheme.Succeeded() && DungeonTheme.Succeeded())
	{
		LevelThemes = { ForestTheme.Object, GraveyardTheme.Object, DungeonTheme.Object };
	}
	LevelColors = {
		FLinearColor(0.26f, 0.48f, 0.18f), // El Bosque: moss green
		FLinearColor(0.42f, 0.30f, 0.58f), // El Cementerio: violet
		FLinearColor(0.62f, 0.44f, 0.22f), // Las Mazmorras: ochre
		FLinearColor(0.18f, 0.40f, 0.62f), // Las Profundidades: deep blue
		FLinearColor(0.66f, 0.14f, 0.10f)  // El Abismo: blood red
	};
	LevelTitles = {
		NSLOCTEXT("Dungeon", "Level1", "El Bosque"),
		NSLOCTEXT("Dungeon", "Level2", "El Cementerio"),
		NSLOCTEXT("Dungeon", "Level3", "Las Mazmorras"),
		NSLOCTEXT("Dungeon", "Level4", "Las Profundidades"),
		NSLOCTEXT("Dungeon", "Level5", "El Abismo")
	};
	BossClasses = {
		AZombieBossButcher::StaticClass(),
		AZombieBossHordeMother::StaticClass(),
		AZombieBossPatientZero::StaticClass(),
		AZombieBossColossus::StaticClass(),
		AZombieBossHiveMind::StaticClass()
	};

	// Enemy types unlock progressively: new threats appear as the player descends.
	auto AddEntry = [this](TSubclassOf<AZombieEscapeEnemyBase> Class, float Weight, int32 MinLevel)
	{
		FEnemySpawnEntry& Entry = EnemyTable.AddDefaulted_GetRef();
		Entry.EnemyClass = Class;
		Entry.Weight = Weight;
		Entry.MinLevel = MinLevel;
	};
	AddEntry(AZombieBasic::StaticClass(), 5.f, 1);
	AddEntry(AZombieRunner::StaticClass(), 2.f, 1);
	AddEntry(AZombieSpitter::StaticClass(), 2.f, 2);
	AddEntry(AZombieExploder::StaticClass(), 1.5f, 2);
	AddEntry(AZombieTank::StaticClass(), 1.f, 3);
}

void ADungeonGenerator::BeginPlay()
{
	Super::BeginPlay();

	int32 CommandLineSeed = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("DungeonSeed="), CommandLineSeed))
	{
		RunSeed = CommandLineSeed;
	}
	else if (bUseFixedSeed)
	{
		RunSeed = FixedSeed;
	}
	else
	{
		RunSeed = FMath::Rand();
	}

	StartLevel(1);
}

int32 ADungeonGenerator::GetLevelSeed(int32 LevelIndex) const
{
	return int32(HashCombine(GetTypeHash(RunSeed), GetTypeHash(LevelIndex)) & 0x7FFFFFFF);
}

FVector ADungeonGenerator::GetCellWorldLocation(const FIntPoint& Cell) const
{
	return GetActorLocation() + FVector(Cell.X * RoomSize, Cell.Y * RoomSize, 0.f);
}

void ADungeonGenerator::RestartWithSeed(int32 NewRunSeed)
{
	RunSeed = NewRunSeed;
	StartLevel(1);
}

void ADungeonGenerator::StartLevel(int32 LevelIndex)
{
	ClearLevel();

	CurrentLevel = FMath::Clamp(LevelIndex, 1, MaxLevels);
	const int32 Seed = GetLevelSeed(CurrentLevel);
	Layout = FDungeonLayoutGenerator::Generate(Seed, GenerationParams);

	bTreasureUnlocked = false;

	// Move the player first: rooms check on BeginPlay whether the player is already inside them.
	MovePlayerToStart();
	SpawnRooms();
	SpawnExitPortal();
	UpdateRoomVisibility();
	UpdateNavigationBounds();

	UE_LOG(LogZombieEscape, Log, TEXT("Dungeon level %d/%d generated: %d rooms, run seed %d, level seed %d."),
		CurrentLevel, MaxLevels, Layout.Rooms.Num(), RunSeed, Seed);

	OnLevelStarted.Broadcast(CurrentLevel, Seed);
}

void ADungeonGenerator::ClearLevel()
{
	if (ExitPortal != nullptr)
	{
		ExitPortal->Destroy();
		ExitPortal = nullptr;
	}

	for (TPair<FIntPoint, TObjectPtr<ADungeonRoom>>& Pair : Rooms)
	{
		if (IsValid(Pair.Value))
		{
			Pair.Value->CleanupSpawnedActors();
			Pair.Value->Destroy();
		}
	}
	Rooms.Reset();

	// Loot, corpses, stray shots and lit dynamite from the previous level.
	UWorld* World = GetWorld();
	for (TActorIterator<APickupBase> It(World); It; ++It)
	{
		It->Destroy();
	}
	for (TActorIterator<AZombieEscapeEnemyBase> It(World); It; ++It)
	{
		It->Destroy();
	}
	for (TActorIterator<AZombieEscapeProjectile> It(World); It; ++It)
	{
		It->Destroy();
	}
	for (TActorIterator<ADynamite> It(World); It; ++It)
	{
		It->Destroy();
	}

	VisitedCells.Reset();
	CurrentCell = FIntPoint::ZeroValue;
	Layout.Reset();
}

void ADungeonGenerator::SpawnRooms()
{
	for (const FDungeonRoomData& RoomData : Layout.Rooms)
	{
		TSubclassOf<ADungeonRoom> RoomClass = DefaultRoomClass;
		if (const TSubclassOf<ADungeonRoom>* Override = RoomClassOverrides.Find(RoomData.Type))
		{
			if (*Override != nullptr)
			{
				RoomClass = *Override;
			}
		}
		if (RoomClass == nullptr)
		{
			RoomClass = ADungeonRoom::StaticClass();
		}

		const FTransform Transform(FRotator::ZeroRotator, GetCellWorldLocation(RoomData.Cell));
		ADungeonRoom* Room = GetWorld()->SpawnActorDeferred<ADungeonRoom>(RoomClass, Transform, this, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Room == nullptr)
		{
			continue;
		}
		URoomThemeData* Theme = LevelThemes.Num() > 0 ? LevelThemes[FMath::Clamp(CurrentLevel - 1, 0, LevelThemes.Num() - 1)].Get() : nullptr;
		FLinearColor LevelColor;
		const bool bHasLevelColor = GetLevelColor(CurrentLevel, LevelColor);
		Room->InitializeRoom(this, RoomData, CurrentLevel, RoomSize, Theme, bHasLevelColor ? &LevelColor : nullptr);
		UGameplayStatics::FinishSpawningActor(Room, Transform);
#if WITH_EDITOR
		Room->SetActorLabel(FString::Printf(TEXT("Room_%s_%d_%d"), *UEnum::GetDisplayValueAsText(RoomData.Type).ToString(),
			RoomData.Cell.X, RoomData.Cell.Y));
		Room->SetFolderPath(TEXT("Dungeon"));
#endif
		Rooms.Add(RoomData.Cell, Room);
	}
}

void ADungeonGenerator::UpdateNavigationBounds()
{
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (NavSys == nullptr || Layout.Rooms.Num() == 0)
	{
		return;
	}

	FBox Bounds(ForceInit);
	for (const FDungeonRoomData& Room : Layout.Rooms)
	{
		const FVector Center = GetCellWorldLocation(Room.Cell);
		Bounds += Center - FVector(RoomSize * 0.5f, RoomSize * 0.5f, 200.f);
		Bounds += Center + FVector(RoomSize * 0.5f, RoomSize * 0.5f, 600.f);
	}
	Bounds = Bounds.ExpandBy(FVector(200.f, 200.f, 0.f));

	// Brushes are static: replace the volume each level instead of moving it.
	if (NavBounds != nullptr)
	{
		NavBounds->Destroy();
		NavBounds = nullptr;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	NavBounds = GetWorld()->SpawnActor<ANavMeshBoundsVolume>(ANavMeshBoundsVolume::StaticClass(),
		FTransform(Bounds.GetCenter()), SpawnParams);
	if (NavBounds == nullptr)
	{
		UE_LOG(LogZombieEscape, Error, TEXT("Could not spawn the dungeon navigation bounds."));
		return;
	}

	// Volumes spawned at runtime have no brush model: give the brush component a box body,
	// which is what UBrushComponent::CalcBounds falls back to outside the editor.
	UBrushComponent* BrushComponent = NavBounds->GetBrushComponent();
	UBodySetup* BodySetup = NewObject<UBodySetup>(BrushComponent);
	FKBoxElem Box(Bounds.GetSize().X, Bounds.GetSize().Y, Bounds.GetSize().Z);
	BodySetup->AggGeom.BoxElems.Add(Box);
	BrushComponent->BrushBodySetup = BodySetup;
	BrushComponent->UpdateBounds();

	NavSys->OnNavigationBoundsUpdated(NavBounds);
}

void ADungeonGenerator::MovePlayerToStart()
{
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Player == nullptr)
	{
		// The pawn may not be spawned yet on the very first frame: try again next tick.
		GetWorldTimerManager().SetTimerForNextTick(this, &ADungeonGenerator::MovePlayerToStart);
		return;
	}

	const FVector StartLocation = GetCellWorldLocation(FIntPoint::ZeroValue) + FVector(0.f, 0.f, 120.f);
	Player->TeleportTo(StartLocation, FRotator::ZeroRotator, false, true);
	if (AController* Controller = Player->GetController())
	{
		Controller->SetControlRotation(FRotator::ZeroRotator);
	}

	VisitedCells.Add(FIntPoint::ZeroValue);
	CurrentCell = FIntPoint::ZeroValue;
	UpdateRoomVisibility();
}

bool ADungeonGenerator::TeleportPlayerToRoom(EDungeonRoomType Type)
{
	const FDungeonRoomData* Room = Layout.FindRoomOfType(Type);
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Room == nullptr || Player == nullptr)
	{
		return false;
	}
	Player->TeleportTo(GetCellWorldLocation(Room->Cell) + FVector(0.f, 0.f, 120.f), Player->GetActorRotation(), false, true);
	return true;
}

void ADungeonGenerator::NotifyPlayerEnteredRoom(ADungeonRoom* Room)
{
	if (Room == nullptr)
	{
		return;
	}
	CurrentCell = Room->GetRoomData().Cell;
	VisitedCells.Add(CurrentCell);
	UpdateRoomVisibility();
}

bool ADungeonGenerator::IsDoorLocked(const FIntPoint& Cell, EDungeonDirection Direction) const
{
	if (!bLockTreasureRooms || bTreasureUnlocked || CurrentLevel < FirstLockedTreasureLevel)
	{
		return false;
	}
	const FDungeonRoomData* Room = Layout.FindRoom(Cell);
	const FDungeonRoomData* Neighbour = Layout.FindRoom(Cell + DungeonDirection::ToOffset(Direction));
	if (Room == nullptr || Neighbour == nullptr || !Room->HasDoor(Direction))
	{
		return false;
	}
	return Room->Type == EDungeonRoomType::Treasure || Neighbour->Type == EDungeonRoomType::Treasure;
}

bool ADungeonGenerator::IsLockedDoorInReach(const AActor* Player) const
{
	if (Player == nullptr)
	{
		return false;
	}
	const FVector RoomCenter = GetCellWorldLocation(CurrentCell);
	for (int32 Dir = 0; Dir < DungeonDirection::Count; ++Dir)
	{
		const EDungeonDirection Direction = EDungeonDirection(Dir);
		if (!IsDoorLocked(CurrentCell, Direction))
		{
			continue;
		}
		const FVector DoorLocation = RoomCenter + DungeonDirection::ToVector(Direction) * (RoomSize * 0.5f);
		if (FVector::DistSquared2D(DoorLocation, Player->GetActorLocation()) <= FMath::Square(LockedDoorReach))
		{
			return true;
		}
	}
	return false;
}

FText ADungeonGenerator::GetLockedDoorPrompt(const AZombieEscapeCharacter* Player) const
{
	if (Player == nullptr || !IsLockedDoorInReach(Player))
	{
		return FText::GetEmpty();
	}
	const ADungeonRoom* Room = Rooms.FindRef(CurrentCell);
	if (Room != nullptr && Room->GetRoomState() == EDungeonRoomState::Fighting)
	{
		return NSLOCTEXT("Dungeon", "LockedDoorEnemies", "Puerta cerrada: elimina a todos los enemigos");
	}
	if (Player->GetKeys() <= 0)
	{
		return NSLOCTEXT("Dungeon", "LockedDoorNoKey", "Puerta cerrada: necesitas una llave");
	}
	return NSLOCTEXT("Dungeon", "LockedDoorOpen", "[E / RB]  Abrir con una llave");
}

bool ADungeonGenerator::TryUnlockDoor(AZombieEscapeCharacter* Player)
{
	if (Player == nullptr || !IsLockedDoorInReach(Player))
	{
		return false;
	}
	const ADungeonRoom* CurrentRoom = Rooms.FindRef(CurrentCell);
	if ((CurrentRoom != nullptr && CurrentRoom->GetRoomState() == EDungeonRoomState::Fighting) || !Player->UseKey())
	{
		return false;
	}

	bTreasureUnlocked = true;
	for (const TPair<FIntPoint, TObjectPtr<ADungeonRoom>>& Pair : Rooms)
	{
		if (Pair.Value != nullptr)
		{
			Pair.Value->RefreshDoors();
		}
	}
	UE_LOG(LogZombieEscape, Log, TEXT("Treasure room of level %d unlocked with a key."), CurrentLevel);
	return true;
}

void ADungeonGenerator::UpdateRoomVisibility()
{
	for (const TPair<FIntPoint, TObjectPtr<ADungeonRoom>>& Pair : Rooms)
	{
		if (Pair.Value != nullptr)
		{
			Pair.Value->SetActorHiddenInGame(bShowOnlyCurrentRoom && Pair.Key != CurrentCell);
		}
	}

	// Actors that are not part of a room: shown only while they stand inside the current one.
	const FVector RoomCenter = GetCellWorldLocation(CurrentCell);
	const float HalfSize = RoomSize * 0.5f;
	auto UpdateActor = [&](AActor* Actor)
	{
		const FVector Offset = Actor->GetActorLocation() - RoomCenter;
		const bool bInside = FMath::Abs(Offset.X) <= HalfSize && FMath::Abs(Offset.Y) <= HalfSize;
		Actor->SetActorHiddenInGame(bShowOnlyCurrentRoom && !bInside);
	};
	UWorld* World = GetWorld();
	for (TActorIterator<APickupBase> It(World); It; ++It)
	{
		UpdateActor(*It);
	}
	for (TActorIterator<AZombieEscapeEnemyBase> It(World); It; ++It)
	{
		UpdateActor(*It);
	}
	for (TActorIterator<AZombieEscapeProjectile> It(World); It; ++It)
	{
		UpdateActor(*It);
	}
	if (ExitPortal != nullptr)
	{
		UpdateActor(ExitPortal);
	}

	UpdateOutsideBlur();
}

void ADungeonGenerator::UpdateOutsideBlur()
{
	const AZombieEscapeCharacter* Player = Cast<AZombieEscapeCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	UCameraComponent* Camera = Player ? Player->GetTopDownCameraComponent() : nullptr;
	if (Camera == nullptr)
	{
		return;
	}
	if (OutsideBlurInstance == nullptr)
	{
		UMaterialInterface* Material = OutsideBlurMaterial.LoadSynchronous();
		if (Material == nullptr)
		{
			return;
		}
		OutsideBlurInstance = UMaterialInstanceDynamic::Create(Material, this);
	}
	OutsideBlurInstance->SetScalarParameterValue(TEXT("Stencil"), float(OutsideStencilValue));
	OutsideBlurInstance->SetScalarParameterValue(TEXT("Radius"), OutsideBlurRadius);
	OutsideBlurInstance->SetVectorParameterValue(TEXT("Tint"), OutsideTint);
	OutsideBlurInstance->SetScalarParameterValue(TEXT("TintAmount"), OutsideTintAmount);

	const URoomThemeData* Theme = LevelThemes.Num() > 0 ? LevelThemes[FMath::Clamp(CurrentLevel - 1, 0, LevelThemes.Num() - 1)].Get() : nullptr;
	const float Weight = (Theme != nullptr && Theme->bNaturalBoundary) ? 1.f : 0.f;
	TArray<FWeightedBlendable>& Blendables = Camera->PostProcessSettings.WeightedBlendables.Array;
	FWeightedBlendable* Entry = Blendables.FindByPredicate([this](const FWeightedBlendable& Blendable)
	{
		return Blendable.Object == OutsideBlurInstance;
	});
	if (Entry == nullptr)
	{
		Entry = &Blendables.Add_GetRef(FWeightedBlendable(Weight, OutsideBlurInstance));
	}
	Entry->Weight = Weight;
}

bool ADungeonGenerator::IsRoomDiscovered(const FIntPoint& Cell) const
{
	if (VisitedCells.Contains(Cell))
	{
		return true;
	}
	const FDungeonRoomData* Room = Layout.FindRoom(Cell);
	if (Room == nullptr || Room->Type == EDungeonRoomType::Secret)
	{
		return false;
	}
	for (int32 Dir = 0; Dir < DungeonDirection::Count; ++Dir)
	{
		const EDungeonDirection Direction = EDungeonDirection(Dir);
		if (Room->HasDoor(Direction) && VisitedCells.Contains(Cell + DungeonDirection::ToOffset(Direction)))
		{
			return true;
		}
	}
	return false;
}

void ADungeonGenerator::GetEnemiesForRoom(const FDungeonRoomData& Room, TArray<FEnemySpawnRequest>& OutRequests) const
{
	OutRequests.Reset();

	// Per-room stream: the same seed always produces the same enemies in the same room.
	FRandomStream Stream(HashCombine(GetTypeHash(GetLevelSeed(CurrentLevel)), GetTypeHash(Room.Cell)));
	const float HealthMultiplier = GetHealthMultiplier();
	const float DamageMultiplier = GetDamageMultiplier();

	if (Room.Type == EDungeonRoomType::Boss)
	{
		if (BossClasses.Num() > 0)
		{
			FEnemySpawnRequest& Boss = OutRequests.AddDefaulted_GetRef();
			Boss.EnemyClass = BossClasses[FMath::Clamp(CurrentLevel - 1, 0, BossClasses.Num() - 1)];
			// Bosses are tuned per level already; only the general curve applies.
			Boss.HealthMultiplier = BossHealthMultiplier;
			Boss.DamageMultiplier = 1.f;
			Boss.Scale = BossScale;
		}
		return;
	}

	TArray<const FEnemySpawnEntry*> Available;
	float TotalWeight = 0.f;
	for (const FEnemySpawnEntry& Entry : EnemyTable)
	{
		if (Entry.EnemyClass != nullptr && Entry.Weight > 0.f && Entry.MinLevel <= CurrentLevel)
		{
			Available.Add(&Entry);
			TotalWeight += Entry.Weight;
		}
	}
	if (Available.Num() == 0)
	{
		return;
	}

	const int32 Count = FMath::Clamp(
		BaseEnemiesPerRoom + FMath::FloorToInt(EnemiesPerLevel * (CurrentLevel - 1)) + Room.Distance / DistancePerExtraEnemy
			+ Stream.RandRange(-1, 1),
		1, MaxEnemiesPerRoom);

	for (int32 Index = 0; Index < Count; ++Index)
	{
		float Roll = Stream.FRandRange(0.f, TotalWeight);
		const FEnemySpawnEntry* Picked = Available.Last();
		for (const FEnemySpawnEntry* Entry : Available)
		{
			Roll -= Entry->Weight;
			if (Roll <= 0.f)
			{
				Picked = Entry;
				break;
			}
		}

		FEnemySpawnRequest& Request = OutRequests.AddDefaulted_GetRef();
		Request.EnemyClass = Picked->EnemyClass;
		Request.HealthMultiplier = HealthMultiplier;
		Request.DamageMultiplier = DamageMultiplier;
	}
}

void ADungeonGenerator::SpawnExitPortal()
{
	const FDungeonRoomData* BossRoom = Layout.FindRoomOfType(EDungeonRoomType::Boss);
	if (BossRoom == nullptr || ExitPortalClass == nullptr || ExitPortal != nullptr)
	{
		return;
	}
	// Shut trapdoor in the centre of the boss room from the start; it opens when the boss dies.
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Location = GetCellWorldLocation(BossRoom->Cell) + FVector(0.f, 0.f, 50.f);
	ExitPortal = GetWorld()->SpawnActor<ALevelExitPortal>(ExitPortalClass, Location, FRotator::ZeroRotator, SpawnParams);
	if (ExitPortal != nullptr)
	{
		ExitPortal->SetGenerator(this);
	}
}

void ADungeonGenerator::NotifyBossRoomCleared(ADungeonRoom* Room)
{
	if (Room == nullptr)
	{
		return;
	}
	SpawnExitPortal();
	if (ExitPortal == nullptr || ExitPortal->IsOpen())
	{
		return;
	}
	ExitPortal->Open();

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Location = ExitPortal->GetActorLocation();
	if (BossRewardClass != nullptr)
	{
		GetWorld()->SpawnActor<APickupBase>(BossRewardClass, Location + BossRewardOffset, FRotator::ZeroRotator, SpawnParams);
	}
	UE_LOG(LogZombieEscape, Log, TEXT("Boss of level %d defeated: exit open."), CurrentLevel);
}

void ADungeonGenerator::AdvanceToNextLevel()
{
	if (bAdvancePending)
	{
		return;
	}
	bAdvancePending = true;
	// Never tear the level down from inside an overlap callback.
	GetWorldTimerManager().SetTimerForNextTick(this, &ADungeonGenerator::FinishAdvance);
}

void ADungeonGenerator::FinishAdvance()
{
	UGameFeedback::PlaySound2D(this, EFeedbackSound::LevelComplete);

	if (CurrentLevel >= MaxLevels)
	{
		bAdvancePending = false;
		if (AZombieEscapeGameMode* GameMode = GetWorld()->GetAuthGameMode<AZombieEscapeGameMode>())
		{
			GameMode->OnRunWon();
		}
		return;
	}

	// Fade to black, swap the level behind it, show its title and fade back in. bAdvancePending stays set
	// (and the player has no control) until the fade-in starts.
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	AZombieEscapeHUD* HUD = PC != nullptr ? Cast<AZombieEscapeHUD>(PC->GetHUD()) : nullptr;
	if (HUD == nullptr)
	{
		bAdvancePending = false;
		StartLevel(CurrentLevel + 1);
		return;
	}

	if (APawn* Pawn = PC->GetPawn())
	{
		Pawn->DisableInput(PC);
	}
	const int32 NextLevel = CurrentLevel + 1;
	HUD->PlayLevelTransition(FText::Format(NSLOCTEXT("Dungeon", "LevelHeader", "Nivel {0}"), FText::AsNumber(NextLevel)),
		GetLevelTitle(NextLevel), TransitionFadeOutTime, TransitionTitleTime, TransitionFadeInTime);
	GetWorldTimerManager().SetTimer(TransitionTimer, this, &ADungeonGenerator::OnTransitionBlack, FMath::Max(TransitionFadeOutTime, 0.01f));
}

void ADungeonGenerator::OnTransitionBlack()
{
	StartLevel(CurrentLevel + 1);
	GetWorldTimerManager().SetTimer(TransitionTimer, this, &ADungeonGenerator::OnTransitionFadingIn, FMath::Max(TransitionTitleTime, 0.01f));
}

void ADungeonGenerator::OnTransitionFadingIn()
{
	bAdvancePending = false;
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (APawn* Pawn = PC->GetPawn())
		{
			Pawn->EnableInput(PC);
		}
	}
}

FText ADungeonGenerator::GetLevelTitle(int32 LevelIndex) const
{
	return LevelTitles.IsValidIndex(LevelIndex - 1) ? LevelTitles[LevelIndex - 1] : FText::GetEmpty();
}
