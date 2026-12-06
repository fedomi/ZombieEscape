// Copyright Epic Games, Inc. All Rights Reserved.

#include "Levels/RoomThemeData.h"

FPrimaryAssetId URoomThemeData::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("RoomThemeData"), GetFName());
}
