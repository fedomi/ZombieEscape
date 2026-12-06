// Copyright Epic Games, Inc. All Rights Reserved.

#include "Weapons/FlameProjectile.h"

#include "Components/StaticMeshComponent.h"
#include "Core/CombatLibrary.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AFlameProjectile::AFlameProjectile()
{
	// Made in Blender (SourceArt/Flame) and imported by Tools/Python/setup_flame_projectile.py: head 50 cm in radius
	// like the engine sphere, pointing +X, tail trailing towards -X. Falls back to the base sphere.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> FlameMesh(TEXT("/Game/Art/Flame/SM_Flame.SM_Flame"));
	if (FlameMesh.Succeeded())
	{
		GetVisualMesh()->SetStaticMesh(FlameMesh.Object);
	}
	// Same unlit "Color" material as the coins (Tools/Python/setup_coin_material.py).
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GlowMaterial(TEXT("/Game/Art/Materials/M_CoinGlow.M_CoinGlow"));
	FlameMaterial = GlowMaterial.Object;
}

void AFlameProjectile::ApplyVisuals()
{
	UStaticMeshComponent* Mesh = GetVisualMesh();
	BaseScale = FMath::Max(1.f, GetParams().Radius) / 60.f;
	FlickerPhase = FMath::FRandRange(0.f, 2.f * PI);
	Mesh->SetRelativeRotation(FRotator(0.f, 0.f, FMath::FRandRange(0.f, 360.f)));
	if (FlameMaterial != nullptr)
	{
		for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
		{
			Mesh->SetMaterial(Slot, FlameMaterial);
		}
	}
	UCombatLibrary::TintMesh(Mesh, OuterColor, 0);
	if (Mesh->GetNumMaterials() > 1)
	{
		UCombatLibrary::TintMesh(Mesh, CoreColor, 1);
	}
	UpdateScale();
}

void AFlameProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsActorBeingDestroyed())
	{
		return;
	}
	FlickerPhase += FlickerSpeed * DeltaSeconds;
	GetVisualMesh()->AddRelativeRotation(FRotator(0.f, 0.f, RollSpeed * DeltaSeconds));
	UpdateScale();
}

void AFlameProjectile::UpdateScale()
{
	const float Growth = FMath::Lerp(StartScale, EndScale, GetTravelFraction());
	const float Flicker = 1.f + FlickerAmount * FMath::Sin(FlickerPhase);
	GetVisualMesh()->SetRelativeScale3D(FVector(BaseScale * Growth * Flicker));
}
