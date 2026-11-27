#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GenericTeamAgentInterface.h"
#include "ARInteractable.h"
#include "ARNPCSchedule.h"
#include "ARVillagerCharacter.generated.h"

class UARNPCScheduleComponent;
class UStaticMeshComponent;

/**
 * Settlement inhabitant with a role, a daily routine and simple conversation barks.
 * Trading and dialogue trees plug in here in Phases 5 and 7 (merchant inventory, quest giver).
 */
UCLASS()
class ARNPC_API AARVillagerCharacter : public ACharacter, public IARInteractable, public IGenericTeamAgentInterface
{
	GENERATED_BODY()

public:
	AARVillagerCharacter();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Villager")
	FText DisplayName;

	/** Lines spoken on interaction; a role-appropriate default set is used when empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Villager")
	TArray<FText> Barks;

	UARNPCScheduleComponent* GetSchedule() const { return Schedule; }

	/** Sets role and display defaults (generator entry point). */
	void InitVillager(EARNPCRole InRole, const FText& InName);

	virtual bool CanInteract_Implementation(AActor* InstigatorActor) const override;
	virtual void Interact_Implementation(AActor* InstigatorActor) override;
	virtual FText GetInteractionPrompt_Implementation() const override;

	virtual FGenericTeamId GetGenericTeamId() const override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AR|Villager")
	TObjectPtr<UARNPCScheduleComponent> Schedule;

	UPROPERTY(VisibleAnywhere, Category = "AR|Villager")
	TObjectPtr<UStaticMeshComponent> GrayboxBody;

	UPROPERTY(VisibleAnywhere, Category = "AR|Villager")
	TObjectPtr<UStaticMeshComponent> GrayboxHead;

private:
	TArray<FText> GetDefaultBarks() const;
	FLinearColor GetRoleColor() const;
	int32 NextBark = 0;
};
