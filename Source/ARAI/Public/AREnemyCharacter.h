#pragma once

#include "CoreMinimal.h"
#include "ARCharacterBase.h"
#include "AREnemyCharacter.generated.h"

class UAREnemyArchetype;

/** Enemy pawn configured entirely by a UAREnemyArchetype. */
UCLASS()
class ARAI_API AAREnemyCharacter : public AARCharacterBase
{
	GENERATED_BODY()

public:
	AAREnemyCharacter(const FObjectInitializer& ObjectInitializer);

	/** Must be set before BeginPlay (spawners use deferred spawning). */
	UFUNCTION(BlueprintCallable, Category = "AR|Enemy")
	void SetArchetype(UAREnemyArchetype* InArchetype) { Archetype = InArchetype; }

	UFUNCTION(BlueprintPure, Category = "AR|Enemy")
	UAREnemyArchetype* GetArchetype() const;

protected:
	virtual void PreInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual UARAbilitySet* ResolveDefaultAbilitySet() const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR|Enemy")
	TObjectPtr<UAREnemyArchetype> Archetype;
};
