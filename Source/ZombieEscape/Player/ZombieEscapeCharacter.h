// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ZombieEscapeCharacter.generated.h"

class UCameraComponent;
class USpringArmComponent;
class UHealthComponent;
class UInputAction;
class UWeaponInventoryComponent;
class UPlayerStatsComponent;
class UCameraFeedbackComponent;
class UWeaponData;
class APickupBase;
class UStaticMesh;
class UStaticMeshComponent;
class ADungeonGenerator;
class ADynamite;
class UMaterialParameterCollection;

/** Static mesh piece (hair, hat, backpack...) attached to a socket of the player model. */
USTRUCT(BlueprintType)
struct ZOMBIEESCAPE_API FPlayerAttachment
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	TObjectPtr<UStaticMesh> Mesh;

	/** Synty sockets on the UE4 mannequin skeleton: SOC_head, SOC_head_b, SOC_spine_03_b (back)... */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	FName Socket = TEXT("SOC_head");

	/** Optional fine adjustment relative to the socket. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	FTransform Offset;
};

/** A selectable player look: body mesh plus its attachments. */
USTRUCT(BlueprintType)
struct ZOMBIEESCAPE_API FPlayerModel
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	TObjectPtr<USkeletalMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	TArray<FPlayerAttachment> Attachments;
};
struct FInputActionValue;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCoinsChangedSignature, int32, Coins);

/**
 * Player character: fixed overhead camera, 8-direction movement and an aim direction that is
 * independent from movement (arrow keys / ABXY / right stick). Aiming fires the active weapon continuously.
 */
UCLASS(Blueprintable)
class ZOMBIEESCAPE_API AZombieEscapeCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AZombieEscapeCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	/** World-space aim direction, or zero when the player is not aiming. */
	UFUNCTION(BlueprintPure, Category = "Combat")
	FVector GetAimDirection() const;

	UFUNCTION(BlueprintPure, Category = "Combat")
	bool IsAiming() const { return !GetAimDirection().IsNearlyZero(); }

	/** True while the player wants to shoot (fire held, or aiming with fire-while-aiming), even between shots. */
	UFUNCTION(BlueprintPure, Category = "Combat")
	bool WantsToFire() const;

	/** Debug: aims (and so fires) as if the aim stick were held at Input (screen space; zero releases it). */
	void DebugSetAimInput(const FVector2D& Input) { AimInput = Input; }

	/** Debug: walks towards screen direction Input, turning back every second (zero stops). */
	/** Debug: taps fire (held 0.1 s) every Period seconds, like clicking each shot (Period <= 0 stops). */
	void DebugSetTapFire(float Period) { DebugTapPeriod = Period; DebugTapTime = 0.f; bFireHeld = false; }

	void DebugSetMoveInput(const FVector2D& Input) { DebugMoveInput = Input; DebugMoveTime = 0.f; }

	/** Debug: camera Length cm from the character's chest at Rotation (Length <= 0 restores the game camera). */
	void DebugSetCloseCamera(float Length, const FRotator& Rotation);

	UFUNCTION(BlueprintPure, Category = "Health")
	bool IsDead() const;

	/** Nearest weapon (non-auto) pickup the player is standing on, if any. */
	UFUNCTION(BlueprintPure, Category = "Items")
	APickupBase* GetInteractablePickup() const;

	UFUNCTION(BlueprintCallable, Category = "Items")
	void AddCoins(int32 Amount);

	UFUNCTION(BlueprintPure, Category = "Items")
	int32 GetCoins() const { return Coins; }

	UPROPERTY(BlueprintAssignable, Category = "Items")
	FOnCoinsChangedSignature OnCoinsChanged;

	/** Keys dropped by enemies; one opens a treasure room. Kept for the whole run, like coins. */
	UFUNCTION(BlueprintCallable, Category = "Items")
	void AddKeys(int32 Amount);

	UFUNCTION(BlueprintPure, Category = "Items")
	int32 GetKeys() const { return Keys; }

	/** Spends one key. False if the player has none. */
	bool UseKey();

	/** Dynamite sticks: StartingDynamite at the start of the run, more dropped by enemies. Kept for the whole run. */
	UFUNCTION(BlueprintCallable, Category = "Items")
	void AddDynamite(int32 Amount);

	UFUNCTION(BlueprintPure, Category = "Items")
	int32 GetDynamite() const { return Dynamite; }

	/** Places a lit stick of dynamite at the player's feet, if there is one left. */
	UFUNCTION(BlueprintCallable, Category = "Items")
	bool PlaceDynamite();

	FORCEINLINE UCameraComponent* GetTopDownCameraComponent() const { return TopDownCameraComponent; }
	FORCEINLINE USpringArmComponent* GetCameraBoom() const { return CameraBoom; }
	/** Ground direction the camera looks along, in degrees (Camera|Style). */
	FORCEINLINE float GetCameraYaw() const { return CameraYaw; }
	FORCEINLINE float GetCameraPitch() const { return CameraPitch; }
	FORCEINLINE UHealthComponent* GetHealthComponent() const { return HealthComponent; }
	FORCEINLINE UWeaponInventoryComponent* GetWeaponInventory() const { return WeaponInventory; }
	FORCEINLINE UPlayerStatsComponent* GetPlayerStats() const { return PlayerStats; }
	FORCEINLINE UCameraFeedbackComponent* GetCameraFeedback() const { return CameraFeedback; }

	/** Selectable looks (male, female): also shown by the character selection screen. */
	const TArray<FPlayerModel>& GetPlayerModels() const { return PlayerModels; }

protected:
	virtual void BeginPlay() override;

	/** Converts a 2D screen-space input (X = right, Y = up) into a world direction for the fixed camera. */
	FVector ScreenInputToWorld(const FVector2D& Input) const;

	UFUNCTION()
	void HandleDeath(UHealthComponent* DeadComponent, AActor* Killer);

	UFUNCTION()
	void HandleHealthChanged(UHealthComponent* ChangedComponent, float CurrentHealth, float MaxHealth, float Delta);

	// --- Input ---
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> AimAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> FireAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> SwitchWeaponAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> InteractAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> PlaceDynamiteAction;

	/** Reloads the active weapon's magazine (R). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> ReloadAction;

	// --- Dynamite ---

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Items|Dynamite")
	TSubclassOf<ADynamite> DynamiteClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Items|Dynamite", meta = (ClampMin = "0"))
	int32 StartingDynamite = 3;

	/** When true, holding an aim direction shoots continuously (twin-stick style). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	bool bFireWhileAiming = true;

	/** Turn speed (degrees/second) used to face the aim direction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement")
	float AimTurnRate = 1440.f;

	/** The camera frames the centre of the current dungeon room instead of following the character. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	bool bFrameCurrentRoom = true;

	/** Seconds the camera takes to move to the next room (ease out). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float RoomCameraMoveTime = 0.35f;

	// --- Diorama camera (STYLE.md section 2) ---

	/** Camera pitch in degrees (negative looks down). STYLE.md: -38 to -42. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera|Style", meta = (ClampMin = "-89", ClampMax = "0"))
	float CameraPitch = -40.f;

	/** Camera yaw in degrees: 45 looks along the room diagonal, isometric style. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera|Style")
	float CameraYaw = 45.f;

	/** Horizontal field of view. Narrow (26-32) to flatten the perspective. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera|Style", meta = (ClampMin = "5", ClampMax = "120"))
	float CameraFieldOfView = 30.f;

	/** Camera distance (cm) from the framed point. Long, to fit a room with the narrow lens. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera|Style", meta = (ClampMin = "0"))
	float CameraArmLength = 4700.f;

	/** Framing shift (cm) towards the camera on the ground plane, to balance the tilted view of the room. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera|Style")
	float CameraFramingOffset = 250.f;

	/** Spring arm lag speed. STYLE.md: 6-8. 0 disables the lag. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera|Style", meta = (ClampMin = "0"))
	float CameraLagSpeed = 7.f;

	/** Depth of field aperture; the focal distance follows the player every frame. STYLE.md: 2.0-2.8. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera|Style", meta = (ClampMin = "0.5"))
	float DepthOfFieldFstop = 2.4f;

	/** Depth of field sensor width (mm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera|Style", meta = (ClampMin = "1"))
	float DepthOfFieldSensorWidth = 36.f;

	/** Parameter collection that receives the player position (wall occlusion dither). Made by setup_diorama_style.py. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera|Style")
	TObjectPtr<UMaterialParameterCollection> WorldInteractionCollection;

	/** Kick the camera on every shot (weapon RecoilStrength). Off: the camera only shakes with explosions and slams. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	bool bCameraRecoilOnFire = false;

	/** Shake the camera when the player takes damage. Off: only explosions and boss slams shake it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	bool bCameraShakeOnDamage = false;

	/** Weapon given at the start of a run. A built-in pistol is used if the asset is missing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	TObjectPtr<UWeaponData> StartingWeapon;

	// --- Model ---

	/** Available player models (POLYGON Explorer Kit male and female) with their hair/hat attachments. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	TArray<FPlayerModel> PlayerModels;

	/** Model used when bRandomPlayerModel is false (0 = male, 1 = female). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model", meta = (ClampMin = "0"))
	int32 PlayerModelIndex = 0;

	/** Pick a random model at the start of every run. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	bool bRandomPlayerModel = false;

	void ApplyPlayerModel();

	/** Components created for the current model's attachments. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> AttachmentComponents;

private:
	void Move(const FInputActionValue& Value);
	void Aim(const FInputActionValue& Value);
	void StopAim(const FInputActionValue& Value);
	void StartFire(const FInputActionValue& Value);
	void StopFire(const FInputActionValue& Value);
	void OnSwitchWeapon(const FInputActionValue& Value);
	void OnInteract(const FInputActionValue& Value);
	void OnPlaceDynamite(const FInputActionValue& Value);
	void OnReload(const FInputActionValue& Value);

	void UpdateFacing(float DeltaSeconds);
	void UpdateFiring();

	/** Moves the camera boom to the current room's centre (or keeps it on the character without a dungeon). */
	void UpdateCamera(float DeltaSeconds);

	/** Applies the Camera|Style values to the boom and camera (pitch, yaw, lens, lag, depth of field). */
	void ApplyCameraStyle();

	/** Keeps the depth of field focused on the player and feeds the player position to WorldInteractionCollection. */
	void UpdateCameraStyle();

	TWeakObjectPtr<ADungeonGenerator> DungeonGenerator;

	/** Camera move between rooms: from, to, and seconds since it started. */
	FVector CameraMoveStart = FVector::ZeroVector;
	FVector CameraMoveTarget = FVector::ZeroVector;
	float CameraMoveElapsed = 0.f;
	bool bCameraPlaced = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCameraComponent> TopDownCameraComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Health", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UHealthComponent> HealthComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UWeaponInventoryComponent> WeaponInventory;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UPlayerStatsComponent> PlayerStats;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCameraFeedbackComponent> CameraFeedback;

	FVector2D AimInput = FVector2D::ZeroVector;
	bool bFireHeld = false;
	int32 Coins = 0;
	int32 Keys = 0;
	int32 Dynamite = 0;

	bool bDebugCloseCamera = false;
	FVector2D DebugMoveInput = FVector2D::ZeroVector;
	float DebugMoveTime = 0.f;
	float DebugTapPeriod = 0.f;
	float DebugTapTime = 0.f;
};
