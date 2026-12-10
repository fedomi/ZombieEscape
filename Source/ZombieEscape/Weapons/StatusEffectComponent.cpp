// Copyright Epic Games, Inc. All Rights Reserved.

#include "Weapons/StatusEffectComponent.h"

#include "Core/HealthComponent.h"
#include "Enemies/ZombieEscapeEnemyBase.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/MeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Player/PlayerStatsComponent.h"

UStatusEffectComponent::UStatusEffectComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

UStatusEffectComponent* UStatusEffectComponent::ApplyStatusEffect(AActor* Target, const FStatusEffectSpec& Spec,
	AActor* InCauser, AController* InInstigator, const FVector& InHitDirection)
{
	if (Target == nullptr || Spec.EffectClass == nullptr || Spec.EffectClass->HasAnyClassFlags(CLASS_Abstract))
	{
		return nullptr;
	}
	if (Spec.Chance < 1.f && FMath::FRand() > Spec.Chance)
	{
		return nullptr;
	}
	// Only living things (player, zombies) take effects: a poison spit hitting a wall must not poison (and tint)
	// the room.
	const UHealthComponent* Health = Target->FindComponentByClass<UHealthComponent>();
	if (Health == nullptr || Health->IsDead())
	{
		return nullptr;
	}
	if (Spec.EffectClass->IsChildOf<UPoisonStatusEffect>())
	{
		const UPlayerStatsComponent* Stats = Target->FindComponentByClass<UPlayerStatsComponent>();
		if (Stats != nullptr && Stats->GetStat(EPlayerStat::PoisonImmunity) >= 1.f)
		{
			return nullptr;
		}
	}

	TInlineComponentArray<UStatusEffectComponent*> Existing(Target);
	for (UStatusEffectComponent* Effect : Existing)
	{
		if (Effect->GetClass() == Spec.EffectClass && !Effect->bRemoved)
		{
			Effect->Causer = InCauser;
			Effect->InstigatorController = InInstigator;
			Effect->HitDirection = InHitDirection.GetSafeNormal2D();
			Effect->OnEffectRefreshed(Spec);
			RefreshStatusTint(Target);
			return Effect;
		}
	}

	UStatusEffectComponent* Effect = NewObject<UStatusEffectComponent>(Target, Spec.EffectClass);
	Effect->Duration = Spec.Duration;
	Effect->Magnitude = Spec.Magnitude;
	Effect->Causer = InCauser;
	Effect->InstigatorController = InInstigator;
	Effect->HitDirection = InHitDirection.GetSafeNormal2D();
	Effect->RegisterComponent();
	Effect->OnEffectApplied();
	RefreshStatusTint(Target);
	return Effect;
}

void UStatusEffectComponent::RefreshStatusTint(AActor* Target)
{
	if (Target == nullptr)
	{
		return;
	}
	// The effect with the most time left decides the colour (green poison, red fire). Stencil values match the
	// toon post-process (M_PP_Toon, Tools/Python/setup_toon_style.py): 1 = poison, 2 = burn.
	int32 Stencil = 0;
	float BestRemaining = -1.f;
	TInlineComponentArray<UStatusEffectComponent*> Effects(Target);
	for (const UStatusEffectComponent* Effect : Effects)
	{
		if (Effect->bRemoved || Effect->GetStatusTintStencil() == 0 || Effect->GetRemainingTime() <= BestRemaining)
		{
			continue;
		}
		BestRemaining = Effect->GetRemainingTime();
		Stencil = Effect->GetStatusTintStencil();
	}

	TInlineComponentArray<UMeshComponent*> Meshes(Target);
	for (UMeshComponent* Mesh : Meshes)
	{
		Mesh->SetRenderCustomDepth(Stencil != 0);
		Mesh->SetCustomDepthStencilValue(Stencil);
	}
}

void UStatusEffectComponent::OnEffectRefreshed(const FStatusEffectSpec& Spec)
{
	// Refresh, never stack: keep the strongest magnitude and restart the timer.
	Magnitude = FMath::Max(Magnitude, Spec.Magnitude);
	Duration = FMath::Max(GetRemainingTime(), Spec.Duration);
	Elapsed = 0.f;
}

void UStatusEffectComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (bRemoved)
	{
		return;
	}

	const UHealthComponent* Health = GetOwner()->FindComponentByClass<UHealthComponent>();
	if (Health != nullptr && Health->IsDead())
	{
		RemoveEffect();
		return;
	}

	Elapsed += DeltaTime;
	TickAccumulator += DeltaTime;
	const float Interval = FMath::Max(0.05f, TickInterval);
	while (TickAccumulator >= Interval && !bRemoved)
	{
		TickAccumulator -= Interval;
		OnEffectTick(Interval);
	}

	if (Elapsed >= Duration)
	{
		RemoveEffect();
	}
}

void UStatusEffectComponent::RemoveEffect()
{
	if (bRemoved)
	{
		return;
	}
	bRemoved = true;
	OnEffectRemoved();
	RefreshStatusTint(GetOwner());
	DestroyComponent();
}

void UStatusEffectComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (!bRemoved)
	{
		bRemoved = true;
		OnEffectRemoved();
	}
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------

void UBurnStatusEffect::OnEffectTick(float Interval)
{
	UGameplayStatics::ApplyDamage(GetOwner(), Magnitude * Interval, InstigatorController.Get(), Causer.Get(), nullptr);
}

// ---------------------------------------------------------------------------

void UPoisonStatusEffect::OnEffectApplied()
{
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
		OriginalWalkSpeed = Movement->MaxWalkSpeed;
		Movement->MaxWalkSpeed = OriginalWalkSpeed * SpeedMultiplier;
	}
}

void UPoisonStatusEffect::OnEffectTick(float Interval)
{
	UGameplayStatics::ApplyDamage(GetOwner(), Magnitude * Interval, InstigatorController.Get(), Causer.Get(), nullptr);
}

void UPoisonStatusEffect::OnEffectRemoved()
{
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (OriginalWalkSpeed > 0.f)
		{
			Character->GetCharacterMovement()->MaxWalkSpeed = OriginalWalkSpeed;
		}
	}
}

// ---------------------------------------------------------------------------

void UKnockbackStatusEffect::OnEffectApplied()
{
	Push();
	Duration = 0.f; // Instant: removed on the next tick.
}

void UKnockbackStatusEffect::OnEffectRefreshed(const FStatusEffectSpec& Spec)
{
	Magnitude = Spec.Magnitude;
	Push();
	Duration = 0.f;
}

void UKnockbackStatusEffect::Push()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (Character == nullptr || HitDirection.IsNearlyZero())
	{
		return;
	}

	float Resistance = 0.f;
	if (const AZombieEscapeEnemyBase* Enemy = Cast<AZombieEscapeEnemyBase>(Character))
	{
		Resistance = Enemy->GetKnockbackResistance();
	}

	const float Strength = Magnitude * (1.f - FMath::Clamp(Resistance, 0.f, 1.f));
	if (Strength > KINDA_SMALL_NUMBER)
	{
		Character->LaunchCharacter(HitDirection * Strength + FVector(0.f, 0.f, 50.f), true, false);
	}
}
