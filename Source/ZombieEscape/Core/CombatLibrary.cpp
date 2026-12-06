// Copyright Epic Games, Inc. All Rights Reserved.

#include "Core/CombatLibrary.h"

#include "Components/MeshComponent.h"
#include "Enemies/ZombieEscapeEnemyBase.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

bool UCombatLibrary::ApplyHit(AActor* Target, float Damage, const TArray<FStatusEffectSpec>& Effects,
	const FVector& HitDirection, AActor* Causer, AController* InstigatorController)
{
	if (Target == nullptr)
	{
		return false;
	}

	// The attacking pawn: the instigator of the causer (weapon, projectile) or the causer itself (melee zombie).
	// Works even if the shooter died while its projectile was in flight.
	const AActor* Attacker = Causer;
	if (Causer != nullptr && Causer->GetInstigator() != nullptr)
	{
		Attacker = Causer->GetInstigator();
	}
	else if (Attacker == nullptr && InstigatorController != nullptr)
	{
		Attacker = InstigatorController->GetPawn();
	}
	if (Attacker != nullptr && AreFriendly(Attacker, Target))
	{
		return false;
	}

	if (Damage > 0.f)
	{
		UGameplayStatics::ApplyDamage(Target, Damage, InstigatorController, Causer, nullptr);
	}

	for (const FStatusEffectSpec& Spec : Effects)
	{
		UStatusEffectComponent::ApplyStatusEffect(Target, Spec, Causer, InstigatorController, HitDirection);
	}
	return true;
}

bool UCombatLibrary::AreFriendly(const AActor* A, const AActor* B)
{
	if (A == nullptr || B == nullptr)
	{
		return false;
	}
	if (A == B)
	{
		return true;
	}
	return A->IsA<AZombieEscapeEnemyBase>() && B->IsA<AZombieEscapeEnemyBase>();
}

UMaterialInstanceDynamic* UCombatLibrary::TintMesh(UMeshComponent* Mesh, const FLinearColor& Color, int32 MaterialIndex)
{
	if (Mesh == nullptr)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* Material = Mesh->CreateAndSetMaterialInstanceDynamic(MaterialIndex);
	if (Material != nullptr)
	{
		Material->SetVectorParameterValue(TEXT("Color"), Color);
	}
	return Material;
}

void UCombatLibrary::TintMeshSlots(UMeshComponent* Mesh, const TArray<FLinearColor>& SlotColors, const FLinearColor& Fallback)
{
	if (Mesh == nullptr)
	{
		return;
	}
	if (SlotColors.IsEmpty())
	{
		TintMesh(Mesh, Fallback);
		return;
	}
	for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
	{
		TintMesh(Mesh, SlotColors[FMath::Min(Slot, SlotColors.Num() - 1)], Slot);
	}
}
