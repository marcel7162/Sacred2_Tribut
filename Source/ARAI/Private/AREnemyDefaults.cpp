#include "AREnemyDefaults.h"
#include "AREnemyArchetype.h"
#include "ARAbilitySet.h"
#include "ARAttackSetDefinition.h"
#include "ARBasicAttackAbility.h"
#include "ARDodgeAbility.h"
#include "ARVitalAttributeSet.h"
#include "ARCombatAttributeSet.h"
#include "ARGameplayTags.h"
#include "ARTeams.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"

#define LOCTEXT_NAMESPACE "AREnemyDefaults"

namespace
{
	void AddAttribute(UARAbilitySet* Set, const FGameplayAttribute& Attribute, float Value)
	{
		FARAttributeInit& Init = Set->Attributes.AddDefaulted_GetRef();
		Init.Attribute = Attribute;
		Init.Value = Value;
	}

	FARAttackStep Bite(float Damage, float Range, float Duration, float HitTime)
	{
		FARAttackStep Step;
		Step.Shape = EARAttackShape::MeleeArc;
		Step.DamageType = ARTags::Damage_Physical;
		Step.BaseDamage = Damage;
		Step.Range = Range;
		Step.ArcAngle = 90.f;
		Step.Duration = Duration;
		Step.HitTime = HitTime;
		return Step;
	}

	UARAbilitySet* MakeSet(UObject* Outer, FName Name, UARAttackSetDefinition* Attacks, bool bCanDodge)
	{
		UARAbilitySet* Set = NewObject<UARAbilitySet>(Outer, Name);
		FARAbilityGrant& Attack = Set->Abilities.AddDefaulted_GetRef();
		Attack.Ability = UARBasicAttackAbility::StaticClass();
		Attack.SourceObject = Attacks;
		if (bCanDodge)
		{
			FARAbilityGrant& Dodge = Set->Abilities.AddDefaulted_GetRef();
			Dodge.Ability = UARDodgeAbility::StaticClass();
		}
		return Set;
	}
}

void UAREnemyDefaults::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// --- Bandit ---------------------------------------------------------------------------
	{
		UARAttackSetDefinition* Attacks = NewObject<UARAttackSetDefinition>(this, TEXT("AttackSet_Bandit"));
		Attacks->ComboWindow = 0.4f;
		Attacks->ComboSteps.Add(Bite(14.f, 210.f, 0.9f, 0.45f));
		Attacks->ComboSteps.Add(Bite(18.f, 220.f, 1.1f, 0.55f));

		Bandit = NewObject<UAREnemyArchetype>(this, TEXT("Enemy_Bandit"));
		Bandit->DisplayName = LOCTEXT("Bandit", "Wegelagerer");
		Bandit->TeamId = ARTeams::Bandits;
		Bandit->Level = 2;
		Bandit->ExperienceReward = 35;
		Bandit->AbilitySet = MakeSet(this, TEXT("AbilitySet_Bandit"), Attacks, true);
		Bandit->AttackAbilityTag = ARTags::Ability_Attack_Basic;
		Bandit->AttackRange = 190.f;
		Bandit->FleeHealthFraction = 0.2f;
		Bandit->DodgeChance = 0.2f;
		Bandit->RunSpeed = 430.f;
		Bandit->GrayboxColor = FLinearColor(0.55f, 0.35f, 0.15f);
		Bandit->Weapon = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/AR/Meshes/Weapons/SM_Axe.SM_Axe")));
		AddAttribute(Bandit->AbilitySet, UARVitalAttributeSet::GetMaxHealthAttribute(), 110.f);
		AddAttribute(Bandit->AbilitySet, UARVitalAttributeSet::GetHealthAttribute(), 110.f);
		AddAttribute(Bandit->AbilitySet, UARVitalAttributeSet::GetHealthRegenAttribute(), 0.5f);
		AddAttribute(Bandit->AbilitySet, UARCombatAttributeSet::GetStrengthAttribute(), 14.f);
		AddAttribute(Bandit->AbilitySet, UARCombatAttributeSet::GetArmorAttribute(), 25.f);
	}

	// --- Wolf -----------------------------------------------------------------------------
	{
		UARAttackSetDefinition* Attacks = NewObject<UARAttackSetDefinition>(this, TEXT("AttackSet_Wolf"));
		Attacks->ComboSteps.Add(Bite(9.f, 170.f, 0.7f, 0.3f));

		Wolf = NewObject<UAREnemyArchetype>(this, TEXT("Enemy_Wolf"));
		Wolf->DisplayName = LOCTEXT("Wolf", "Grauwolf");
		Wolf->TeamId = ARTeams::Monsters;
		Wolf->Level = 1;
		Wolf->ExperienceReward = 15;
		Wolf->AbilitySet = MakeSet(this, TEXT("AbilitySet_Wolf"), Attacks, false);
		Wolf->AttackAbilityTag = ARTags::Ability_Attack_Basic;
		Wolf->AttackRange = 160.f;
		Wolf->FleeHealthFraction = 0.15f;
		Wolf->RunSpeed = 620.f;
		Wolf->SightRadius = 1800.f;
		Wolf->HearingRange = 2600.f;
		Wolf->Scale = 0.7f;
		Wolf->GrayboxColor = FLinearColor(0.35f, 0.35f, 0.38f);
		AddAttribute(Wolf->AbilitySet, UARVitalAttributeSet::GetMaxHealthAttribute(), 60.f);
		AddAttribute(Wolf->AbilitySet, UARVitalAttributeSet::GetHealthAttribute(), 60.f);
		AddAttribute(Wolf->AbilitySet, UARCombatAttributeSet::GetStrengthAttribute(), 8.f);
	}
}

UAREnemyDefaults* UAREnemyDefaults::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UAREnemyDefaults>() : nullptr;
}

#undef LOCTEXT_NAMESPACE
