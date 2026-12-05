// Copyright Epic Games, Inc. All Rights Reserved.

#include "Levels/DungeonRoom.h"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "Components/StaticMeshComponent.h"
#include "Core/CombatLibrary.h"
#include "Core/HealthComponent.h"
#include "Enemies/ZombieEscapeEnemyBase.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Core/GameFeedback.h"
#include "Items/PassiveItemData.h"
#include "Items/Pickups.h"
#include "Core/ZombieEscapeGameMode.h"
#include "Kismet/GameplayStatics.h"
#include "Levels/DungeonGenerator.h"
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

	Doors.SetNum(DungeonDirection::Count);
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

void ADungeonRoom::InitializeRoom(ADungeonGenerator* InGenerator, const FDungeonRoomData& InData, int32 InLevelIndex, float InRoomSize)
{
	Generator = InGenerator;
	RoomData = InData;
	LevelIndex = InLevelIndex;
	RoomSize = InRoomSize;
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
	UStaticMeshComponent* Floor = AddBox(TEXT("Floor"), FVector(0.f, 0.f, -10.f), FVector(RoomSize, RoomSize, 20.f),
		GetRoomTypeColor(RoomData.Type));
	if (FloorMaterial != nullptr)
	{
		Floor->SetMaterial(0, FloorMaterial);
	}

	const float SegmentLength = (RoomSize - DoorWidth) * 0.5f;
	const float WallZ = WallHeight * 0.5f;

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
		AddBox(*FString::Printf(TEXT("Wall_%d_A"), DirIndex), WallCenter + Tangent * SegmentOffset, SizeFor(SegmentLength), WallColor);
		AddBox(*FString::Printf(TEXT("Wall_%d_B"), DirIndex), WallCenter - Tangent * SegmentOffset, SizeFor(SegmentLength), WallColor);

		const FName GapName = *FString::Printf(TEXT("Gap_%d"), DirIndex);
		if (!RoomData.HasDoor(Direction))
		{
			// No neighbour: seal the gap.
			AddBox(GapName, WallCenter, SizeFor(DoorWidth), WallColor);
			continue;
		}

		const ADungeonGenerator* Gen = Generator.Get();
		const FDungeonRoomData* Neighbour = Gen ? Gen->GetLayout().FindRoom(RoomData.Cell + DungeonDirection::ToOffset(Direction)) : nullptr;
		const bool bSecretPassage = RoomData.Type == EDungeonRoomType::Secret
			|| (Neighbour != nullptr && Neighbour->Type == EDungeonRoomType::Secret);
		if (bSecretPassage)
		{
			// Fake wall: looks like the rest (slightly lighter, the only hint) but can be walked through.
			AddBox(GapName, WallCenter, SizeFor(DoorWidth), WallColor * 1.35f, false, false);
			continue;
		}

		// Real door: hidden while open, shown and blocking while the room is being fought.
		UStaticMeshComponent* Door = AddBox(GapName, WallCenter, SizeFor(DoorWidth) * FVector(1.f, 1.f, 0.9f), DoorColor);
		Doors[DirIndex] = Door;
	}

	InteriorTrigger->SetBoxExtent(FVector(Half - TriggerInset, Half - TriggerInset, 150.f));
	InteriorTrigger->SetRelativeLocation(FVector(0.f, 0.f, 150.f));

	SetDoorsClosed(false);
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

void ADungeonRoom::SetDoorsClosed(bool bClosed)
{
	for (UStaticMeshComponent* Door : Doors)
	{
		if (Door != nullptr)
		{
			Door->SetVisibility(bClosed);
			Door->SetCollisionEnabled(bClosed ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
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
