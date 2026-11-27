#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "AttributeSet.h"
#include "GameplayAbilitySpecHandle.h"
#include "ActiveGameplayEffectHandle.h"
#include "ARAbilitySet.generated.h"

class UAbilitySystemComponent;
class UARGameplayAbility;
class UGameplayEffect;

USTRUCT(BlueprintType)
struct FARAbilityGrant
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR")
	TSubclassOf<UARGameplayAbility> Ability;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR", meta = (ClampMin = "1"))
	int32 Level = 1;

	/** Input binding; leave empty for AI-only or passive abilities. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR", meta = (Categories = "Input"))
	FGameplayTag InputTag;

	/** Optional data object handed to the ability through the spec (e.g. an attack set). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR")
	TObjectPtr<UObject> SourceObject;
};

USTRUCT(BlueprintType)
struct FARAttributeInit
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR")
	FGameplayAttribute Attribute;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR")
	float Value = 0.f;
};

/** Handles returned when granting an ability set, used to revoke it again (e.g. class change). */
USTRUCT(BlueprintType)
struct ARABILITIES_API FARGrantedAbilitySetHandles
{
	GENERATED_BODY()

	TArray<FGameplayAbilitySpecHandle> Abilities;
	TArray<FActiveGameplayEffectHandle> Effects;

	void RevokeFrom(UAbilitySystemComponent* ASC);
};

/**
 * Data-driven bundle of abilities, passive effects and base attribute values.
 * Classes (Krieger, Magier...) and enemy archetypes each reference one.
 */
UCLASS(BlueprintType)
class ARABILITIES_API UARAbilitySet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR")
	TArray<FARAbilityGrant> Abilities;

	/** Infinite / passive effects applied on grant. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR")
	TArray<TSubclassOf<UGameplayEffect>> Effects;

	/** Base values written before abilities are granted. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR")
	TArray<FARAttributeInit> Attributes;

	void GiveToAbilitySystem(UAbilitySystemComponent* ASC, FARGrantedAbilitySetHandles* OutHandles = nullptr) const;
};
