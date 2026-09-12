// Copyright Epic Games, Inc. All Rights Reserved.

#include "ZombieEscapeGameMode.h"
#include "ZombieEscapePlayerController.h"
#include "ZombieEscapeCharacter.h"
#include "UObject/ConstructorHelpers.h"

AZombieEscapeGameMode::AZombieEscapeGameMode()
{
	// use our custom PlayerController class
	PlayerControllerClass = AZombieEscapePlayerController::StaticClass();
	DefaultPawnClass = AZombieEscapeCharacter::StaticClass();
}