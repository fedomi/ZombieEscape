// Copyright Epic Games, Inc. All Rights Reserved.

#include "ZombieEscapePlayerController.h"
#include "GameFramework/Pawn.h"
#include "Blueprint/AIBlueprintHelperLibrary.h"
#include "NiagaraSystem.h"
#include "NiagaraFunctionLibrary.h"
#include "ZombieEscapeCharacter.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY(LogTemplateCharacter);

AZombieEscapePlayerController::AZombieEscapePlayerController()
{
	bShowMouseCursor = true;
	DefaultMouseCursor = EMouseCursor::Default;
	CachedDestination = FVector::ZeroVector;
	FollowTime = 0.f;
	MoveForwardAxisName = TEXT("MoveForward");
	MoveRightAxisName = TEXT("MoveRight");
	NextAllowedFireTime = 0.f;
}

void AZombieEscapePlayerController::BeginPlay()
{
	// Call the base class  
	Super::BeginPlay();

	//Add Input Mapping Context
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Subsystem->AddMappingContext(DefaultMappingContext, 0);
	}
}

void AZombieEscapePlayerController::SetupInputComponent()
{
	// set up gameplay key bindings
	Super::SetupInputComponent();

	InputComponent->BindAxis(MoveForwardAxisName, this, &AZombieEscapePlayerController::MoveForward);
	InputComponent->BindAxis(MoveRightAxisName, this, &AZombieEscapePlayerController::MoveRight);

	InputComponent->BindKey(EKeys::Up, IE_Pressed, this, &AZombieEscapePlayerController::StartFireUp);
	InputComponent->BindKey(EKeys::Up, IE_Released, this, &AZombieEscapePlayerController::StopFireUp);
	InputComponent->BindKey(EKeys::Down, IE_Pressed, this, &AZombieEscapePlayerController::StartFireDown);
	InputComponent->BindKey(EKeys::Down, IE_Released, this, &AZombieEscapePlayerController::StopFireDown);
	InputComponent->BindKey(EKeys::Left, IE_Pressed, this, &AZombieEscapePlayerController::StartFireLeft);
	InputComponent->BindKey(EKeys::Left, IE_Released, this, &AZombieEscapePlayerController::StopFireLeft);
	InputComponent->BindKey(EKeys::Right, IE_Pressed, this, &AZombieEscapePlayerController::StartFireRight);
	InputComponent->BindKey(EKeys::Right, IE_Released, this, &AZombieEscapePlayerController::StopFireRight);

	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(InputComponent))
	{
		// Setup mouse input events
		EnhancedInputComponent->BindAction(SetDestinationClickAction, ETriggerEvent::Started, this, &AZombieEscapePlayerController::OnInputStarted);
		EnhancedInputComponent->BindAction(SetDestinationClickAction, ETriggerEvent::Triggered, this, &AZombieEscapePlayerController::OnSetDestinationTriggered);
		EnhancedInputComponent->BindAction(SetDestinationClickAction, ETriggerEvent::Completed, this, &AZombieEscapePlayerController::OnSetDestinationReleased);
		EnhancedInputComponent->BindAction(SetDestinationClickAction, ETriggerEvent::Canceled, this, &AZombieEscapePlayerController::OnSetDestinationReleased);

		// Setup touch input events
		EnhancedInputComponent->BindAction(SetDestinationTouchAction, ETriggerEvent::Started, this, &AZombieEscapePlayerController::OnInputStarted);
		EnhancedInputComponent->BindAction(SetDestinationTouchAction, ETriggerEvent::Triggered, this, &AZombieEscapePlayerController::OnTouchTriggered);
		EnhancedInputComponent->BindAction(SetDestinationTouchAction, ETriggerEvent::Completed, this, &AZombieEscapePlayerController::OnTouchReleased);
		EnhancedInputComponent->BindAction(SetDestinationTouchAction, ETriggerEvent::Canceled, this, &AZombieEscapePlayerController::OnTouchReleased);
	}
	else
	{
		UE_LOG(LogTemplateCharacter, Error, TEXT("'%s' Failed to find an Enhanced Input Component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void AZombieEscapePlayerController::MoveForward(float Value)
{
	if (APawn* ControlledPawn = GetPawn())
	{
		if (Value != 0.0f)
		{
			ControlledPawn->AddMovementInput(FVector::ForwardVector, Value);
		}
	}
}

void AZombieEscapePlayerController::MoveRight(float Value)
{
	if (APawn* ControlledPawn = GetPawn())
	{
		if (Value != 0.0f)
		{
			ControlledPawn->AddMovementInput(FVector::RightVector, Value);
		}
	}
}

AZombieEscapeCharacter* AZombieEscapePlayerController::GetControlledCharacter() const
{
	return Cast<AZombieEscapeCharacter>(GetPawn());
}

float AZombieEscapePlayerController::GetShootDelay() const
{
	if (const AZombieEscapeCharacter* ControlledCharacter = GetControlledCharacter())
	{
		return FMath::Max(0.05f, ControlledCharacter->GetShootDelay());
	}

	return 0.25f;
}

bool AZombieEscapePlayerController::CanFire() const
{
	return GetWorld() != nullptr && GetWorld()->GetTimeSeconds() >= NextAllowedFireTime;
}

void AZombieEscapePlayerController::CommitFireCooldown()
{
	NextAllowedFireTime = GetWorld()->GetTimeSeconds() + GetShootDelay();
}

bool AZombieEscapePlayerController::IsFireTimerActive(const FTimerHandle& TimerHandle) const
{
	return GetWorldTimerManager().IsTimerActive(TimerHandle);
}

void AZombieEscapePlayerController::StartFireUp()
{
	if (IsFireTimerActive(FireUpTimerHandle))
	{
		return;
	}

	if (!CanFire())
	{
		return;
	}

	FireUpRepeated();
	GetWorldTimerManager().SetTimer(FireUpTimerHandle, this, &AZombieEscapePlayerController::FireUpRepeated, GetShootDelay(), true);
}

void AZombieEscapePlayerController::StartFireDown()
{
	if (IsFireTimerActive(FireDownTimerHandle))
	{
		return;
	}

	if (!CanFire())
	{
		return;
	}

	FireDownRepeated();
	GetWorldTimerManager().SetTimer(FireDownTimerHandle, this, &AZombieEscapePlayerController::FireDownRepeated, GetShootDelay(), true);
}

void AZombieEscapePlayerController::StartFireLeft()
{
	if (IsFireTimerActive(FireLeftTimerHandle))
	{
		return;
	}

	if (!CanFire())
	{
		return;
	}

	FireLeftRepeated();
	GetWorldTimerManager().SetTimer(FireLeftTimerHandle, this, &AZombieEscapePlayerController::FireLeftRepeated, GetShootDelay(), true);
}

void AZombieEscapePlayerController::StartFireRight()
{
	if (IsFireTimerActive(FireRightTimerHandle))
	{
		return;
	}

	if (!CanFire())
	{
		return;
	}

	FireRightRepeated();
	GetWorldTimerManager().SetTimer(FireRightTimerHandle, this, &AZombieEscapePlayerController::FireRightRepeated, GetShootDelay(), true);
}

void AZombieEscapePlayerController::StopFireUp()
{
	GetWorldTimerManager().ClearTimer(FireUpTimerHandle);
}

void AZombieEscapePlayerController::StopFireDown()
{
	GetWorldTimerManager().ClearTimer(FireDownTimerHandle);
}

void AZombieEscapePlayerController::StopFireLeft()
{
	GetWorldTimerManager().ClearTimer(FireLeftTimerHandle);
}

void AZombieEscapePlayerController::StopFireRight()
{
	GetWorldTimerManager().ClearTimer(FireRightTimerHandle);
}

void AZombieEscapePlayerController::FireUpRepeated()
{
	if (AZombieEscapeCharacter* ControlledCharacter = GetControlledCharacter())
	{
		ControlledCharacter->FireBullet(FVector::ForwardVector);
		CommitFireCooldown();
	}
}

void AZombieEscapePlayerController::FireDownRepeated()
{
	if (AZombieEscapeCharacter* ControlledCharacter = GetControlledCharacter())
	{
		ControlledCharacter->FireBullet(-FVector::ForwardVector);
		CommitFireCooldown();
	}
}

void AZombieEscapePlayerController::FireLeftRepeated()
{
	if (AZombieEscapeCharacter* ControlledCharacter = GetControlledCharacter())
	{
		ControlledCharacter->FireBullet(-FVector::RightVector);
		CommitFireCooldown();
	}
}

void AZombieEscapePlayerController::FireRightRepeated()
{
	if (AZombieEscapeCharacter* ControlledCharacter = GetControlledCharacter())
	{
		ControlledCharacter->FireBullet(FVector::RightVector);
		CommitFireCooldown();
	}
}

void AZombieEscapePlayerController::OnInputStarted()
{
	StopMovement();
}

// Triggered every frame when the input is held down
void AZombieEscapePlayerController::OnSetDestinationTriggered()
{
	// We flag that the input is being pressed
	FollowTime += GetWorld()->GetDeltaSeconds();
	
	// We look for the location in the world where the player has pressed the input
	FHitResult Hit;
	bool bHitSuccessful = false;
	if (bIsTouch)
	{
		bHitSuccessful = GetHitResultUnderFinger(ETouchIndex::Touch1, ECollisionChannel::ECC_Visibility, true, Hit);
	}
	else
	{
		bHitSuccessful = GetHitResultUnderCursor(ECollisionChannel::ECC_Visibility, true, Hit);
	}

	// If we hit a surface, cache the location
	if (bHitSuccessful)
	{
		CachedDestination = Hit.Location;
	}
	
	// Move towards mouse pointer or touch
	APawn* ControlledPawn = GetPawn();
	if (ControlledPawn != nullptr)
	{
		FVector WorldDirection = (CachedDestination - ControlledPawn->GetActorLocation()).GetSafeNormal();
		ControlledPawn->AddMovementInput(WorldDirection, 1.0, false);
	}
}

void AZombieEscapePlayerController::OnSetDestinationReleased()
{
	// If it was a short press
	if (FollowTime <= ShortPressThreshold)
	{
		// We move there and spawn some particles
		UAIBlueprintHelperLibrary::SimpleMoveToLocation(this, CachedDestination);
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, FXCursor, CachedDestination, FRotator::ZeroRotator, FVector(1.f, 1.f, 1.f), true, true, ENCPoolMethod::None, true);
	}

	FollowTime = 0.f;
}

// Triggered every frame when the input is held down
void AZombieEscapePlayerController::OnTouchTriggered()
{
	bIsTouch = true;
	OnSetDestinationTriggered();
}

void AZombieEscapePlayerController::OnTouchReleased()
{
	bIsTouch = false;
	OnSetDestinationReleased();
}
