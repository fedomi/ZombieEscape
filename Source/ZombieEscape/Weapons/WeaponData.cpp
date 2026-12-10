// Copyright Epic Games, Inc. All Rights Reserved.

#include "Weapons/WeaponData.h"

FPrimaryAssetId UWeaponData::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("WeaponData"), GetFName());
}

float UWeaponData::GetKnockbackMultiplier(float Distance, float InRange) const
{
	if (!bKnockbackScalesWithDistance)
	{
		return 1.f;
	}
	const float Alpha = FMath::Clamp(Distance / FMath::Max(InRange, 1.f), 0.f, 1.f);
	return FMath::Lerp(PointBlankKnockbackMultiplier, MaxRangeKnockbackMultiplier, Alpha);
}
