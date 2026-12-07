// Copyright Epic Games, Inc. All Rights Reserved.

#include "Weapons/ZombieEscapeProjectile.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/CombatLibrary.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AZombieEscapeProjectile::AZombieEscapeProjectile()
{
	PrimaryActorTick.bCanEverTick = true;

	CollisionComponent = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionComponent"));
	CollisionComponent->InitSphereRadius(12.f);
	CollisionComponent->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CollisionComponent->SetCollisionObjectType(ECC_WorldDynamic);
	CollisionComponent->SetCollisionResponseToAllChannels(ECR_Block);
	// Ignore other projectiles, pickups and trigger volumes: only walls and pawns stop a shot.
	CollisionComponent->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Ignore);
	CollisionComponent->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	CollisionComponent->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	CollisionComponent->SetCanEverAffectNavigation(false);
	RootComponent = CollisionComponent;

	VisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisualMesh"));
	VisualMesh->SetupAttachment(RootComponent);
	VisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VisualMesh->SetCastShadow(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded())
	{
		VisualMesh->SetStaticMesh(SphereMesh.Object);
		VisualMesh->SetRelativeScale3D(FVector(0.15f));
	}

	// Created by Tools/Python/setup_coin_material.py.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GlowMat(TEXT("/Game/Art/Materials/M_CoinGlow.M_CoinGlow"));
	GlowShotMaterial = GlowMat.Object;

	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	ProjectileMovement->InitialSpeed = 1500.f;
	ProjectileMovement->MaxSpeed = 1500.f;
	ProjectileMovement->ProjectileGravityScale = 0.f;
	ProjectileMovement->bRotationFollowsVelocity = true;
	ProjectileMovement->bShouldBounce = false;

	CollisionComponent->OnComponentHit.AddDynamic(this, &AZombieEscapeProjectile::OnProjectileHit);
}

void AZombieEscapeProjectile::BeginPlay()
{
	Super::BeginPlay();
	StartLocation = GetActorLocation();

	if (AActor* OwnerActor = GetOwner())
	{
		CollisionComponent->IgnoreActorWhenMoving(OwnerActor, true);
	}
}

void AZombieEscapeProjectile::Launch(const FVector& Direction, const FProjectileParams& InParams)
{
	Params = InParams;
	StartLocation = GetActorLocation();

	CollisionComponent->SetSphereRadius(FMath::Max(1.f, Params.Radius));
	ApplyVisuals();

	const FVector FlatDirection = Direction.GetSafeNormal2D();
	if (!FlatDirection.IsNearlyZero())
	{
		ProjectileMovement->InitialSpeed = Params.Speed;
		ProjectileMovement->MaxSpeed = Params.Speed;
		ProjectileMovement->Velocity = FlatDirection * Params.Speed;
		SetActorRotation(FlatDirection.Rotation());
	}
}

void AZombieEscapeProjectile::ApplyVisuals()
{
	VisualMesh->SetRelativeScale3D(FVector(FMath::Max(1.f, Params.Radius) / 60.f));
	if (Params.bGlow && GlowShotMaterial != nullptr)
	{
		VisualMesh->SetMaterial(0, GlowShotMaterial);
	}
	UCombatLibrary::TintMesh(VisualMesh, Params.Color);
}

float AZombieEscapeProjectile::GetTravelFraction() const
{
	return Params.Range > 0.f ? FMath::Clamp(FVector::Dist2D(StartLocation, GetActorLocation()) / Params.Range, 0.f, 1.f) : 1.f;
}

void AZombieEscapeProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (FVector::DistSquared2D(StartLocation, GetActorLocation()) >= FMath::Square(Params.Range))
	{
		Destroy();
	}
}

void AZombieEscapeProjectile::OnProjectileHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	if (bHasHit || OtherActor == nullptr || OtherActor == this || OtherActor == GetOwner())
	{
		return;
	}
	bHasHit = true;

	APawn* InstigatorPawn = GetInstigator();
	AController* InstigatorController = InstigatorPawn ? InstigatorPawn->GetController() : nullptr;
	UCombatLibrary::ApplyHit(OtherActor, Params.Damage, Params.Effects, ProjectileMovement->Velocity.GetSafeNormal2D(),
		this, InstigatorController);

	Destroy();
}
