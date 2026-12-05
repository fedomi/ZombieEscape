// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "MainMenuGameMode.generated.h"

class UZEMenuWidget;

/** Game mode of /Game/Levels/L_MainMenu: no pawn, just the menu and its music. */
UCLASS()
class ZOMBIEESCAPE_API AMainMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMainMenuGameMode();

protected:
	virtual void StartPlay() override;
};

/** Shows the main menu and gives it keyboard/gamepad focus. */
UCLASS()
class ZOMBIEESCAPE_API AMainMenuPlayerController : public APlayerController
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UZEMenuWidget> Menu;
};
