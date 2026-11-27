#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ARInteractionComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FARInteractionFocusChanged, AActor*, NewFocus);

/**
 * Finds the best IARInteractable in front of the owner on a low-frequency timer and performs
 * interactions. The owner's view direction (controller rotation for players) defines "in front".
 */
UCLASS(ClassGroup = (AR), meta = (BlueprintSpawnableComponent))
class ARINTERACTION_API UARInteractionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UARInteractionComponent();

	UFUNCTION(BlueprintCallable, Category = "AR|Interaction")
	bool Interact();

	UFUNCTION(BlueprintPure, Category = "AR|Interaction")
	AActor* GetFocusedActor() const { return FocusedActor.Get(); }

	UFUNCTION(BlueprintPure, Category = "AR|Interaction")
	FText GetFocusedPrompt() const;

	UPROPERTY(BlueprintAssignable, Category = "AR|Interaction")
	FARInteractionFocusChanged OnFocusChanged;

	UPROPERTY(EditAnywhere, Category = "AR|Interaction", meta = (ClampMin = "50"))
	float InteractionRange = 260.f;

	/** Full cone angle in which candidates are considered. */
	UPROPERTY(EditAnywhere, Category = "AR|Interaction", meta = (ClampMin = "10", ClampMax = "360"))
	float InteractionAngle = 120.f;

	UPROPERTY(EditAnywhere, Category = "AR|Interaction", meta = (ClampMin = "0.03"))
	float ScanInterval = 0.12f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void Scan();
	FVector GetViewDirection() const;

	TWeakObjectPtr<AActor> FocusedActor;
	FTimerHandle ScanTimer;
};
