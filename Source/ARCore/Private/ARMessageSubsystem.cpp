#include "ARMessageSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "ARLog.h"

void UARMessageSubsystem::PostMessage(const FText& Speaker, const FText& Text, float Duration)
{
	FARWorldMessage Message;
	Message.Speaker = Speaker;
	Message.Text = Text;
	Message.Duration = FMath::Max(0.5f, Duration);

	UE_LOG(LogAR, Verbose, TEXT("[Message] %s: %s"), *Speaker.ToString(), *Text.ToString());
	OnMessagePosted.Broadcast(Message);
}

UARMessageSubsystem* UARMessageSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UARMessageSubsystem>() : nullptr;
}
