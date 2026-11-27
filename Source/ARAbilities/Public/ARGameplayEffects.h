#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "ARGameplayEffects.generated.h"

/**
 * Instant damage. Base damage per type is supplied via SetByCaller using the Damage.* tags.
 * Native so that combat code never depends on a content asset for the core damage path.
 */
UCLASS()
class ARABILITIES_API UARDamageEffect : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UARDamageEffect();
};

/**
 * Damage over time (burning, poison...). SetByCaller:
 *  - Damage.<Type> : damage per tick (1 tick per second)
 *  - Data.Duration : total duration in seconds
 * The status tag (Status.Burning...) is granted dynamically through the spec.
 */
UCLASS()
class ARABILITIES_API UARDamageOverTimeEffect : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UARDamageOverTimeEffect();
};

/**
 * Generic cooldown. SetByCaller Data.Cooldown = duration in seconds.
 * The concrete cooldown tag is granted dynamically, so one class serves every ability.
 */
UCLASS()
class ARABILITIES_API UARCooldownEffect : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UARCooldownEffect();
};
