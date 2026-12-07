// Copyright Epic Games, Inc. All Rights Reserved.

#include "Weapons/Dynamite.h"

#include "Components/StaticMeshComponent.h"
#include "Core/CombatLibrary.h"
#include "Core/GameFeedback.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Player/CameraFeedbackComponent.h"
#include "Player/ZombieEscapeCharacter.h"
#include "UObject/ConstructorHelpers.h"
#include "Weapons/StatusEffectComponent.h"

ADynamite::ADynamite()
{
	PrimaryActorTick.bCanEverTick = true;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);

	Spark = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Spark"));
	Spark->SetupAttachment(Mesh);
	Spark->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Spark->SetCanEverAffectNavigation(false);
	Spark->SetCastShadow(false);

	// Blender model (Tools/Blender/build_item_models.py, imported by Tools/Python/setup_item_meshes.py):
	// 27 cm bundle of three sticks along X, pivot in the centre. Falls back to a red cylinder.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> DynamiteMesh(TEXT("/Game/Art/Dynamite/SM_Dynamite.SM_Dynamite"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (DynamiteMesh.Succeeded())
	{
		Mesh->SetStaticMesh(DynamiteMesh.Object);
	}
	else if (CylinderMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CylinderMesh.Object);
	}
	Spark->SetStaticMesh(SphereMesh.Object);

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> LitMaterial(TEXT("/Game/Art/Materials/M_RoomFloor.M_RoomFloor"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GlowMaterial(TEXT("/Game/Art/Materials/M_CoinGlow.M_CoinGlow"));
	ModelMaterial = LitMaterial.Object;
	SparkMaterial = GlowMaterial.Object;

	SlotColors = {
		FLinearColor(0.85f, 0.08f, 0.05f),
		FLinearColor(0.1f, 0.08f, 0.07f),
		FLinearColor(0.85f, 0.8f, 0.65f),
		FLinearColor(1.f, 0.6f, 0.1f)
	};
}

void ADynamite::BeginPlay()
{
	Super::BeginPlay();

	ExplodeTime = GetWorld()->GetTimeSeconds() + FuseTime;

	const bool bModel = Mesh->GetNumMaterials() > 1;
	if (bModel)
	{
		// Lying on the floor: the actor stands on it, the mesh pivot is in the centre of its bounds.
		const FBox Bounds = Mesh->GetStaticMesh()->GetBoundingBox();
		Mesh->SetRelativeScale3D(FVector(ModelScale));
		Mesh->SetRelativeLocation(FVector(0.f, 0.f, -Bounds.Min.Z * ModelScale));
		if (ModelMaterial != nullptr)
		{
			for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
			{
				Mesh->SetMaterial(Slot, ModelMaterial);
			}
		}
		UCombatLibrary::TintMeshSlots(Mesh, SlotColors, SlotColors.IsEmpty() ? FLinearColor::Red : SlotColors[0]);
		Spark->SetRelativeLocation(SparkOffset);
	}
	else
	{
		Mesh->SetRelativeScale3D(FVector(0.2f, 0.2f, 0.3f));
		Mesh->SetRelativeLocation(FVector(0.f, 0.f, 15.f));
		UCombatLibrary::TintMesh(Mesh, SlotColors.IsEmpty() ? FLinearColor::Red : SlotColors[0]);
		Spark->SetRelativeLocation(FVector(0.f, 0.f, 55.f));
	}

	if (SparkMaterial != nullptr)
	{
		Spark->SetMaterial(0, SparkMaterial);
	}
	UCombatLibrary::TintMesh(Spark, SparkColor);
	// Spark is attached to the scaled mesh: undo its scale so SparkSize is in world cm.
	Spark->SetWorldScale3D(FVector(SparkSize / 100.f));
}

void ADynamite::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bExploded)
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	if (Now >= ExplodeTime)
	{
		Explode();
		return;
	}

	// The spark flickers faster as the fuse burns down.
	const float Burnt = FuseTime > 0.f ? FMath::Clamp(1.f - float(ExplodeTime - Now) / FuseTime, 0.f, 1.f) : 1.f;
	SparkPhase += DeltaSeconds * FMath::Lerp(SparkFlickerRate.X, SparkFlickerRate.Y, Burnt) * UE_TWO_PI;
	const float Pulse = 0.75f + 0.35f * FMath::Sin(SparkPhase);
	Spark->SetWorldScale3D(FVector(SparkSize / 100.f * Pulse));
}

void ADynamite::Explode()
{
	bExploded = true;
	const FVector Origin = GetActorLocation() + FVector(0.f, 0.f, 50.f);

	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(DynamiteExplosion), false, this);
	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(Overlaps, Origin, FQuat::Identity, ObjectParams,
		FCollisionShape::MakeSphere(ExplosionRadius), QueryParams);

	FStatusEffectSpec Knockback;
	Knockback.EffectClass = UKnockbackStatusEffect::StaticClass();
	Knockback.Magnitude = ExplosionKnockback;
	const TArray<FStatusEffectSpec> Effects = { Knockback };

	// The dynamite itself is the causer and has no instigator, so nobody is friendly to it: zombies and the
	// player alike get hurt. Kills still count for the player (the owner) through its controller.
	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	AController* PlayerController = OwnerPawn != nullptr ? OwnerPawn->GetController() : nullptr;
	TSet<AActor*> Damaged;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Victim = Overlap.GetActor();
		if (Victim == nullptr || Damaged.Contains(Victim))
		{
			continue;
		}
		Damaged.Add(Victim);

		const float Distance = FVector::Dist2D(Origin, Victim->GetActorLocation());
		const float Falloff = FMath::GetMappedRangeValueClamped(FVector2D(0.f, ExplosionRadius),
			FVector2D(1.f, ExplosionEdgeDamageFraction), Distance);
		const FVector Direction = (Victim->GetActorLocation() - Origin).GetSafeNormal2D();
		UCombatLibrary::ApplyHit(Victim, ExplosionDamage * Falloff, Effects, Direction, this, PlayerController);
	}

	UGameFeedback::PlaySound(this, EFeedbackSound::Explosion, Origin);
	UGameFeedback::SpawnEffect(this, EFeedbackEffect::Explosion, GetActorLocation(), FRotator::ZeroRotator, ExplosionRadius / 300.f);
	if (const AZombieEscapeCharacter* Player = Cast<AZombieEscapeCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		const float Distance = FVector::Dist2D(Player->GetActorLocation(), Origin);
		const float ShakeRadius = ExplosionRadius * 4.f;
		if (Player->GetCameraFeedback() != nullptr && Distance < ShakeRadius)
		{
			Player->GetCameraFeedback()->AddTrauma(CameraTrauma * (1.f - Distance / ShakeRadius));
		}
	}

	Destroy();
}
