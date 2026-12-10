// Copyright Epic Games, Inc. All Rights Reserved.

#include "Weapons/MeleeSwingTrail.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AMeleeSwingTrail::AMeleeSwingTrail()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	// Low-poly puffs: the engine's sphere at a few centimetres reads as a small round cloud.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	PuffMesh = Sphere.Object;
	// Unlit "Color" material created by Tools/Python/setup_coin_material.py.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Glow(TEXT("/Game/Art/Materials/M_CoinGlow.M_CoinGlow"));
	PuffMaterial = Glow.Object;
}

void AMeleeSwingTrail::Start(const FVector& Direction, float Reach, float ArcAngle)
{
	const FVector Forward = Direction.GetSafeNormal2D();
	if (PuffMesh == nullptr || Forward.IsNearlyZero())
	{
		Destroy();
		return;
	}
	if (PuffMaterial != nullptr)
	{
		PuffInstance = UMaterialInstanceDynamic::Create(PuffMaterial, this);
		PuffInstance->SetVectorParameterValue(TEXT("Color"), PuffColor);
	}

	const float MeshSize = FMath::Max(PuffMesh->GetBoundingBox().GetSize().X, 1.f);
	const int32 Count = FMath::Max(2, PuffCount);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		// From the right edge (+ yaw turns right in Unreal) to the left one, as the bat swings.
		const float Yaw = ArcAngle * 0.5f - ArcAngle * Index / float(Count - 1);
		const FVector Out = Forward.RotateAngleAxis(Yaw, FVector::UpVector);
		FPuff& Puff = Puffs.AddDefaulted_GetRef();
		Puff.Start = Out * Reach * FMath::FRandRange(0.94f, 1.02f) + FVector(0.f, 0.f, Height + FMath::FRandRange(-6.f, 6.f));
		Puff.Drift = Out * PuffDrift + FVector(0.f, 0.f, PuffDrift * 0.4f);
		Puff.Delay = PuffInterval * Index;
		Puff.Size = FMath::FRandRange(PuffSize.X, PuffSize.Y) / MeshSize;

		UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(this);
		Component->SetStaticMesh(PuffMesh);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetCastShadow(false);
		Component->SetCanEverAffectNavigation(false);
		Component->SetupAttachment(RootComponent);
		Component->SetRelativeLocation(Puff.Start);
		Component->SetRelativeScale3D(FVector::ZeroVector);
		if (PuffInstance != nullptr)
		{
			Component->SetMaterial(0, PuffInstance);
		}
		Component->RegisterComponent();
		PuffComponents.Add(Component);
	}
}

void AMeleeSwingTrail::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Elapsed += DeltaSeconds;

	bool bAnyAlive = false;
	for (int32 Index = 0; Index < Puffs.Num(); ++Index)
	{
		const FPuff& Puff = Puffs[Index];
		const float Age = (Elapsed - Puff.Delay) / PuffLifetime;
		float Scale = 0.f;
		if (Age < 1.f)
		{
			bAnyAlive = true;
		}
		if (Age > 0.f && Age < 1.f)
		{
			// Pops up in the first fifth of its life, then shrinks away while drifting outwards.
			Scale = Age < 0.2f ? Age / 0.2f : 1.f - (Age - 0.2f) / 0.8f;
			PuffComponents[Index]->SetRelativeLocation(Puff.Start + Puff.Drift * Age);
		}
		PuffComponents[Index]->SetRelativeScale3D(FVector(Puff.Size * Scale));
	}
	if (!bAnyAlive)
	{
		Destroy();
	}
}
