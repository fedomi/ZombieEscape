// Copyright Epic Games, Inc. All Rights Reserved.

#include "Levels/LevelExitPortal.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/CombatLibrary.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Levels/DungeonGenerator.h"
#include "Player/ZombieEscapeCharacter.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

ALevelExitPortal::ALevelExitPortal()
{
	PrimaryActorTick.bCanEverTick = false;

	Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("Trigger"));
	Trigger->InitSphereRadius(110.f);
	Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Trigger->SetCollisionObjectType(ECC_WorldDynamic);
	Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	Trigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Trigger->SetGenerateOverlapEvents(true);
	Trigger->SetCanEverAffectNavigation(false);
	RootComponent = Trigger;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetRelativeScale3D(FVector(2.f, 2.f, 0.05f));
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, -45.f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CylinderMesh.Object);
	}
}

void ALevelExitPortal::SetGenerator(ADungeonGenerator* InGenerator)
{
	Generator = InGenerator;
}

void ALevelExitPortal::BeginPlay()
{
	Super::BeginPlay();

	UCombatLibrary::TintMesh(Mesh, FLinearColor(0.02f, 0.02f, 0.02f));
	ArmedTime = GetWorld()->GetTimeSeconds() + ArmDelay;
	Trigger->OnComponentBeginOverlap.AddDynamic(this, &ALevelExitPortal::OnPortalOverlap);

	// Re-check once armed in case the player is already standing on it.
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		TArray<AActor*> Overlapping;
		GetOverlappingActors(Overlapping, AZombieEscapeCharacter::StaticClass());
		if (Overlapping.Num() > 0)
		{
			OnPortalOverlap(Trigger, Overlapping[0], nullptr, 0, false, FHitResult());
		}
	}), ArmDelay + 0.05f, false);
}

void ALevelExitPortal::OnPortalOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	const AZombieEscapeCharacter* Player = Cast<AZombieEscapeCharacter>(OtherActor);
	if (bUsed || Player == nullptr || Player->IsDead() || GetWorld()->GetTimeSeconds() < ArmedTime)
	{
		return;
	}

	if (ADungeonGenerator* Gen = Generator.Get())
	{
		bUsed = true;
		Gen->AdvanceToNextLevel();
	}
}
