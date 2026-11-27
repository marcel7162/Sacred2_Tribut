#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "ARInputConfig.generated.h"

class UInputAction;
class UInputMappingContext;

USTRUCT(BlueprintType)
struct FARInputActionBinding
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR|Input")
	TObjectPtr<const UInputAction> Action;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR|Input", meta = (Categories = "Input"))
	FGameplayTag InputTag;
};

/**
 * Maps Enhanced Input actions to gameplay tags. Native actions (move, look...) are handled by
 * the character; ability actions are forwarded to the ASC by tag.
 * CreateDefault() builds a complete keyboard/mouse + gamepad layout at runtime, so the game is
 * controllable before any input asset is authored. Authored assets take precedence.
 */
UCLASS(BlueprintType)
class ARCHARACTER_API UARInputConfig : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR|Input")
	TObjectPtr<UInputMappingContext> MappingContext;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR|Input")
	TArray<FARInputActionBinding> NativeActions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR|Input")
	TArray<FARInputActionBinding> AbilityActions;

	const UInputAction* FindNativeAction(const FGameplayTag& Tag) const;

	static UARInputConfig* CreateDefault(UObject* Outer);
};
