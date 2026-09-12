// Copyright Epic Games, Inc. All Rights Reserved.

#include "ZombieEscapeProjectile.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "UObject/ConstructorHelpers.h"

AZombieEscapeProjectile::AZombieEscapeProjectile()
	: TravelRange(1200.f)
{
	PrimaryActorTick.bCanEverTick = true;

	CollisionComponent = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionComponent"));
	CollisionComponent->InitSphereRadius(12.f);
	CollisionComponent->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CollisionComponent->SetCollisionObjectType(ECC_WorldDynamic);
	CollisionComponent->SetCollisionResponseToAllChannels(ECR_Block);
	CollisionComponent->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	RootComponent = CollisionComponent;

	VisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisualMesh"));
	VisualMesh->SetupAttachment(RootComponent);
	VisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded())
	{
		VisualMesh->SetStaticMesh(SphereMesh.Object);
		VisualMesh->SetWorldScale3D(FVector(0.15f));
	}

	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	ProjectileMovement->InitialSpeed = 1800.f;
	ProjectileMovement->MaxSpeed = 1800.f;
	ProjectileMovement->bRotationFollowsVelocity = true;
	ProjectileMovement->bShouldBounce = false;

	CollisionComponent->OnComponentHit.AddDynamic(this, &AZombieEscapeProjectile::OnProjectileHit);
}

void AZombieEscapeProjectile::BeginPlay()
{
	Super::BeginPlay();
	StartLocation = GetActorLocation();
}

void AZombieEscapeProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (FVector::DistSquared(StartLocation, GetActorLocation()) >= FMath::Square(TravelRange))
	{
		Destroy();
	}
}
void AZombieEscapeProjectile::SetRange(float InRange)
{
	TravelRange = FMath::Max(0.f, InRange);
}

void AZombieEscapeProjectile::SetDirection(const FVector& InDirection)
{
	if (!InDirection.IsNearlyZero())
	{
		ProjectileMovement->Velocity = InDirection.GetSafeNormal() * ProjectileMovement->InitialSpeed;
		SetActorRotation(ProjectileMovement->Velocity.Rotation());
	}
}

void AZombieEscapeProjectile::OnProjectileHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	if (OtherActor != nullptr && OtherActor != this && OtherActor != GetOwner())
	{
		Destroy();
	}
}
