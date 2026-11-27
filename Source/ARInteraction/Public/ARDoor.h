#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ARInteractable.h"
#include "ARDoor.generated.h"

class UStaticMeshComponent;
class USceneComponent;
class UBoxComponent;

/**
 * Hinged door. Swings away from the interacting actor. Only ticks while moving.
 * The door leaf is a scaled cube so buildings work without art assets; assign DoorMesh for art.
 */
UCLASS()
class ARINTERACTION_API AARDoor : public AActor, public IARInteractable
{
	GENERATED_BODY()

public:
	AARDoor();

	/** Door leaf size in cm (width, thickness, height). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Door")
	FVector DoorSize = FVector(110.f, 8.f, 210.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Door")
	float OpenAngle = 95.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Door")
	float SwingSpeed = 220.f;

	/** Locked doors cannot be opened (keys/lockpicking arrive with the inventory, Phase 5). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Door")
	bool bLocked = false;

	/** NPCs (non-player pawns) open the door when walking through and it closes behind them. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Door")
	bool bAutoOpenForNPCs = true;

	UFUNCTION(BlueprintCallable, Category = "AR|Door")
	void SetOpen(bool bOpen, AActor* FromActor = nullptr);

	UFUNCTION(BlueprintPure, Category = "AR|Door")
	bool IsOpen() const { return TargetYaw != 0.f; }

	virtual bool CanInteract_Implementation(AActor* InstigatorActor) const override;
	virtual void Interact_Implementation(AActor* InstigatorActor) override;
	virtual FText GetInteractionPrompt_Implementation() const override;
	virtual FVector GetInteractionLocation_Implementation() const override;

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	UPROPERTY(VisibleAnywhere, Category = "AR|Door")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "AR|Door")
	TObjectPtr<USceneComponent> Hinge;

	UPROPERTY(VisibleAnywhere, Category = "AR|Door")
	TObjectPtr<UStaticMeshComponent> Leaf;

	UPROPERTY(VisibleAnywhere, Category = "AR|Door")
	TObjectPtr<UBoxComponent> NPCTrigger;

	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleTriggerBegin(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void HandleTriggerEnd(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

private:
	bool IsNPC(const AActor* Actor) const;
	void CloseIfClear();

	int32 NPCsInTrigger = 0;
	bool bOpenedByNPC = false;
	FTimerHandle CloseTimer;

	float CurrentYaw = 0.f;
	float TargetYaw = 0.f;
};
