#include "ARInteractable.h"
#include "GameFramework/Actor.h"

bool IARInteractable::CanInteract_Implementation(AActor* InstigatorActor) const
{
	return InstigatorActor != nullptr;
}

void IARInteractable::Interact_Implementation(AActor* InstigatorActor)
{
}

FText IARInteractable::GetInteractionPrompt_Implementation() const
{
	return NSLOCTEXT("AR", "DefaultInteract", "Interagieren");
}

FVector IARInteractable::GetInteractionLocation_Implementation() const
{
	const AActor* Actor = Cast<AActor>(_getUObject());
	return Actor ? Actor->GetActorLocation() : FVector::ZeroVector;
}
