#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ARMessageSubsystem.generated.h"

USTRUCT(BlueprintType)
struct FARWorldMessage
{
	GENERATED_BODY()

	/** Who is talking (empty for system messages). */
	UPROPERTY(BlueprintReadOnly, Category = "AR|Message")
	FText Speaker;

	UPROPERTY(BlueprintReadOnly, Category = "AR|Message")
	FText Text;

	/** Real seconds the message should stay visible. */
	UPROPERTY(BlueprintReadOnly, Category = "AR|Message")
	float Duration = 4.f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FARWorldMessageEvent, const FARWorldMessage&, Message);

/**
 * Decoupled channel for short on-screen messages (NPC barks, discoveries, system notes).
 * Gameplay code posts messages; the UI listens. Neither side knows the other.
 */
UCLASS()
class ARCORE_API UARMessageSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "AR|Message")
	void PostMessage(const FText& Speaker, const FText& Text, float Duration = 4.f);

	UPROPERTY(BlueprintAssignable, Category = "AR|Message")
	FARWorldMessageEvent OnMessagePosted;

	/** Convenience accessor; returns null when no game instance exists (e.g. editor preview). */
	static UARMessageSubsystem* Get(const UObject* WorldContext);
};
