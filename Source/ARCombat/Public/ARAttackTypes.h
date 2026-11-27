#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "ARAttackTypes.generated.h"

class UAnimMontage;
class UGameplayEffect;
class UNiagaraSystem;
class AARProjectile;

UENUM(BlueprintType)
enum class EARAttackShape : uint8
{
	/** Cone in front of the attacker (sword swings). */
	MeleeArc,
	/** Full circle around the attacker (whirlwind, nova). */
	AreaAroundSelf,
	/** Circle at the current target or at Range in front (ground slam, lightning strike). */
	AreaAtTarget,
	/** Spawns a projectile (fireball, arrow). Impact may explode with Radius. */
	Projectile
};

/**
 * One executable combat action. Basic-attack combos and skills (and therefore combat series)
 * are all composed of these, so hit detection, damage and timing exist exactly once.
 */
USTRUCT(BlueprintType)
struct ARCOMBAT_API FARAttackStep
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	EARAttackShape Shape = EARAttackShape::MeleeArc;

	/** Reach in cm (melee arc length, AreaAtTarget cast distance, projectile max lock distance). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0"))
	float Range = 220.f;

	/** Area radius in cm (AreaAroundSelf, AreaAtTarget, projectile explosion; 0 = single target). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0"))
	float Radius = 0.f;

	/** Full cone angle for MeleeArc. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "1", ClampMax = "360"))
	float ArcAngle = 110.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage", meta = (Categories = "Damage"))
	FGameplayTag DamageType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage", meta = (ClampMin = "0"))
	float BaseDamage = 10.f;

	/** Impulse applied to hit characters (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage", meta = (ClampMin = "0"))
	float Knockback = 0.f;

	/** Optional status effect: tag granted on the target (e.g. Status.Burning). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Status", meta = (Categories = "Status"))
	FGameplayTag StatusTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Status", meta = (ClampMin = "0"))
	float StatusDamagePerSecond = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Status", meta = (ClampMin = "0"))
	float StatusDuration = 0.f;

	/** Seconds the step occupies the character (scaled by PlayRate). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing", meta = (ClampMin = "0.05"))
	float Duration = 0.6f;

	/** Seconds from step start until the hit is evaluated (scaled by PlayRate). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing", meta = (ClampMin = "0"))
	float HitTime = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing", meta = (ClampMin = "0.1"))
	float PlayRate = 1.f;

	/** Cooldown contribution when used as a skill in a combat series. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost", meta = (ClampMin = "0"))
	float Cooldown = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost", meta = (ClampMin = "0"))
	float ManaCost = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost", meta = (ClampMin = "0"))
	float StaminaCost = 0.f;

	/** Optional visuals; the step works without them (timing is data-driven, not notify-driven). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	TObjectPtr<UAnimMontage> Montage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	TObjectPtr<UNiagaraSystem> CastEffect;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	TObjectPtr<UNiagaraSystem> ImpactEffect;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Projectile", meta = (EditCondition = "Shape == EARAttackShape::Projectile"))
	TSubclassOf<AARProjectile> ProjectileClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Projectile", meta = (EditCondition = "Shape == EARAttackShape::Projectile", ClampMin = "100"))
	float ProjectileSpeed = 2200.f;

	/** AI hearing loudness of the impact (0 = silent). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0"))
	float NoiseLoudness = 1.f;

	float GetScaledDuration() const { return Duration / FMath::Max(PlayRate, 0.1f); }
	float GetScaledHitTime() const { return FMath::Min(HitTime, Duration) / FMath::Max(PlayRate, 0.1f); }
};

/** Pure aggregation rules for combat series (unit tested). */
struct ARCOMBAT_API FARCombatSeriesMath
{
	/** Every additional step in a series deals this much more damage (rewards longer series). */
	static constexpr float ChainDamageBonusPerStep = 0.1f;

	/** Series cooldown = sum of skill cooldowns * Factor. */
	static float TotalCooldown(TConstArrayView<FARAttackStep> Steps, float Factor = 1.f);
	static float TotalManaCost(TConstArrayView<FARAttackStep> Steps);
	static float TotalStaminaCost(TConstArrayView<FARAttackStep> Steps);
	/** Applies the chain bonus to each step in-place. */
	static void ApplyChainBonus(TArray<FARAttackStep>& Steps);
};
