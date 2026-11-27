#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ARAttackTypes.h"
#include "ARAbilitySet.h"
#include "ARCombatSeriesComponent.generated.h"

class UARSkillDefinition;
class UAbilitySystemComponent;

USTRUCT(BlueprintType)
struct FARCombatSeries
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Series")
	FText Name;

	/** Skills executed in order when the series is triggered. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Series")
	TArray<TObjectPtr<UARSkillDefinition>> Skills;
};

USTRUCT(BlueprintType)
struct FARSkillRank
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Series")
	TObjectPtr<UARSkillDefinition> Skill;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Series", meta = (ClampMin = "1"))
	int32 Rank = 1;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FARCombatSeriesChanged, int32, SeriesIndex);

/**
 * Owns the player's known skills and their arrangement into combat series ("Kampfserien").
 * Each series slot is backed by one UARCombatSeriesAbility bound to Input.Series.N, which
 * reads the resolved steps from this component when activated.
 */
UCLASS(ClassGroup = (AR), meta = (BlueprintSpawnableComponent))
class ARCOMBAT_API UARCombatSeriesComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UARCombatSeriesComponent();

	UFUNCTION(BlueprintCallable, Category = "AR|Series")
	void LearnSkill(UARSkillDefinition* Skill, int32 Rank = 1);

	UFUNCTION(BlueprintPure, Category = "AR|Series")
	bool KnowsSkill(const UARSkillDefinition* Skill) const;

	UFUNCTION(BlueprintPure, Category = "AR|Series")
	int32 GetSkillRank(const UARSkillDefinition* Skill) const;

	/** Puts Skill at StepIndex of the series (appends if StepIndex == current length). */
	UFUNCTION(BlueprintCallable, Category = "AR|Series")
	bool AssignSkill(int32 SeriesIndex, int32 StepIndex, UARSkillDefinition* Skill);

	UFUNCTION(BlueprintCallable, Category = "AR|Series")
	void ClearSeries(int32 SeriesIndex);

	UFUNCTION(BlueprintCallable, Category = "AR|Series")
	void SetSeriesName(int32 SeriesIndex, const FText& Name);

	UFUNCTION(BlueprintPure, Category = "AR|Series")
	const FARCombatSeries& GetSeries(int32 SeriesIndex) const;

	UFUNCTION(BlueprintPure, Category = "AR|Series")
	int32 GetNumSeries() const { return Series.Num(); }

	/** Steps of the series with skill ranks and chain bonus applied. */
	TArray<FARAttackStep> GetResolvedSteps(int32 SeriesIndex) const;

	UFUNCTION(BlueprintPure, Category = "AR|Series")
	float GetSeriesCooldown(int32 SeriesIndex) const;

	UFUNCTION(BlueprintPure, Category = "AR|Series")
	void GetSeriesCost(int32 SeriesIndex, float& OutMana, float& OutStamina) const;

	/** Grants one series ability per slot to the given ASC. Safe to call once per ASC. */
	void GrantSeriesAbilities(UAbilitySystemComponent* ASC);

	UPROPERTY(BlueprintAssignable, Category = "AR|Series")
	FARCombatSeriesChanged OnSeriesChanged;

	/** Number of skills a series may contain. Grows with character level (Phase 5). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Series", meta = (ClampMin = "1", ClampMax = "6"))
	int32 MaxSkillsPerSeries = 3;

	/** Multiplier on the summed skill cooldowns. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Series", meta = (ClampMin = "0"))
	float CooldownFactor = 1.f;

protected:
	UPROPERTY(EditAnywhere, Category = "AR|Series")
	TArray<FARSkillRank> KnownSkills;

	UPROPERTY(EditAnywhere, Category = "AR|Series")
	TArray<FARCombatSeries> Series;

private:
	FARGrantedAbilitySetHandles GrantedHandles;
	TWeakObjectPtr<UAbilitySystemComponent> GrantedTo;
};
