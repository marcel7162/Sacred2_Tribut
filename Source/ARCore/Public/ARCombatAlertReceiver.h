#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "ARCombatAlertReceiver.generated.h"

UINTERFACE(MinimalAPI)
class UARCombatAlertReceiver : public UInterface
{
	GENERATED_BODY()
};

/**
 * Implemented by AI controllers that can be alerted by allies ("Verstärkung rufen")
 * without knowing the concrete controller class of the caller.
 */
class ARCORE_API IARCombatAlertReceiver
{
	GENERATED_BODY()

public:
	/** An ally spotted Threat at the given location. */
	virtual void ReceiveCombatAlert(AActor* Threat, const FVector& ThreatLocation) = 0;
};
