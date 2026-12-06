// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "RoomThemeData.generated.h"

class UStaticMesh;

/** One kind of decoration a room can be filled with. */
USTRUCT(BlueprintType)
struct ZOMBIEESCAPE_API FRoomPropEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prop")
	TObjectPtr<UStaticMesh> Mesh;

	/** Relative frequency among the theme's props. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prop", meta = (ClampMin = "0"))
	float Weight = 1.f;

	/** Random uniform scale between X and Y (1 = the mesh's own size). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prop")
	FVector2D ScaleRange = FVector2D(1.f, 1.f);

	/** Solid obstacle (collision, cuts the navmesh). Otherwise pure floor decoration. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prop")
	bool bBlocksMovement = true;
};

/**
 * Look of the rooms of one level: wall and door meshes (fitted to the room's wall segments) and the
 * props scattered inside. One Data Asset per theme in Content/Levels/Themes, created by
 * Tools/Python/setup_kenney_assets.py.
 */
UCLASS(BlueprintType)
class ZOMBIEESCAPE_API URoomThemeData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	/**
	 * Wall pieces, picked at random per segment. Expected pivot: centred along X, back face on Y = 0,
	 * front towards -Y, base on Z = 0 (Kenney's modular dungeon kit).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Architecture")
	TArray<TObjectPtr<UStaticMesh>> WallMeshes;

	/** Arch around every doorway, always visible. Centred on its pivot, spanning X. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Architecture")
	TObjectPtr<UStaticMesh> DoorFrameMesh;

	/** Shown in the doorway while the doors are closed (fight). Same pivot as DoorFrameMesh. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Architecture")
	TObjectPtr<UStaticMesh> DoorClosedMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Props")
	TArray<FRoomPropEntry> Props;

	/** Floor colour of the combat rooms (special rooms keep their type colour). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Floor")
	FLinearColor FloorColor = FLinearColor(0.5f, 0.45f, 0.38f);
};
