// Copyright Epic Games, Inc. All Rights Reserved.

#include "Items/PassiveItemData.h"

FPrimaryAssetId UPassiveItemData::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("PassiveItemData"), GetFName());
}
