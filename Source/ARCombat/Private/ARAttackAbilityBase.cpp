#include "ARAttackAbilityBase.h"
#include "ARCombatLibrary.h"
#include "ARProjectile.h"
#include "ARGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "MotionWarpingComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "GameFramework/Character.h"
#include "Engine/World.h"

const FName UARAttackAbilityBase::WarpTargetName(TEXT("AttackTarget"));

UARAttackAbilityBase::UARAttackAbilityBase()
{
	ActivationOwnedTags.AddTag(ARTags::State_Attacking);
	ActivationBlockedTags.AddTag(ARTags::State_Blocking);
	ActivationBlockedTags.AddTag(ARTags::State_Dodging);
}

void UARAttackAbilityBase::RunSteps(const TArray<FARAttackStep>& InSteps, int32 StartIndex)
{
	Steps = InSteps;
	if (!Steps.IsValidIndex(StartIndex))
	{
		OnStepsFinished();
		return;
	}
	StartStep(StartIndex);
}

void UARAttackAbilityBase::StartStep(int32 Index)
{
	CurrentStep = Index;
	const FARAttackStep& Step = Steps[Index];
	AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!Avatar)
	{
		OnStepsFinished();
		return;
	}

	// Soft lock: turn towards the most relevant enemy so combat feels direct without hard targeting.
	AActor* Target = UARCombatLibrary::FindBestTarget(Avatar, FMath::Max(SoftLockRange, Step.Range), SoftLockAngle);
	LockedTarget = Target;
	if (Target)
	{
		const FVector ToTarget = (Target->GetActorLocation() - Avatar->GetActorLocation()).GetSafeNormal2D();
		if (!ToTarget.IsNearlyZero())
		{
			Avatar->SetActorRotation(ToTarget.Rotation());
		}
		if (UMotionWarpingComponent* Warping = Avatar->FindComponentByClass<UMotionWarpingComponent>())
		{
			Warping->AddOrUpdateWarpTargetFromLocationAndRotation(WarpTargetName, Target->GetActorLocation(), ToTarget.Rotation());
		}
	}

	if (Step.Montage)
	{
		UAbilityTask_PlayMontageAndWait* MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
			this, NAME_None, Step.Montage, Step.PlayRate, NAME_None, true, 1.f);
		MontageTask->ReadyForActivation();
	}

	if (Step.CastEffect)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(Avatar, Step.CastEffect, Avatar->GetActorLocation(), Avatar->GetActorRotation());
	}

	UAbilityTask_WaitDelay* HitDelay = UAbilityTask_WaitDelay::WaitDelay(this, FMath::Max(Step.GetScaledHitTime(), 0.01f));
	HitDelay->OnFinish.AddDynamic(this, &ThisClass::HandleHitTime);
	HitDelay->ReadyForActivation();
}

void UARAttackAbilityBase::HandleHitTime()
{
	if (!Steps.IsValidIndex(CurrentStep))
	{
		return;
	}

	ExecuteHit();

	const FARAttackStep& Step = Steps[CurrentStep];
	const float Remaining = FMath::Max(Step.GetScaledDuration() - Step.GetScaledHitTime(), 0.01f);
	UAbilityTask_WaitDelay* EndDelay = UAbilityTask_WaitDelay::WaitDelay(this, Remaining);
	EndDelay->OnFinish.AddDynamic(this, &ThisClass::HandleStepEnd);
	EndDelay->ReadyForActivation();
}

void UARAttackAbilityBase::ExecuteHit()
{
	const FARAttackStep& Step = Steps[CurrentStep];
	AActor* Avatar = GetAvatarActorFromActorInfo();
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	UWorld* World = GetWorld();
	if (!Avatar || !ASC || !World)
	{
		return;
	}

	const FVector Origin = Avatar->GetActorLocation();
	const FVector Forward = Avatar->GetActorForwardVector();
	AActor* Target = LockedTarget.Get();
	TArray<AActor*> Targets;

	switch (Step.Shape)
	{
	case EARAttackShape::MeleeArc:
		UARCombatLibrary::CollectTargets(Avatar, Origin, Forward, Step.Range, Step.ArcAngle, Targets);
		break;

	case EARAttackShape::AreaAroundSelf:
		UARCombatLibrary::CollectTargets(Avatar, Origin, Forward, FMath::Max(Step.Radius, Step.Range), 360.f, Targets);
		break;

	case EARAttackShape::AreaAtTarget:
	{
		FVector Center = Origin + Forward * Step.Range;
		if (Target && FVector::Dist2D(Target->GetActorLocation(), Origin) <= Step.Range * 1.25f)
		{
			Center = Target->GetActorLocation();
		}
		UARCombatLibrary::CollectTargets(Avatar, Center, Forward, FMath::Max(Step.Radius, 50.f), 360.f, Targets);
		if (Step.ImpactEffect)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(Avatar, Step.ImpactEffect, Center);
		}
		break;
	}

	case EARAttackShape::Projectile:
	{
		const FVector SpawnLocation = Origin + Forward * 70.f + FVector(0, 0, 40.f);
		FVector Direction = Forward;
		if (Target)
		{
			Direction = (Target->GetActorLocation() - SpawnLocation).GetSafeNormal();
		}
		TSubclassOf<AARProjectile> ProjectileClass = Step.ProjectileClass ? Step.ProjectileClass : TSubclassOf<AARProjectile>(AARProjectile::StaticClass());

		FActorSpawnParameters Params;
		Params.Owner = Avatar;
		Params.Instigator = Cast<APawn>(Avatar);
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AARProjectile* Projectile = World->SpawnActor<AARProjectile>(ProjectileClass, SpawnLocation, Direction.Rotation(), Params))
		{
			Projectile->InitProjectile(ASC, Step, Direction);
		}
		UARCombatLibrary::ReportCombatNoise(Avatar, Origin, Step.NoiseLoudness * 0.5f);
		return;
	}
	}

	for (AActor* Hit : Targets)
	{
		UARCombatLibrary::ApplyStepToTarget(ASC, Hit, Step, Avatar, Origin);
	}
	UARCombatLibrary::ReportCombatNoise(Avatar, Origin, Step.NoiseLoudness * 0.5f);
}

void UARAttackAbilityBase::HandleStepEnd()
{
	const int32 Finished = CurrentStep;
	if (Steps.IsValidIndex(Finished + 1) && ShouldContinueAfterStep(Finished))
	{
		StartStep(Finished + 1);
		return;
	}
	OnStepsFinished();
}

void UARAttackAbilityBase::OnStepsFinished()
{
	if (IsActive())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
	}
}

void UARAttackAbilityBase::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	Steps.Reset();
	CurrentStep = INDEX_NONE;
	LockedTarget.Reset();
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
