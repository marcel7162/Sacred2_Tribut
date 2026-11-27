#include "ARDamageExecution.h"
#include "ARCombatAttributeSet.h"
#include "ARVitalAttributeSet.h"
#include "ARDamageModel.h"
#include "ARGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Actor.h"

namespace
{
	struct FARDamageStatics
	{
		DECLARE_ATTRIBUTE_CAPTUREDEF(Strength);
		DECLARE_ATTRIBUTE_CAPTUREDEF(Intelligence);
		DECLARE_ATTRIBUTE_CAPTUREDEF(CriticalChance);
		DECLARE_ATTRIBUTE_CAPTUREDEF(CriticalMultiplier);
		DECLARE_ATTRIBUTE_CAPTUREDEF(Armor);
		DECLARE_ATTRIBUTE_CAPTUREDEF(BlockReduction);
		DECLARE_ATTRIBUTE_CAPTUREDEF(ResistFire);
		DECLARE_ATTRIBUTE_CAPTUREDEF(ResistFrost);
		DECLARE_ATTRIBUTE_CAPTUREDEF(ResistLightning);
		DECLARE_ATTRIBUTE_CAPTUREDEF(ResistPoison);

		FARDamageStatics()
		{
			// Source stats are captured on execution (not snapshotted) so buffs during a
			// projectile's flight still count; target stats are always live.
			DEFINE_ATTRIBUTE_CAPTUREDEF(UARCombatAttributeSet, Strength, Source, false);
			DEFINE_ATTRIBUTE_CAPTUREDEF(UARCombatAttributeSet, Intelligence, Source, false);
			DEFINE_ATTRIBUTE_CAPTUREDEF(UARCombatAttributeSet, CriticalChance, Source, false);
			DEFINE_ATTRIBUTE_CAPTUREDEF(UARCombatAttributeSet, CriticalMultiplier, Source, false);
			DEFINE_ATTRIBUTE_CAPTUREDEF(UARCombatAttributeSet, Armor, Target, false);
			DEFINE_ATTRIBUTE_CAPTUREDEF(UARCombatAttributeSet, BlockReduction, Target, false);
			DEFINE_ATTRIBUTE_CAPTUREDEF(UARCombatAttributeSet, ResistFire, Target, false);
			DEFINE_ATTRIBUTE_CAPTUREDEF(UARCombatAttributeSet, ResistFrost, Target, false);
			DEFINE_ATTRIBUTE_CAPTUREDEF(UARCombatAttributeSet, ResistLightning, Target, false);
			DEFINE_ATTRIBUTE_CAPTUREDEF(UARCombatAttributeSet, ResistPoison, Target, false);
		}
	};

	const FARDamageStatics& DamageStatics()
	{
		static FARDamageStatics Statics;
		return Statics;
	}

	float CaptureMagnitude(const FGameplayEffectCustomExecutionParameters& Params,
		const FGameplayEffectAttributeCaptureDefinition& Def, const FAggregatorEvaluateParameters& EvalParams)
	{
		float Value = 0.f;
		Params.AttemptCalculateCapturedAttributeMagnitude(Def, EvalParams, Value);
		return Value;
	}
}

UARDamageExecution::UARDamageExecution()
{
	const FARDamageStatics& S = DamageStatics();
	RelevantAttributesToCapture.Add(S.StrengthDef);
	RelevantAttributesToCapture.Add(S.IntelligenceDef);
	RelevantAttributesToCapture.Add(S.CriticalChanceDef);
	RelevantAttributesToCapture.Add(S.CriticalMultiplierDef);
	RelevantAttributesToCapture.Add(S.ArmorDef);
	RelevantAttributesToCapture.Add(S.BlockReductionDef);
	RelevantAttributesToCapture.Add(S.ResistFireDef);
	RelevantAttributesToCapture.Add(S.ResistFrostDef);
	RelevantAttributesToCapture.Add(S.ResistLightningDef);
	RelevantAttributesToCapture.Add(S.ResistPoisonDef);
}

void UARDamageExecution::Execute_Implementation(const FGameplayEffectCustomExecutionParameters& ExecutionParams,
	FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const
{
	const FARDamageStatics& S = DamageStatics();
	const FGameplayEffectSpec& Spec = ExecutionParams.GetOwningSpec();

	UAbilitySystemComponent* TargetASC = ExecutionParams.GetTargetAbilitySystemComponent();
	UAbilitySystemComponent* SourceASC = ExecutionParams.GetSourceAbilitySystemComponent();
	if (!TargetASC || TargetASC->HasMatchingGameplayTag(ARTags::State_Dead))
	{
		return;
	}

	FAggregatorEvaluateParameters EvalParams;
	EvalParams.SourceTags = Spec.CapturedSourceTags.GetAggregatedTags();
	EvalParams.TargetTags = Spec.CapturedTargetTags.GetAggregatedTags();

	// Frontal block check uses actor orientation at the moment of the hit.
	bool bBlockingFrontal = false;
	if (TargetASC->HasMatchingGameplayTag(ARTags::State_Blocking))
	{
		const AActor* TargetActor = TargetASC->GetAvatarActor();
		const AActor* SourceActor = SourceASC ? SourceASC->GetAvatarActor() : nullptr;
		if (!SourceActor)
		{
			SourceActor = Spec.GetContext().GetEffectCauser();
		}
		if (TargetActor && SourceActor)
		{
			const FVector ToSource = (SourceActor->GetActorLocation() - TargetActor->GetActorLocation()).GetSafeNormal2D();
			bBlockingFrontal = FVector::DotProduct(TargetActor->GetActorForwardVector().GetSafeNormal2D(), ToSource) >= BlockFacingDot;
		}
	}

	const float CritRoll = FMath::FRand();
	const float Strength = CaptureMagnitude(ExecutionParams, S.StrengthDef, EvalParams);
	const float Intelligence = CaptureMagnitude(ExecutionParams, S.IntelligenceDef, EvalParams);
	const float CritChance = CaptureMagnitude(ExecutionParams, S.CriticalChanceDef, EvalParams);
	const float CritMultiplier = CaptureMagnitude(ExecutionParams, S.CriticalMultiplierDef, EvalParams);
	const float Armor = CaptureMagnitude(ExecutionParams, S.ArmorDef, EvalParams);
	const float BlockReduction = CaptureMagnitude(ExecutionParams, S.BlockReductionDef, EvalParams);
	const bool bInvulnerable = TargetASC->HasMatchingGameplayTag(ARTags::State_Invulnerable);

	struct FTypeEntry { FGameplayTag Tag; const FGameplayEffectAttributeCaptureDefinition* Resist; };
	const FTypeEntry Types[] = {
		{ ARTags::Damage_Physical, nullptr },
		{ ARTags::Damage_Fire, &S.ResistFireDef },
		{ ARTags::Damage_Frost, &S.ResistFrostDef },
		{ ARTags::Damage_Lightning, &S.ResistLightningDef },
		{ ARTags::Damage_Poison, &S.ResistPoisonDef },
	};

	float Total = 0.f;
	bool bCritical = false;
	for (const FTypeEntry& Type : Types)
	{
		const float Base = Spec.GetSetByCallerMagnitude(Type.Tag, false, 0.f);
		if (Base <= 0.f)
		{
			continue;
		}

		FARDamageInput In;
		In.BaseDamage = Base;
		In.bPhysical = (Type.Resist == nullptr);
		In.ScalingStat = In.bPhysical ? Strength : Intelligence;
		In.CriticalChance = CritChance;
		In.CriticalMultiplier = CritMultiplier;
		In.TargetArmor = Armor;
		In.TargetResistance = Type.Resist ? CaptureMagnitude(ExecutionParams, *Type.Resist, EvalParams) : 0.f;
		In.bTargetBlockingFrontal = bBlockingFrontal;
		In.TargetBlockReduction = BlockReduction;
		In.bTargetInvulnerable = bInvulnerable;
		In.CritRoll = CritRoll;

		const FARDamageResult Result = FARDamageModel::Compute(In);
		Total += Result.Amount;
		bCritical |= Result.bCritical;
	}

	if (Total > 0.f)
	{
		const FGameplayAttribute OutAttribute = bCritical
			? UARVitalAttributeSet::GetIncomingCriticalDamageAttribute()
			: UARVitalAttributeSet::GetIncomingDamageAttribute();
		OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(OutAttribute, EGameplayModOp::Additive, Total));
	}
}
