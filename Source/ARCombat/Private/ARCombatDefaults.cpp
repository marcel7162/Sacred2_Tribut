#include "ARCombatDefaults.h"
#include "ARAbilitySet.h"
#include "ARAttackSetDefinition.h"
#include "ARSkillDefinition.h"
#include "ARCombatSeriesComponent.h"
#include "ARBasicAttackAbility.h"
#include "ARDodgeAbility.h"
#include "ARBlockAbility.h"
#include "ARVitalAttributeSet.h"
#include "ARCombatAttributeSet.h"
#include "ARGameplayTags.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "ARCombatDefaults"

namespace
{
	FARAttackStep MeleeStep(float Damage, float Range, float Arc, float Duration, float HitTime, float Stamina, float Knockback = 0.f)
	{
		FARAttackStep Step;
		Step.Shape = EARAttackShape::MeleeArc;
		Step.DamageType = ARTags::Damage_Physical;
		Step.BaseDamage = Damage;
		Step.Range = Range;
		Step.ArcAngle = Arc;
		Step.Duration = Duration;
		Step.HitTime = HitTime;
		Step.StaminaCost = Stamina;
		Step.Knockback = Knockback;
		return Step;
	}

	FARAttackStep AreaStep(EARAttackShape Shape, FGameplayTag Type, float Damage, float Range, float Radius, float Duration, float HitTime)
	{
		FARAttackStep Step;
		Step.Shape = Shape;
		Step.DamageType = Type;
		Step.BaseDamage = Damage;
		Step.Range = Range;
		Step.Radius = Radius;
		Step.Duration = Duration;
		Step.HitTime = HitTime;
		return Step;
	}

	void AddAttribute(UARAbilitySet* Set, const FGameplayAttribute& Attribute, float Value)
	{
		FARAttributeInit& Init = Set->Attributes.AddDefaulted_GetRef();
		Init.Attribute = Attribute;
		Init.Value = Value;
	}
}

UARSkillDefinition* UARCombatDefaults::MakeSkill(FName Id, const FText& Name, const FText& Description, const FARAttackStep& Step)
{
	UARSkillDefinition* Skill = NewObject<UARSkillDefinition>(this, Id);
	Skill->DisplayName = Name;
	Skill->Description = Description;
	Skill->Step = Step;
	WarriorSkills.Add(Skill);
	return Skill;
}

void UARCombatDefaults::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// --- Basic attack: three-swing sword combo -------------------------------------------
	WarriorAttackSet = NewObject<UARAttackSetDefinition>(this, TEXT("AttackSet_WarriorSword"));
	WarriorAttackSet->ComboWindow = 0.6f;
	WarriorAttackSet->ComboSteps.Add(MeleeStep(16.f, 230.f, 110.f, 0.55f, 0.22f, 6.f));
	WarriorAttackSet->ComboSteps.Add(MeleeStep(18.f, 230.f, 120.f, 0.55f, 0.22f, 6.f));
	WarriorAttackSet->ComboSteps.Add(MeleeStep(30.f, 260.f, 70.f, 0.8f, 0.38f, 10.f, 450.f));

	// --- Skills --------------------------------------------------------------------------
	{
		FARAttackStep Step = MeleeStep(45.f, 260.f, 90.f, 0.75f, 0.35f, 15.f, 300.f);
		Step.Cooldown = 2.f;
		MakeSkill(TEXT("Skill_HeavyStrike"), LOCTEXT("HeavyStrike", "Schwerthieb"),
			LOCTEXT("HeavyStrikeDesc", "Ein wuchtiger Hieb, der Gegner zurückstößt."), Step);
	}
	{
		FARAttackStep Step = AreaStep(EARAttackShape::AreaAroundSelf, ARTags::Damage_Physical, 35.f, 0.f, 320.f, 0.9f, 0.45f);
		Step.StaminaCost = 20.f;
		Step.Cooldown = 4.f;
		MakeSkill(TEXT("Skill_Whirlwind"), LOCTEXT("Whirlwind", "Wirbelangriff"),
			LOCTEXT("WhirlwindDesc", "Trifft alle Gegner im Umkreis."), Step);
	}
	{
		FARAttackStep Step = AreaStep(EARAttackShape::AreaAtTarget, ARTags::Damage_Physical, 50.f, 420.f, 300.f, 1.0f, 0.55f);
		Step.StaminaCost = 25.f;
		Step.Cooldown = 6.f;
		Step.Knockback = 600.f;
		Step.NoiseLoudness = 2.f;
		MakeSkill(TEXT("Skill_GroundSlam"), LOCTEXT("GroundSlam", "Bodenstoß"),
			LOCTEXT("GroundSlamDesc", "Erschüttert den Boden vor dem Krieger."), Step);
	}
	{
		FARAttackStep Step;
		Step.Shape = EARAttackShape::Projectile;
		Step.DamageType = ARTags::Damage_Fire;
		Step.BaseDamage = 40.f;
		Step.Radius = 180.f;
		Step.StatusTag = ARTags::Status_Burning;
		Step.StatusDamagePerSecond = 8.f;
		Step.StatusDuration = 4.f;
		Step.Duration = 0.6f;
		Step.HitTime = 0.3f;
		Step.ManaCost = 12.f;
		Step.Cooldown = 3.f;
		Step.ProjectileSpeed = 2400.f;
		MakeSkill(TEXT("Skill_Fireball"), LOCTEXT("Fireball", "Feuerball"),
			LOCTEXT("FireballDesc", "Explodiert beim Aufprall und setzt Gegner in Brand."), Step);
	}
	{
		FARAttackStep Step = AreaStep(EARAttackShape::AreaAtTarget, ARTags::Damage_Lightning, 55.f, 900.f, 160.f, 0.6f, 0.25f);
		Step.ManaCost = 16.f;
		Step.Cooldown = 4.f;
		Step.NoiseLoudness = 2.5f;
		MakeSkill(TEXT("Skill_Lightning"), LOCTEXT("Lightning", "Blitzschlag"),
			LOCTEXT("LightningDesc", "Ruft einen Blitz auf das anvisierte Ziel herab."), Step);
	}
	{
		FARAttackStep Step = AreaStep(EARAttackShape::AreaAroundSelf, ARTags::Damage_Fire, 70.f, 0.f, 450.f, 1.1f, 0.6f);
		Step.ManaCost = 30.f;
		Step.Cooldown = 8.f;
		Step.Knockback = 500.f;
		Step.NoiseLoudness = 3.f;
		MakeSkill(TEXT("Skill_Explosion"), LOCTEXT("Explosion", "Feuerexplosion"),
			LOCTEXT("ExplosionDesc", "Eine Feuerwelle schleudert Gegner davon."), Step);
	}

	// --- Ability set ---------------------------------------------------------------------
	WarriorAbilitySet = NewObject<UARAbilitySet>(this, TEXT("AbilitySet_Warrior"));
	{
		FARAbilityGrant& Attack = WarriorAbilitySet->Abilities.AddDefaulted_GetRef();
		Attack.Ability = UARBasicAttackAbility::StaticClass();
		Attack.InputTag = ARTags::Input_Attack;
		Attack.SourceObject = WarriorAttackSet;

		FARAbilityGrant& Dodge = WarriorAbilitySet->Abilities.AddDefaulted_GetRef();
		Dodge.Ability = UARDodgeAbility::StaticClass();
		Dodge.InputTag = ARTags::Input_Dodge;

		FARAbilityGrant& Block = WarriorAbilitySet->Abilities.AddDefaulted_GetRef();
		Block.Ability = UARBlockAbility::StaticClass();
		Block.InputTag = ARTags::Input_Block;
	}
	AddAttribute(WarriorAbilitySet, UARVitalAttributeSet::GetMaxHealthAttribute(), 220.f);
	AddAttribute(WarriorAbilitySet, UARVitalAttributeSet::GetHealthAttribute(), 220.f);
	AddAttribute(WarriorAbilitySet, UARVitalAttributeSet::GetHealthRegenAttribute(), 2.f);
	AddAttribute(WarriorAbilitySet, UARVitalAttributeSet::GetMaxManaAttribute(), 90.f);
	AddAttribute(WarriorAbilitySet, UARVitalAttributeSet::GetManaAttribute(), 90.f);
	AddAttribute(WarriorAbilitySet, UARVitalAttributeSet::GetManaRegenAttribute(), 3.f);
	AddAttribute(WarriorAbilitySet, UARCombatAttributeSet::GetStrengthAttribute(), 22.f);
	AddAttribute(WarriorAbilitySet, UARCombatAttributeSet::GetIntelligenceAttribute(), 12.f);
	AddAttribute(WarriorAbilitySet, UARCombatAttributeSet::GetEnduranceAttribute(), 18.f);
	AddAttribute(WarriorAbilitySet, UARCombatAttributeSet::GetArmorAttribute(), 40.f);
	AddAttribute(WarriorAbilitySet, UARCombatAttributeSet::GetCriticalChanceAttribute(), 0.08f);
}

void UARCombatDefaults::ApplyStarterSeries(UARCombatSeriesComponent* Component) const
{
	if (!Component || WarriorSkills.Num() < 6)
	{
		return;
	}
	for (UARSkillDefinition* Skill : WarriorSkills)
	{
		Component->LearnSkill(Skill, 1);
	}
	Component->ClearSeries(0);
	Component->SetSeriesName(0, LOCTEXT("Series1", "Klingensturm"));
	Component->AssignSkill(0, 0, WarriorSkills[0]);
	Component->AssignSkill(0, 1, WarriorSkills[1]);
	Component->AssignSkill(0, 2, WarriorSkills[2]);

	Component->ClearSeries(1);
	Component->SetSeriesName(1, LOCTEXT("Series2", "Elementarzorn"));
	Component->AssignSkill(1, 0, WarriorSkills[3]);
	Component->AssignSkill(1, 1, WarriorSkills[4]);
	Component->AssignSkill(1, 2, WarriorSkills[5]);

	// Single-skill series show that series can be short and cheap, too.
	Component->ClearSeries(2);
	Component->SetSeriesName(2, LOCTEXT("Series3", "Feuerball"));
	Component->AssignSkill(2, 0, WarriorSkills[3]);
}

UARCombatDefaults* UARCombatDefaults::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UARCombatDefaults>() : nullptr;
}

#undef LOCTEXT_NAMESPACE
