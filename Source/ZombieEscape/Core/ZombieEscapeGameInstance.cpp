// Copyright Epic Games, Inc. All Rights Reserved.

#include "Core/ZombieEscapeGameInstance.h"

#include "Components/AudioComponent.h"
#include "Core/GameFeedback.h"
#include "Core/ZEGameUserSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

UZombieEscapeGameInstance::UZombieEscapeGameInstance()
{
	// Created by Tools/Python/setup_phase56_assets.py.
	static ConstructorHelpers::FObjectFinder<UGameFeedbackData> FeedbackAsset(TEXT("/Game/Core/DA_GameFeedback.DA_GameFeedback"));
	FeedbackData = FeedbackAsset.Object;
}

void UZombieEscapeGameInstance::PlayMusic(USoundBase* Music)
{
	CurrentMusic = Music;
	if (MusicComponent != nullptr && IsValid(MusicComponent) && MusicComponent->Sound == Music && MusicComponent->IsPlaying())
	{
		return;
	}
	if (MusicComponent != nullptr && IsValid(MusicComponent))
	{
		MusicComponent->FadeOut(0.5f, 0.f);
		MusicComponent = nullptr;
	}
	// Muted: nothing plays (a silent sound is culled by the engine and would never come back).
	// RefreshMusicVolume starts CurrentMusic again once the volume goes up.
	const float Volume = GetMusicVolume();
	if (Music == nullptr || GetWorld() == nullptr || IsMusicMuted())
	{
		return;
	}

	// Not persistent: each map's game mode asks for its own track.
	MusicComponent = UGameplayStatics::CreateSound2D(GetWorld(), Music, Volume, 1.f, 0.f, nullptr, false, false);
	if (MusicComponent != nullptr)
	{
		MusicComponent->FadeIn(1.f, Volume);
	}
}

bool UZombieEscapeGameInstance::IsMusicMuted() const
{
	const UZEGameUserSettings* Settings = UZEGameUserSettings::Get();
	return GetMusicVolume() <= KINDA_SMALL_NUMBER || (Settings != nullptr && Settings->MasterVolume <= KINDA_SMALL_NUMBER);
}

float UZombieEscapeGameInstance::GetMusicVolume() const
{
	return (FeedbackData ? FeedbackData->MusicVolume : 0.4f) * UZEGameUserSettings::GetMusicVolumeScale();
}

void UZombieEscapeGameInstance::RefreshMusicVolume()
{
	const float Volume = GetMusicVolume();
	const bool bPlaying = MusicComponent != nullptr && IsValid(MusicComponent) && MusicComponent->IsPlaying();
	if (IsMusicMuted())
	{
		// Stop instead of playing silently; CurrentMusic is kept to resume it.
		if (bPlaying)
		{
			MusicComponent->Stop();
		}
		MusicComponent = nullptr;
		return;
	}
	if (!bPlaying)
	{
		PlayMusic(CurrentMusic);
		return;
	}
	MusicComponent->SetVolumeMultiplier(Volume);
}

void UZombieEscapeGameInstance::OnStart()
{
	Super::OnStart();
	if (const UZEGameUserSettings* Settings = UZEGameUserSettings::Get())
	{
		Settings->ApplyAudio(this);
	}
}

int32 UZombieEscapeGameInstance::GetMenuBackgroundIndex(int32 Count)
{
	if (Count <= 0)
	{
		return INDEX_NONE;
	}
	if (MenuBackgroundIndex < 0 || MenuBackgroundIndex >= Count)
	{
		MenuBackgroundIndex = FMath::RandRange(0, Count - 1);
	}
	return MenuBackgroundIndex;
}
