// Copyright Epic Games, Inc. All Rights Reserved.

#include "ZombieEscapeEnemyBase.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/ConstructorHelpers.h"

AZombieEscapeEnemyBase::AZombieEscapeEnemyBase()
	: Health(100.f)
	, MovementSpeed(300.f)
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(34.f, 88.f);
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 640.f, 0.f);
	GetCharacterMovement()->bConstrainToPlane = true;
	GetCharacterMovement()->bSnapToPlaneAtStart = true;

	VisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisualMesh"));
	VisualMesh->SetupAttachment(RootComponent);
	VisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VisualMesh->SetRelativeLocation(FVector(0.f, 0.f, -40.f));
	VisualMesh->SetRelativeScale3D(FVector(0.75f, 0.75f, 1.0f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> EnemyMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (EnemyMesh.Succeeded())
	{
		VisualMesh->SetStaticMesh(EnemyMesh.Object);
	}
}

void AZombieEscapeEnemyBase::BeginPlay()
{
	Super::BeginPlay();
	GetCharacterMovement()->MaxWalkSpeed = MovementSpeed;
}