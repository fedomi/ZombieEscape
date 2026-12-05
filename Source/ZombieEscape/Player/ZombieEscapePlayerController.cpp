// Copyright Epic Games, Inc. All Rights Reserved.

#include "Player/ZombieEscapePlayerController.h"

#include "Core/ZombieEscapeGameMode.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "Levels/DungeonGenerator.h"
#include "TimerManager.h"
#include "Blueprint/UserWidget.h"
#include "UI/ZombieEscapeHUD.h"
#include "UObject/ConstructorHelpers.h"
#include "ZombieEscape.h"

AZombieEscapePlayerController::AZombieEscapePlayerController()
{
	bShowMouseCursor = false;

	static ConstructorHelpers::FObjectFinder<UInputMappingContext> MappingContextAsset(TEXT("/Game/Core/Input/IMC_Default.IMC_Default"));
	static ConstructorHelpers::FObjectFinder<UInputAction> RestartActionAsset(TEXT("/Game/Core/Input/IA_Restart.IA_Restart"));
	static ConstructorHelpers::FObjectFinder<UInputAction> PauseActionAsset(TEXT("/Game/Core/Input/IA_Pause.IA_Pause"));
	DefaultMappingContext = MappingContextAsset.Object;
	RestartAction = RestartActionAsset.Object;
	PauseAction = PauseActionAsset.Object;
}

void AZombieEscapePlayerController::BeginPlay()
{
	Super::BeginPlay();

	SetInputMode(FInputModeGameOnly());

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		if (DefaultMappingContext)
		{
			Subsystem->AddMappingContext(DefaultMappingContext, 0);
		}
		else
		{
			UE_LOG(LogZombieEscape, Error, TEXT("DefaultMappingContext missing: run Tools/Python/setup_project_assets.py."));
		}
	}
}

void AZombieEscapePlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent))
	{
		if (RestartAction)
		{
			EnhancedInput->BindAction(RestartAction, ETriggerEvent::Started, this, &AZombieEscapePlayerController::OnRestartPressed);
		}
		if (PauseAction)
		{
			// IA_Pause has bTriggerWhenPaused, so the same key also closes the menu.
			EnhancedInput->BindAction(PauseAction, ETriggerEvent::Started, this, &AZombieEscapePlayerController::OnPausePressed);
		}
	}
	else
	{
		UE_LOG(LogZombieEscape, Error, TEXT("'%s' needs an EnhancedInputComponent (check DefaultInput.ini)."), *GetNameSafe(this));
	}
}

AZombieEscapeHUD* AZombieEscapePlayerController::GetGameHUD() const
{
	return Cast<AZombieEscapeHUD>(GetHUD());
}

void AZombieEscapePlayerController::ApplyMenuInputMode(UUserWidget* FocusWidget)
{
	if (FocusWidget != nullptr)
	{
		// The menu focuses its first button itself (the user widget root is not focusable).
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		SetInputMode(Mode);
		bShowMouseCursor = true;
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
		bShowMouseCursor = false;
	}
}

void AZombieEscapePlayerController::OnPausePressed()
{
	if (bWaitingForRestart)
	{
		return;
	}
	SetGamePausedWithMenu(!IsPaused());
}

void AZombieEscapePlayerController::SetGamePausedWithMenu(bool bPaused)
{
	if (bWaitingForRestart && bPaused)
	{
		return;
	}
	SetPause(bPaused);

	AZombieEscapeHUD* GameHUD = GetGameHUD();
	UUserWidget* Menu = GameHUD ? GameHUD->ShowPauseMenu(bPaused) : nullptr;
	ApplyMenuInputMode(bPaused ? Menu : nullptr);
}

void AZombieEscapePlayerController::NotifyPlayerDied()
{
	bWaitingForRestart = true;
	DeathTime = GetWorld()->GetTimeSeconds();
	ScheduleEndScreen();
}

void AZombieEscapePlayerController::NotifyRunWon()
{
	bRunWon = true;
	bWaitingForRestart = true;
	DeathTime = GetWorld()->GetTimeSeconds();
	if (APawn* ControlledPawn = GetPawn())
	{
		ControlledPawn->DisableInput(this);
	}
	ScheduleEndScreen();
}

void AZombieEscapePlayerController::ScheduleEndScreen()
{
	if (IsPaused())
	{
		SetGamePausedWithMenu(false);
	}
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		const AZombieEscapeGameMode* GameMode = GetWorld()->GetAuthGameMode<AZombieEscapeGameMode>();
		FRunSummary Summary = GameMode ? GameMode->GetRunSummary() : FRunSummary();
		Summary.bWon = bRunWon;
		if (AZombieEscapeHUD* GameHUD = GetGameHUD())
		{
			ApplyMenuInputMode(GameHUD->ShowEndScreen(Summary));
		}
	}), FMath::Max(0.1f, RestartInputDelay), false);
}

void AZombieEscapePlayerController::DungeonSeed(int32 Seed)
{
	for (TActorIterator<ADungeonGenerator> It(GetWorld()); It; ++It)
	{
		It->RestartWithSeed(Seed);
		return;
	}
	UE_LOG(LogZombieEscape, Warning, TEXT("DungeonSeed: no DungeonGenerator in this map."));
}

void AZombieEscapePlayerController::DungeonStartLevel(int32 Level)
{
	for (TActorIterator<ADungeonGenerator> It(GetWorld()); It; ++It)
	{
		It->StartLevel(Level);
		return;
	}
}

void AZombieEscapePlayerController::DungeonNextLevel()
{
	for (TActorIterator<ADungeonGenerator> It(GetWorld()); It; ++It)
	{
		It->AdvanceToNextLevel();
		return;
	}
	UE_LOG(LogZombieEscape, Warning, TEXT("DungeonNextLevel: no DungeonGenerator in this map."));
}

void AZombieEscapePlayerController::DungeonGotoRoom(const FString& RoomType)
{
	const int64 Value = StaticEnum<EDungeonRoomType>()->GetValueByNameString(RoomType);
	if (Value == INDEX_NONE)
	{
		UE_LOG(LogZombieEscape, Warning, TEXT("DungeonGotoRoom: unknown room type '%s'."), *RoomType);
		return;
	}
	for (TActorIterator<ADungeonGenerator> It(GetWorld()); It; ++It)
	{
		if (!It->TeleportPlayerToRoom(EDungeonRoomType(Value)))
		{
			UE_LOG(LogZombieEscape, Warning, TEXT("DungeonGotoRoom: no '%s' room in this level."), *RoomType);
		}
		return;
	}
}

bool AZombieEscapePlayerController::CanRestart() const
{
	return bWaitingForRestart && GetWorld()->GetTimeSeconds() - DeathTime >= RestartInputDelay;
}

void AZombieEscapePlayerController::OnRestartPressed()
{
	if (!CanRestart())
	{
		return;
	}

	if (AZombieEscapeGameMode* GameMode = GetWorld()->GetAuthGameMode<AZombieEscapeGameMode>())
	{
		GameMode->RestartRun();
	}
}
