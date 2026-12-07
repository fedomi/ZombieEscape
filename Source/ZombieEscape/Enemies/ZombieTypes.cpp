// Copyright Epic Games, Inc. All Rights Reserved.

#include "Enemies/ZombieTypes.h"

#include "Components/CapsuleComponent.h"
#include "Core/CombatLibrary.h"
#include "Core/HealthComponent.h"
#include "Core/GameFeedback.h"
#include "Kismet/GameplayStatics.h"
#include "Player/CameraFeedbackComponent.h"
#include "Player/ZombieEscapeCharacter.h"
#include "Engine/OverlapResult.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"
#include "Weapons/ZombieEscapeProjectile.h"

#define ZOMBIE_MESH(Name) TEXT("/Game/PolygonCityZombies/Meshes/Characters_UE4Mannequin/" Name "." Name)

// ---------------------------------------------------------------------------

AZombieBasic::AZombieBasic()
{
	MaxHealth = 60.f;
	MovementSpeed = 230.f;
	AttackDamage = 10.f;
	AttackRange = 50.f;
	AttackWindup = 0.4f;
	AttackCooldown = 1.f;
}

// ---------------------------------------------------------------------------

AZombieRunner::AZombieRunner()
{
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> RunnerMesh(ZOMBIE_MESH("SK_Zombie_Jock_Male_01"));
	SetZombieMesh(RunnerMesh.Object);

	MaxHealth = 30.f;
	MovementSpeed = 470.f;
	AttackDamage = 7.f;
	AttackRange = 45.f;
	AttackWindup = 0.25f;
	AttackCooldown = 0.7f;
	DetectionRadius = 2200.f;
}

// ---------------------------------------------------------------------------

AZombieTank::AZombieTank()
{
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> TankMesh(ZOMBIE_MESH("SK_Zombie_RiotCop_Male_01"));
	SetZombieMesh(TankMesh.Object);

	// Bigger body: scaling the root scales capsule and mesh together.
	GetCapsuleComponent()->SetRelativeScale3D(FVector(1.4f));

	MaxHealth = 260.f;
	MovementSpeed = 160.f;
	KnockbackResistance = 0.85f;
	AttackDamage = 25.f;
	AttackRange = 70.f;
	AttackWindup = 0.7f;
	AttackCooldown = 1.6f;
}

// ---------------------------------------------------------------------------

AZombieSpitter::AZombieSpitter()
{
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> SpitterMesh(ZOMBIE_MESH("SK_Zombie_BioHazardSuit_Male_01"));
	SetZombieMesh(SpitterMesh.Object);

	MaxHealth = 45.f;
	MovementSpeed = 260.f;
	AttackDamage = 8.f;
	AttackRange = 750.f;
	AttackWindup = 0.5f;
	AttackCooldown = 1.8f;
	PreferredMinDistance = 380.f;

	FStatusEffectSpec Poison;
	Poison.EffectClass = UPoisonStatusEffect::StaticClass();
	Poison.Duration = 2.f;
	Poison.Magnitude = 3.f;
	Poison.Chance = 1.f;
	SpitEffects.Add(Poison);
}

void AZombieSpitter::ExecuteAttack(AActor* Target)
{
	const FVector Direction = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	if (Direction.IsNearlyZero())
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.Instigator = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	const FVector SpawnLocation = GetActorLocation() + Direction * 60.f + FVector(0.f, 0.f, 30.f);
	if (AZombieEscapeProjectile* Spit = GetWorld()->SpawnActor<AZombieEscapeProjectile>(
		AZombieEscapeProjectile::StaticClass(), SpawnLocation, Direction.Rotation(), SpawnParams))
	{
		FProjectileParams Params;
		Params.Damage = AttackDamage * DamageMultiplier;
		Params.Speed = SpitSpeed;
		Params.Range = AttackRange + 400.f;
		Params.Radius = 16.f;
		Params.Color = SpitColor;
		Params.bGlow = true;
		Params.Effects = SpitEffects;
		Spit->Launch(Direction, Params);
	}
}

// ---------------------------------------------------------------------------

AZombieExploder::AZombieExploder()
{
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> ExploderMesh(ZOMBIE_MESH("SK_Zombie_HotDogSuit_Male_01"));
	SetZombieMesh(ExploderMesh.Object);

	MaxHealth = 35.f;
	MovementSpeed = 340.f;
	AttackDamage = 0.f;
	AttackRange = 60.f;
	AttackWindup = 0.6f; // Fuse: time to get away.
	AttackCooldown = 0.f;

	// Explodes instead of dropping a corpse; loot still drops.
	CorpseLifeSpan = 0.1f;
}

void AZombieExploder::ExecuteAttack(AActor* Target)
{
	// Killing itself triggers HandleDeath, which explodes.
	HealthComponent->Kill(this);
}

void AZombieExploder::HandleDeath(UHealthComponent* DeadComponent, AActor* Killer)
{
	Super::HandleDeath(DeadComponent, Killer);
	Explode();
	SetActorHiddenInGame(true);
}

void AZombieExploder::Explode()
{
	if (bExploded)
	{
		return;
	}
	bExploded = true;

	const FVector Origin = GetActorLocation();

	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ZombieExplosion), false, this);

	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(Overlaps, Origin, FQuat::Identity, ObjectParams,
		FCollisionShape::MakeSphere(ExplosionRadius), QueryParams);

	FStatusEffectSpec Knockback;
	Knockback.EffectClass = UKnockbackStatusEffect::StaticClass();
	Knockback.Magnitude = ExplosionKnockback;
	const TArray<FStatusEffectSpec> Effects = { Knockback };

	TSet<AActor*> Damaged;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Victim = Overlap.GetActor();
		if (Victim == nullptr || Victim == this || Damaged.Contains(Victim))
		{
			continue;
		}
		Damaged.Add(Victim);

		// Damage falls off to 50% at the edge. Friendly fire on purpose: the explosion hurts zombies too,
		// so Causer is null (ApplyHit would otherwise treat zombie victims as allies).
		const float Distance = FVector::Dist(Origin, Victim->GetActorLocation());
		const float Falloff = FMath::GetMappedRangeValueClamped(FVector2D(0.f, ExplosionRadius), FVector2D(1.f, 0.5f), Distance);
		const FVector Direction = (Victim->GetActorLocation() - Origin).GetSafeNormal2D();
		UCombatLibrary::ApplyHit(Victim, ExplosionDamage * DamageMultiplier * Falloff, Effects, Direction, nullptr, nullptr);
	}

	UGameFeedback::PlaySound(this, EFeedbackSound::Explosion, Origin);
	UGameFeedback::SpawnEffect(this, EFeedbackEffect::Explosion, Origin, FRotator::ZeroRotator, ExplosionRadius / 300.f);
	if (const AZombieEscapeCharacter* Player = Cast<AZombieEscapeCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		const float Distance = FVector::Dist2D(Player->GetActorLocation(), Origin);
		if (Player->GetCameraFeedback() != nullptr && Distance < ExplosionRadius * 4.f)
		{
			Player->GetCameraFeedback()->AddTrauma(0.6f * (1.f - Distance / (ExplosionRadius * 4.f)));
		}
	}
}

#undef ZOMBIE_MESH
