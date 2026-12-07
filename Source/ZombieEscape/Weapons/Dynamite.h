// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Dynamite.generated.h"

class UMaterialInterface;
class UStaticMeshComponent;

/**
 * Dynamite placed by the player (Q): lies on the floor, its fuse sparks for FuseTime seconds and then it explodes,
 * hurting and pushing every pawn within ExplosionRadius, the player included. Damage falls off towards the edge.
 * Spawn it with the player as Owner and no Instigator (an instigator would make the player immune to it).
 */
UCLASS(Blueprintable)
class ZOMBIEESCAPE_API ADynamite : public AActor
{
	GENERATED_BODY()

public:
	ADynamite();

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	void Explode();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dynamite")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Glowing ball on the tip of the fuse; flickers faster as the fuse burns down. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dynamite")
	TObjectPtr<UStaticMeshComponent> Spark;

	/** Seconds from being placed to the explosion. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dynamite", meta = (ClampMin = "0"))
	float FuseTime = 3.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dynamite", meta = (ClampMin = "0"))
	float ExplosionRadius = 350.f;

	/** Damage at the centre; ExplosionEdgeDamageFraction of it at the edge of the radius. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dynamite", meta = (ClampMin = "0"))
	float ExplosionDamage = 80.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dynamite", meta = (ClampMin = "0", ClampMax = "1"))
	float ExplosionEdgeDamageFraction = 0.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dynamite", meta = (ClampMin = "0"))
	float ExplosionKnockback = 900.f;

	/** Camera shake for the player standing on it; fades out at four times the radius. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dynamite", meta = (ClampMin = "0"))
	float CameraTrauma = 0.7f;

	/** Size of the model (1 = 27 cm long). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dynamite", meta = (ClampMin = "0.1"))
	float ModelScale = 1.5f;

	/** Lit "Color" material on every slot of the model (sticks, bands, fuse, spark). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dynamite")
	TObjectPtr<UMaterialInterface> ModelMaterial;

	/** Colour of each slot of the model: red sticks, dark bands, pale fuse, orange tip. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dynamite")
	TArray<FLinearColor> SlotColors;

	/** Unlit material of the spark, so the toon post-process keeps it bright. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dynamite")
	TObjectPtr<UMaterialInterface> SparkMaterial;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dynamite")
	FLinearColor SparkColor = FLinearColor(2.f, 1.2f, 0.2f);

	/** Spark diameter in cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dynamite", meta = (ClampMin = "0"))
	float SparkSize = 9.f;

	/** Tip of the fuse in the model, in cm from its centre before ModelScale. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dynamite")
	FVector SparkOffset = FVector(13.6f, 0.f, 4.5f);

	/** Flickers per second of the spark when placed and right before exploding. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dynamite", meta = (ClampMin = "0"))
	FVector2D SparkFlickerRate = FVector2D(4.f, 14.f);

private:
	double ExplodeTime = 0.0;
	float SparkPhase = 0.f;
	bool bExploded = false;
};
