// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Levels/DungeonLayout.h"
#include "Levels/RoomBoundaryLayout.h"
#include "Levels/RoomPropLayout.h"
#include "DungeonRoom.generated.h"

class ADungeonGenerator;
class AZombieEscapeEnemyBase;
class UBoxComponent;
class UHealthComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class URoomThemeData;
class UStaticMesh;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EDungeonRoomState : uint8
{
	/** Player hasn't entered yet. */
	Dormant,
	/** Doors closed, enemies alive. */
	Fighting,
	/** Nothing left to do; doors open. */
	Cleared
};

/**
 * Square room of the dungeon, all the same size, with a door gap in the middle of each side.
 * Geometry is built from scaled cubes when the room is initialised: sides without a neighbour get
 * a wall in the gap, connected sides get a door that closes while fighting.
 * With a theme (URoomThemeData), the cubes only collide: the theme's wall and door meshes are fitted
 * over them and props are scattered inside (more on deeper levels), away from doorways and the centre.
 * Enemies spawn at random points inside the room, outside the solid props.
 * Open-air themes (URoomThemeData::bNaturalBoundary, levels 1 and 2) show no walls at all: natural obstacles line
 * the edges over a strip of ground, doorways are gaps between them and a barrier fills them while fighting.
 */
UCLASS(Blueprintable)
class ZOMBIEESCAPE_API ADungeonRoom : public AActor
{
	GENERATED_BODY()

public:
	ADungeonRoom();

	/** Called by the generator after a deferred spawn, before BeginPlay. */
	void InitializeRoom(ADungeonGenerator* InGenerator, const FDungeonRoomData& InData, int32 InLevelIndex, float InRoomSize,
		URoomThemeData* InTheme = nullptr, const FLinearColor* InLevelColor = nullptr);

	UFUNCTION(BlueprintPure, Category = "Room")
	const FDungeonRoomData& GetRoomData() const { return RoomData; }

	UFUNCTION(BlueprintPure, Category = "Room")
	EDungeonRoomState GetRoomState() const { return State; }

	UFUNCTION(BlueprintPure, Category = "Room")
	int32 GetAliveEnemyCount() const { return AliveEnemies.Num(); }

	/** Re-applies the door state: closed while fighting, and always closed towards a locked treasure room. */
	void RefreshDoors();

	/** Destroys enemies spawned by this room (used when the level is regenerated). */
	void CleanupSpawnedActors();

	static FLinearColor GetRoomTypeColor(EDungeonRoomType Type);

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void OnInteriorBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void HandleEnemyDied(AZombieEscapeEnemyBase* Enemy, AActor* Killer);

	/** Player stepped fully inside the room. */
	virtual void OnPlayerEntered(APawn* Player);

	virtual void StartFight(APawn* Player);
	virtual void OnRoomCleared();

	/** Spawns the room's fixed content (treasure, shop, secret stash...). */
	virtual void SpawnRoomContent();

	/** Shop: two passive items and a weapon or consumable, bought with coins. */
	virtual void SpawnShop();

	void SetDoorsClosed(bool bClosedForFight);

	/** Random floor point inside the room, at least MinDistanceFromPlayer away from Player. */
	FVector GetRandomSpawnPoint(const APawn* Player, float MinDistanceFromPlayer) const;

	AActor* SpawnPickup(TSubclassOf<AActor> PickupClass, const FVector& Location);

	// --- Layout ---

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Geometry")
	float WallHeight = 250.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Geometry")
	float WallThickness = 40.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Geometry")
	float DoorWidth = 320.f;

	/** The player must be this far past the doorway before the room triggers (avoids closing doors on them). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Geometry")
	float TriggerInset = 160.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Geometry")
	TObjectPtr<UStaticMesh> CubeMesh;

	/**
	 * Floor material, tinted through its "Color" vector parameter: M_RoomFloorTiles by default (low-poly flagstones
	 * in world space, Tools/Python/setup_level_style.py), M_RoomFloor (flat colour) if that one is missing.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Geometry")
	TObjectPtr<UMaterialInterface> FloorMaterial;

	/** Centimetres covered by one repeat of the flagstone texture ("TileWorldSize"; 3 x 3 stones per repeat). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Geometry", meta = (ClampMin = "50"))
	float FloorTileWorldSize = 900.f;

	/** Flagstone floor "Brightness" (the texture is light grey, ~0.8, so this keeps the floor colours as tuned). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Geometry", meta = (ClampMin = "0"))
	float FloorTextureBrightness = 1.15f;

	/** Combat-room floor = level colour, desaturated by this much (0-1) and times LevelFloorBrightness, so enemies stand out. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|LevelColor", meta = (ClampMin = "0", ClampMax = "1"))
	float LevelFloorDesaturation = 0.2f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|LevelColor", meta = (ClampMin = "0"))
	float LevelFloorBrightness = 1.05f;

	/**
	 * Put on the theme's walls and door arches and tinted with the level colour through its "Color" parameter
	 * (M_ThemeWallTint: the Kenney dungeon palette, desaturated and coloured). None = walls keep their own material.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|LevelColor")
	TObjectPtr<UMaterialInterface> WallTintMaterial;

	/**
	 * Diorama wall material (STYLE.md: clay-like stone with moss on top, darker at the base and the camera occlusion
	 * dither). Replaces WallTintMaterial when it exists. Made by Tools/Python/setup_diorama_style.py; soft so the
	 * script can rebuild it.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|LevelColor")
	TSoftObjectPtr<UMaterialInterface> DioramaWallMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Art/Materials/M_Diorama_Wall.M_Diorama_Wall")));

	/** Diorama floor material (flagstones with soft clay specular). Replaces FloorMaterial when it exists. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Geometry")
	TSoftObjectPtr<UMaterialInterface> DioramaFloorMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Art/Materials/M_Diorama_Floor.M_Diorama_Floor")));

	/** Diorama wall "LevelTint": how much the level colour tints the warm limestone of the walls (0 = plain stone). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|LevelColor", meta = (ClampMin = "0", ClampMax = "1"))
	float LevelWallStoneTint = 0.3f;

	/** Shaded stone (STYLE.md #7D8597) that combat-room floors mix with the level colour. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|LevelColor")
	FLinearColor FloorStoneColor = FLinearColor(0.205f, 0.231f, 0.308f);

	/** How much of the level colour goes into combat-room floors (0 = plain stone, 1 = level colour). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|LevelColor", meta = (ClampMin = "0", ClampMax = "1"))
	float LevelFloorTint = 0.45f;

	/** WallTintMaterial "TintAmount": 0 = original palette, 1 = palette greys fully in the level colour. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|LevelColor", meta = (ClampMin = "0", ClampMax = "1"))
	float LevelWallTintAmount = 1.f;

	/** WallTintMaterial "Brightness": the palette greys are dark, so the level colour is boosted on the walls. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|LevelColor", meta = (ClampMin = "0"))
	float LevelWallBrightness = 2.2f;

	/** Plain cube walls (rooms without a theme) are the level colour times this. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|LevelColor", meta = (ClampMin = "0"))
	float LevelCubeWallBrightness = 0.5f;

	/** Special rooms (start, boss, shop...) tint the floor with their type colour times this. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Geometry", meta = (ClampMin = "0"))
	float SpecialFloorBrightness = 0.4f;

	/** How much of the special rooms' type colour saturation is removed on the floor (0 = full colour). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Geometry", meta = (ClampMin = "0", ClampMax = "1"))
	float SpecialFloorDesaturation = 0.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Geometry")
	FLinearColor WallColor = FLinearColor(0.18f, 0.17f, 0.16f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Geometry")
	FLinearColor DoorColor = FLinearColor(0.45f, 0.08f, 0.05f);

	// --- Door light ---

	/** Opaque unlit strip on the floor beyond an open doorway, fading to the black background (M_DoorLight). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|DoorLight")
	TObjectPtr<UMaterialInterface> DoorLightMaterial;

	/** Additive glow on the room's own floor inside an open doorway (M_DoorLightSpill). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|DoorLight")
	TObjectPtr<UMaterialInterface> DoorSpillMaterial;

	/** Flat mesh for both (engine plane: 100 cm, U along X). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|DoorLight")
	TObjectPtr<UStaticMesh> DoorLightPlane;

	/** Warm white of the light beyond the doorway. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|DoorLight")
	FLinearColor DoorLightColor = FLinearColor(1.f, 0.85f, 0.6f);

	/** Glow added to the room's floor, weaker so the floor colour still shows. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|DoorLight")
	FLinearColor DoorSpillColor = FLinearColor(0.35f, 0.28f, 0.18f);

	/** How far the light reaches beyond the doorway, in cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|DoorLight", meta = (ClampMin = "0"))
	float DoorLightLength = 350.f;

	/** Treasure room doors: gold light beyond the doorway (STYLE.md warm gold, #FFC94D). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|DoorLight")
	FLinearColor TreasureDoorLightColor = FLinearColor(1.f, 0.584f, 0.074f);

	/** Treasure room doors: gold glow inside the doorway. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|DoorLight")
	FLinearColor TreasureDoorSpillColor = FLinearColor(0.45f, 0.28f, 0.03f);

	/** Open-air rooms: the strip beyond the doorway is additive over the ground, its colour times this. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|DoorLight", meta = (ClampMin = "0"))
	float OpenAirDoorLightBrightness = 0.55f;

	/** How far the glow reaches into the room, in cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|DoorLight", meta = (ClampMin = "0"))
	float DoorSpillLength = 260.f;

	// --- Treasure doors ---

	/** Colour of the arch around every doorway of the treasure room, so the player spots it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Treasure")
	FLinearColor TreasureArchColor = FLinearColor(1.f, 0.75f, 0.03f);

	/** Flat lit "Color" material put on the treasure arches (the theme's own material has no colour parameter). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Treasure")
	TObjectPtr<UMaterialInterface> TreasureArchMaterial;

	/** Hangs on the room side of a treasure door while it is locked (Blender model, 50 x 70 cm, pivot in the centre). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Treasure")
	TObjectPtr<UStaticMesh> PadlockMesh;

	/** Lit "Color" material on every slot of the padlock. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Treasure")
	TObjectPtr<UMaterialInterface> PadlockMaterial;

	/** Colour of each slot of the padlock: body, shackle, keyhole. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Treasure")
	TArray<FLinearColor> PadlockColors;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Treasure", meta = (ClampMin = "0.1"))
	float PadlockScale = 1.f;

	/** Height of the padlock's centre above the floor, in cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Treasure", meta = (ClampMin = "0"))
	float PadlockHeight = 130.f;

	/** How far into the room from the doorway the padlock hangs, in cm (in front of the closed door). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Treasure", meta = (ClampMin = "0"))
	float PadlockInset = 32.f;

	// --- Props ---

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Props")
	FRoomPropLayoutParams PropLayout;

	/** Props in a combat room of level 1... */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Props", meta = (ClampMin = "0"))
	int32 BasePropCount = 8;

	/** ...plus this many per level below it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Props", meta = (ClampMin = "0"))
	float PropsPerLevel = 2.f;

	/** Boss, shop and treasure rooms keep props along the walls only, and this fraction of them. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Props", meta = (ClampMin = "0", ClampMax = "1"))
	float OpenRoomPropFactor = 0.5f;

	/** Enemies don't spawn closer than this to a solid prop's footprint. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Props", meta = (ClampMin = "0"))
	float SpawnPropClearance = 60.f;

	// --- Natural boundary (open-air themes) ---

	/** Where the obstacles go along the edges (tall on the sides away from the camera, low on the near ones). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Boundary")
	FRoomBoundaryLayoutParams BoundaryLayout;

	/** The ground under the obstacles reaches this far out of the room, in cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Boundary", meta = (ClampMin = "0"))
	float BoundaryGroundMargin = 1500.f;

	/** The ground's top sits this far below the room floor, in cm (no flicker where it meets the floor). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Boundary", meta = (ClampMin = "0"))
	float BoundaryGroundDrop = 2.f;

	/** The scenery outside the room casts shadows (on the ground around the room). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Boundary")
	bool bOutsideSceneryCastsShadows = true;

	/** Outside scenery stops drawing this far from the camera, in cm (0 = never culled). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Boundary", meta = (ClampMin = "0"))
	float OutsideSceneryCullDistance = 0.f;

	/** Flat lit "Color" material of that ground, tinted with the theme's BoundaryGroundColor (M_RoomFloor). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Boundary")
	TObjectPtr<UMaterialInterface> BoundaryGroundMaterial;

	// --- Rewards ---

	/** Chance of a reward appearing in the centre when a combat room is cleared. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room|Rewards", meta = (ClampMin = "0", ClampMax = "1"))
	float ClearRewardChance = 0.4f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Room")
	FDungeonRoomData RoomData;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Room")
	EDungeonRoomState State = EDungeonRoomState::Dormant;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Room")
	int32 LevelIndex = 1;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Room")
	TObjectPtr<URoomThemeData> Theme;

	float RoomSize = 1600.f;

	/** Signature colour of the level (see ADungeonGenerator::LevelColors). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Room")
	FLinearColor LevelColor = FLinearColor::White;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Room")
	bool bHasLevelColor = false;

	/** One tinted instance of WallTintMaterial shared by all the walls of this room. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LevelWallMaterial;

	TWeakObjectPtr<ADungeonGenerator> Generator;

private:
	void BuildGeometry();
	UStaticMeshComponent* AddBox(const FName& Name, const FVector& Center, const FVector& Size, const FLinearColor& Color,
		bool bAffectsNavigation = true, bool bCollision = true);
	UStaticMeshComponent* AddMeshPiece(const FName& Name, UStaticMesh* Mesh, const FVector& Location, const FRotator& Rotation,
		const FVector& Scale, bool bCollision);

	/** Gives a theme wall or arch the level's wall material (no-op without level colour). */
	void ApplyLevelWallTint(UStaticMeshComponent* Piece);

	/** Whether the theme provides the walls (the cubes then only collide). */
	bool HasThemedArchitecture() const;

	/**
	 * Light strip beyond the doorway and glow inside it, on side DirIndex (shown while the door is open).
	 * Open-air rooms draw the strip additive (it fades into the ground outside instead of into black).
	 * Treasure doors glow gold.
	 */
	void AddDoorLight(int32 DirIndex, bool bOpenAir, bool bTreasureDoor);

	/** Puts a component in the custom stencil the outside blur reads (ADungeonGenerator::OutsideStencilValue). */
	void MarkAsOutside(UPrimitiveComponent* Component) const;

	/** Instanced scenery around the room, beyond the edge rows (open-air themes; blurred by the generator). */
	void BuildOutsideScenery(TArrayView<const FRoomBoundaryCandidate> Tall, TArrayView<const FRoomBoundaryCandidate> Low,
		const FRoomBoundaryLayoutParams& Params, uint8 DoorMask);

	/** Theme walls and door arches over one side of the room. A treasure doorway gets its arch, in yellow, on both sides. */
	void BuildThemedSide(EDungeonDirection Direction, bool bDoorway, bool bRealDoor, bool bTreasureDoor = false);

	/** Padlock on the room side of the treasure door on side DirIndex (shown while it is locked). */
	void AddPadlock(int32 DirIndex);

	/** Whether the theme is open-air: obstacles along the edges instead of walls. */
	bool HasNaturalBoundary() const;

	/** Obstacles along every edge and the ground under them (open-air themes). */
	void BuildNaturalBoundary();

	/** Theme barrier across the doorway on side DirIndex, shown while the door is closed (open-air themes). */
	void AddDoorBarrier(int32 DirIndex);
	void SpawnProps();
	bool IsBlockedByProp(const FVector& WorldLocation) const;

	/** Doorway mesh shown while the doors are closed, per side (null where there is none). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> DoorClosedVisuals;

	/** Solid props: room-local X, Y and footprint radius. */
	TArray<FVector> PropBlockers;

	UPROPERTY(VisibleAnywhere, Category = "Room")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Room")
	TObjectPtr<UBoxComponent> InteriorTrigger;

	/** Light beyond each open door and glow inside it, per side (null where there is no door). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> DoorLights;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> DoorSpills;

	/** Padlock on each treasure door, per side (null where there is none). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Padlocks;

	/** Door blockers on connected sides (null where there is no door). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Doors;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AZombieEscapeEnemyBase>> AliveEnemies;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> SpawnedActors;

	bool bGeometryBuilt = false;
};
