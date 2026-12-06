// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Weapons/StatusEffectComponent.h"
#include "CombatLibrary.generated.h"

class UMaterialInstanceDynamic;
class UMeshComponent;

/** Shared combat helpers used by weapons, projectiles and enemies. */
UCLASS()
class ZOMBIEESCAPE_API UCombatLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Deals damage and rolls every secondary effect. Returns false if Target was friendly or invalid. */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	static bool ApplyHit(AActor* Target, float Damage, const TArray<FStatusEffectSpec>& Effects,
		const FVector& HitDirection, AActor* Causer, AController* InstigatorController);

	/** True when both actors are on the same side (two zombies, or the same actor). */
	UFUNCTION(BlueprintPure, Category = "Combat")
	static bool AreFriendly(const AActor* A, const AActor* B);

	/** Tints a mesh that uses /Engine/BasicShapes/BasicShapeMaterial (prototype art). */
	static UMaterialInstanceDynamic* TintMesh(UMeshComponent* Mesh, const FLinearColor& Color, int32 MaterialIndex = 0);

	/** Tints material slot i with SlotColors[i] (slots past the end keep the last colour). Empty: Fallback on slot 0. */
	static void TintMeshSlots(UMeshComponent* Mesh, const TArray<FLinearColor>& SlotColors, const FLinearColor& Fallback);
};
