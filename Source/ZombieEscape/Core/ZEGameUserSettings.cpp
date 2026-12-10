// Copyright Epic Games, Inc. All Rights Reserved.

#include "Core/ZEGameUserSettings.h"

#include "AudioDevice.h"
#include "Core/ZombieEscapeGameInstance.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

UZEGameUserSettings::UZEGameUserSettings(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

UZEGameUserSettings* UZEGameUserSettings::Get()
{
	return GEngine ? Cast<UZEGameUserSettings>(GEngine->GetGameUserSettings()) : nullptr;
}

float UZEGameUserSettings::GetEffectsVolumeScale()
{
	const UZEGameUserSettings* Settings = Get();
	return Settings ? FMath::Clamp(Settings->EffectsVolume, 0.f, 1.f) : 1.f;
}

float UZEGameUserSettings::GetMusicVolumeScale()
{
	const UZEGameUserSettings* Settings = Get();
	return Settings ? FMath::Clamp(Settings->MusicVolume, 0.f, 1.f) : 1.f;
}

void UZEGameUserSettings::SetToDefaults()
{
	Super::SetToDefaults();
	MasterVolume = 1.f;
	MusicVolume = 1.f;
	EffectsVolume = 1.f;
}

void UZEGameUserSettings::ApplyAudio(const UObject* WorldContextObject) const
{
	if (GEngine != nullptr)
	{
		FAudioDeviceHandle Device = GEngine->GetMainAudioDevice();
		if (Device.IsValid())
		{
			Device->SetTransientPrimaryVolume(FMath::Clamp(MasterVolume, 0.f, 1.f));
		}
	}

	const UWorld* World = GEngine && WorldContextObject
		? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (UZombieEscapeGameInstance* GameInstance = World ? World->GetGameInstance<UZombieEscapeGameInstance>() : nullptr)
	{
		GameInstance->RefreshMusicVolume();
	}
}
