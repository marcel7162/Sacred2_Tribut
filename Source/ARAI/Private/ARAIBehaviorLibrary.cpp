#include "ARAIBehaviorLibrary.h"
#include "ARAIBlackboardKeys.h"
#include "ARBTNodes.h"
#include "AREnemyArchetype.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardData.h"
#include "BehaviorTree/BTCompositeNode.h"
#include "BehaviorTree/Composites/BTComposite_Selector.h"
#include "BehaviorTree/Composites/BTComposite_Sequence.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Bool.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Object.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Vector.h"

namespace
{
	template <typename TKeyType>
	void AddKey(UBlackboardData* BB, FName Name)
	{
		FBlackboardEntry& Entry = BB->Keys.AddDefaulted_GetRef();
		Entry.EntryName = Name;
		Entry.KeyType = NewObject<TKeyType>(BB);
	}

	/** Small helper to keep the tree definition readable. */
	struct FTreeWriter
	{
		UBehaviorTree* Tree;

		template <typename TComposite>
		TComposite* Composite(const TCHAR* Name)
		{
			TComposite* Node = NewObject<TComposite>(Tree);
			Node->NodeName = Name;
			return Node;
		}

		template <typename TNode>
		TNode* Node()
		{
			return NewObject<TNode>(Tree);
		}

		static FBTCompositeChild& AddChild(UBTCompositeNode* Parent, UBTCompositeNode* Child, UBTDecorator* Decorator = nullptr)
		{
			FBTCompositeChild& Entry = Parent->Children.AddDefaulted_GetRef();
			Entry.ChildComposite = Child;
			if (Decorator)
			{
				Entry.Decorators.Add(Decorator);
			}
			return Entry;
		}

		static FBTCompositeChild& AddTask(UBTCompositeNode* Parent, UBTTaskNode* Task, UBTDecorator* Decorator = nullptr)
		{
			FBTCompositeChild& Entry = Parent->Children.AddDefaulted_GetRef();
			Entry.ChildTask = Task;
			if (Decorator)
			{
				Entry.Decorators.Add(Decorator);
			}
			return Entry;
		}

		UARBTDecorator_KeySet* IsSet(FName Key, EBTFlowAbortMode::Type Abort)
		{
			UARBTDecorator_KeySet* Decorator = Node<UARBTDecorator_KeySet>();
			Decorator->Configure(Key, Abort);
			return Decorator;
		}

		UARBTTask_MoveToConfigured* MoveTo(FName Key, float Radius, bool bTrack)
		{
			UARBTTask_MoveToConfigured* Task = Node<UARBTTask_MoveToConfigured>();
			Task->Configure(Key, Radius, bTrack);
			return Task;
		}

		UARBTTask_WaitConfigured* Wait(float Seconds, float Deviation)
		{
			UARBTTask_WaitConfigured* Task = Node<UARBTTask_WaitConfigured>();
			Task->Configure(Seconds, Deviation);
			return Task;
		}

		UARBTTask_FindLocation* Find(EARLocationQuery Query, float Distance)
		{
			UARBTTask_FindLocation* Task = Node<UARBTTask_FindLocation>();
			Task->Query = Query;
			Task->Distance = Distance;
			return Task;
		}
	};
}

UBlackboardData* UARAIBehaviorLibrary::GetDefaultBlackboard()
{
	if (!Blackboard)
	{
		Blackboard = NewObject<UBlackboardData>(this, TEXT("BB_AREnemy"));
		AddKey<UBlackboardKeyType_Object>(Blackboard, ARBlackboardKeys::TargetActor);
		AddKey<UBlackboardKeyType_Vector>(Blackboard, ARBlackboardKeys::HomeLocation);
		AddKey<UBlackboardKeyType_Vector>(Blackboard, ARBlackboardKeys::MoveLocation);
		AddKey<UBlackboardKeyType_Vector>(Blackboard, ARBlackboardKeys::NoiseLocation);
		AddKey<UBlackboardKeyType_Bool>(Blackboard, ARBlackboardKeys::ShouldFlee);
		AddKey<UBlackboardKeyType_Bool>(Blackboard, ARBlackboardKeys::InAttackRange);
		AddKey<UBlackboardKeyType_Bool>(Blackboard, ARBlackboardKeys::TooClose);
	}
	return Blackboard;
}

UBehaviorTree* UARAIBehaviorLibrary::GetDefaultTree(const UAREnemyArchetype& Archetype)
{
	const FObjectKey Key(&Archetype);
	if (const TWeakObjectPtr<UBehaviorTree>* Found = TreesByArchetype.Find(Key))
	{
		if (UBehaviorTree* Existing = Found->Get())
		{
			return Existing;
		}
	}
	UBehaviorTree* Tree = BuildTree(Archetype);
	OwnedTrees.Add(Tree);
	TreesByArchetype.Add(Key, Tree);
	return Tree;
}

UBehaviorTree* UARAIBehaviorLibrary::BuildTree(const UAREnemyArchetype& Archetype)
{
	UBehaviorTree* Tree = NewObject<UBehaviorTree>(this, *FString::Printf(TEXT("BT_%s"), *Archetype.GetName()));
	Tree->BlackboardAsset = GetDefaultBlackboard();
	FTreeWriter W{ Tree };

	UBTComposite_Selector* Root = W.Composite<UBTComposite_Selector>(TEXT("Root"));
	Root->Services.Add(W.Node<UARBTService_CombatState>());
	Tree->RootNode = Root;

	// Flee
	{
		UBTComposite_Sequence* Flee = W.Composite<UBTComposite_Sequence>(TEXT("Flee"));
		FTreeWriter::AddTask(Flee, W.Find(EARLocationQuery::AwayFromTarget, 1500.f));
		FTreeWriter::AddTask(Flee, W.MoveTo(ARBlackboardKeys::MoveLocation, 80.f, false));
		FTreeWriter::AddChild(Root, Flee, W.IsSet(ARBlackboardKeys::ShouldFlee, EBTFlowAbortMode::Both));
	}

	// Combat
	{
		UBTComposite_Sequence* Combat = W.Composite<UBTComposite_Sequence>(TEXT("Combat"));
		FTreeWriter::AddTask(Combat, W.Node<UARBTTask_CallReinforcements>());

		UBTComposite_Selector* Engage = W.Composite<UBTComposite_Selector>(TEXT("Engage"));
		if (Archetype.PreferredMinDistance > 0.f)
		{
			UBTComposite_Sequence* Keep = W.Composite<UBTComposite_Sequence>(TEXT("KeepDistance"));
			FTreeWriter::AddTask(Keep, W.Find(EARLocationQuery::AwayFromTarget, Archetype.PreferredMinDistance * 1.3f));
			FTreeWriter::AddTask(Keep, W.MoveTo(ARBlackboardKeys::MoveLocation, 60.f, false));
			FTreeWriter::AddChild(Engage, Keep, W.IsSet(ARBlackboardKeys::TooClose, EBTFlowAbortMode::LowerPriority));
		}
		{
			UBTComposite_Sequence* Attack = W.Composite<UBTComposite_Sequence>(TEXT("Attack"));
			FTreeWriter::AddTask(Attack, W.Node<UARBTTask_ActivateAbility>());
			FTreeWriter::AddTask(Attack, W.Wait(0.35f, 0.2f));
			FTreeWriter::AddChild(Engage, Attack, W.IsSet(ARBlackboardKeys::InAttackRange, EBTFlowAbortMode::LowerPriority));
		}
		FTreeWriter::AddTask(Engage, W.MoveTo(ARBlackboardKeys::TargetActor, Archetype.AttackRange * 0.7f, true));

		FTreeWriter::AddChild(Combat, Engage);
		FTreeWriter::AddChild(Root, Combat, W.IsSet(ARBlackboardKeys::TargetActor, EBTFlowAbortMode::Both));
	}

	// Investigate
	{
		UBTComposite_Sequence* Investigate = W.Composite<UBTComposite_Sequence>(TEXT("Investigate"));
		// FromNoise consumes the key first, so an unreachable noise cannot loop the branch.
		FTreeWriter::AddTask(Investigate, W.Find(EARLocationQuery::FromNoise, 0.f));
		FTreeWriter::AddTask(Investigate, W.MoveTo(ARBlackboardKeys::MoveLocation, 120.f, false));
		FTreeWriter::AddTask(Investigate, W.Wait(2.5f, 1.f));
		FTreeWriter::AddChild(Root, Investigate, W.IsSet(ARBlackboardKeys::NoiseLocation, EBTFlowAbortMode::LowerPriority));
	}

	// Patrol
	{
		UBTComposite_Sequence* Patrol = W.Composite<UBTComposite_Sequence>(TEXT("Patrol"));
		FTreeWriter::AddTask(Patrol, W.Find(EARLocationQuery::RandomAroundHome, 0.f));
		FTreeWriter::AddTask(Patrol, W.MoveTo(ARBlackboardKeys::MoveLocation, 60.f, false));
		FTreeWriter::AddTask(Patrol, W.Wait(4.f, 2.f));
		FTreeWriter::AddChild(Root, Patrol);
	}

	return Tree;
}
