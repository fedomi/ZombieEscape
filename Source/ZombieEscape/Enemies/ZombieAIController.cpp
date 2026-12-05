// Copyright Epic Games, Inc. All Rights Reserved.

#include "Enemies/ZombieAIController.h"

#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Object.h"
#include "BehaviorTree/Composites/BTComposite_Selector.h"
#include "BehaviorTree/Composites/BTComposite_Sequence.h"
#include "Enemies/ZombieBTNodes.h"
#include "Enemies/ZombieEscapeEnemyBase.h"
#include "ZombieEscape.h"

const FName AZombieAIController::TargetActorKey(TEXT("TargetActor"));

AZombieAIController::AZombieAIController()
{
	bStartAILogicOnPossess = true;
	bSetControlRotationFromPawnOrientation = true;
}

AZombieEscapeEnemyBase* AZombieAIController::GetZombie() const
{
	return Cast<AZombieEscapeEnemyBase>(GetPawn());
}

void AZombieAIController::SetTargetActor(AActor* NewTarget)
{
	TargetActor = NewTarget;
	if (UBlackboardComponent* BlackboardComp = GetBlackboardComponent())
	{
		BlackboardComp->SetValueAsObject(TargetActorKey, NewTarget);
	}
}

void AZombieAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	UBehaviorTree* Tree = BehaviorTreeAsset ? BehaviorTreeAsset.Get() : BuildDefaultBehaviorTree();
	if (Tree == nullptr || !RunBehaviorTree(Tree))
	{
		UE_LOG(LogZombieEscape, Error, TEXT("%s could not start its behavior tree."), *GetNameSafe(this));
	}
}

namespace
{
	void AddChild(UBTCompositeNode* Parent, UBTNode* Child, std::initializer_list<UBTDecorator*> Decorators = {})
	{
		FBTCompositeChild& Entry = Parent->Children.AddDefaulted_GetRef();
		if (UBTCompositeNode* Composite = Cast<UBTCompositeNode>(Child))
		{
			Entry.ChildComposite = Composite;
		}
		else
		{
			Entry.ChildTask = CastChecked<UBTTaskNode>(Child);
		}
		for (UBTDecorator* Decorator : Decorators)
		{
			Entry.Decorators.Add(Decorator);
		}
	}

	UBTDecorator_ZombieCondition* MakeCondition(UObject* Outer, EZombieCondition Condition)
	{
		UBTDecorator_ZombieCondition* Decorator = NewObject<UBTDecorator_ZombieCondition>(Outer);
		Decorator->Condition = Condition;
		return Decorator;
	}
}

UBehaviorTree* AZombieAIController::BuildDefaultBehaviorTree()
{
	if (RuntimeBehaviorTree != nullptr)
	{
		return RuntimeBehaviorTree;
	}

	UBehaviorTree* Tree = NewObject<UBehaviorTree>(this, TEXT("BT_Zombie_Default"));

	UBlackboardData* BlackboardData = NewObject<UBlackboardData>(Tree, TEXT("BB_Zombie_Default"));
	if (UBlackboardKeyType_Object* TargetKey = BlackboardData->UpdatePersistentKey<UBlackboardKeyType_Object>(TargetActorKey))
	{
		TargetKey->BaseClass = AActor::StaticClass();
	}
	BlackboardData->UpdateParentKeys();
	BlackboardData->UpdateKeyIDs();
	Tree->BlackboardAsset = BlackboardData;

	UBTComposite_Selector* Root = NewObject<UBTComposite_Selector>(Tree, TEXT("Root"));
	Root->Services.Add(NewObject<UBTService_ZombieDetectPlayer>(Tree));

	UBTComposite_Sequence* CombatSequence = NewObject<UBTComposite_Sequence>(Tree, TEXT("Combat"));
	UBTComposite_Selector* CombatChoice = NewObject<UBTComposite_Selector>(Tree, TEXT("CombatChoice"));
	AddChild(CombatSequence, CombatChoice);

	AddChild(CombatChoice, NewObject<UBTTask_ZombieKeepDistance>(Tree), { MakeCondition(Tree, EZombieCondition::TargetTooClose) });
	AddChild(CombatChoice, NewObject<UBTTask_ZombieAttack>(Tree), { MakeCondition(Tree, EZombieCondition::TargetInAttackRange) });
	AddChild(CombatChoice, NewObject<UBTTask_ZombieChase>(Tree));

	AddChild(Root, CombatSequence, { MakeCondition(Tree, EZombieCondition::HasTarget) });
	AddChild(Root, NewObject<UBTTask_ZombieIdle>(Tree));

	Tree->RootNode = Root;
	RuntimeBehaviorTree = Tree;
	return Tree;
}
