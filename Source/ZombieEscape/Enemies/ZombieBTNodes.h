// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTDecorator.h"
#include "BehaviorTree/BTService.h"
#include "BehaviorTree/BTTaskNode.h"
#include "ZombieBTNodes.generated.h"

/**
 * Behavior tree nodes shared by every zombie. They talk to AZombieEscapeEnemyBase through
 * AZombieAIController, so the same tree drives melee, ranged and explosive zombies:
 * each type only changes its stats and its ExecuteAttack.
 */

/** Detects the player (radius + line of sight) and stores it as the controller's target. */
UCLASS(meta = (DisplayName = "Zombie: Detect Player"))
class ZOMBIEESCAPE_API UBTService_ZombieDetectPlayer : public UBTService
{
	GENERATED_BODY()

public:
	UBTService_ZombieDetectPlayer();

protected:
	virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
};

UENUM()
enum class EZombieCondition : uint8
{
	HasTarget,
	TargetInAttackRange,
	TargetTooClose
};

/** Checks a zombie condition. Tasks are short, so the tree re-evaluates often without abort observers. */
UCLASS(meta = (DisplayName = "Zombie: Condition"))
class ZOMBIEESCAPE_API UBTDecorator_ZombieCondition : public UBTDecorator
{
	GENERATED_BODY()

public:
	UBTDecorator_ZombieCondition();

	UPROPERTY(EditAnywhere, Category = "Condition")
	EZombieCondition Condition = EZombieCondition::HasTarget;

	virtual FString GetStaticDescription() const override;

protected:
	virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;
};

/** Walks towards the target until in attack range (or RepathTime elapses, to re-evaluate the tree). */
UCLASS(meta = (DisplayName = "Zombie: Chase Target"))
class ZOMBIEESCAPE_API UBTTask_ZombieChase : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_ZombieChase();

	UPROPERTY(EditAnywhere, Category = "Chase")
	float RepathTime = 0.5f;

protected:
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

private:
	float Elapsed = 0.f;
};

/** Faces the target, waits for the cooldown and performs one attack (wind-up included). */
UCLASS(meta = (DisplayName = "Zombie: Attack Target"))
class ZOMBIEESCAPE_API UBTTask_ZombieAttack : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_ZombieAttack();

protected:
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

private:
	bool bAttackStarted = false;
};

/** Ranged zombies: steps away from the target to keep their preferred distance. */
UCLASS(meta = (DisplayName = "Zombie: Keep Distance"))
class ZOMBIEESCAPE_API UBTTask_ZombieKeepDistance : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_ZombieKeepDistance();

	UPROPERTY(EditAnywhere, Category = "Retreat")
	float MaxRetreatTime = 0.8f;

protected:
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

private:
	float Elapsed = 0.f;
};

/** Idle: stands still for a moment (no target yet, or still emerging from the ground). */
UCLASS(meta = (DisplayName = "Zombie: Idle"))
class ZOMBIEESCAPE_API UBTTask_ZombieIdle : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_ZombieIdle();

	UPROPERTY(EditAnywhere, Category = "Idle")
	float Duration = 0.3f;

protected:
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

private:
	float Elapsed = 0.f;
};
