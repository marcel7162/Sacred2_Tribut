#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ARCameraRigComponent.generated.h"

class USpringArmComponent;
class UCameraComponent;

/**
 * Third-person camera behaviour on top of a spring arm:
 *  - smooth, clamped zoom
 *  - exploration vs. combat framing (combat pulls the camera back and up a bit)
 *  - hides the owner's visuals when the camera is pushed into the character by geometry
 * Ticks only while interpolating.
 */
UCLASS(ClassGroup = (AR), meta = (BlueprintSpawnableComponent))
class ARCHARACTER_API UARCameraRigComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UARCameraRigComponent();

	void Initialize(USpringArmComponent* InArm, UCameraComponent* InCamera);

	/** Positive = zoom in. */
	void AddZoomInput(float Value);

	void SetCombatFraming(bool bInCombat);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Camera") float MinArmLength = 180.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Camera") float MaxArmLength = 900.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Camera") float DefaultArmLength = 420.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Camera") float ZoomStep = 60.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Camera") float ZoomInterpSpeed = 8.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Camera") float CombatArmBonus = 90.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Camera") FVector ExplorationSocketOffset = FVector(0.f, 45.f, 70.f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Camera") FVector CombatSocketOffset = FVector(0.f, 20.f, 110.f);
	/** Below this camera-to-pivot distance the owner is hidden to avoid seeing inside it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Camera") float HideOwnerDistance = 90.f;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

private:
	void UpdateOwnerVisibility();
	void CheckOcclusion();

	TWeakObjectPtr<USpringArmComponent> Arm;
	TWeakObjectPtr<UCameraComponent> Camera;
	float DesiredArmLength = 420.f;
	bool bCombat = false;
	bool bOwnerHidden = false;
	FTimerHandle OcclusionTimer;
};
