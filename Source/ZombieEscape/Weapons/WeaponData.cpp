// Copyright Epic Games, Inc. All Rights Reserved.

#include "Weapons/WeaponData.h"

FPrimaryAssetId UWeaponData::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("WeaponData"), GetFName());
}
