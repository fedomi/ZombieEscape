// Copyright Epic Games, Inc. All Rights Reserved.

#include "Core/MainMenuGameMode.h"

#include "Core/GameFeedback.h"
#include "Core/ZombieEscapeGameInstance.h"
#include "Engine/Texture2D.h"
#include "TimerManager.h"
#include "UnrealClient.h"
#include "UI/ZEWidgets.h"
#include "UObject/ConstructorHelpers.h"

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

AMainMenuPlayerController::AMainMenuPlayerController()
{
	static ConstructorHelpers::FObjectFinder<UTexture2D> Background1(TEXT("/Game/UI/Textures/T_MenuBackground_1.T_MenuBackground_1"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> Background2(TEXT("/Game/UI/Textures/T_MenuBackground_2.T_MenuBackground_2"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> Background3(TEXT("/Game/UI/Textures/T_MenuBackground_3.T_MenuBackground_3"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> Background4(TEXT("/Game/UI/Textures/T_MenuBackground_4.T_MenuBackground_4"));
	for (UTexture2D* Image : { Background1.Object, Background2.Object, Background3.Object, Background4.Object })
	{
		if (Image != nullptr)
		{
			BackgroundImages.Add(Image);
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
	UTexture2D* Background = nullptr;
	if (UZombieEscapeGameInstance* GameInstance = GetGameInstance<UZombieEscapeGameInstance>())
	{
		const int32 Index = GameInstance->GetMenuBackgroundIndex(BackgroundImages.Num());
		Background = BackgroundImages.IsValidIndex(Index) ? BackgroundImages[Index].Get() : nullptr;
	}
	Menu->SetBackgroundImage(Background);
	Menu->Setup(NSLOCTEXT("Menu", "GameTitle", "LAST DESCENT"), Body, FLinearColor(0.85f, 0.12f, 0.08f), {
		{ NSLOCTEXT("Menu", "Play", "Jugar"), EZEMenuAction::ChooseCharacter },
		{ NSLOCTEXT("Menu", "Options", "Opciones"), EZEMenuAction::Options },
		{ NSLOCTEXT("Menu", "Quit", "Salir del juego"), EZEMenuAction::Quit }
	}, Background != nullptr ? BackgroundDarkening : 0.92f);
	Menu->AddToViewport();

	// The menu focuses its first button itself (the user widget root is not focusable).
	FInputModeUIOnly Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
	bShowMouseCursor = true;
}

void AMainMenuPlayerController::ShowCharacterSelect(int32 Index)
{
	if (UZombieEscapeGameInstance* GameInstance = GetGameInstance<UZombieEscapeGameInstance>())
	{
		GameInstance->SelectedPlayerModel = Index;
	}
	if (Menu != nullptr)
	{
		Menu->OpenCharacterSelect();
	}
}

void AMainMenuPlayerController::ScreenshotIn(float Delay)
{
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, []()
	{
		FScreenshotRequest::RequestScreenshot(true);
	}), FMath::Max(0.01f, Delay), false);
}
