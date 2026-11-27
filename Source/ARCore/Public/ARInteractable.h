#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "ARInteractable.generated.h"

UINTERFACE(MinimalAPI, BlueprintType, Blueprintable)
class UARInteractable : public UInterface
{
	GENERATED_BODY()
};

/**
 * Anything the player can interact with (doors, NPCs, chests, levers...).
 * Implemented by world actors; discovered by UARInteractionComponent.
 */
class ARCORE_API IARInteractable
{
	GENERATED_BODY()

public:
	/** Whether the given instigator may interact right now. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "AR|Interaction")
	bool CanInteract(AActor* InstigatorActor) const;

	/** Perform the interaction. Only called when CanInteract returned true. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "AR|Interaction")
	void Interact(AActor* InstigatorActor);

	/** Short verb/name shown in the HUD prompt, e.g. "Tür öffnen" or "Mit Bertram sprechen". */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "AR|Interaction")
	FText GetInteractionPrompt() const;

	/** World location the interaction prompt / focus test refers to. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "AR|Interaction")
	FVector GetInteractionLocation() const;
};
