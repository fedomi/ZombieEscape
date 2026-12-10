// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "ZEGameUserSettings.generated.h"

/**
 * Player options saved in GameUserSettings.ini (Saved/Config): the engine's resolution and window mode plus
 * three volumes. Registered as the engine's GameUserSettingsClassName in DefaultEngine.ini.
 * Only options are kept between runs; the game itself saves no progress.
 */
UCLASS(config = GameUserSettings, configdonotcheckdefaults)
class ZOMBIEESCAPE_API UZEGameUserSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
	UZEGameUserSettings(const FObjectInitializer& ObjectInitializer);

	/** The engine's settings object (null only if the class is not registered in DefaultEngine.ini). */
	static UZEGameUserSettings* Get();

	/** Volume multiplier for sound effects (1 when the settings are unavailable). */
	static float GetEffectsVolumeScale();

	/** Volume multiplier for the music (1 when the settings are unavailable). */
	static float GetMusicVolumeScale();

	virtual void SetToDefaults() override;

	/** Pushes the master volume to the audio device and the music volume to the playing track. */
	void ApplyAudio(const UObject* WorldContextObject) const;

	/** 0-1. Scales everything (audio device master volume). */
	UPROPERTY(config)
	float MasterVolume = 1.f;

	/** 0-1. Scales the music on top of the master volume. */
	UPROPERTY(config)
	float MusicVolume = 1.f;

	/** 0-1. Scales shots, hits, pickups and the rest of the effects on top of the master volume. */
	UPROPERTY(config)
	float EffectsVolume = 1.f;
};
