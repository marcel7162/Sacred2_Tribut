#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ARCombatDefaults.generated.h"

class UARAbilitySet;
class UARAttackSetDefinition;
class UARSkillDefinition;
class UARCombatSeriesComponent;

/**
 * Built-in starter kit (warrior class) so the project is playable before any content asset
 * exists. Every object created here is an ordinary data object of the same type a designer
 * would author as an asset; characters only fall back to these when nothing is assigned.
 */
UCLASS()
class ARCOMBAT_API UARCombatDefaults : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UARAbilitySet* GetWarriorAbilitySet() const { return WarriorAbilitySet; }
	const TArray<TObjectPtr<UARSkillDefinition>>& GetWarriorSkills() const { return WarriorSkills; }

	/** Teaches the starter skills and fills series 1 (melee) and 2 (magic). */
	void ApplyStarterSeries(UARCombatSeriesComponent* Component) const;

	static UARCombatDefaults* Get(const UObject* WorldContext);

private:
	UARSkillDefinition* MakeSkill(FName Id, const FText& Name, const FText& Description, const struct FARAttackStep& Step);

	UPROPERTY() TObjectPtr<UARAttackSetDefinition> WarriorAttackSet;
	UPROPERTY() TObjectPtr<UARAbilitySet> WarriorAbilitySet;
	UPROPERTY() TArray<TObjectPtr<UARSkillDefinition>> WarriorSkills;
};
