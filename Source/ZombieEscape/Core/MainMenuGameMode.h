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

public:
	AMainMenuPlayerController();

	/** Debug: opens the character selection screen as if "Jugar" had been pressed, showing model Index. */
	UFUNCTION(Exec)
	void ShowCharacterSelect(int32 Index = 0);

	/** Debug: saves a screenshot (Saved/Screenshots) after Delay seconds. */
	UFUNCTION(Exec)
	void ScreenshotIn(float Delay);

protected:
	virtual void BeginPlay() override;

	/** Pictures behind the main menu: one is picked at random each time the game starts (Tools/Python/setup_ui_textures.py). */
	UPROPERTY(EditDefaultsOnly, Category = "Menu")
	TArray<TObjectPtr<class UTexture2D>> BackgroundImages;

	/** Darkening over the picture so the title and buttons stay readable (0 = picture as is). */
	UPROPERTY(EditDefaultsOnly, Category = "Menu", meta = (ClampMin = "0", ClampMax = "1"))
	float BackgroundDarkening = 0.45f;

private:
	UPROPERTY(Transient)
	TObjectPtr<UZEMenuWidget> Menu;
};
