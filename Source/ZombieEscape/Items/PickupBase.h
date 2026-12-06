// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/GameFeedback.h"
#include "PickupBase.generated.h"

class AZombieEscapeCharacter;
class UMaterialInterface;
class USphereComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Base of every item lying on the floor. Auto pickups are collected on touch (ammo, coins);
 * the rest wait for the Interact action while the player stands on them (weapons).
 */
UCLASS(Abstract, Blueprintable)
class ZOMBIEESCAPE_API APickupBase : public AActor
{
	GENERATED_BODY()

public:
	APickupBase();

	virtual void Tick(float DeltaSeconds) override;

	/** Tries to give the item to Character. Destroys the pickup and returns true on success. */
	UFUNCTION(BlueprintCallable, Category = "Pickup")
	bool TryPickup(AZombieEscapeCharacter* Character);

	UFUNCTION(BlueprintPure, Category = "Pickup")
	bool IsAutoPickup() const { return bAutoPickup; }

	/** Text shown by the HUD while the player can interact with this pickup (includes the price). */
	FText GetFullPromptText() const;

	/** Turns the pickup into a shop article: it must be bought with Interact. Call before BeginPlay. */
	UFUNCTION(BlueprintCallable, Category = "Pickup")
	void SetShopPrice(int32 InPrice);

	UFUNCTION(BlueprintPure, Category = "Pickup")
	int32 GetPrice() const { return Price; }

	/** Default price of this pickup when sold in a shop. */
	virtual int32 GetDefaultShopPrice() const { return 10; }

	/** Shows the pickup on a stone pedestal (shop articles, treasure items). Call before BeginPlay. */
	UFUNCTION(BlueprintCallable, Category = "Pickup")
	void SetOnPedestal(bool bInOnPedestal) { bOnPedestal = bInOnPedestal; }

protected:
	virtual void BeginPlay() override;

	/** Name of the item, used in the prompt. */
	virtual FText GetPromptText() const;

	/** Sound played when collected. */
	virtual EFeedbackSound GetPickupSound() const { return EFeedbackSound::Pickup; }

	/** Gives the item. Return false to leave the pickup on the floor (e.g. ammo already full). */
	virtual bool ApplyPickup(AZombieEscapeCharacter* Character) PURE_VIRTUAL(APickupBase::ApplyPickup, return false;);

	void SetMeshColor(const FLinearColor& Color);

	/** Whether a magnetic pickup should fly to Character right now (e.g. not when the ammo is full). */
	virtual bool CanBeAttractedBy(const AZombieEscapeCharacter* Character) const { return true; }

	/** Flies towards the player when inside the player's MagnetRadius stat (free pickups only). */
	void UpdateMagnet(float DeltaSeconds);

	UFUNCTION()
	void OnPickupOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pickup")
	TObjectPtr<USphereComponent> PickupSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pickup")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickup")
	bool bAutoPickup = true;

	/** Seconds after spawning before an auto pickup can be collected (lets loot visibly pop out). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickup")
	float PickupDelay = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickup")
	float SpinSpeed = 90.f;

	/** Pulled by the scrap magnet item (ammo, coins). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pickup|Magnet")
	bool bMagnetic = false;

	/** Speed in cm/s at which a magnetic pickup flies to the player. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pickup|Magnet", meta = (ClampMin = "0", EditCondition = "bMagnetic"))
	float MagnetSpeed = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickup")
	float BobHeight = 10.f;

	/** Coins needed to take it (0 = free). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickup", meta = (ClampMin = "0"))
	int32 Price = 0;

	// --- Pedestal ---

	/** Stands on a stone pedestal; the item floats above it at PedestalItemHeight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickup|Pedestal")
	bool bOnPedestal = false;

	/** Pedestal model (SM_Pedestal, made in Blender: 55 cm tall, pivot on the floor). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pickup|Pedestal")
	TObjectPtr<UStaticMesh> PedestalMesh;

	/** Lit material of the pedestal, tinted through its "Color" parameter. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pickup|Pedestal")
	TObjectPtr<UMaterialInterface> PedestalMaterial;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pickup|Pedestal")
	FLinearColor PedestalColor = FLinearColor(0.16f, 0.15f, 0.14f);

	/** Height of the floor below the actor (pickups are spawned 50 cm above the floor). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pickup|Pedestal")
	float PedestalFloorZ = -50.f;

	/** Height of the item mesh above the actor while on the pedestal (the pedestal top is at +5). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pickup|Pedestal")
	float PedestalItemHeight = 60.f;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Pedestal;

private:
	/** Creates the pedestal component and lifts the item onto it (bOnPedestal). */
	void SetupPedestal();

	FVector BaseMeshLocation = FVector::ZeroVector;
	double SpawnTime = 0.0;
};
