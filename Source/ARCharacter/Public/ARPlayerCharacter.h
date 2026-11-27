#pragma once

#include "CoreMinimal.h"
#include "ARCharacterBase.h"
#include "ARPlayerCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UARCameraRigComponent;
class UARInteractionComponent;
class UARCombatSeriesComponent;
class UARInputConfig;
struct FInputActionValue;
struct FGameplayTag;

/**
 * Player avatar: camera, input routing, interaction, combat series.
 * Movement is camera-relative. In exploration the character turns into its movement
 * direction; while blocking it keeps facing the camera direction and strafes/backpedals.
 */
UCLASS()
class ARCHARACTER_API AARPlayerCharacter : public AARCharacterBase
{
	GENERATED_BODY()

public:
	AARPlayerCharacter(const FObjectInitializer& ObjectInitializer);

	UARInteractionComponent* GetInteraction() const { return Interaction; }
	UARCombatSeriesComponent* GetCombatSeries() const { return CombatSeries; }
	UARCameraRigComponent* GetCameraRig() const { return CameraRig; }

	/** Look sensitivity multipliers (settings menu, Phase 8). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Input")
	FVector2D LookSensitivity = FVector2D(1.f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Input")
	bool bInvertLookY = false;

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PawnClientRestart() override;

protected:
	virtual void BeginPlay() override;
	virtual UARAbilitySet* ResolveDefaultAbilitySet() const override;

	void Input_Move(const FInputActionValue& Value);
	void Input_Look(const FInputActionValue& Value);
	void Input_Zoom(const FInputActionValue& Value);
	void Input_JumpStarted(const FInputActionValue& Value);
	void Input_JumpCompleted(const FInputActionValue& Value);
	void Input_SprintStarted(const FInputActionValue& Value);
	void Input_SprintCompleted(const FInputActionValue& Value);
	void Input_Interact(const FInputActionValue& Value);
	void Input_AbilityPressed(FGameplayTag InputTag);
	void Input_AbilityReleased(FGameplayTag InputTag);

	void OnBlockingTagChanged(const FGameplayTag Tag, int32 NewCount);
	void OnCombatTagChanged(const FGameplayTag Tag, int32 NewCount);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AR|Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AR|Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AR|Camera")
	TObjectPtr<UARCameraRigComponent> CameraRig;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AR|Interaction")
	TObjectPtr<UARInteractionComponent> Interaction;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AR|Combat")
	TObjectPtr<UARCombatSeriesComponent> CombatSeries;

	/** Authored input config; when empty a default layout is generated at runtime. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR|Input")
	TObjectPtr<UARInputConfig> InputConfig;

private:
	const UARInputConfig* GetOrCreateInputConfig();
	void AddMappingContext() const;

	UPROPERTY(Transient)
	TObjectPtr<UARInputConfig> RuntimeInputConfig;
};
