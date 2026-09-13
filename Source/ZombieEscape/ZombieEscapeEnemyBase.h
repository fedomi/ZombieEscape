// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ZombieEscapeEnemyBase.generated.h"

UCLASS(Blueprintable)
class ZOMBIEESCAPE_API AZombieEscapeEnemyBase : public ACharacter
{
	GENERATED_BODY()

public:
	AZombieEscapeEnemyBase();

	FORCEINLINE float GetHealth() const { return Health; }
	FORCEINLINE float GetMovementSpeed() const { return MovementSpeed; }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Stats, meta = (AllowPrivateAccess = "true"))
	float Health;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Stats, meta = (AllowPrivateAccess = "true"))
	float MovementSpeed;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = Visual, meta = (AllowPrivateAccess = "true"))
	class UStaticMeshComponent* VisualMesh;
};