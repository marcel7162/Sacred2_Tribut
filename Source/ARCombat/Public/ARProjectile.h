#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ARAttackTypes.h"
#include "ARProjectile.generated.h"

class USphereComponent;
class UProjectileMovementComponent;
class UStaticMeshComponent;
class UNiagaraComponent;
class UAbilitySystemComponent;

/** Spell / arrow projectile. Applies its attack step on impact (single target or explosion). */
UCLASS()
class ARCOMBAT_API AARProjectile : public AActor
{
	GENERATED_BODY()

public:
	AARProjectile();

	/** Must be called right after spawning. */
	void InitProjectile(UAbilitySystemComponent* InSourceASC, const FARAttackStep& InStep, const FVector& Direction);

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void HandleHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		FVector NormalImpulse, const FHitResult& Hit);

	void Impact(AActor* DirectTarget, const FVector& Location);

	UPROPERTY(VisibleAnywhere, Category = "AR|Projectile")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, Category = "AR|Projectile")
	TObjectPtr<UProjectileMovementComponent> Movement;

	/** Graybox visual; replace by a Niagara trail in a Blueprint subclass. */
	UPROPERTY(VisibleAnywhere, Category = "AR|Projectile")
	TObjectPtr<UStaticMeshComponent> Visual;

	UPROPERTY(EditDefaultsOnly, Category = "AR|Projectile")
	float MaxLifetime = 4.f;

private:
	TWeakObjectPtr<UAbilitySystemComponent> SourceASC;
	FARAttackStep Step;
	bool bImpacted = false;
};
