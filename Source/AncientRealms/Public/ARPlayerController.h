#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerCameraManager.h"
#include "ARPlayerController.generated.h"

/** Clamps camera pitch for third-person play. */
UCLASS()
class ANCIENTREALMS_API AARPlayerCameraManager : public APlayerCameraManager
{
	GENERATED_BODY()

public:
	AARPlayerCameraManager();
};

UCLASS()
class ANCIENTREALMS_API AARPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AARPlayerController();

protected:
	virtual void BeginPlay() override;
};
