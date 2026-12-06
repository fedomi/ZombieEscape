// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Core/ZombieEscapeGameInstance.h"
#include "GameFramework/HUD.h"
#include "ZombieEscapeHUD.generated.h"

class UZEGameHUDWidget;
class UZELevelTransitionWidget;
class UZEMenuWidget;
class UUserWidget;

/** Owns the UMG widgets of a gameplay map: in-game HUD, pause menu and end-of-run screen. */
UCLASS()
class ZOMBIEESCAPE_API AZombieEscapeHUD : public AHUD
{
	GENERATED_BODY()

public:
	/** Shows or hides the pause menu. Returns the menu when shown. */
	UUserWidget* ShowPauseMenu(bool bShow);

	/** Shows the death/victory screen with the run statistics. */
	UUserWidget* ShowEndScreen(const FRunSummary& Summary);

	/**
	 * Covers the screen (HUD included) with the black fade between levels and shows the next level's title:
	 * fade out, hold, fade in. The level must be swapped while the screen is black (after FadeOutTime).
	 */
	void PlayLevelTransition(const FText& Header, const FText& Title, float FadeOutTime, float HoldTime, float FadeInTime);

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UZEGameHUDWidget> GameHUDClass;

private:
	UPROPERTY(Transient) TObjectPtr<UZEGameHUDWidget> GameHUD;
	UPROPERTY(Transient) TObjectPtr<UZEMenuWidget> PauseMenu;
	UPROPERTY(Transient) TObjectPtr<UZEMenuWidget> EndScreen;
	UPROPERTY(Transient) TObjectPtr<UZELevelTransitionWidget> LevelTransition;
};
