// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "ZombieEscapePlayerController.generated.h"

class UInputMappingContext;
class UInputAction;
class UUserWidget;
class AZombieEscapeHUD;

/**
 * Registers the default input mapping context and handles run-level input (restart after death).
 * Gameplay input (move, aim, fire) is bound by the possessed character.
 */
UCLASS()
class ZOMBIEESCAPE_API AZombieEscapePlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AZombieEscapePlayerController();

	/** Called by the game mode when the possessed character dies. */
	void NotifyPlayerDied();

	/** Called by the game mode when the last boss is defeated. */
	void NotifyRunWon();

	UFUNCTION(BlueprintPure, Category = "Run")
	bool IsWaitingForRestart() const { return bWaitingForRestart; }

	UFUNCTION(BlueprintPure, Category = "Run")
	bool HasWonRun() const { return bRunWon; }

	/** Pauses/resumes the game and shows/hides the pause menu. */
	UFUNCTION(BlueprintCallable, Category = "Run")
	void SetGamePausedWithMenu(bool bPaused);

	// --- Debug console commands (dungeon) ---

	/** Restarts the dungeon from level 1 with the given run seed. */
	UFUNCTION(Exec)
	void DungeonSeed(int32 Seed);

	/** Regenerates the dungeon directly at level N of the current run (keeps the player's gear). */
	UFUNCTION(Exec)
	void DungeonStartLevel(int32 Level);

	/** Jumps to the next dungeon level. */
	UFUNCTION(Exec)
	void DungeonNextLevel();

	/** Teleports to the first room of a type: Start, Combat, Boss, Treasure, Shop, Secret. */
	UFUNCTION(Exec)
	void DungeonGotoRoom(const FString& RoomType);

	/** Saves a screenshot (Saved/Screenshots) after Delay seconds, e.g. from -ExecCmds to check a scene headless. */
	UFUNCTION(Exec)
	void ScreenshotIn(float Delay);

	/** Debug: poisons ("Poison") or burns ("Burn") the player and every zombie for 30 s, without damage. */
	UFUNCTION(Exec)
	void DebugStatus(const FString& Effect);

	/** Debug: holds the aim (and fire) towards screen direction X, Y (0 0 releases it). */
	UFUNCTION(Exec)
	void DebugAim(float X, float Y);

	/** Debug: walks back and forth (one second each way) along screen direction X, Y (0 0 stops). */
	UFUNCTION(Exec)
	void DebugMove(float X, float Y);

	/** Debug: taps fire every Period seconds (each tap held 0.1 s, like clicking every shot); 0 stops. */
	UFUNCTION(Exec)
	void DebugTapFire(float Period);

	/** Debug: every Interval seconds, logs the raised-arm weight, fire intent and right arm bone positions. */
	UFUNCTION(Exec)
	void DebugLogArm(float Interval);

	/** Debug: moves the player by X, Y cm (world), e.g. behind a near wall to check the camera occlusion dither. */
	UFUNCTION(Exec)
	void DebugOffset(float X, float Y);

	/** Debug: gives the weapon /Game/Weapons/Data/DA_Weapon_<Name> (Pistol, Shotgun, Bat, Flamethrower, ToxicRifle). */
	UFUNCTION(Exec)
	void DebugGiveWeapon(const FString& Name);

	/** Debug: after Delay seconds, logs the active weapon's axes against the character's facing (LogZombieEscape). */
	UFUNCTION(Exec)
	void DebugLogWeapon(float Delay);

	/** Debug: close-up camera Length cm from the player at Pitch / Yaw (world); 0 restores the game camera. */
	UFUNCTION(Exec)
	void DebugCloseCamera(float Length, float Pitch, float Yaw);

	/** Debug: places the held weapon at this rotation / location relative to the hand socket (tunes HandAttachOffset). */
	UFUNCTION(Exec)
	void DebugWeaponOffset(float Pitch, float Yaw, float Roll, float X, float Y, float Z);

	/** Debug: right-hand finger curl axis (local) and angles for the three joints of each finger. */
	UFUNCTION(Exec)
	void DebugGrip(float AxisX, float AxisY, float AxisZ, float Angle1, float Angle2, float Angle3);

	/**
	 * Development tool (not in Shipping): renders the HUD icons from the 3D POLYGON Icons pack, one per second,
	 * into SourceArt/UI/Icons/<Name>.rgba (float RGBA, alpha 1 = opaque). Tools/Textures/finish_ui_icons.py makes
	 * the PNGs. Run in L_Dungeon with -game; the list is in BakeHudIconsList.
	 */
	UFUNCTION(Exec)
	void BakeHudIcons();

	/** Bakes the next icon of BakeHudIcons (timer driven). */
	void BakeNextHudIcon();

	UPROPERTY(Transient) TObjectPtr<class UTextureRenderTarget2D> IconBakeTarget;
	UPROPERTY(Transient) TObjectPtr<class ASceneCapture2D> IconBakeCapture;
	/** Icon spawned on one tick and captured on the next (new primitives reach the renderer at the end of the frame). */
	UPROPERTY(Transient) TObjectPtr<class AStaticMeshActor> IconBakePending;
	int32 IconBakeIndex = 0;
	FTimerHandle IconBakeTimer;

	/** True once the death screen has been visible long enough to accept a restart. */
	UFUNCTION(BlueprintPure, Category = "Run")
	bool CanRestart() const;

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> RestartAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> PauseAction;

	/** Delay before the end screen appears and accepts input, so a held button doesn't skip it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Run")
	float RestartInputDelay = 1.f;

private:
	void OnRestartPressed();
	void OnPausePressed();
	void ScheduleEndScreen();
	void ApplyMenuInputMode(UUserWidget* FocusWidget);
	AZombieEscapeHUD* GetGameHUD() const;

	bool bWaitingForRestart = false;
	bool bRunWon = false;
	double DeathTime = 0.0;
};
