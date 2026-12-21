// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "RoomThemeData.generated.h"

class UMaterialInterface;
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

	/**
	 * Boundary pieces only: laid along the room edge (mesh X along the edge, front -Y towards the room) and placed
	 * end to end, like a fence or a wall. Otherwise the piece gets a random yaw (trees, rocks, bushes).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prop")
	bool bAlignToEdge = false;

	/** Boundary pieces aligned to the edge: free space left after each one along the edge, in cm (rows of graves). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prop", meta = (ClampMin = "0"))
	float EdgeGap = 0.f;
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

	/**
	 * Open-air level (forest, cemetery): rooms have no visible walls. Their edges are lined with the boundary props
	 * below (tall ones on the sides away from the camera, low ones on the sides near it) and the collision stays on
	 * the invisible wall boxes. Doorways are gaps between obstacles, closed by BoundaryDoorBarrierMesh while fighting.
	 * Pieces made in Blender (Tools/Blender/build_boundary_models.py), set by Tools/Python/setup_boundary_props.py.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boundary")
	bool bNaturalBoundary = false;

	/** Along the edges away from the camera: trees, niche walls, fences... (can be tall, they hide nothing). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boundary")
	TArray<FRoomPropEntry> TallBoundaryProps;

	/** Along the edges near the camera: low obstacles (logs, rocks, graves) so the player is never hidden. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boundary")
	TArray<FRoomPropEntry> LowBoundaryProps;

	/** Fills a doorway while the room fights. Pivot centred on the ground, spanning X, front -Y; stretched to the door width. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boundary")
	TObjectPtr<UStaticMesh> BoundaryDoorBarrierMesh;

	/** Ground around the room, under the boundary props: flat colour, or the tint of the GroundMaterial when there is one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boundary")
	FLinearColor BoundaryGroundColor = FLinearColor(0.05f, 0.12f, 0.07f);

	/** Floor colour of the combat rooms (special rooms keep their type colour). With a GroundMaterial, its tint. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Floor")
	FLinearColor FloorColor = FLinearColor(0.5f, 0.45f, 0.38f);

	/**
	 * Natural-boundary levels only: ground material (world-space texture tinted through its "Color" parameter) used for
	 * the room floor and for the ground around the room, so the clearing and the outside read as one field.
	 * Empty: the room keeps its flagstone floor and the flat outside ground.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Floor")
	TObjectPtr<UMaterialInterface> GroundMaterial;

	/** With a GroundMaterial: how far special rooms (treasure, shop, boss...) tint the ground towards their type colour. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Floor", meta = (ClampMin = "0", ClampMax = "1"))
	float SpecialRoomGroundTint = 0.3f;

	bool UsesNaturalGround() const { return bNaturalBoundary && GroundMaterial != nullptr; }
};
