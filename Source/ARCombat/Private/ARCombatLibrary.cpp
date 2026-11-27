#include "ARCombatLibrary.h"
#include "ARGameplayEffects.h"
#include "ARGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GenericTeamAgentInterface.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "NiagaraFunctionLibrary.h"
#include "Perception/AISense_Hearing.h"

bool UARCombatLibrary::IsAlive(const AActor* Actor)
{
	if (!IsValid(Actor))
	{
		return false;
	}
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor);
	return ASC && !ASC->HasMatchingGameplayTag(ARTags::State_Dead);
}

bool UARCombatLibrary::IsHostile(const AActor* A, const AActor* B)
{
	return A && B && A != B && FGenericTeamId::GetAttitude(A, B) == ETeamAttitude::Hostile;
}

void UARCombatLibrary::CollectTargets(const AActor* Attacker, const FVector& Center, const FVector& Forward,
	float Radius, float ArcDegrees, TArray<AActor*>& OutTargets)
{
	UWorld* World = Attacker ? Attacker->GetWorld() : nullptr;
	if (!World || Radius <= 0.f)
	{
		return;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(ARCollectTargets), false, Attacker);
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(Radius), Params);

	const FVector Facing = Forward.GetSafeNormal2D();
	const float HalfArcCos = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(ArcDegrees, 1.f, 360.f) * 0.5f));
	const bool bFullCircle = ArcDegrees >= 359.f;

	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Candidate = Overlap.GetActor();
		if (!Candidate || OutTargets.Contains(Candidate) || !IsHostile(Attacker, Candidate) || !IsAlive(Candidate))
		{
			continue;
		}

		const FVector ToTarget = Candidate->GetActorLocation() - Center;
		if (!bFullCircle && !Facing.IsNearlyZero())
		{
			const FVector Dir2D = ToTarget.GetSafeNormal2D();
			// Targets practically on top of the attacker always count.
			if (ToTarget.Size2D() > 60.f && FVector::DotProduct(Facing, Dir2D) < HalfArcCos)
			{
				continue;
			}
		}

		// Line of sight: walls and terrain block hits.
		FHitResult Block;
		FCollisionQueryParams LosParams(SCENE_QUERY_STAT(ARTargetLOS), false, Attacker);
		LosParams.AddIgnoredActor(Candidate);
		if (World->LineTraceSingleByChannel(Block, Center + FVector(0, 0, 40.f), Candidate->GetActorLocation(), ECC_Visibility, LosParams))
		{
			continue;
		}

		OutTargets.Add(Candidate);
	}
}

AActor* UARCombatLibrary::FindBestTarget(const AActor* Attacker, float MaxRange, float MaxAngleDegrees)
{
	TArray<AActor*> Candidates;
	CollectTargets(Attacker, Attacker ? Attacker->GetActorLocation() : FVector::ZeroVector,
		Attacker ? Attacker->GetActorForwardVector() : FVector::ForwardVector, MaxRange, MaxAngleDegrees, Candidates);

	AActor* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	for (AActor* Candidate : Candidates)
	{
		const FVector ToTarget = Candidate->GetActorLocation() - Attacker->GetActorLocation();
		const float Angle = FMath::Acos(FMath::Clamp(FVector::DotProduct(Attacker->GetActorForwardVector().GetSafeNormal2D(), ToTarget.GetSafeNormal2D()), -1.f, 1.f));
		// One radian of angle "costs" as much as half the search range.
		const float Score = ToTarget.Size() + Angle * MaxRange * 0.5f;
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = Candidate;
		}
	}
	return Best;
}

void UARCombatLibrary::ApplyStepToTarget(UAbilitySystemComponent* SourceASC, AActor* Target, const FARAttackStep& Step,
	AActor* Causer, const FVector& HitOrigin)
{
	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
	if (!SourceASC || !TargetASC)
	{
		return;
	}

	FGameplayEffectContextHandle Context = SourceASC->MakeEffectContext();
	Context.AddInstigator(SourceASC->GetAvatarActor(), Causer);
	Context.AddOrigin(HitOrigin);

	const FGameplayTag DamageType = Step.DamageType.IsValid() ? Step.DamageType : FGameplayTag(ARTags::Damage_Physical);

	if (Step.BaseDamage > 0.f)
	{
		FGameplayEffectSpecHandle Spec = SourceASC->MakeOutgoingSpec(UARDamageEffect::StaticClass(), 1.f, Context);
		if (Spec.IsValid())
		{
			Spec.Data->SetSetByCallerMagnitude(DamageType, Step.BaseDamage);
			SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data, TargetASC);
		}
	}

	if (Step.StatusTag.IsValid() && Step.StatusDuration > 0.f && Step.StatusDamagePerSecond > 0.f
		&& !TargetASC->HasMatchingGameplayTag(ARTags::State_Dead))
	{
		FGameplayEffectSpecHandle Spec = SourceASC->MakeOutgoingSpec(UARDamageOverTimeEffect::StaticClass(), 1.f, Context);
		if (Spec.IsValid())
		{
			Spec.Data->SetSetByCallerMagnitude(DamageType, Step.StatusDamagePerSecond);
			Spec.Data->SetSetByCallerMagnitude(ARTags::Data_Duration, Step.StatusDuration);
			Spec.Data->DynamicGrantedTags.AddTag(Step.StatusTag);
			SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data, TargetASC);
		}
	}

	if (Step.Knockback > 0.f && !TargetASC->HasMatchingGameplayTag(ARTags::State_Blocking))
	{
		if (ACharacter* Character = Cast<ACharacter>(Target))
		{
			const FVector Dir = (Target->GetActorLocation() - HitOrigin).GetSafeNormal2D();
			Character->LaunchCharacter(Dir * Step.Knockback + FVector(0, 0, Step.Knockback * 0.25f), true, false);
		}
	}

	if (Step.ImpactEffect)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(Target, Step.ImpactEffect, Target->GetActorLocation(), Target->GetActorRotation());
	}

	ReportCombatNoise(SourceASC->GetAvatarActor(), Target->GetActorLocation(), Step.NoiseLoudness);
}

void UARCombatLibrary::ReportCombatNoise(AActor* Instigator, const FVector& Location, float Loudness)
{
	if (Instigator && Loudness > 0.f)
	{
		UAISense_Hearing::ReportNoiseEvent(Instigator, Location, Loudness, Instigator, 0.f, NAME_None);
	}
}
