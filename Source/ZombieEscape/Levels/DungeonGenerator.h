// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Levels/DungeonLayout.h"
#include "DungeonGenerator.generated.h"

class ADungeonRoom;
class ALevelExitPortal;
class APickupBase;
class URoomThemeData;
class UCameraComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class ANavMeshBoundsVolume;
class AZombieEscapeEnemyBase;
class AZombieEscapeCharacter;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnDungeonLevelStartedSignature, int32, LevelIndex, int32, Seed);

/** A zombie type that can appear in combat rooms from MinLevel on. */
USTRUCT(BlueprintType)
struct ZOMBIEESCAPE_API FEnemySpawnEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn")
	TSubclassOf<AZombieEscapeEnemyBase> EnemyClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn", meta = (ClampMin = "0"))
	float Weight = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn", meta = (ClampMin = "1"))
	int32 MinLevel = 1;
};

/** What a room must spawn when the fight starts. */
USTRUCT(BlueprintType)
struct ZOMBIEESCAPE_API FEnemySpawnRequest
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "Spawn")
	TSubclassOf<AZombieEscapeEnemyBase> EnemyClass;

	UPROPERTY(BlueprintReadWrite, Category = "Spawn")
	float HealthMultiplier = 1.f;

	UPROPERTY(BlueprintReadWrite, Category = "Spawn")
	float DamageMultiplier = 1.f;

	UPROPERTY(BlueprintReadWrite, Category = "Spawn")
	float Scale = 1.f;
};

/**
 * Builds and runs the dungeon: generates the grid layout from a seed, spawns one ADungeonRoom per cell,
 * tracks visited rooms (minimap), scales difficulty per level and moves to the next level when the
 * boss room's exit is used. Levels are regenerated in place, so the player keeps weapons, ammo and coins.
 *
 * Place one in the dungeon map (Tools/Python/setup_gameplay_assets.py creates /Game/Levels/L_Dungeon).
 * The generator creates its own navigation bounds around the generated rooms (the navmesh is built at
 * runtime, RuntimeGeneration=Dynamic), so the map doesn't need a NavMeshBoundsVolume.
 *
 * Seeds: bUseFixedSeed + FixedSeed, the command line (-DungeonSeed=123) or the console (DungeonSeed 123)
 * repeat the same run. Each level uses RunSeed + level offset, so a run seed reproduces all its levels.
 */
UCLASS(Blueprintable)
class ZOMBIEESCAPE_API ADungeonGenerator : public AActor
{
	GENERATED_BODY()

public:
	ADungeonGenerator();

	/** Clears the current level and generates level LevelIndex (1-based) of the current run. */
	UFUNCTION(BlueprintCallable, Category = "Dungeon")
	void StartLevel(int32 LevelIndex);

	/** Restarts the run from level 1 with a new run seed. */
	UFUNCTION(BlueprintCallable, Category = "Dungeon")
	void RestartWithSeed(int32 NewRunSeed);

	/** Goes to the next level, or ends the run as a victory after the last one. Deferred to the next tick. */
	UFUNCTION(BlueprintCallable, Category = "Dungeon")
	void AdvanceToNextLevel();

	/** Fills OutRequests with the enemies a room spawns, using the level's difficulty. Deterministic per room. */
	void GetEnemiesForRoom(const FDungeonRoomData& Room, TArray<FEnemySpawnRequest>& OutRequests) const;

	/** Debug: teleports the player to the centre of the first room of Type. */
	bool TeleportPlayerToRoom(EDungeonRoomType Type);

	void NotifyPlayerEnteredRoom(ADungeonRoom* Room);
	void NotifyBossRoomCleared(ADungeonRoom* Room);

	/** True while the door on side Direction of Cell leads into (or out of) a treasure room that is still locked. */
	bool IsDoorLocked(const FIntPoint& Cell, EDungeonDirection Direction) const;

	/** Whether rooms other than the current one are hidden (bShowOnlyCurrentRoom). */
	bool IsShowingOnlyCurrentRoom() const { return bShowOnlyCurrentRoom; }

	/** Fallback custom stencil of the blurred outside when there is no generator. */
	static constexpr int32 DefaultOutsideStencilValue = 4;

	/** Custom stencil value rooms write on their outside scenery, read by the outside blur. */
	int32 GetOutsideStencilValue() const { return OutsideStencilValue; }

	/** Hint for the locked door within reach of the player; empty when there is none. */
	UFUNCTION(BlueprintPure, Category = "Dungeon")
	FText GetLockedDoorPrompt(const AZombieEscapeCharacter* Player) const;

	/** Spends one key to open the locked door within reach, if the room the player stands in has no enemies left. */
	UFUNCTION(BlueprintCallable, Category = "Dungeon")
	bool TryUnlockDoor(AZombieEscapeCharacter* Player);

	const FDungeonLayout& GetLayout() const { return Layout; }

	UFUNCTION(BlueprintPure, Category = "Dungeon")
	int32 GetCurrentLevel() const { return CurrentLevel; }

	UFUNCTION(BlueprintPure, Category = "Dungeon")
	int32 GetMaxLevels() const { return MaxLevels; }

	/** Name of a level (1-based), e.g. "El Cementerio"; empty if it has none. */
	FText GetLevelTitle(int32 LevelIndex) const;

	UFUNCTION(BlueprintPure, Category = "Dungeon")
	int32 GetRunSeed() const { return RunSeed; }

	UFUNCTION(BlueprintPure, Category = "Dungeon")
	int32 GetLevelSeed(int32 LevelIndex) const;

	UFUNCTION(BlueprintPure, Category = "Dungeon")
	FIntPoint GetCurrentCell() const { return CurrentCell; }

	UFUNCTION(BlueprintPure, Category = "Dungeon")
	bool IsRoomVisited(const FIntPoint& Cell) const { return VisitedCells.Contains(Cell); }

	/** Visited, or next to a visited room through a (non-secret) door: shown on the minimap. */
	UFUNCTION(BlueprintPure, Category = "Dungeon")
	bool IsRoomDiscovered(const FIntPoint& Cell) const;

	UFUNCTION(BlueprintPure, Category = "Dungeon")
	FVector GetCellWorldLocation(const FIntPoint& Cell) const;

	UPROPERTY(BlueprintAssignable, Category = "Dungeon")
	FOnDungeonLevelStartedSignature OnLevelStarted;

protected:
	virtual void BeginPlay() override;

	// --- Generation ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Generation")
	FDungeonGenerationParams GenerationParams;

	/** Side of every room in cm. Rooms are placed edge to edge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Generation", meta = (ClampMin = "800"))
	float RoomSize = 1600.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Generation")
	bool bUseFixedSeed = false;

	/** Treasure rooms stay shut until the player spends a key at their door. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Rooms")
	bool bLockTreasureRooms = true;

	/** First level whose treasure room needs a key; on earlier levels it opens like any other room. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Rooms", meta = (ClampMin = "1", EditCondition = "bLockTreasureRooms"))
	int32 FirstLockedTreasureLevel = 2;

	/** How close (cm) the player must stand to a locked door to open it with E. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Rooms", meta = (ClampMin = "50"))
	float LockedDoorReach = 300.f;

	/** Only the room the player is in is drawn (with its enemies, pickups and portal); the rest stay hidden. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Rooms")
	bool bShowOnlyCurrentRoom = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Generation", meta = (EditCondition = "bUseFixedSeed"))
	int32 FixedSeed = 12345;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Generation", meta = (ClampMin = "1"))
	int32 MaxLevels = 5;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Rooms")
	TSubclassOf<ADungeonRoom> DefaultRoomClass;

	/** Optional per-type room Blueprints (layouts with props/cover). DefaultRoomClass is used otherwise. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Rooms")
	TMap<EDungeonRoomType, TSubclassOf<ADungeonRoom>> RoomClassOverrides;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Rooms")
	TSubclassOf<ALevelExitPortal> ExitPortalClass;

	/** Reward left in front of the exit portal when the boss dies (the boss itself drops no item). None = no reward. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Rooms")
	TSubclassOf<APickupBase> BossRewardClass;

	/** Where the boss reward appears, relative to the exit portal. -X is towards the camera: in front of the trapdoor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Rooms")
	FVector BossRewardOffset = FVector(-260.f, 0.f, 0.f);

	/** Room look per level (index 0 = level 1). Levels past the end use the last theme; none = plain cubes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Rooms")
	TArray<TObjectPtr<URoomThemeData>> LevelThemes;

	/**
	 * Signature colour of each level (index 0 = level 1), so every level is recognisable at a glance: it tints the
	 * walls and door arches of every room and the floor of the combat rooms. Levels past the end use the last colour;
	 * empty = the theme's own floor colour and untinted walls.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Rooms")
	TArray<FLinearColor> LevelColors;

	/** Colour of the given level (1-based), or false when LevelColors is empty. */
	bool GetLevelColor(int32 Level, FLinearColor& OutColor) const;

	// --- Outside blur (open-air levels) ---

	/**
	 * Post-process material that blurs what lies outside the current room on open-air levels (themes with
	 * bNaturalBoundary): the pixels whose visible surface is in custom stencil OutsideStencilValue (ground around the
	 * room, back row and outside scenery). The room, its edge row, characters, pickups and the HUD stay sharp.
	 * Made by Tools/Python/setup_outside_blur.py; added to the player camera's blendables at runtime.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|OutsideBlur")
	TSoftObjectPtr<UMaterialInterface> OutsideBlurMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Art/PostProcess/M_PP_OutsideBlur.M_PP_OutsideBlur")));

	/** Custom stencil value of the outside (keep clear of the status tints, 1 and 2). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|OutsideBlur", meta = (ClampMin = "3", ClampMax = "255"))
	int32 OutsideStencilValue = DefaultOutsideStencilValue;

	/** Blur radius in pixels at 1080p (scales with the resolution). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|OutsideBlur", meta = (ClampMin = "0"))
	float OutsideBlurRadius = 12.f;

	/** Haze colour mixed into the blurred outside (STYLE.md cool teal-indigo shadow). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|OutsideBlur")
	FLinearColor OutsideTint = FLinearColor(0.049f, 0.107f, 0.181f);

	/** How much of OutsideTint goes into the outside (0 = only blurred). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|OutsideBlur", meta = (ClampMin = "0", ClampMax = "1"))
	float OutsideTintAmount = 0.2f;

	// --- Transition between levels ---

	/** Name of each level shown on the black screen between levels (index 0 = level 1). Empty = only "Nivel N". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Transition")
	TArray<FText> LevelTitles;

	/** Seconds to fade to black after taking the exit portal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Transition", meta = (ClampMin = "0"))
	float TransitionFadeOutTime = 0.6f;

	/** Seconds the next level's title stays on the black screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Transition", meta = (ClampMin = "0"))
	float TransitionTitleTime = 2.f;

	/** Seconds to fade back in on the new level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Transition", meta = (ClampMin = "0"))
	float TransitionFadeInTime = 0.6f;
	// --- Difficulty ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Difficulty")
	TArray<FEnemySpawnEntry> EnemyTable;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Difficulty", meta = (ClampMin = "1"))
	int32 BaseEnemiesPerRoom = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Difficulty", meta = (ClampMin = "0"))
	float EnemiesPerLevel = 1.f;

	/** Extra enemy every N doors away from the start. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Difficulty", meta = (ClampMin = "1"))
	int32 DistancePerExtraEnemy = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Difficulty", meta = (ClampMin = "1"))
	int32 MaxEnemiesPerRoom = 10;

	/** Health multiplier added per level (level 1 = x1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Difficulty", meta = (ClampMin = "0"))
	float HealthPerLevel = 0.15f;

	/** Damage multiplier added per level (level 1 = x1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Difficulty", meta = (ClampMin = "0"))
	float DamagePerLevel = 0.1f;

	/** Boss of each level (index 0 = level 1). The last entry repeats if there are more levels than bosses. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Boss")
	TArray<TSubclassOf<AZombieEscapeEnemyBase>> BossClasses;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Boss", meta = (ClampMin = "0.5"))
	float BossScale = 1.f;

	/** Extra health multiplier for bosses on top of the level's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon|Boss", meta = (ClampMin = "0.1"))
	float BossHealthMultiplier = 1.f;

private:
	void ClearLevel();
	void SpawnRooms();
	/** Shut trapdoor (exit portal) in the centre of the boss room. */
	void SpawnExitPortal();
	void MovePlayerToStart();
	/** Shows the current room and what stands inside it, and hides every other room (bShowOnlyCurrentRoom). */
	void UpdateRoomVisibility();
	/** Turns the outside blur on the player's camera on for open-air levels and off for the rest. */
	void UpdateOutsideBlur();
	/** Locked door of the current room within LockedDoorReach of Player, if any. */
	bool IsLockedDoorInReach(const AActor* Player) const;
	void UpdateNavigationBounds();
	void FinishAdvance();
	/** Screen is black: swap to the next level. */
	void OnTransitionBlack();
	/** Fade-in started: give control back to the player. */
	void OnTransitionFadingIn();
	float GetHealthMultiplier() const { return 1.f + HealthPerLevel * (CurrentLevel - 1); }
	float GetDamageMultiplier() const { return 1.f + DamagePerLevel * (CurrentLevel - 1); }

	FDungeonLayout Layout;

	UPROPERTY(Transient)
	TMap<FIntPoint, TObjectPtr<ADungeonRoom>> Rooms;

	UPROPERTY(Transient)
	TObjectPtr<ALevelExitPortal> ExitPortal;

	/** Runtime nav bounds that wrap the current layout. */
	UPROPERTY(Transient)
	TObjectPtr<ANavMeshBoundsVolume> NavBounds;

	TSet<FIntPoint> VisitedCells;
	FIntPoint CurrentCell = FIntPoint::ZeroValue;
	int32 CurrentLevel = 1;
	int32 RunSeed = 0;
	bool bAdvancePending = false;
	/** A key has been spent on this level's treasure room. */
	bool bTreasureUnlocked = false;
	FTimerHandle TransitionTimer;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> OutsideBlurInstance;
};
