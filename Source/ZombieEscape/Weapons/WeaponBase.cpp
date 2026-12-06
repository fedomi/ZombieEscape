// Copyright Epic Games, Inc. All Rights Reserved.

#include "Weapons/WeaponBase.h"

#include "Components/StaticMeshComponent.h"
#include "Core/CombatLibrary.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Core/GameFeedback.h"
#include "Player/PlayerStatsComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Weapons/WeaponData.h"
#include "Weapons/ZombieEscapeProjectile.h"

namespace
{
	/** Height above the wielder's origin where shots start, so they fly over low props. */
	constexpr float MuzzleHeight = 20.f;
	constexpr float MuzzleForwardOffset = 60.f;
}

AWeaponBase::AWeaponBase()
{
	PrimaryActorTick.bCanEverTick = false;

	WeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeaponMesh"));
	WeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeaponMesh->SetCanEverAffectNavigation(false);
	RootComponent = WeaponMesh;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		WeaponMesh->SetStaticMesh(CubeMesh.Object);
	}
}

void AWeaponBase::InitializeWeapon(UWeaponData* InData, int32 InAmmo)
{
	Data = InData;
	if (Data == nullptr)
	{
		return;
	}

	Ammo = (InAmmo < 0) ? GetMaxAmmo() : FMath::Min(InAmmo, GetMaxAmmo());
	NextFireTime = 0.0;

	if (Data->Mesh != nullptr)
	{
		WeaponMesh->SetStaticMesh(Data->Mesh);
	}
	WeaponMesh->SetRelativeScale3D(Data->MeshScale);
	UCombatLibrary::TintMeshSlots(WeaponMesh, Data->MeshSlotColors, Data->Color);
}

int32 AWeaponBase::GetMaxAmmo() const
{
	return Data ? FMath::Max(1, FMath::RoundToInt(Data->MaxAmmo * GetWielderStat(EPlayerStat::MaxAmmo))) : 0;
}

bool AWeaponBase::HasInfiniteAmmo() const
{
	return Data == nullptr || Data->bInfiniteAmmo;
}

bool AWeaponBase::HasAmmo() const
{
	return HasInfiniteAmmo() || Ammo >= FMath::Max(1, Data->AmmoPerShot);
}

bool AWeaponBase::IsAmmoFull() const
{
	return HasInfiniteAmmo() || Ammo >= GetMaxAmmo();
}

int32 AWeaponBase::AddAmmo(int32 Amount)
{
	if (HasInfiniteAmmo() || Amount <= 0)
	{
		return 0;
	}
	const int32 OldAmmo = Ammo;
	Ammo = FMath::Min(Ammo + Amount, GetMaxAmmo());
	return Ammo - OldAmmo;
}

void AWeaponBase::SetEquipped(bool bEquipped)
{
	SetActorHiddenInGame(!bEquipped);
}

float AWeaponBase::GetWielderStat(EPlayerStat Stat) const
{
	const AActor* Wielder = GetOwner();
	const UPlayerStatsComponent* Stats = Wielder ? Wielder->FindComponentByClass<UPlayerStatsComponent>() : nullptr;
	if (Stats != nullptr)
	{
		return Stats->GetStat(Stat);
	}
	return UPlayerStatsComponent::GetDefaultStatValue(Stat);
}

float AWeaponBase::GetHitDamage() const
{
	return Data->Damage * GetWielderStat(EPlayerStat::Damage);
}

TArray<FStatusEffectSpec> AWeaponBase::GetHitEffects() const
{
	TArray<FStatusEffectSpec> Effects = Data->StatusEffects;
	const AActor* Wielder = GetOwner();
	if (const UPlayerStatsComponent* Stats = Wielder ? Wielder->FindComponentByClass<UPlayerStatsComponent>() : nullptr)
	{
		Effects.Append(Stats->GetBonusHitEffects());
	}
	return Effects;
}

AController* AWeaponBase::GetOwnerController() const
{
	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	return OwnerPawn ? OwnerPawn->GetController() : nullptr;
}

bool AWeaponBase::TryFire(const FVector& Direction)
{
	const AActor* Wielder = GetOwner();
	const FVector FlatDirection = Direction.GetSafeNormal2D();
	if (Data == nullptr || Wielder == nullptr || FlatDirection.IsNearlyZero())
	{
		return false;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < NextFireTime || !HasAmmo())
	{
		return false;
	}

	NextFireTime = Now + Data->GetFireInterval() / GetWielderStat(EPlayerStat::FireRate);
	if (!Data->bInfiniteAmmo && FMath::FRand() >= GetWielderStat(EPlayerStat::AmmoSaveChance))
	{
		Ammo = FMath::Max(0, Ammo - FMath::Max(1, Data->AmmoPerShot));
	}

	const FVector Origin = Wielder->GetActorLocation() + FVector(0.f, 0.f, MuzzleHeight);
	switch (Data->FireMode)
	{
	case EWeaponFireMode::Projectile:
		FireProjectiles(Origin, FlatDirection);
		break;
	case EWeaponFireMode::Trace:
		FireTraces(Origin, FlatDirection);
		break;
	case EWeaponFireMode::Melee:
		FireMelee(Origin, FlatDirection);
		break;
	}

	if (Data->FireSound != nullptr)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Data->FireSound, Origin);
	}
	else
	{
		UGameFeedback::PlaySound(this, Data->FireMode == EWeaponFireMode::Melee ? EFeedbackSound::Swing : EFeedbackSound::Shot, Origin);
	}
	OnFired.Broadcast(this, FlatDirection);
	return true;
}

FVector AWeaponBase::GetPelletDirection(const FVector& Direction, int32 Index, int32 Count) const
{
	const float Spread = Data->SpreadAngle;
	if (Spread <= 0.f)
	{
		return Direction;
	}

	float Yaw = 0.f;
	if (Count > 1)
	{
		// Evenly fanned pellets with a little jitter so shotgun blasts don't look identical.
		const float Step = Spread / float(Count - 1);
		Yaw = -Spread * 0.5f + Step * Index + FMath::FRandRange(-Step, Step) * 0.25f;
	}
	else
	{
		Yaw = FMath::FRandRange(-Spread * 0.5f, Spread * 0.5f);
	}
	return Direction.RotateAngleAxis(Yaw, FVector::UpVector);
}

void AWeaponBase::FireProjectiles(const FVector& Origin, const FVector& Direction)
{
	UClass* ProjectileClass = Data->ProjectileClass ? Data->ProjectileClass.Get() : AZombieEscapeProjectile::StaticClass();

	FProjectileParams Params;
	Params.Damage = GetHitDamage();
	Params.Speed = Data->ProjectileSpeed * GetWielderStat(EPlayerStat::ProjectileSpeed);
	Params.Range = Data->Range * GetWielderStat(EPlayerStat::Range);
	Params.Radius = Data->ProjectileRadius;
	Params.Color = Data->Color;
	Params.Effects = GetHitEffects();

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = GetOwner();
	SpawnParams.Instigator = Cast<APawn>(GetOwner());
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	const int32 Count = FMath::Max(1, Data->PelletsPerShot);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector PelletDirection = GetPelletDirection(Direction, Index, Count);
		const FVector SpawnLocation = Origin + PelletDirection * MuzzleForwardOffset;
		if (AZombieEscapeProjectile* Projectile = GetWorld()->SpawnActor<AZombieEscapeProjectile>(
			ProjectileClass, SpawnLocation, PelletDirection.Rotation(), SpawnParams))
		{
			Projectile->Launch(PelletDirection, Params);
		}
	}
}

void AWeaponBase::FireTraces(const FVector& Origin, const FVector& Direction)
{
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);
	ObjectParams.AddObjectTypesToQuery(ECC_PhysicsBody);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(WeaponTrace), false, GetOwner());
	QueryParams.AddIgnoredActor(this);

	AController* InstigatorController = GetOwnerController();
	const float Damage = GetHitDamage();
	const TArray<FStatusEffectSpec> Effects = GetHitEffects();
	const float Range = Data->Range * GetWielderStat(EPlayerStat::Range);
	const int32 Count = FMath::Max(1, Data->PelletsPerShot);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector PelletDirection = GetPelletDirection(Direction, Index, Count);
		const FVector Start = Origin + PelletDirection * (MuzzleForwardOffset * 0.5f);
		FVector End = Origin + PelletDirection * Range;

		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByObjectType(Hit, Start, End, ObjectParams, QueryParams))
		{
			End = Hit.ImpactPoint;
			if (UCombatLibrary::ApplyHit(Hit.GetActor(), Damage, Effects, PelletDirection, this, InstigatorController))
			{
				UGameFeedback::SpawnEffect(this, EFeedbackEffect::Hit, Hit.ImpactPoint, (-PelletDirection).Rotation());
			}
		}

		DrawDebugLine(GetWorld(), Start, End, Data->Color.ToFColor(true), false, DebugFeedbackTime, 0, 3.f);
	}
}

void AWeaponBase::FireMelee(const FVector& Origin, const FVector& Direction)
{
	const float Reach = Data->Range * GetWielderStat(EPlayerStat::Range);
	const float Damage = GetHitDamage();
	const TArray<FStatusEffectSpec> Effects = GetHitEffects();
	const float HalfArcCos = FMath::Cos(FMath::DegreesToRadians(Data->MeleeArcAngle * 0.5f));

	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);
	ObjectParams.AddObjectTypesToQuery(ECC_PhysicsBody);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(WeaponMelee), false, GetOwner());

	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(Overlaps, Origin, FQuat::Identity, ObjectParams,
		FCollisionShape::MakeSphere(Reach), QueryParams);

	TSet<AActor*> AlreadyHit;
	AController* InstigatorController = GetOwnerController();
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Target = Overlap.GetActor();
		if (Target == nullptr || Target == GetOwner() || AlreadyHit.Contains(Target))
		{
			continue;
		}

		const FVector ToTarget = (Target->GetActorLocation() - Origin).GetSafeNormal2D();
		if (FVector::DotProduct(ToTarget, Direction) < HalfArcCos)
		{
			continue;
		}

		AlreadyHit.Add(Target);
		if (UCombatLibrary::ApplyHit(Target, Damage, Effects, ToTarget, this, InstigatorController))
		{
			UGameFeedback::SpawnEffect(this, EFeedbackEffect::Hit, Target->GetActorLocation(), (-ToTarget).Rotation());
		}
	}

	// Swing feedback: the two edges of the arc.
	const FColor SwingColor = Data->Color.ToFColor(true);
	const float HalfArc = Data->MeleeArcAngle * 0.5f;
	DrawDebugLine(GetWorld(), Origin, Origin + Direction.RotateAngleAxis(-HalfArc, FVector::UpVector) * Reach, SwingColor, false, DebugFeedbackTime * 2.f, 0, 4.f);
	DrawDebugLine(GetWorld(), Origin, Origin + Direction.RotateAngleAxis(HalfArc, FVector::UpVector) * Reach, SwingColor, false, DebugFeedbackTime * 2.f, 0, 4.f);
	DrawDebugLine(GetWorld(), Origin + Direction.RotateAngleAxis(-HalfArc, FVector::UpVector) * Reach,
		Origin + Direction.RotateAngleAxis(HalfArc, FVector::UpVector) * Reach, SwingColor, false, DebugFeedbackTime * 2.f, 0, 4.f);
}
