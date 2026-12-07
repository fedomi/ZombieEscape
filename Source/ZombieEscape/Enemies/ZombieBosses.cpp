// Copyright Epic Games, Inc. All Rights Reserved.

#include "Enemies/ZombieBosses.h"

#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/CombatLibrary.h"
#include "Core/GameFeedback.h"
#include "Core/HealthComponent.h"
#include "Core/ZombieEscapeGameMode.h"
#include "Enemies/ZombieAIController.h"
#include "Enemies/ZombieTypes.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Items/Pickups.h"
#include "Kismet/GameplayStatics.h"
#include "Player/CameraFeedbackComponent.h"
#include "Player/ZombieEscapeCharacter.h"
#include "UObject/ConstructorHelpers.h"
#include "Weapons/ZombieEscapeProjectile.h"
#include "ZombieEscape.h"

#define ZOMBIE_MESH(Name) TEXT("/Game/PolygonCityZombies/Meshes/Characters_UE4Mannequin/" Name "." Name)

namespace
{
	void ShakePlayerCamera(const UObject* WorldContext, const FVector& Origin, float Trauma, float Radius)
	{
		const AZombieEscapeCharacter* Player = Cast<AZombieEscapeCharacter>(UGameplayStatics::GetPlayerPawn(WorldContext, 0));
		if (Player != nullptr && Player->GetCameraFeedback() != nullptr)
		{
			const float Distance = FVector::Dist2D(Player->GetActorLocation(), Origin);
			const float Falloff = FMath::Clamp(1.f - Distance / Radius, 0.f, 1.f);
			if (Falloff > 0.f)
			{
				Player->GetCameraFeedback()->AddTrauma(Trauma * Falloff);
			}
		}
	}
}

// ---------------------------------------------------------------------------
// Boss base
// ---------------------------------------------------------------------------

AZombieBoss::AZombieBoss()
{
	PrimaryActorTick.bCanEverTick = true;

	SpawnDelay = 1.2f;
	DetectionRadius = 5000.f; // Bosses always know where the player is.
	KnockbackResistance = 0.9f;
	CorpseLifeSpan = 6.f;

	SummonClasses = { AZombieBasic::StaticClass(), AZombieRunner::StaticClass() };

	FStatusEffectSpec Poison;
	Poison.EffectClass = UPoisonStatusEffect::StaticClass();
	Poison.Duration = 2.5f;
	Poison.Magnitude = 4.f;
	PoisonEffects.Add(Poison);

	// Bosses always pay out coins and a heal. Their passive item is left by the dungeon generator in front of the
	// exit portal (ADungeonGenerator::BossRewardClass), not where they die.
	LootTable.Reset();
	FLootEntry Coins;
	Coins.PickupClass = ACoinPickup::StaticClass();
	Coins.Chance = 1.f;
	Coins.MinCount = 6;
	Coins.MaxCount = 10;
	LootTable.Add(Coins);
	FLootEntry Health;
	Health.PickupClass = AHealthPickup::StaticClass();
	Health.Chance = 1.f;
	LootTable.Add(Health);
}

void AZombieBoss::BeginPlay()
{
	Super::BeginPlay();

	DefaultWalkSpeed = GetCharacterMovement()->MaxWalkSpeed;
	MeshBaseRotation = GetMesh()->GetRelativeRotation();
	const double Now = GetWorld()->GetTimeSeconds();
	AbilityReadyTime.Init(Now + SpawnDelay + 1.5, Abilities.Num());
	NextAbilityAllowed = Now + SpawnDelay + 1.5;

	if (AZombieEscapeGameMode* GameMode = GetWorld()->GetAuthGameMode<AZombieEscapeGameMode>())
	{
		GameMode->SetActiveBoss(this);
	}
	UGameFeedback::PlaySound2D(this, EFeedbackSound::BossRoar);
	UE_LOG(LogZombieEscape, Log, TEXT("Boss: %s"), *BossName.ToString());
}

float AZombieBoss::GetHealthFraction() const
{
	return HealthComponent->GetHealthPercent();
}

bool AZombieBoss::IsArmorExposed() const
{
	return GetWorld() != nullptr && GetWorld()->GetTimeSeconds() < ArmorExposedUntil;
}

AActor* AZombieBoss::GetTarget() const
{
	if (const AZombieAIController* AIController = Cast<AZombieAIController>(GetController()))
	{
		if (AActor* Target = AIController->GetTargetActor())
		{
			return Target;
		}
	}
	const AZombieEscapeCharacter* Player = Cast<AZombieEscapeCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	return (Player != nullptr && !Player->IsDead()) ? const_cast<AZombieEscapeCharacter*>(Player) : nullptr;
}

float AZombieBoss::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (bHasArmor)
	{
		if (IsArmorExposed())
		{
			DamageAmount *= WeakPointDamageMultiplier;
		}
		else if (DamageCauser != nullptr)
		{
			const FVector ToSource = (DamageCauser->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
			const float Facing = FVector::DotProduct(GetActorForwardVector(), ToSource);
			if (Facing > 0.2f)
			{
				DamageAmount *= FrontDamageMultiplier;
			}
			else if (Facing < -0.4f)
			{
				DamageAmount *= WeakPointDamageMultiplier;
			}
		}
	}
	return Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
}

void AZombieBoss::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (IsDead() || !IsActive())
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	switch (State)
	{
	case EBossState::Idle:
		if (Now >= NextAbilityCheck)
		{
			NextAbilityCheck = Now + AbilityCheckInterval;
			TryStartAbility();
		}
		break;

	case EBossState::Telegraph:
		if (AActor* Target = GetTarget())
		{
			const FVector ToTarget = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
			if (!ToTarget.IsNearlyZero() && CurrentAbility != INDEX_NONE && Abilities[CurrentAbility].Ability != EBossAbility::GroundSlam)
			{
				SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), ToTarget.Rotation(), DeltaSeconds, 360.f));
			}
		}
		if (Now >= StateEndTime)
		{
			StartActing();
		}
		break;

	case EBossState::Acting:
		TickActing(DeltaSeconds);
		break;

	case EBossState::Recovering:
		if (Now >= StateEndTime)
		{
			bWallStun = false;
			EnterState(EBossState::Idle, 0.f);
		}
		break;
	}

	UpdateStunSway();
}

void AZombieBoss::UpdateStunSway()
{
	if (!bWallStun || State != EBossState::Recovering)
	{
		if (!GetMesh()->GetRelativeRotation().Equals(MeshBaseRotation))
		{
			GetMesh()->SetRelativeRotation(MeshBaseRotation);
		}
		return;
	}

	// Dazed after the crash: the body rocks from side to side around the feet, fading in and out of the stun.
	const double Now = GetWorld()->GetTimeSeconds();
	const float Elapsed = float(Now - WallStunStartTime);
	const float Remaining = float(StateEndTime - Now);
	const float Blend = StunSwayBlendTime > 0.f
		? FMath::Clamp(FMath::Min(Elapsed, Remaining) / StunSwayBlendTime, 0.f, 1.f)
		: 1.f;
	const float Phase = Elapsed * StunSwayFrequency * UE_TWO_PI;
	// The mesh is turned -90 yaw inside the capsule, so its pitch tilts sideways and its roll back and forth.
	const FRotator Sway(StunSwayAngle.X * FMath::Sin(Phase) * Blend, 0.f, StunSwayAngle.Y * FMath::Sin(Phase * 2.f) * Blend);
	GetMesh()->SetRelativeRotation(MeshBaseRotation + Sway);
}

void AZombieBoss::TryStartAbility()
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < NextAbilityAllowed || GetTarget() == nullptr || IsAttacking())
	{
		return;
	}

	const float Health = GetHealthFraction();
	TArray<int32, TInlineAllocator<8>> Ready;
	for (int32 Index = 0; Index < Abilities.Num(); ++Index)
	{
		const FBossAbilityEntry& Entry = Abilities[Index];
		if (Health >= Entry.MinHealthFraction && Health <= Entry.MaxHealthFraction && Now >= AbilityReadyTime[Index])
		{
			if (Entry.Ability == EBossAbility::Summon && Minions.Num() >= MaxMinions)
			{
				continue;
			}
			Ready.Add(Index);
		}
	}
	if (Ready.Num() > 0)
	{
		BeginAbility(Ready[FMath::RandRange(0, Ready.Num() - 1)]);
	}
}

void AZombieBoss::BeginAbility(int32 EntryIndex)
{
	CurrentAbility = EntryIndex;
	if (AAIController* AIController = Cast<AAIController>(GetController()))
	{
		AIController->StopMovement();
	}

	// Telegraph: glow (hit flash material) + roar, the player's cue to move.
	if (const UGameFeedbackData* Feedback = UGameFeedback::GetData(this))
	{
		GetMesh()->SetOverlayMaterial(Feedback->HitFlashMaterial);
	}
	UGameFeedback::PlaySound(this, EFeedbackSound::BossRoar, GetActorLocation(), 0.6f);

	const EBossAbility Ability = Abilities[EntryIndex].Ability;
	UE_LOG(LogZombieEscape, Log, TEXT("%s: %s"), *BossName.ToString(), *UEnum::GetValueAsString(Ability));
	const float Windup = (Ability == EBossAbility::PoisonVolley) ? TelegraphTime * 0.6f : TelegraphTime;
	EnterState(EBossState::Telegraph, Windup);
}

void AZombieBoss::EnterState(EBossState NewState, float Duration)
{
	State = NewState;
	StateEndTime = GetWorld()->GetTimeSeconds() + Duration;
}

void AZombieBoss::StartActing()
{
	GetMesh()->SetOverlayMaterial(nullptr);
	ActingStartTime = GetWorld()->GetTimeSeconds();
	EnterState(EBossState::Acting, 0.f);

	switch (Abilities[CurrentAbility].Ability)
	{
	case EBossAbility::Charge:
	{
		const AActor* Target = GetTarget();
		ChargeDirection = Target ? (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() : GetActorForwardVector();
		bChargeHit = false;
		GetCharacterMovement()->MaxWalkSpeed = ChargeSpeed;
		GetCharacterMovement()->MaxAcceleration = 8000.f;
		break;
	}
	case EBossAbility::Summon:
		DoSummon();
		FinishAbility(0.6f);
		break;
	case EBossAbility::PoisonPuddles:
		DoPoisonPuddles();
		FinishAbility(0.5f);
		break;
	case EBossAbility::PoisonVolley:
		DoPoisonVolley();
		FinishAbility(0.4f);
		break;
	case EBossAbility::GroundSlam:
		DoGroundSlam();
		FinishAbility(0.8f);
		break;
	}
}

void AZombieBoss::TickActing(float DeltaSeconds)
{
	if (CurrentAbility == INDEX_NONE || Abilities[CurrentAbility].Ability != EBossAbility::Charge)
	{
		return;
	}

	const double Elapsed = GetWorld()->GetTimeSeconds() - ActingStartTime;
	AddMovementInput(ChargeDirection, 1.f, true);
	SetActorRotation(ChargeDirection.Rotation());

	// Hit the player once.
	if (AActor* Target = GetTarget(); Target != nullptr && !bChargeHit && GetDistanceTo2D(Target) <= 40.f)
	{
		bChargeHit = true;
		FStatusEffectSpec Knockback;
		Knockback.EffectClass = UKnockbackStatusEffect::StaticClass();
		Knockback.Magnitude = ChargeKnockback;
		UCombatLibrary::ApplyHit(Target, ChargeDamage * DamageMultiplier, { Knockback }, ChargeDirection, this, GetController());
		ShakePlayerCamera(this, GetActorLocation(), 0.6f, 1500.f);
		FinishAbility(0.7f);
		return;
	}

	// Crashed into a wall: stunned and vulnerable.
	const float Speed = GetVelocity().Size2D();
	if (Elapsed > 0.2 && Speed < ChargeSpeed * 0.25f)
	{
		bWallStun = true;
		WallStunStartTime = GetWorld()->GetTimeSeconds();
		UGameFeedback::PlaySound(this, EFeedbackSound::Explosion, GetActorLocation(), 0.6f);
		ShakePlayerCamera(this, GetActorLocation(), 0.5f, 2000.f);
		FinishAbility(WallStunTime);
		return;
	}

	if (Elapsed >= ChargeMaxDuration)
	{
		FinishAbility(0.5f);
	}
}

void AZombieBoss::FinishAbility(float RecoverTime)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (CurrentAbility != INDEX_NONE)
	{
		AbilityReadyTime[CurrentAbility] = Now + Abilities[CurrentAbility].Cooldown * GetCooldownScale();
	}
	NextAbilityAllowed = Now + RecoverTime + GlobalAbilityCooldown * GetCooldownScale();

	GetCharacterMovement()->MaxWalkSpeed = DefaultWalkSpeed;
	GetCharacterMovement()->MaxAcceleration = 2048.f;
	GetCharacterMovement()->StopMovementImmediately();
	EnterState(EBossState::Recovering, RecoverTime);
}

void AZombieBoss::DoSummon()
{
	Minions.RemoveAll([](const AZombieEscapeEnemyBase* Minion) { return !IsValid(Minion) || Minion->IsDead(); });
	if (SummonClasses.Num() == 0)
	{
		return;
	}

	const int32 Count = FMath::Min(SummonCount, MaxMinions - Minions.Num());
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector Offset = FVector(FMath::FRandRange(300.f, 600.f), 0.f, 0.f).RotateAngleAxis(FMath::FRandRange(0.f, 360.f), FVector::UpVector);
		const FTransform Transform(FRotator::ZeroRotator, GetActorLocation() + Offset + FVector(0.f, 0.f, 20.f));
		TSubclassOf<AZombieEscapeEnemyBase> Class = SummonClasses[FMath::RandRange(0, SummonClasses.Num() - 1)];
		AZombieEscapeEnemyBase* Minion = GetWorld()->SpawnActorDeferred<AZombieEscapeEnemyBase>(Class, Transform, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (Minion == nullptr)
		{
			continue;
		}
		Minion->ApplyDifficulty(DamageMultiplier, DamageMultiplier);
		Minion->DisableLoot(); // No coin farming from endless summons.
		UGameplayStatics::FinishSpawningActor(Minion, Transform);
		Minions.Add(Minion);
		UGameFeedback::SpawnEffect(this, EFeedbackEffect::Death, Minion->GetActorLocation());
	}
}

void AZombieBoss::DoPoisonPuddles()
{
	const AActor* Target = GetTarget();
	if (Target == nullptr)
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.Instigator = this;
	SpawnParams.Owner = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	const FVector Floor = FVector(0.f, 0.f, GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.f);
	for (int32 Index = 0; Index < PuddleCount; ++Index)
	{
		// First puddle right under the player, the rest around them to cut escape routes.
		const FVector Offset = Index == 0 ? FVector::ZeroVector
			: FVector(FMath::FRandRange(250.f, 450.f), 0.f, 0.f).RotateAngleAxis(FMath::FRandRange(0.f, 360.f), FVector::UpVector);
		const FVector Location(Target->GetActorLocation().X + Offset.X, Target->GetActorLocation().Y + Offset.Y, Floor.Z);
		if (APoisonPuddle* Puddle = GetWorld()->SpawnActor<APoisonPuddle>(APoisonPuddle::StaticClass(), Location, FRotator::ZeroRotator, SpawnParams))
		{
			Puddle->Setup(PuddleRadius, PuddleDamagePerSecond * DamageMultiplier, PoisonEffects);
		}
	}
}

void AZombieBoss::SpawnSpit(const FVector& Direction, float Damage)
{
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.Instigator = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	const FVector SpawnLocation = GetActorLocation() + Direction * (GetCapsuleComponent()->GetScaledCapsuleRadius() + 40.f) + FVector(0.f, 0.f, 20.f);
	if (AZombieEscapeProjectile* Spit = GetWorld()->SpawnActor<AZombieEscapeProjectile>(
		AZombieEscapeProjectile::StaticClass(), SpawnLocation, Direction.Rotation(), SpawnParams))
	{
		FProjectileParams Params;
		Params.Damage = Damage;
		Params.Speed = 800.f;
		Params.Range = 1600.f;
		Params.Radius = 20.f;
		Params.Color = SpitColor;
		Params.bGlow = true;
		Params.Effects = PoisonEffects;
		Spit->Launch(Direction, Params);
	}
}

void AZombieBoss::DoPoisonVolley()
{
	const AActor* Target = GetTarget();
	const FVector Aim = Target ? (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() : GetActorForwardVector();
	const int32 Count = FMath::Max(1, VolleyCount);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float Yaw = Count > 1 ? -VolleySpread * 0.5f + VolleySpread * Index / (Count - 1) : 0.f;
		SpawnSpit(Aim.RotateAngleAxis(Yaw, FVector::UpVector), AttackDamage * DamageMultiplier * 0.7f);
	}
}

void AZombieBoss::DoGroundSlam()
{
	const FVector Origin = GetActorLocation();
	UGameFeedback::PlaySound(this, EFeedbackSound::Explosion, Origin);
	UGameFeedback::SpawnEffect(this, EFeedbackEffect::Explosion, Origin - FVector(0.f, 0.f, 80.f), FRotator::ZeroRotator, 1.5f);
	ShakePlayerCamera(this, Origin, 0.8f, 2500.f);

	if (AActor* Target = GetTarget(); Target != nullptr && GetDistanceTo2D(Target) <= SlamRadius)
	{
		FStatusEffectSpec Knockback;
		Knockback.EffectClass = UKnockbackStatusEffect::StaticClass();
		Knockback.Magnitude = SlamKnockback;
		const FVector Direction = (Target->GetActorLocation() - Origin).GetSafeNormal2D();
		UCombatLibrary::ApplyHit(Target, SlamDamage * DamageMultiplier, { Knockback }, Direction, this, GetController());
	}

	if (bHasArmor)
	{
		ArmorExposedUntil = GetWorld()->GetTimeSeconds() + ArmorExposedTime;
	}
}

void AZombieBoss::HandleDeath(UHealthComponent* DeadComponent, AActor* Killer)
{
	GetMesh()->SetOverlayMaterial(nullptr);
	State = EBossState::Idle;
	bWallStun = false;
	GetMesh()->SetRelativeRotation(MeshBaseRotation);
	GetCharacterMovement()->MaxWalkSpeed = DefaultWalkSpeed;

	Super::HandleDeath(DeadComponent, Killer);

	// The horde dies with its master.
	for (AZombieEscapeEnemyBase* Minion : Minions)
	{
		if (IsValid(Minion) && !Minion->IsDead())
		{
			Minion->GetHealthComponent()->Kill(this);
		}
	}
	Minions.Reset();

	UGameFeedback::PlaySound2D(this, EFeedbackSound::LevelComplete);
	UGameFeedback::SpawnEffect(this, EFeedbackEffect::Explosion, GetActorLocation(), FRotator::ZeroRotator, 2.f);
	ShakePlayerCamera(this, GetActorLocation(), 0.7f, 3000.f);
}

// ---------------------------------------------------------------------------
// The five bosses
// ---------------------------------------------------------------------------

AZombieBossButcher::AZombieBossButcher()
{
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> BossMesh(ZOMBIE_MESH("SK_Zombie_Gangster_Male_01"));
	SetZombieMesh(BossMesh.Object);
	GetCapsuleComponent()->SetRelativeScale3D(FVector(1.6f));

	BossName = NSLOCTEXT("Bosses", "Butcher", "El Carnicero");
	MaxHealth = 650.f;
	MovementSpeed = 260.f;
	AttackDamage = 22.f;
	AttackRange = 60.f;
	AttackWindup = 0.5f;
	AttackCooldown = 1.3f;

	FBossAbilityEntry Charge;
	Charge.Ability = EBossAbility::Charge;
	Charge.Cooldown = 4.5f;
	Abilities.Add(Charge);
}

AZombieBossHordeMother::AZombieBossHordeMother()
{
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> BossMesh(ZOMBIE_MESH("SK_Zombie_Mother_Female_01"));
	SetZombieMesh(BossMesh.Object);
	GetCapsuleComponent()->SetRelativeScale3D(FVector(1.7f));

	BossName = NSLOCTEXT("Bosses", "HordeMother", "La Madre de la Horda");
	MaxHealth = 600.f;
	MovementSpeed = 170.f;
	AttackDamage = 15.f;
	AttackRange = 60.f;
	AttackCooldown = 1.5f;
	PreferredMinDistance = 450.f;

	SummonCount = 4;
	MaxMinions = 8;
	SummonClasses = { AZombieBasic::StaticClass(), AZombieRunner::StaticClass(), AZombieRunner::StaticClass() };

	FBossAbilityEntry Summon;
	Summon.Ability = EBossAbility::Summon;
	Summon.Cooldown = 7.f;
	Abilities.Add(Summon);
}

AZombieBossPatientZero::AZombieBossPatientZero()
{
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> BossMesh(ZOMBIE_MESH("SK_Zombie_Patient_Female_01"));
	SetZombieMesh(BossMesh.Object);
	GetCapsuleComponent()->SetRelativeScale3D(FVector(1.6f));

	BossName = NSLOCTEXT("Bosses", "PatientZero", "El Paciente Cero");
	MaxHealth = 700.f;
	MovementSpeed = 220.f;
	AttackDamage = 12.f;
	AttackRange = 800.f;
	AttackWindup = 0.4f;
	AttackCooldown = 1.4f;
	PreferredMinDistance = 420.f;

	FBossAbilityEntry Puddles;
	Puddles.Ability = EBossAbility::PoisonPuddles;
	Puddles.Cooldown = 5.5f;
	Abilities.Add(Puddles);

	FBossAbilityEntry Volley;
	Volley.Ability = EBossAbility::PoisonVolley;
	Volley.Cooldown = 4.f;
	Abilities.Add(Volley);
}

void AZombieBossPatientZero::ExecuteAttack(AActor* Target)
{
	const FVector Direction = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	if (!Direction.IsNearlyZero())
	{
		SpawnSpit(Direction, AttackDamage * DamageMultiplier);
	}
}

AZombieBossColossus::AZombieBossColossus()
{
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> BossMesh(ZOMBIE_MESH("SK_Zombie_Military_Male_01"));
	SetZombieMesh(BossMesh.Object);
	GetCapsuleComponent()->SetRelativeScale3D(FVector(2.1f));

	BossName = NSLOCTEXT("Bosses", "Colossus", "El Coloso");
	MaxHealth = 900.f;
	MovementSpeed = 150.f;
	AttackDamage = 30.f;
	AttackRange = 70.f;
	AttackWindup = 0.8f;
	AttackCooldown = 1.8f;
	KnockbackResistance = 1.f;

	// Turns slowly so the player can circle around to the weak point.
	GetCharacterMovement()->RotationRate = FRotator(0.f, 70.f, 0.f);

	bHasArmor = true;

	FBossAbilityEntry Slam;
	Slam.Ability = EBossAbility::GroundSlam;
	Slam.Cooldown = 6.f;
	Abilities.Add(Slam);

	// Glowing weak point on its back.
	WeakPointMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeakPoint"));
	WeakPointMesh->SetupAttachment(GetCapsuleComponent());
	WeakPointMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeakPointMesh->SetCanEverAffectNavigation(false);
	WeakPointMesh->SetRelativeLocation(FVector(-30.f, 0.f, 35.f));
	WeakPointMesh->SetRelativeScale3D(FVector(0.25f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (Sphere.Succeeded())
	{
		WeakPointMesh->SetStaticMesh(Sphere.Object);
	}
}

void AZombieBossColossus::BeginPlay()
{
	Super::BeginPlay();
	UCombatLibrary::TintMesh(WeakPointMesh, FLinearColor(1.f, 0.4f, 0.f));
}

void AZombieBossColossus::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// The weak point swells while the armour is open.
	const float Target = IsArmorExposed() ? 0.45f : 0.25f;
	const float Current = WeakPointMesh->GetRelativeScale3D().X;
	WeakPointMesh->SetRelativeScale3D(FVector(FMath::FInterpTo(Current, Target, DeltaSeconds, 10.f)));
}

AZombieBossHiveMind::AZombieBossHiveMind()
{
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> BossMesh(ZOMBIE_MESH("SK_Zombie_Clown_Male_01"));
	SetZombieMesh(BossMesh.Object);
	GetCapsuleComponent()->SetRelativeScale3D(FVector(1.9f));

	BossName = NSLOCTEXT("Bosses", "HiveMind", "La Mente Colmena");
	MaxHealth = 1300.f;
	MovementSpeed = 210.f;
	AttackDamage = 20.f;
	AttackRange = 65.f;
	AttackCooldown = 1.3f;
	GlobalAbilityCooldown = 1.6f;
	SummonCount = 3;
	MaxMinions = 6;
	SummonClasses = { AZombieRunner::StaticClass(), AZombieExploder::StaticClass(), AZombieSpitter::StaticClass() };

	auto Add = [this](EBossAbility Ability, float Cooldown, float MinHealth, float MaxHealthFraction)
	{
		FBossAbilityEntry& Entry = Abilities.AddDefaulted_GetRef();
		Entry.Ability = Ability;
		Entry.Cooldown = Cooldown;
		Entry.MinHealthFraction = MinHealth;
		Entry.MaxHealthFraction = MaxHealthFraction;
	};
	// Phase 1 (100-66%): the horde and the patient.
	Add(EBossAbility::Summon, 8.f, 0.66f, 1.f);
	Add(EBossAbility::PoisonVolley, 4.f, 0.66f, 1.f);
	// Phase 2 (66-33%): the butcher and the patient.
	Add(EBossAbility::Charge, 5.f, 0.33f, 0.66f);
	Add(EBossAbility::PoisonPuddles, 6.f, 0.33f, 0.66f);
	Add(EBossAbility::PoisonVolley, 4.f, 0.33f, 0.66f);
	// Phase 3 (<33%): everything.
	Add(EBossAbility::Summon, 9.f, 0.f, 0.33f);
	Add(EBossAbility::Charge, 5.f, 0.f, 0.33f);
	Add(EBossAbility::PoisonPuddles, 6.f, 0.f, 0.33f);
	Add(EBossAbility::PoisonVolley, 4.f, 0.f, 0.33f);
	Add(EBossAbility::GroundSlam, 6.f, 0.f, 0.33f);
}

float AZombieBossHiveMind::GetCooldownScale() const
{
	return CurrentPhase == 0 ? 1.f : (CurrentPhase == 1 ? 0.85f : 0.65f);
}

void AZombieBossHiveMind::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (IsDead())
	{
		return;
	}
	const float Health = GetHealthFraction();
	const int32 Phase = Health > 0.66f ? 0 : (Health > 0.33f ? 1 : 2);
	if (Phase > CurrentPhase)
	{
		CurrentPhase = Phase;
		GetCharacterMovement()->MaxWalkSpeed = MovementSpeed * (1.f + 0.2f * Phase);
		UGameFeedback::PlaySound2D(this, EFeedbackSound::BossRoar);
		UE_LOG(LogZombieEscape, Log, TEXT("%s enters phase %d."), *BossName.ToString(), Phase + 1);
	}
}

// ---------------------------------------------------------------------------
// Poison puddle
// ---------------------------------------------------------------------------

APoisonPuddle::APoisonPuddle()
{
	PrimaryActorTick.bCanEverTick = true;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetCastShadow(false);
	RootComponent = Mesh;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cylinder.Succeeded())
	{
		Mesh->SetStaticMesh(Cylinder.Object);
	}
}

void APoisonPuddle::Setup(float InRadius, float InDamagePerSecond, const TArray<FStatusEffectSpec>& InEffects)
{
	Radius = InRadius;
	DamagePerSecond = InDamagePerSecond;
	Effects = InEffects;
}

void APoisonPuddle::BeginPlay()
{
	Super::BeginPlay();
	UCombatLibrary::TintMesh(Mesh, FLinearColor(0.1f, 0.35f, 0.02f));
	Mesh->SetRelativeScale3D(FVector(0.01f, 0.01f, 0.02f));
	UGameFeedback::SpawnEffect(this, EFeedbackEffect::Poison, GetActorLocation());
}

void APoisonPuddle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Age += DeltaSeconds;
	const float Diameter = Radius * 2.f / 100.f; // Engine cylinder is 100 cm wide.

	if (Age < ArmTime)
	{
		// Growing, dark and harmless: the warning.
		const float Alpha = Age / ArmTime;
		Mesh->SetRelativeScale3D(FVector(Diameter * Alpha, Diameter * Alpha, 0.02f));
		return;
	}

	Mesh->SetRelativeScale3D(FVector(Diameter, Diameter, 0.03f));
	if (Age >= ArmTime + Lifetime)
	{
		Destroy();
		return;
	}

	DamageAccumulator += DeltaSeconds;
	if (DamageAccumulator < DamageInterval)
	{
		return;
	}
	DamageAccumulator -= DamageInterval;

	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Player != nullptr && FVector::Dist2D(Player->GetActorLocation(), GetActorLocation()) <= Radius)
	{
		APawn* BossPawn = GetInstigator();
		UCombatLibrary::ApplyHit(Player, DamagePerSecond * DamageInterval, Effects, FVector::ZeroVector, this,
			BossPawn ? BossPawn->GetController() : nullptr);
	}
}

#undef ZOMBIE_MESH
