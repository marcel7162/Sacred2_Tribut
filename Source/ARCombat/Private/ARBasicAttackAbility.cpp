#include "ARBasicAttackAbility.h"
#include "ARAttackSetDefinition.h"
#include "ARGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"

UARBasicAttackAbility::UARBasicAttackAbility()
{
	SetAssetTags(FGameplayTagContainer(ARTags::Ability_Attack_Basic));
}

const UARAttackSetDefinition* UARBasicAttackAbility::ResolveAttackSet(const FGameplayAbilityActorInfo* ActorInfo, FGameplayAbilitySpecHandle Handle) const
{
	if (ActorInfo && ActorInfo->AbilitySystemComponent.IsValid())
	{
		if (const FGameplayAbilitySpec* Spec = ActorInfo->AbilitySystemComponent->FindAbilitySpecFromHandle(Handle))
		{
			if (const UARAttackSetDefinition* FromSpec = Cast<UARAttackSetDefinition>(Spec->SourceObject.Get()))
			{
				return FromSpec;
			}
		}
	}
	return DefaultAttackSet;
}

bool UARBasicAttackAbility::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	const UARAttackSetDefinition* Set = ResolveAttackSet(ActorInfo, Handle);
	return Set && !Set->ComboSteps.IsEmpty()
		&& Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}

float UARBasicAttackAbility::GetStaminaCost() const
{
	const UARAttackSetDefinition* Set = ActiveSet.Get();
	if (Set && Set->ComboSteps.IsValidIndex(PendingStaminaStep))
	{
		return Set->ComboSteps[PendingStaminaStep].StaminaCost;
	}
	return Super::GetStaminaCost();
}

void UARBasicAttackAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	const UARAttackSetDefinition* Set = ResolveAttackSet(ActorInfo, Handle);
	if (!Set || Set->ComboSteps.IsEmpty())
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	ActiveSet = Set;

	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	int32 StartIndex = 0;
	if (LastFinishedIndex != INDEX_NONE && Now - LastFinishedTime <= Set->ComboWindow)
	{
		StartIndex = (LastFinishedIndex + 1) % Set->ComboSteps.Num();
	}

	PendingStaminaStep = StartIndex;
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	bNextQueued = false;
	RunSteps(Set->ComboSteps, StartIndex);
}

void UARBasicAttackAbility::InputPressed(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputPressed(Handle, ActorInfo, ActivationInfo);
	bNextQueued = true;
}

bool UARBasicAttackAbility::ShouldContinueAfterStep(int32 FinishedIndex)
{
	LastFinishedIndex = FinishedIndex;
	if (!bNextQueued)
	{
		return false;
	}
	bNextQueued = false;

	// Each continued swing pays its own stamina.
	PendingStaminaStep = FinishedIndex + 1;
	return CommitAbilityCost(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo);
}

void UARBasicAttackAbility::OnStepsFinished()
{
	const int32 Current = GetCurrentStepIndex();
	if (Current != INDEX_NONE)
	{
		LastFinishedIndex = Current;
	}
	// Completing the last swing restarts the chain on the next press.
	if (ActiveSet.IsValid() && LastFinishedIndex >= ActiveSet->ComboSteps.Num() - 1)
	{
		LastFinishedIndex = INDEX_NONE;
	}
	LastFinishedTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	Super::OnStepsFinished();
}
