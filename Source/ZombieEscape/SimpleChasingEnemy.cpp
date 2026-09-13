// Copyright Epic Games, Inc. All Rights Reserved.

#include "SimpleChasingEnemy.h"

#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "Kismet/GameplayStatics.h"

ASimpleChasingEnemy::ASimpleChasingEnemy()
	: ContactDamage(10.f)
	, ContactDamageInterval(0.5f)
	, NextContactDamageTime(0.f)
{
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
}

void ASimpleChasingEnemy::BeginPlay()
{
	Super::BeginPlay();

	SpawnDefaultController();
	GetCapsuleComponent()->OnComponentBeginOverlap.AddDynamic(this, &ASimpleChasingEnemy::OnContactBegin);
	GetCapsuleComponent()->OnComponentEndOverlap.AddDynamic(this, &ASimpleChasingEnemy::OnContactEnd);
}

void ASimpleChasingEnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	ChasePlayer();
	TryDealContactDamage();
}

void ASimpleChasingEnemy::OnContactBegin(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	AActor* PlayerActor = UGameplayStatics::GetPlayerPawn(this, 0);
	if (OtherActor != nullptr && OtherActor == PlayerActor)
	{
		ContactTarget = OtherActor;
		TryDealContactDamage();
	}
}

void ASimpleChasingEnemy::OnContactEnd(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (ContactTarget.Get() == OtherActor)
	{
		ContactTarget = nullptr;
	}
}

void ASimpleChasingEnemy::ChasePlayer()
{
	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);
	AAIController* EnemyController = Cast<AAIController>(GetController());
	if (PlayerPawn != nullptr && EnemyController != nullptr)
	{
		EnemyController->MoveToActor(PlayerPawn, 75.f);
	}
}

void ASimpleChasingEnemy::TryDealContactDamage()
{
	AActor* TargetActor = ContactTarget.Get();
	if (TargetActor == nullptr)
	{
		return;
	}

	const float WorldTime = GetWorld()->GetTimeSeconds();
	if (WorldTime < NextContactDamageTime)
	{
		return;
	}

	UGameplayStatics::ApplyDamage(TargetActor, ContactDamage, GetController(), this, nullptr);
	UE_LOG(LogTemp, Log, TEXT("%s dealt %.2f contact damage to %s"), *GetName(), ContactDamage, *TargetActor->GetName());
	NextContactDamageTime = WorldTime + FMath::Max(0.05f, ContactDamageInterval);
}