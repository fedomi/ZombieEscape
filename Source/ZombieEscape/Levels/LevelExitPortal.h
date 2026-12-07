// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LevelExitPortal.generated.h"

class ADungeonGenerator;
class UMaterialInterface;
class USphereComponent;
class UStaticMeshComponent;

/**
 * Round trapdoor in the centre of the boss room. It is there, shut, from the start of the level; when the boss dies
 * its two halves swing down on hinges at the rim and uncover a black hole: stepping in descends to the next level.
 * Models from Tools/Blender/build_item_models.py (SM_TrapdoorHalf, SM_TrapdoorRim), imported by setup_item_meshes.py.
 */
UCLASS(Blueprintable)
class ZOMBIEESCAPE_API ALevelExitPortal : public AActor
{
	GENERATED_BODY()

public:
	ALevelExitPortal();

	virtual void Tick(float DeltaSeconds) override;

	void SetGenerator(ADungeonGenerator* InGenerator);

	/** Swings the doors open; the hole works as an exit once they are open. */
	UFUNCTION(BlueprintCallable, Category = "Portal")
	void Open();

	UFUNCTION(BlueprintPure, Category = "Portal")
	bool IsOpen() const { return bOpen; }

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void OnPortalOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	/** Takes the player down if they stand in the open hole. */
	void CheckPlayerInside();

	UPROPERTY(VisibleAnywhere, Category = "Portal")
	TObjectPtr<USphereComponent> Trigger;

	/** Black disc: the hole under the doors. */
	UPROPERTY(VisibleAnywhere, Category = "Portal")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Portal")
	TObjectPtr<UStaticMeshComponent> Rim;

	/** Hinges on opposite sides of the rim; each door half turns around its hinge. */
	UPROPERTY(VisibleAnywhere, Category = "Portal")
	TObjectPtr<USceneComponent> HingeA;

	UPROPERTY(VisibleAnywhere, Category = "Portal")
	TObjectPtr<USceneComponent> HingeB;

	UPROPERTY(VisibleAnywhere, Category = "Portal")
	TObjectPtr<UStaticMeshComponent> DoorA;

	UPROPERTY(VisibleAnywhere, Category = "Portal")
	TObjectPtr<UStaticMeshComponent> DoorB;

	/** Short delay so the portal can't be used the very frame the boss dies under the player (counted from Open). */
	UPROPERTY(EditAnywhere, Category = "Portal")
	float ArmDelay = 1.f;

	/** Seconds the doors take to swing open. */
	UPROPERTY(EditAnywhere, Category = "Portal", meta = (ClampMin = "0"))
	float OpenTime = 1.f;

	/** Degrees each half turns down into the hole (90 = hanging straight down). */
	UPROPERTY(EditAnywhere, Category = "Portal", meta = (ClampMin = "0", ClampMax = "180"))
	float OpenAngle = 100.f;

	/** Distance from the centre to each hinge, in cm: the radius of the door model. */
	UPROPERTY(EditDefaultsOnly, Category = "Portal", meta = (ClampMin = "0"))
	float DoorRadius = 97.f;

	/** Height of the bottom of the doors above the floor, in cm (they lie over the hole). */
	UPROPERTY(EditDefaultsOnly, Category = "Portal", meta = (ClampMin = "0"))
	float DoorHeight = 1.5f;

	/** Lit "Color" material on the doors and the rim. */
	UPROPERTY(EditDefaultsOnly, Category = "Portal")
	TObjectPtr<UMaterialInterface> TrapdoorMaterial;

	/** Colour of each slot of the door model: wood, iron, plank seams. */
	UPROPERTY(EditDefaultsOnly, Category = "Portal")
	TArray<FLinearColor> DoorColors;

	UPROPERTY(EditDefaultsOnly, Category = "Portal")
	FLinearColor RimColor = FLinearColor(0.32f, 0.3f, 0.28f);

	UPROPERTY(EditDefaultsOnly, Category = "Portal")
	FLinearColor HoleColor = FLinearColor(0.01f, 0.01f, 0.01f);

private:
	void SetDoorAngle(float Angle);

	TWeakObjectPtr<ADungeonGenerator> Generator;
	double OpenStartTime = 0.0;
	double ArmedTime = 0.0;
	bool bOpen = false;
	bool bUsed = false;
};
