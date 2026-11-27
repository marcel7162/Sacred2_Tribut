#include "ARPlayerController.h"

AARPlayerCameraManager::AARPlayerCameraManager()
{
	ViewPitchMin = -70.f;
	ViewPitchMax = 35.f;
}

AARPlayerController::AARPlayerController()
{
	PlayerCameraManagerClass = AARPlayerCameraManager::StaticClass();
	bShowMouseCursor = false;
}

void AARPlayerController::BeginPlay()
{
	Super::BeginPlay();
	SetInputMode(FInputModeGameOnly());
}
