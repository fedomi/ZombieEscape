// Copyright Epic Games, Inc. All Rights Reserved.

#include "Enemies/ZombieEscapeEnemyBase.h"

#include "AIController.h"
#include "Animation/AnimInstance.h"
#include "BrainComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/CombatLibrary.h"
#include "Core/HealthComponent.h"
#include "Enemies/ZombieAIController.h"
#include "Enemies/ZombieAnimInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Core/GameFeedback.h"
#include "Core/ZombieEscapeGameMode.h"
#include "Items/Pickups.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Player/PlayerStatsComponent.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AZombieEscapeEnemyBase::AZombieEscapeEnemyBase()
{
	PrimaryActorTick.bCanEverTick = false;

	GetCapsuleComponent()->InitCapsuleSize(34.f, 88.f);
	bUseControllerRotationYaw = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.f, 640.f, 0.f);
	Movement->bConstrainToPlane = true;
	Movement->bSnapToPlaneAtStart = true;
	// Crowd-ish separation without a crowd manager: avoid piling onto the same spot.
	Movement->bUseRVOAvoidance = true;
	Movement->AvoidanceConsiderationRadius = 200.f;

	// Synty zombie rigged to the UE4 mannequin skeleton, animated by the pack's locomotion AnimBP
	// (idle/walk/run blended by speed). Subclasses swap the mesh per zombie type.
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> ZombieMesh(TEXT("/Game/PolygonCityZombies/Meshes/Characters_UE4Mannequin/SK_Zombie_BusinessShirt_Male_01.SK_Zombie_BusinessShirt_Male_01"));
	if (ZombieMesh.Succeeded())
	{
		GetMesh()->SetSkeletalMesh(ZombieMesh.Object);
	}
	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -88.f)); // Mesh origin is at the feet.
	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f)); // Mesh faces +Y, actor faces +X.

	// Native animation (locomotion of the pack's ThirdPerson_AnimBP plus reach and attack swing).
	GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	GetMesh()->SetAnimInstanceClass(UZombieAnimInstance::StaticClass());

	HealthComponent = CreateDefaultSubobject<UHealthComponent>(TEXT("HealthComponent"));

	AIControllerClass = AZombieAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	FLootEntry Coins;
	Coins.PickupClass = ACoinPickup::StaticClass();
	Coins.Chance = 0.5f;
	Coins.MinCount = 1;
	Coins.MaxCount = 2;
	LootTable.Add(Coins);

	FLootEntry Ammo;
	Ammo.PickupClass = AAmmoPickup::StaticClass();
	Ammo.Chance = 0.2f;
	LootTable.Add(Ammo);

	FLootEntry Health;
	Health.PickupClass = AHealthPickup::StaticClass();
	Health.Chance = 0.05f;
	LootTable.Add(Health);

	FLootEntry Weapon;
	Weapon.PickupClass = AWeaponPickup::StaticClass();
	Weapon.Chance = 0.03f;
	LootTable.Add(Weapon);

	// Keys open treasure rooms: about one or two per level with ~30 enemies.
	FLootEntry Key;
	Key.PickupClass = AKeyPickup::StaticClass();
	Key.Chance = 0.05f;
	LootTable.Add(Key);

	// Dynamite for the player's Q: about one or two per level, like the keys.
	FLootEntry Dynamite;
	Dynamite.PickupClass = ADynamitePickup::StaticClass();
	Dynamite.Chance = 0.05f;
	LootTable.Add(Dynamite);
}

void AZombieEscapeEnemyBase::SetZombieMesh(USkeletalMesh* NewMesh)
{
	if (NewMesh != nullptr)
	{
		GetMesh()->SetSkeletalMesh(NewMesh);
	}
}

void AZombieEscapeEnemyBase::BeginPlay()
{
	Super::BeginPlay();

	GetCharacterMovement()->MaxWalkSpeed = MovementSpeed;
	HealthComponent->SetMaxHealth(MaxHealth * PendingHealthMultiplier, true);
	HealthComponent->OnDeath.AddDynamic(this, &AZombieEscapeEnemyBase::HandleDeath);
	HealthComponent->OnHealthChanged.AddDynamic(this, &AZombieEscapeEnemyBase::HandleHealthChanged);
	ActiveFromTime = GetWorld()->GetTimeSeconds() + SpawnDelay;
}

void AZombieEscapeEnemyBase::ApplyDifficulty(float HealthMultiplier, float InDamageMultiplier)
{
	DamageMultiplier = FMath::Max(0.f, InDamageMultiplier);
	PendingHealthMultiplier = FMath::Max(0.01f, HealthMultiplier);
	if (HasActorBegunPlay())
	{
		HealthComponent->SetMaxHealth(MaxHealth * PendingHealthMultiplier, true);
	}
}

bool AZombieEscapeEnemyBase::IsDead() const
{
	return HealthComponent->IsDead();
}

bool AZombieEscapeEnemyBase::IsActive() const
{
	return !IsDead() && GetWorld() != nullptr && GetWorld()->GetTimeSeconds() >= ActiveFromTime;
}

bool AZombieEscapeEnemyBase::CanAttack() const
{
	return IsActive() && !IsBusy() && !bAttacking && GetWorld()->GetTimeSeconds() >= NextAttackTime;
}

void AZombieEscapeEnemyBase::HandleHealthChanged(UHealthComponent* ChangedComponent, float CurrentHealth, float InMaxHealth, float Delta)
{
	if (Delta < 0.f && CurrentHealth > 0.f)
	{
		UGameFeedback::PlaySound(this, EFeedbackSound::Hit, GetActorLocation(), 0.7f);
		FlashHit();
	}
}

void AZombieEscapeEnemyBase::FlashHit()
{
	const UGameFeedbackData* Feedback = UGameFeedback::GetData(this);
	if (Feedback == nullptr || Feedback->HitFlashMaterial == nullptr)
	{
		return;
	}
	GetMesh()->SetOverlayMaterial(Feedback->HitFlashMaterial);
	GetWorldTimerManager().SetTimer(HitFlashTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		GetMesh()->SetOverlayMaterial(nullptr);
	}), 0.08f, false);
}

float AZombieEscapeEnemyBase::GetDistanceTo2D(const AActor* Target) const
{
	if (Target == nullptr)
	{
		return TNumericLimits<float>::Max();
	}
	float TargetRadius = 0.f;
	float TargetHalfHeight = 0.f;
	Target->GetSimpleCollisionCylinder(TargetRadius, TargetHalfHeight);
	const float Distance = FVector::Dist2D(GetActorLocation(), Target->GetActorLocation());
	return Distance - TargetRadius - GetCapsuleComponent()->GetScaledCapsuleRadius();
}

bool AZombieEscapeEnemyBase::IsInAttackRange(const AActor* Target) const
{
	return GetDistanceTo2D(Target) <= AttackRange;
}

bool AZombieEscapeEnemyBase::IsTooClose(const AActor* Target) const
{
	return PreferredMinDistance > 0.f && GetDistanceTo2D(Target) < PreferredMinDistance;
}

void AZombieEscapeEnemyBase::StartAttack(AActor* Target)
{
	if (Target == nullptr || !CanAttack())
	{
		return;
	}

	bAttacking = true;
	AttackStartTime = GetWorld()->GetTimeSeconds();
	const FVector ToTarget = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	if (!ToTarget.IsNearlyZero())
	{
		SetActorRotation(ToTarget.Rotation());
	}

	if (AttackWindup <= 0.f)
	{
		FinishAttack(Target);
		return;
	}
	GetWorldTimerManager().SetTimer(AttackTimer,
		FTimerDelegate::CreateUObject(this, &AZombieEscapeEnemyBase::FinishAttack, TWeakObjectPtr<AActor>(Target)),
		AttackWindup, false);
}

float AZombieEscapeEnemyBase::GetTimeSinceAttackStart() const
{
	return AttackStartTime < 0.0 ? -1.f : float(GetWorld()->GetTimeSeconds() - AttackStartTime);
}

void AZombieEscapeEnemyBase::FinishAttack(TWeakObjectPtr<AActor> Target)
{
	if (!IsDead() && Target.IsValid())
	{
		ExecuteAttack(Target.Get());
	}
	bAttacking = false;
	NextAttackTime = GetWorld()->GetTimeSeconds() + AttackCooldown;
}

void AZombieEscapeEnemyBase::ExecuteAttack(AActor* Target)
{
	// A little leniency so a hit that was clearly telegraphed doesn't whiff by a few centimetres.
	if (GetDistanceTo2D(Target) <= AttackRange * 1.3f + 10.f)
	{
		const FVector Direction = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		UCombatLibrary::ApplyHit(Target, AttackDamage * DamageMultiplier, {}, Direction, this, GetController());
	}
}

void AZombieEscapeEnemyBase::HandleDeath(UHealthComponent* DeadComponent, AActor* Killer)
{
	GetWorldTimerManager().ClearTimer(AttackTimer);
	bAttacking = false;

	if (AAIController* AIController = Cast<AAIController>(GetController()))
	{
		AIController->StopMovement();
		if (AIController->GetBrainComponent())
		{
			AIController->GetBrainComponent()->StopLogic(TEXT("Dead"));
		}
	}

	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Provisional death feedback: ragdoll when the mesh has a physics asset.
	if (GetMesh()->GetPhysicsAsset() != nullptr)
	{
		GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
		GetMesh()->SetSimulatePhysics(true);
	}

	GetWorldTimerManager().ClearTimer(HitFlashTimer);
	GetMesh()->SetOverlayMaterial(nullptr);
	UGameFeedback::PlaySound(this, EFeedbackSound::EnemyDeath, GetActorLocation());
	UGameFeedback::SpawnEffect(this, EFeedbackEffect::Death, GetActorLocation());

	if (AZombieEscapeGameMode* GameMode = GetWorld()->GetAuthGameMode<AZombieEscapeGameMode>())
	{
		GameMode->NotifyEnemyKilled(this, Killer);
	}

	DropLoot();
	OnEnemyDied.Broadcast(this, Killer);
	SetLifeSpan(CorpseLifeSpan);
}

void AZombieEscapeEnemyBase::DropLoot()
{
	const FVector FeetLocation = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// Passive items can raise every drop chance.
	float Luck = 1.f;
	if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		if (const UPlayerStatsComponent* Stats = Player->FindComponentByClass<UPlayerStatsComponent>())
		{
			Luck = Stats->GetStat(EPlayerStat::LootLuck);
		}
	}

	for (const FLootEntry& Entry : LootTable)
	{
		if (Entry.PickupClass == nullptr || FMath::FRand() > Entry.Chance * Luck)
		{
			continue;
		}
		const int32 Count = FMath::RandRange(Entry.MinCount, FMath::Max(Entry.MinCount, Entry.MaxCount));
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FVector2D Scatter = FMath::RandPointInCircle(60.f);
			const FVector Location = FeetLocation + FVector(Scatter.X, Scatter.Y, 50.f);
			GetWorld()->SpawnActor<APickupBase>(Entry.PickupClass, Location, FRotator::ZeroRotator, SpawnParams);
		}
	}
}
