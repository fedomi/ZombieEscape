// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ZombieEscapeGameMode.generated.h"

class AZombieEscapeEnemyBase;

UCLASS(minimalapi)
class AZombieEscapeGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AZombieEscapeGameMode();

protected:
	virtual void StartPlay() override;

private:
	UPROPERTY(EditDefaultsOnly, Category = Enemies)
	TSubclassOf<AZombieEscapeEnemyBase> TestEnemyClass;
};



