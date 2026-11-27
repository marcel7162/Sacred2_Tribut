#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ARAttackTypes.h"
#include "ARCombatLibrary.generated.h"

class UAbilitySystemComponent;

/** Shared combat queries and the single code path that applies an attack step to a target. */
UCLASS()
class ARCOMBAT_API UARCombatLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "AR|Combat")
	static bool IsAlive(const AActor* Actor);

	UFUNCTION(BlueprintPure, Category = "AR|Combat")
	static bool IsHostile(const AActor* A, const AActor* B);

	/**
	 * Living hostile pawns within Radius of Center whose direction lies inside ArcDegrees around
	 * Forward (360 = full circle). Requires an unobstructed line from Center to the target.
	 */
	static void CollectTargets(const AActor* Attacker, const FVector& Center, const FVector& Forward,
		float Radius, float ArcDegrees, TArray<AActor*>& OutTargets);

	/** Best hostile target for soft-locking: weighs distance and angle to the attacker's facing. */
	UFUNCTION(BlueprintCallable, Category = "AR|Combat")
	static AActor* FindBestTarget(const AActor* Attacker, float MaxRange, float MaxAngleDegrees);

	/** Applies damage, status effect, knockback, impact FX and AI noise of Step to Target. */
	static void ApplyStepToTarget(UAbilitySystemComponent* SourceASC, AActor* Target, const FARAttackStep& Step,
		AActor* Causer, const FVector& HitOrigin);

	/** Reports an AI-audible noise (combat sounds attract and alert enemies). */
	static void ReportCombatNoise(AActor* Instigator, const FVector& Location, float Loudness);
};
