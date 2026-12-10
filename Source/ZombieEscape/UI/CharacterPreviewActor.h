// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CharacterPreviewActor.generated.h"

class UAnimSequence;
class UCameraComponent;
class USpotLightComponent;
class UPointLightComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;
struct FPlayerModel;

/**
 * 3D stage of the character selection screen: one player model playing its idle animation on a slowly swaying
 * turntable, its own camera (the menu becomes its view target) and lights. Spawned by UZECharacterSelectWidget
 * far from anything else in the menu map and destroyed when the screen closes.
 */
UCLASS(NotBlueprintable)
class ZOMBIEESCAPE_API ACharacterPreviewActor : public AActor
{
	GENERATED_BODY()

public:
	ACharacterPreviewActor();

	virtual void Tick(float DeltaSeconds) override;

	/** Shows Model (body plus hair/hat attachments) on the stage. */
	void ShowModel(const FPlayerModel& Model);

protected:
	UPROPERTY(VisibleAnywhere, Category = "Preview")
	TObjectPtr<USceneComponent> Turntable;

	UPROPERTY(VisibleAnywhere, Category = "Preview")
	TObjectPtr<USkeletalMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, Category = "Preview")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, Category = "Preview")
	TObjectPtr<USpotLightComponent> KeyLight;

	UPROPERTY(VisibleAnywhere, Category = "Preview")
	TObjectPtr<UPointLightComponent> FillLight;

	UPROPERTY(VisibleAnywhere, Category = "Preview")
	TObjectPtr<UPointLightComponent> RimLight;

	UPROPERTY(EditDefaultsOnly, Category = "Preview")
	TObjectPtr<UAnimSequence> IdleAnimation;

	/** Maximum turn of the turntable to each side (deg) and its period (s). */
	UPROPERTY(EditDefaultsOnly, Category = "Preview")
	float SwayAngle = 25.f;

	UPROPERTY(EditDefaultsOnly, Category = "Preview", meta = (ClampMin = "0.5"))
	float SwayPeriod = 6.f;

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Attachments;

	float Time = 0.f;
};
