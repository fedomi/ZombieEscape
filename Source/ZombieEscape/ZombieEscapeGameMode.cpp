// Copyright Epic Games, Inc. All Rights Reserved.

#include "ZombieEscapeGameMode.h"
#include "SimpleChasingEnemy.h"
#include "ZombieEscapePlayerController.h"
#include "ZombieEscapeCharacter.h"
#include "ZombieEscapeEnemyBase.h"
#include "Kismet/GameplayStatics.h"

AZombieEscapeGameMode::AZombieEscapeGameMode()
{
	// use our custom PlayerController class
	PlayerControllerClass = AZombieEscapePlayerController::StaticClass();
	DefaultPawnClass = AZombieEscapeCharacter::StaticClass();
	TestEnemyClass = ASimpleChasingEnemy::StaticClass();
}

void AZombieEscapeGameMode::StartPlay()
{
	Super::StartPlay();

	if (TestEnemyClass == nullptr)
	{
		return;
	}

	FVector SpawnLocation(500.f, 0.f, 100.f);
	if (APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		SpawnLocation = PlayerPawn->GetActorLocation() + FVector(500.f, 0.f, 0.f);
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	GetWorld()->SpawnActor<AZombieEscapeEnemyBase>(TestEnemyClass, SpawnLocation, FRotator::ZeroRotator, SpawnParameters);
}