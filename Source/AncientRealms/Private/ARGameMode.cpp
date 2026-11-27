#include "ARGameMode.h"
#include "ARPlayerCharacter.h"
#include "ARPlayerController.h"
#include "ARHUD.h"
#include "ARMessageSubsystem.h"
#include "TimerManager.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "ARGameMode"

AARGameMode::AARGameMode()
{
	DefaultPawnClass = AARPlayerCharacter::StaticClass();
	PlayerControllerClass = AARPlayerController::StaticClass();
	HUDClass = AARHUD::StaticClass();
}

void AARGameMode::RestartPlayer(AController* NewPlayer)
{
	Super::RestartPlayer(NewPlayer);
	if (AARCharacterBase* Character = NewPlayer ? Cast<AARCharacterBase>(NewPlayer->GetPawn()) : nullptr)
	{
		Character->OnDeath.AddUniqueDynamic(this, &ThisClass::HandlePlayerDeath);
	}
}

void AARGameMode::HandlePlayerDeath(AARCharacterBase* Character, AActor* Killer)
{
	if (UARMessageSubsystem* Messages = UARMessageSubsystem::Get(this))
	{
		Messages->PostMessage(FText::GetEmpty(), LOCTEXT("Died", "Du bist gefallen..."), RespawnDelay);
	}

	FTimerHandle Timer;
	const TWeakObjectPtr<AController> Controller = Character ? Character->GetController() : nullptr;
	const TWeakObjectPtr<AARCharacterBase> OldPawn = Character;
	GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateUObject(this, &ThisClass::RespawnPlayer, Controller, OldPawn), RespawnDelay, false);
}

void AARGameMode::RespawnPlayer(TWeakObjectPtr<AController> Controller, TWeakObjectPtr<AARCharacterBase> OldPawn)
{
	AController* PC = Controller.Get();
	if (!PC)
	{
		return;
	}
	if (AARCharacterBase* Old = OldPawn.Get())
	{
		PC->UnPossess();
		Old->Destroy();
	}
	RestartPlayer(PC);
}

#undef LOCTEXT_NAMESPACE
