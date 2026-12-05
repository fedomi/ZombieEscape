// Copyright Epic Games, Inc. All Rights Reserved.

#include "Enemies/ZombieBTNodes.h"

#include "BehaviorTree/BehaviorTreeComponent.h"
#include "Enemies/ZombieAIController.h"
#include "Enemies/ZombieEscapeEnemyBase.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "Player/ZombieEscapeCharacter.h"
#include "ZombieEscape.h"

namespace
{
	AZombieAIController* GetZombieController(const UBehaviorTreeComponent& OwnerComp)
	{
		return Cast<AZombieAIController>(OwnerComp.GetAIOwner());
	}

	bool IsTargetAlive(const AActor* Target)
	{
		if (Target == nullptr || Target->IsActorBeingDestroyed())
		{
			return false;
		}
		const AZombieEscapeCharacter* Player = Cast<AZombieEscapeCharacter>(Target);
		return Player == nullptr || !Player->IsDead();
	}

	/** Moves towards the target; falls back to a straight line when there is no navmesh yet. */
	void MoveTowards(AZombieAIController* Controller, AActor* Target, float AcceptanceRadius)
	{
		const EPathFollowingRequestResult::Type Result = Controller->MoveToActor(Target, AcceptanceRadius, true, true, false);
		if (Result == EPathFollowingRequestResult::Failed)
		{
			static bool bWarned = false;
			if (!bWarned)
			{
				bWarned = true;
				UE_LOG(LogZombieEscape, Warning, TEXT("%s found no navigation path: moving in a straight line (is there a navmesh?)."),
					*GetNameSafe(Controller->GetPawn()));
			}
			Controller->MoveToActor(Target, AcceptanceRadius, true, false, false);
		}
	}
}

// ---------------------------------------------------------------------------
// Detect player
// ---------------------------------------------------------------------------

UBTService_ZombieDetectPlayer::UBTService_ZombieDetectPlayer()
{
	NodeName = TEXT("Detect Player");
	bNotifyTick = true;
	Interval = 0.25f;
	RandomDeviation = 0.05f;
}

void UBTService_ZombieDetectPlayer::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);

	AZombieAIController* Controller = GetZombieController(OwnerComp);
	AZombieEscapeEnemyBase* Zombie = Controller ? Controller->GetZombie() : nullptr;
	if (Zombie == nullptr || Zombie->IsDead())
	{
		return;
	}

	APawn* Player = UGameplayStatics::GetPlayerPawn(Zombie, 0);
	if (!IsTargetAlive(Player))
	{
		if (Controller->GetTargetActor() != nullptr)
		{
			Controller->SetTargetActor(nullptr);
		}
		return;
	}

	// Once noticed, the player stays the target: zombies are locked in the same room.
	if (Controller->GetTargetActor() == Player)
	{
		return;
	}

	const float Distance = FVector::Dist2D(Zombie->GetActorLocation(), Player->GetActorLocation());
	if (Distance <= Zombie->GetDetectionRadius() && Controller->LineOfSightTo(Player))
	{
		Controller->SetTargetActor(Player);
	}
}

// ---------------------------------------------------------------------------
// Condition
// ---------------------------------------------------------------------------

UBTDecorator_ZombieCondition::UBTDecorator_ZombieCondition()
{
	NodeName = TEXT("Zombie Condition");
}

FString UBTDecorator_ZombieCondition::GetStaticDescription() const
{
	return UEnum::GetValueAsString(Condition);
}

bool UBTDecorator_ZombieCondition::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
	const AZombieAIController* Controller = GetZombieController(OwnerComp);
	const AZombieEscapeEnemyBase* Zombie = Controller ? Controller->GetZombie() : nullptr;
	const AActor* Target = Controller ? Controller->GetTargetActor() : nullptr;
	if (Zombie == nullptr || !Zombie->IsActive() || Zombie->IsBusy() || !IsTargetAlive(Target))
	{
		return false;
	}

	switch (Condition)
	{
	case EZombieCondition::HasTarget:
		return true;
	case EZombieCondition::TargetInAttackRange:
		return Zombie->IsInAttackRange(Target);
	case EZombieCondition::TargetTooClose:
		// Keep attacking if cornered: only back off while the attack is cooling down.
		return Zombie->IsTooClose(Target) && !Zombie->CanAttack();
	}
	return false;
}

// ---------------------------------------------------------------------------
// Chase
// ---------------------------------------------------------------------------

UBTTask_ZombieChase::UBTTask_ZombieChase()
{
	NodeName = TEXT("Chase Target");
	bNotifyTick = true;
	bCreateNodeInstance = true;
}

EBTNodeResult::Type UBTTask_ZombieChase::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AZombieAIController* Controller = GetZombieController(OwnerComp);
	AZombieEscapeEnemyBase* Zombie = Controller ? Controller->GetZombie() : nullptr;
	AActor* Target = Controller ? Controller->GetTargetActor() : nullptr;
	if (Zombie == nullptr || !IsTargetAlive(Target))
	{
		return EBTNodeResult::Failed;
	}
	if (Zombie->IsInAttackRange(Target))
	{
		return EBTNodeResult::Succeeded;
	}

	Elapsed = 0.f;
	if (Controller->GetMoveStatus() != EPathFollowingStatus::Moving)
	{
		MoveTowards(Controller, Target, FMath::Max(5.f, Zombie->GetAttackRange() * 0.5f));
	}
	return EBTNodeResult::InProgress;
}

void UBTTask_ZombieChase::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	AZombieAIController* Controller = GetZombieController(OwnerComp);
	AZombieEscapeEnemyBase* Zombie = Controller ? Controller->GetZombie() : nullptr;
	AActor* Target = Controller ? Controller->GetTargetActor() : nullptr;
	if (Zombie == nullptr || !Zombie->IsActive() || Zombie->IsBusy() || !IsTargetAlive(Target))
	{
		if (Controller)
		{
			Controller->StopMovement();
		}
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	if (Zombie->IsInAttackRange(Target))
	{
		Controller->StopMovement();
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
		return;
	}

	Elapsed += DeltaSeconds;
	if (Elapsed >= RepathTime)
	{
		// Keep walking; finishing just lets the tree re-check the other branches.
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
		return;
	}

	if (Controller->GetMoveStatus() == EPathFollowingStatus::Idle)
	{
		MoveTowards(Controller, Target, FMath::Max(5.f, Zombie->GetAttackRange() * 0.5f));
	}
}

EBTNodeResult::Type UBTTask_ZombieChase::AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	if (AZombieAIController* Controller = GetZombieController(OwnerComp))
	{
		Controller->StopMovement();
	}
	return EBTNodeResult::Aborted;
}

// ---------------------------------------------------------------------------
// Attack
// ---------------------------------------------------------------------------

UBTTask_ZombieAttack::UBTTask_ZombieAttack()
{
	NodeName = TEXT("Attack Target");
	bNotifyTick = true;
	bCreateNodeInstance = true;
}

EBTNodeResult::Type UBTTask_ZombieAttack::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AZombieAIController* Controller = GetZombieController(OwnerComp);
	AZombieEscapeEnemyBase* Zombie = Controller ? Controller->GetZombie() : nullptr;
	AActor* Target = Controller ? Controller->GetTargetActor() : nullptr;
	if (Zombie == nullptr || !IsTargetAlive(Target) || !Zombie->IsInAttackRange(Target))
	{
		return EBTNodeResult::Failed;
	}

	bAttackStarted = false;
	Controller->StopMovement();
	return EBTNodeResult::InProgress;
}

void UBTTask_ZombieAttack::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	AZombieAIController* Controller = GetZombieController(OwnerComp);
	AZombieEscapeEnemyBase* Zombie = Controller ? Controller->GetZombie() : nullptr;
	AActor* Target = Controller ? Controller->GetTargetActor() : nullptr;
	if (Zombie == nullptr || Zombie->IsDead() || !IsTargetAlive(Target) || (!bAttackStarted && Zombie->IsBusy()))
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	if (bAttackStarted)
	{
		if (!Zombie->IsAttacking())
		{
			FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
		}
		return;
	}

	// Waiting for the cooldown: face the target, give up if it walks away.
	const FVector ToTarget = (Target->GetActorLocation() - Zombie->GetActorLocation()).GetSafeNormal2D();
	if (!ToTarget.IsNearlyZero())
	{
		const FRotator Desired = ToTarget.Rotation();
		Zombie->SetActorRotation(FMath::RInterpConstantTo(Zombie->GetActorRotation(), Desired, DeltaSeconds, 540.f));
	}

	// Out of reach -> chase. Ranged zombies cooling down with the target in their face -> back off.
	if (!Zombie->IsInAttackRange(Target) || (Zombie->IsTooClose(Target) && !Zombie->CanAttack()))
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	if (Zombie->CanAttack())
	{
		Zombie->StartAttack(Target);
		bAttackStarted = true;
	}
}

// ---------------------------------------------------------------------------
// Keep distance
// ---------------------------------------------------------------------------

UBTTask_ZombieKeepDistance::UBTTask_ZombieKeepDistance()
{
	NodeName = TEXT("Keep Distance");
	bNotifyTick = true;
	bCreateNodeInstance = true;
}

EBTNodeResult::Type UBTTask_ZombieKeepDistance::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AZombieAIController* Controller = GetZombieController(OwnerComp);
	AZombieEscapeEnemyBase* Zombie = Controller ? Controller->GetZombie() : nullptr;
	AActor* Target = Controller ? Controller->GetTargetActor() : nullptr;
	if (Zombie == nullptr || !IsTargetAlive(Target))
	{
		return EBTNodeResult::Failed;
	}

	FVector Away = (Zombie->GetActorLocation() - Target->GetActorLocation()).GetSafeNormal2D();
	if (Away.IsNearlyZero())
	{
		Away = -Zombie->GetActorForwardVector();
	}
	// Slight random sidestep so it doesn't back straight into a wall every time.
	Away = Away.RotateAngleAxis(FMath::FRandRange(-35.f, 35.f), FVector::UpVector);
	FVector Destination = Zombie->GetActorLocation() + Away * Zombie->GetPreferredMinDistance();

	if (const UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Zombie->GetWorld()))
	{
		FNavLocation Projected;
		if (NavSys->ProjectPointToNavigation(Destination, Projected, FVector(200.f, 200.f, 300.f)))
		{
			Destination = Projected.Location;
		}
	}

	Elapsed = 0.f;
	if (Controller->MoveToLocation(Destination, 20.f, false) == EPathFollowingRequestResult::Failed)
	{
		return EBTNodeResult::Failed;
	}
	return EBTNodeResult::InProgress;
}

void UBTTask_ZombieKeepDistance::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	AZombieAIController* Controller = GetZombieController(OwnerComp);
	AZombieEscapeEnemyBase* Zombie = Controller ? Controller->GetZombie() : nullptr;
	if (Zombie == nullptr || Zombie->IsDead())
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	Elapsed += DeltaSeconds;
	if (Elapsed >= MaxRetreatTime || Controller->GetMoveStatus() == EPathFollowingStatus::Idle)
	{
		Controller->StopMovement();
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
	}
}

EBTNodeResult::Type UBTTask_ZombieKeepDistance::AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	if (AZombieAIController* Controller = GetZombieController(OwnerComp))
	{
		Controller->StopMovement();
	}
	return EBTNodeResult::Aborted;
}

// ---------------------------------------------------------------------------
// Idle
// ---------------------------------------------------------------------------

UBTTask_ZombieIdle::UBTTask_ZombieIdle()
{
	NodeName = TEXT("Idle");
	bNotifyTick = true;
	bCreateNodeInstance = true;
}

EBTNodeResult::Type UBTTask_ZombieIdle::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	Elapsed = 0.f;
	return EBTNodeResult::InProgress;
}

void UBTTask_ZombieIdle::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Elapsed += DeltaSeconds;
	if (Elapsed >= Duration)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
	}
}
