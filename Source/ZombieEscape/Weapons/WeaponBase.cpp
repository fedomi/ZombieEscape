// Copyright Epic Games, Inc. All Rights Reserved.

#include "Weapons/WeaponBase.h"

#include "Components/StaticMeshComponent.h"
#include "Core/CombatLibrary.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Core/GameFeedback.h"
#include "Core/ZEGameUserSettings.h"
#include "Player/PlayerStatsComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Weapons/MeleeSwingTrail.h"
#include "Weapons/WeaponData.h"
#include "Weapons/ZombieEscapeProjectile.h"

namespace
{
	/** Height above the wielder's origin where shots start, so they fly over low props. */
	constexpr float MuzzleHeight = 20.f;
	constexpr float MuzzleForwardOffset = 60.f;

	TArray<FStatusEffectSpec> ScaleKnockback(const TArray<FStatusEffectSpec>& Effects, float Scale)
	{
		TArray<FStatusEffectSpec> Scaled = Effects;
		for (FStatusEffectSpec& Spec : Scaled)
		{
			if (Spec.EffectClass != nullptr && Spec.EffectClass->IsChildOf(UKnockbackStatusEffect::StaticClass()))
			{
				Spec.Magnitude *= Scale;
			}
		}
		return Scaled;
	}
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

	CancelReload();
	NextFireTime = 0.0;
	if (InAmmo < 0)
	{
		MagazineAmmo = UsesMagazine() ? GetMagazineSize() : 0;
		Ammo = GetMaxAmmo();
	}
	else
	{
		MagazineAmmo = UsesMagazine() ? FMath::Min(InAmmo, GetMagazineSize()) : 0;
		Ammo = FMath::Min(InAmmo - MagazineAmmo, GetMaxAmmo());
	}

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

int32 AWeaponBase::GetAmmoPerShot() const
{
	return Data ? FMath::Max(1, Data->AmmoPerShot) : 1;
}

bool AWeaponBase::UsesMagazine() const
{
	return Data != nullptr && Data->UsesMagazine();
}

int32 AWeaponBase::GetMagazineSize() const
{
	return UsesMagazine() ? FMath::Max(1, FMath::RoundToInt(Data->MagazineSize * GetWielderStat(EPlayerStat::MaxAmmo))) : 0;
}

bool AWeaponBase::HasLoadedShot() const
{
	if (UsesMagazine())
	{
		return MagazineAmmo >= GetAmmoPerShot();
	}
	return HasInfiniteAmmo() || Ammo >= GetAmmoPerShot();
}

bool AWeaponBase::HasAmmo() const
{
	if (UsesMagazine())
	{
		return MagazineAmmo >= GetAmmoPerShot() || HasInfiniteAmmo() || Ammo > 0;
	}
	return HasInfiniteAmmo() || Ammo >= GetAmmoPerShot();
}

bool AWeaponBase::StartReload()
{
	if (!UsesMagazine() || bReloading || MagazineAmmo >= GetMagazineSize() || (!HasInfiniteAmmo() && Ammo <= 0))
	{
		return false;
	}
	bReloading = true;
	ReloadStartTime = GetWorld()->GetTimeSeconds();
	ReloadDuration = Data->ReloadTime;
	if (ReloadDuration <= 0.f)
	{
		FinishReload();
		return true;
	}
	GetWorldTimerManager().SetTimer(ReloadTimer, this, &AWeaponBase::FinishReload, ReloadDuration, false);
	UGameFeedback::PlaySound(this, EFeedbackSound::UIClick, GetActorLocation(), 0.7f);
	return true;
}

void AWeaponBase::FinishReload()
{
	if (!bReloading)
	{
		return;
	}
	bReloading = false;
	GetWorldTimerManager().ClearTimer(ReloadTimer);

	const int32 Missing = FMath::Max(0, GetMagazineSize() - MagazineAmmo);
	const int32 Loaded = HasInfiniteAmmo() ? Missing : FMath::Min(Missing, Ammo);
	MagazineAmmo += Loaded;
	if (!HasInfiniteAmmo())
	{
		Ammo -= Loaded;
	}
	UGameFeedback::PlaySound(this, EFeedbackSound::Pickup, GetActorLocation(), 0.6f);
}

void AWeaponBase::CancelReload()
{
	bReloading = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ReloadTimer);
	}
}

float AWeaponBase::GetTimeSinceLastFire() const
{
	return LastFireTime < 0.0 ? -1.f : float(GetWorld()->GetTimeSeconds() - LastFireTime);
}

float AWeaponBase::GetReloadProgress() const
{
	if (!bReloading || ReloadDuration <= 0.f)
	{
		return 0.f;
	}
	return FMath::Clamp(float(GetWorld()->GetTimeSeconds() - ReloadStartTime) / ReloadDuration, 0.f, 1.f);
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
	if (!bEquipped)
	{
		// Switching weapons interrupts the reload: nothing is loaded.
		CancelReload();
	}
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
	if (Now < NextFireTime || bReloading)
	{
		return false;
	}
	if (!HasLoadedShot())
	{
		// Empty magazine: reload on its own if there is ammo left.
		StartReload();
		return false;
	}

	NextFireTime = Now + Data->GetFireInterval() / GetWielderStat(EPlayerStat::FireRate);
	LastFireTime = Now;
	const bool bSaveAmmo = FMath::FRand() < GetWielderStat(EPlayerStat::AmmoSaveChance);
	if (UsesMagazine())
	{
		if (!bSaveAmmo)
		{
			MagazineAmmo = FMath::Max(0, MagazineAmmo - GetAmmoPerShot());
		}
	}
	else if (!Data->bInfiniteAmmo && !bSaveAmmo)
	{
		Ammo = FMath::Max(0, Ammo - GetAmmoPerShot());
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
		UGameplayStatics::PlaySoundAtLocation(this, Data->FireSound, Origin, UZEGameUserSettings::GetEffectsVolumeScale());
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
			const float KnockbackScale = Data->GetKnockbackMultiplier(FVector::Dist2D(Origin, Hit.ImpactPoint), Range);
			if (UCombatLibrary::ApplyHit(Hit.GetActor(), Damage, KnockbackScale == 1.f ? Effects : ScaleKnockback(Effects, KnockbackScale),
				PelletDirection, this, InstigatorController))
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

	// Swing feedback: a trail of air puffs along the maximum reach of the arc.
	FActorSpawnParameters TrailParams;
	TrailParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AMeleeSwingTrail* Trail = GetWorld()->SpawnActor<AMeleeSwingTrail>(Origin, FRotator::ZeroRotator, TrailParams))
	{
		Trail->Start(Direction, Reach, Data->MeleeArcAngle);
	}
}
