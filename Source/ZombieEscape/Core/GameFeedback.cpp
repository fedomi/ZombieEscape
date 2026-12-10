// Copyright Epic Games, Inc. All Rights Reserved.

#include "Core/GameFeedback.h"
#include "Core/ZEGameUserSettings.h"

#include "Core/ZombieEscapeGameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"

namespace
{
	/** Minimum seconds between two plays of the same sound (a shotgun blast hits 7 times in one frame). */
	constexpr double SoundRateLimit = 0.04;
	double LastPlayTime[uint8(EFeedbackSound::Count)] = {};

	USoundBase* FindSound(const UObject* WorldContextObject, EFeedbackSound Sound, float& OutVolume)
	{
		const UGameFeedbackData* Data = UGameFeedback::GetData(WorldContextObject);
		if (Data == nullptr)
		{
			return nullptr;
		}
		const TObjectPtr<USoundBase>* Found = Data->Sounds.Find(Sound);
		if (Found == nullptr || *Found == nullptr)
		{
			return nullptr;
		}

		const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
		const double Now = World ? World->GetRealTimeSeconds() : 0.0;
		double& Last = LastPlayTime[uint8(Sound)];
		if (Now >= Last && Now - Last < SoundRateLimit)
		{
			return nullptr;
		}
		Last = Now;

		OutVolume = Data->SfxVolume;
		return *Found;
	}
}

const UGameFeedbackData* UGameFeedback::GetData(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const UZombieEscapeGameInstance* GameInstance = World ? World->GetGameInstance<UZombieEscapeGameInstance>() : nullptr;
	return GameInstance ? GameInstance->GetFeedbackData() : nullptr;
}

void UGameFeedback::PlaySound(const UObject* WorldContextObject, EFeedbackSound Sound, FVector Location, float VolumeMultiplier)
{
	float Volume = 1.f;
	if (USoundBase* Asset = FindSound(WorldContextObject, Sound, Volume))
	{
		UGameplayStatics::PlaySoundAtLocation(WorldContextObject, Asset, Location,
			Volume * VolumeMultiplier * UZEGameUserSettings::GetEffectsVolumeScale(), FMath::FRandRange(0.92f, 1.08f));
	}
}

void UGameFeedback::PlaySound2D(const UObject* WorldContextObject, EFeedbackSound Sound, float VolumeMultiplier)
{
	float Volume = 1.f;
	if (USoundBase* Asset = FindSound(WorldContextObject, Sound, Volume))
	{
		UGameplayStatics::PlaySound2D(WorldContextObject, Asset, Volume * VolumeMultiplier * UZEGameUserSettings::GetEffectsVolumeScale(),
			FMath::FRandRange(0.95f, 1.05f));
	}
}

void UGameFeedback::SpawnEffect(const UObject* WorldContextObject, EFeedbackEffect Effect, FVector Location, FRotator Rotation, float Scale)
{
	const UGameFeedbackData* Data = GetData(WorldContextObject);
	const TObjectPtr<UNiagaraSystem>* Found = Data ? Data->Effects.Find(Effect) : nullptr;
	if (Found != nullptr && *Found != nullptr)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(WorldContextObject, *Found, Location, Rotation, FVector(Scale));
	}
}
