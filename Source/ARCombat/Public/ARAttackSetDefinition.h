#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ARAttackTypes.h"
#include "ARAttackSetDefinition.generated.h"

/**
 * Basic-attack combo chain of a weapon type or creature (e.g. three sword swings, wolf bites).
 * Handed to UARBasicAttackAbility via the ability spec's source object.
 */
UCLASS(BlueprintType)
class ARCOMBAT_API UARAttackSetDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	TArray<FARAttackStep> ComboSteps;

	/** Seconds after a swing ends during which the next press continues the combo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0"))
	float ComboWindow = 0.6f;
};
