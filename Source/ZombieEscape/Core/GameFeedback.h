// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GameFeedback.generated.h"

class UMaterialInterface;
class UNiagaraSystem;
class USoundBase;

UENUM(BlueprintType)
enum class EFeedbackSound : uint8
{
	Shot,
	Swing,
	Hit,
	EnemyDeath,
	PlayerHurt,
	Pickup,
	Coin,
	Purchase,
	Denied,
	DoorClose,
	DoorOpen,
	Explosion,
	BossRoar,
	LevelComplete,
	UIClick,
	Count UMETA(Hidden)
};

UENUM(BlueprintType)
enum class EFeedbackEffect : uint8
{
	/** Bullet/melee impact on a zombie. */
	Hit,
	/** Zombie death burst. */
	Death,
	Explosion,
	/** Poison puddle / poison burst. */
	Poison,
	/** Item or coin picked up. */
	Pickup,
	Count UMETA(Hidden)
};

/**
 * Every sound, music track and Niagara effect of the game in one place, so code only names *what*
 * happened and designers choose how it looks and sounds. Asset: /Game/Core/DA_GameFeedback.
 */
UCLASS(BlueprintType)
class ZOMBIEESCAPE_API UGameFeedbackData : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TMap<EFeedbackSound, TObjectPtr<USoundBase>> Sounds;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> GameMusic;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> MenuMusic;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio", meta = (ClampMin = "0", ClampMax = "2"))
	float MusicVolume = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio", meta = (ClampMin = "0", ClampMax = "2"))
	float SfxVolume = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects")
	TMap<EFeedbackEffect, TObjectPtr<UNiagaraSystem>> Effects;

	/** Overlay material flashed on zombies when they are hit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects")
	TObjectPtr<UMaterialInterface> HitFlashMaterial;
};

/** Fire-and-forget helpers to play the feedback described in UGameFeedbackData. */
UCLASS()
class ZOMBIEESCAPE_API UGameFeedback : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Plays a positional sound (small random pitch variation, rate-limited per type). */
	UFUNCTION(BlueprintCallable, Category = "Feedback", meta = (WorldContext = "WorldContextObject"))
	static void PlaySound(const UObject* WorldContextObject, EFeedbackSound Sound, FVector Location, float VolumeMultiplier = 1.f);

	UFUNCTION(BlueprintCallable, Category = "Feedback", meta = (WorldContext = "WorldContextObject"))
	static void PlaySound2D(const UObject* WorldContextObject, EFeedbackSound Sound, float VolumeMultiplier = 1.f);

	UFUNCTION(BlueprintCallable, Category = "Feedback", meta = (WorldContext = "WorldContextObject"))
	static void SpawnEffect(const UObject* WorldContextObject, EFeedbackEffect Effect, FVector Location,
		FRotator Rotation = FRotator::ZeroRotator, float Scale = 1.f);

	static const UGameFeedbackData* GetData(const UObject* WorldContextObject);
};
