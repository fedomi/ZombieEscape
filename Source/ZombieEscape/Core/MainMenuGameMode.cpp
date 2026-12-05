// Copyright Epic Games, Inc. All Rights Reserved.

#include "Core/MainMenuGameMode.h"

#include "Core/GameFeedback.h"
#include "Core/ZombieEscapeGameInstance.h"
#include "UI/ZEWidgets.h"

AMainMenuGameMode::AMainMenuGameMode()
{
	DefaultPawnClass = nullptr;
	PlayerControllerClass = AMainMenuPlayerController::StaticClass();
	HUDClass = nullptr;
}

void AMainMenuGameMode::StartPlay()
{
	Super::StartPlay();

	if (UZombieEscapeGameInstance* GameInstance = GetGameInstance<UZombieEscapeGameInstance>())
	{
		if (const UGameFeedbackData* Feedback = GameInstance->GetFeedbackData())
		{
			GameInstance->PlayMusic(Feedback->MenuMusic);
		}
	}
}

void AMainMenuPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalController())
	{
		return;
	}

	FText Body = NSLOCTEXT("Menu", "Tagline", "Cinco niveles. Cinco jefes. Una sola vida.");
	if (const UZombieEscapeGameInstance* GameInstance = GetGameInstance<UZombieEscapeGameInstance>())
	{
		const FRunSummary& Last = GameInstance->LastRun;
		if (Last.Kills > 0 || Last.LevelReached > 1)
		{
			Body = FText::Format(NSLOCTEXT("Menu", "LastRun", "{0}\n\nUltima partida: nivel {1}, {2} zombies abatidos{3}"),
				Body, FText::AsNumber(Last.LevelReached), FText::AsNumber(Last.Kills),
				Last.bWon ? NSLOCTEXT("Menu", "LastWon", " - escapaste") : FText::GetEmpty());
		}
	}

	Menu = CreateWidget<UZEMenuWidget>(this, UZEMenuWidget::StaticClass());
	Menu->Setup(NSLOCTEXT("Menu", "GameTitle", "LAST DESCENT"), Body, FLinearColor(0.85f, 0.12f, 0.08f), {
		{ NSLOCTEXT("Menu", "Play", "Jugar"), EZEMenuAction::NewRun },
		{ NSLOCTEXT("Menu", "Quit", "Salir del juego"), EZEMenuAction::Quit }
	}, 0.92f);
	Menu->AddToViewport();

	// The menu focuses its first button itself (the user widget root is not focusable).
	FInputModeUIOnly Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
	bShowMouseCursor = true;
}
