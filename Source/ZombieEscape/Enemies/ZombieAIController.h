// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "ZombieAIController.generated.h"

class AZombieEscapeEnemyBase;
class UBehaviorTree;
class UBlackboardData;

/**
 * Runs the zombie behavior tree. If no BehaviorTreeAsset is assigned, it builds the default tree in code:
 *
 *   Selector                          [Service: Detect Player]
 *   |- Sequence    (HasTarget)
 *   |  '- Selector
 *   |     |- Keep Distance   (TargetTooClose)       -> ranged zombies back off
 *   |     |- Attack Target   (TargetInAttackRange)
 *   |     '- Chase Target
 *   '- Idle
 */
UCLASS()
class ZOMBIEESCAPE_API AZombieAIController : public AAIController
{
	GENERATED_BODY()

public:
	AZombieAIController();

	static const FName TargetActorKey;

	UFUNCTION(BlueprintPure, Category = "AI")
	AActor* GetTargetActor() const { return TargetActor.Get(); }

	UFUNCTION(BlueprintCallable, Category = "AI")
	void SetTargetActor(AActor* NewTarget);

	AZombieEscapeEnemyBase* GetZombie() const;

protected:
	virtual void OnPossess(APawn* InPawn) override;

	/** Optional editor-made tree. Leave empty to use the tree built in code. */
	UPROPERTY(EditDefaultsOnly, Category = "AI")
	TObjectPtr<UBehaviorTree> BehaviorTreeAsset;

private:
	UBehaviorTree* BuildDefaultBehaviorTree();

	UPROPERTY(Transient)
	TObjectPtr<UBehaviorTree> RuntimeBehaviorTree;

	TWeakObjectPtr<AActor> TargetActor;
};
