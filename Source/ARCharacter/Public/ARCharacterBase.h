#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "GenericTeamAgentInterface.h"
#include "ARAbilitySet.h"
#include "ARCharacterBase.generated.h"

class UARAbilitySystemComponent;
class UARVitalAttributeSet;
class UARCombatAttributeSet;
class UARAbilitySet;
class UMotionWarpingComponent;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FARCharacterDeathEvent, AARCharacterBase*, Character, AActor*, Killer);

/**
 * Shared base for player and enemies: owns the ASC + attribute sets, applies an ability set,
 * handles death, and provides a graybox body when no skeletal mesh is assigned.
 * Deliberately thin: input, camera, AI and UI live in their own classes/components.
 */
UCLASS(Abstract)
class ARCHARACTER_API AARCharacterBase : public ACharacter, public IAbilitySystemInterface, public IGenericTeamAgentInterface
{
	GENERATED_BODY()

public:
	AARCharacterBase(const FObjectInitializer& ObjectInitializer);

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	UARAbilitySystemComponent* GetARAbilitySystemComponent() const { return AbilitySystem; }

	virtual FGenericTeamId GetGenericTeamId() const override { return TeamId; }
	virtual void SetGenericTeamId(const FGenericTeamId& NewTeamId) override { TeamId = NewTeamId; }

	UFUNCTION(BlueprintPure, Category = "AR|Character")
	bool IsAlive() const;

	UFUNCTION(BlueprintPure, Category = "AR|Character")
	float GetHealthFraction() const;

	/** Restores all pools and removes the dead state (respawn). */
	UFUNCTION(BlueprintCallable, Category = "AR|Character")
	virtual void Revive();

	UPROPERTY(BlueprintAssignable, Category = "AR|Character")
	FARCharacterDeathEvent OnDeath;

	/** Grants an ability set, revoking the previously granted one. */
	void SetAbilitySet(UARAbilitySet* NewSet);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Override to supply a fallback set when AbilitySet is not configured. */
	virtual UARAbilitySet* ResolveDefaultAbilitySet() const { return nullptr; }

	virtual void HandleOutOfHealth(AActor* Killer);
	virtual void HandleDamageTaken(AActor* InstigatorActor, AActor* Causer, float Amount, bool bCritical);

	/** Applies the graybox color to the fallback body. */
	void SetGrayboxColor(const FLinearColor& Color);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AR|Character")
	TObjectPtr<UARAbilitySystemComponent> AbilitySystem;

	UPROPERTY()
	TObjectPtr<UARVitalAttributeSet> VitalAttributes;

	UPROPERTY()
	TObjectPtr<UARCombatAttributeSet> CombatAttributes;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AR|Character")
	TObjectPtr<UMotionWarpingComponent> MotionWarping;

	/** Placeholder body shown when the skeletal mesh component has no mesh asset. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AR|Character")
	TObjectPtr<UStaticMeshComponent> GrayboxBody;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AR|Character")
	TObjectPtr<UStaticMeshComponent> GrayboxHead;

	/** Visual weapon. Attached to the skeletal socket WeaponSocket, or held at the graybox's side. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AR|Character")
	TObjectPtr<UStaticMeshComponent> WeaponMesh;

	/** Weapon mesh shown in the hand (equipment system replaces this in Phase 5). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Character")
	TSoftObjectPtr<UStaticMesh> WeaponAsset;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "AR|Character")
	FName WeaponSocket = TEXT("hand_r");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR|Character")
	TObjectPtr<UARAbilitySet> AbilitySet;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR|Character")
	FGenericTeamId TeamId = FGenericTeamId::NoTeam;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "AR|Character")
	FLinearColor GrayboxColor = FLinearColor(0.6f, 0.6f, 0.6f);

	/** Seconds before a dead non-player character is removed (0 = keep). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "AR|Character")
	float CorpseLifetime = 0.f;

private:
	void UpdateGrayboxVisibility();
	void AttachWeapon();

	FARGrantedAbilitySetHandles GrantedSet;
	FDelegateHandle OutOfHealthHandle;
	FDelegateHandle DamageHandle;
};
