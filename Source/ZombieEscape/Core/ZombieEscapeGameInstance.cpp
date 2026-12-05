// Copyright Epic Games, Inc. All Rights Reserved.

#include "Core/ZombieEscapeGameInstance.h"

#include "Components/AudioComponent.h"
#include "Core/GameFeedback.h"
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
	if (MusicComponent != nullptr && IsValid(MusicComponent) && MusicComponent->Sound == Music && MusicComponent->IsPlaying())
	{
		return;
	}
	if (MusicComponent != nullptr && IsValid(MusicComponent))
	{
		MusicComponent->FadeOut(0.5f, 0.f);
		MusicComponent = nullptr;
	}
	if (Music == nullptr || GetWorld() == nullptr)
	{
		return;
	}

	const float Volume = FeedbackData ? FeedbackData->MusicVolume : 0.4f;
	// Not persistent: each map's game mode asks for its own track.
	MusicComponent = UGameplayStatics::CreateSound2D(GetWorld(), Music, Volume, 1.f, 0.f, nullptr, false, false);
	if (MusicComponent != nullptr)
	{
		MusicComponent->FadeIn(1.f, Volume);
	}
}
