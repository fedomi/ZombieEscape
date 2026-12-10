// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/ZombieEscapeHUD.h"

#include "Blueprint/UserWidget.h"
#include "EngineUtils.h"
#include "Levels/DungeonGenerator.h"
#include "UI/ZEWidgets.h"

namespace
{
	FText FormatRunTime(float Seconds)
	{
		const int32 Total = FMath::Max(0, FMath::FloorToInt(Seconds));
		return FText::FromString(FString::Printf(TEXT("%02d:%02d"), Total / 60, Total % 60));
	}
}

void AZombieEscapeHUD::BeginPlay()
{
	Super::BeginPlay();

	APlayerController* PC = GetOwningPlayerController();
	if (PC == nullptr || !PC->IsLocalController())
	{
		return;
	}

	TSubclassOf<UZEGameHUDWidget> Class = GameHUDClass ? GameHUDClass : TSubclassOf<UZEGameHUDWidget>(UZEGameHUDWidget::StaticClass());
	GameHUD = CreateWidget<UZEGameHUDWidget>(PC, Class);
	if (GameHUD != nullptr)
	{
		GameHUD->AddToViewport(0);
	}
}

UUserWidget* AZombieEscapeHUD::ShowPauseMenu(bool bShow)
{
	if (!bShow)
	{
		if (PauseMenu != nullptr)
		{
			PauseMenu->RemoveFromParent();
			PauseMenu = nullptr;
		}
		return nullptr;
	}

	if (PauseMenu == nullptr)
	{
		// Current level under the title, e.g. "Nivel 2 de 5 - El Cementerio".
		FText LevelText;
		for (TActorIterator<ADungeonGenerator> It(GetWorld()); It; ++It)
		{
			const FText Title = It->GetLevelTitle(It->GetCurrentLevel());
			LevelText = FText::Format(NSLOCTEXT("Menu", "PausedLevel", "Nivel {0} de {1}"), FText::AsNumber(It->GetCurrentLevel()),
				FText::AsNumber(It->GetMaxLevels()));
			if (!Title.IsEmpty())
			{
				LevelText = FText::Format(NSLOCTEXT("Menu", "PausedLevelTitle", "{0}  -  {1}"), LevelText, Title);
			}
			break;
		}
		PauseMenu = CreateWidget<UZEMenuWidget>(GetOwningPlayerController(), UZEMenuWidget::StaticClass());
		PauseMenu->Setup(NSLOCTEXT("Menu", "Paused", "PAUSA"), LevelText, FLinearColor::White, {
			{ NSLOCTEXT("Menu", "Resume", "Continuar"), EZEMenuAction::Resume },
			{ NSLOCTEXT("Menu", "Restart", "Reiniciar partida"), EZEMenuAction::Restart },
			{ NSLOCTEXT("Menu", "Options", "Opciones"), EZEMenuAction::Options },
			{ NSLOCTEXT("Menu", "MainMenu", "Menu principal"), EZEMenuAction::MainMenu },
			{ NSLOCTEXT("Menu", "Quit", "Salir del juego"), EZEMenuAction::Quit }
		}, 0.6f);
		PauseMenu->AddToViewport(10);
	}
	return PauseMenu;
}

UUserWidget* AZombieEscapeHUD::ShowEndScreen(const FRunSummary& Summary)
{
	if (EndScreen != nullptr)
	{
		return EndScreen;
	}

	const FText Title = Summary.bWon ? NSLOCTEXT("Menu", "Won", "HAS ESCAPADO") : NSLOCTEXT("Menu", "Died", "HAS MUERTO");
	const FLinearColor TitleColor = Summary.bWon ? FLinearColor(0.3f, 0.95f, 0.4f) : FLinearColor(0.9f, 0.1f, 0.1f);

	FFormatNamedArguments Args;
	Args.Add(TEXT("Level"), Summary.LevelReached);
	Args.Add(TEXT("Time"), FormatRunTime(Summary.TimeSeconds));
	Args.Add(TEXT("Kills"), Summary.Kills);
	Args.Add(TEXT("Coins"), Summary.CoinsCollected);
	Args.Add(TEXT("Items"), Summary.ItemsCollected);
	Args.Add(TEXT("Seed"), FText::AsNumber(Summary.Seed, &FNumberFormattingOptions::DefaultNoGrouping()));
	const FText Body = FText::Format(NSLOCTEXT("Menu", "Summary",
		"Nivel alcanzado: {Level}     Tiempo: {Time}\nZombies abatidos: {Kills}     Monedas: {Coins}     Objetos: {Items}\nSemilla: {Seed}"), Args);

	EndScreen = CreateWidget<UZEMenuWidget>(GetOwningPlayerController(), UZEMenuWidget::StaticClass());
	EndScreen->Setup(Title, Body, TitleColor, {
		{ NSLOCTEXT("Menu", "NewRun", "Nueva partida"), EZEMenuAction::Restart },
		{ NSLOCTEXT("Menu", "MainMenu", "Menu principal"), EZEMenuAction::MainMenu },
		{ NSLOCTEXT("Menu", "Quit", "Salir del juego"), EZEMenuAction::Quit }
	}, 0.7f);
	EndScreen->AddToViewport(20);
	return EndScreen;
}

void AZombieEscapeHUD::PlayLevelTransition(const FText& Header, const FText& Title, float FadeOutTime, float HoldTime, float FadeInTime)
{
	if (LevelTransition != nullptr)
	{
		LevelTransition->RemoveFromParent();
	}
	LevelTransition = CreateWidget<UZELevelTransitionWidget>(GetOwningPlayerController(), UZELevelTransitionWidget::StaticClass());
	if (LevelTransition != nullptr)
	{
		LevelTransition->Setup(Header, Title, FadeOutTime, HoldTime, FadeInTime);
		// Above the game HUD (0), below the pause menu (10) and the end screen (20).
		LevelTransition->AddToViewport(5);
	}
}