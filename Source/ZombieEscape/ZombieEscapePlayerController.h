// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"
#include "GameFramework/PlayerController.h"
#include "ZombieEscapePlayerController.generated.h"

/** Forward declaration to improve compiling times */
class UNiagaraSystem;
class UInputMappingContext;
class UInputAction;
class AZombieEscapeCharacter;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

UCLASS()
class AZombieEscapePlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AZombieEscapePlayerController();

	/** Time Threshold to know if it was a short press */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = Input)
	float ShortPressThreshold;

	/** FX Class that we will spawn when clicking */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = Input)
	UNiagaraSystem* FXCursor;

	/** MappingContext */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category=Input, meta=(AllowPrivateAccess = "true"))
	UInputMappingContext* DefaultMappingContext;
	
	/** Jump Input Action */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category=Input, meta=(AllowPrivateAccess = "true"))
	UInputAction* SetDestinationClickAction;

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category=Input, meta=(AllowPrivateAccess = "true"))
	UInputAction* SetDestinationTouchAction;

	/** Move forward/backward axis name */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category=Input)
	FName MoveForwardAxisName;

	/** Move right/left axis name */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category=Input)
	FName MoveRightAxisName;

protected:
	/** True if the controlled character should navigate to the mouse cursor. */
	uint32 bMoveToMouseCursor : 1;

	virtual void SetupInputComponent() override;
	
	// To add mapping context
	virtual void BeginPlay();

	/** Input handlers for SetDestination action. */
	void OnInputStarted();
	void OnSetDestinationTriggered();
	void OnSetDestinationReleased();
	void OnTouchTriggered();
	void OnTouchReleased();
	void MoveForward(float Value);
	void MoveRight(float Value);
	void StartFireUp();
	void StartFireDown();
	void StartFireLeft();
	void StartFireRight();
	void StopFireUp();
	void StopFireDown();
	void StopFireLeft();
	void StopFireRight();
	void FireUpRepeated();
	void FireDownRepeated();
	void FireLeftRepeated();
	void FireRightRepeated();
	float GetShootDelay() const;
	bool CanFire() const;
	void CommitFireCooldown();
	AZombieEscapeCharacter* GetControlledCharacter() const;
	bool IsFireTimerActive(const FTimerHandle& TimerHandle) const;

private:
	FVector CachedDestination;

	bool bIsTouch; // Is it a touch device
	float FollowTime; // For how long it has been pressed

	FTimerHandle FireUpTimerHandle;
	FTimerHandle FireDownTimerHandle;
	FTimerHandle FireLeftTimerHandle;
	FTimerHandle FireRightTimerHandle;

	float NextAllowedFireTime;
};


