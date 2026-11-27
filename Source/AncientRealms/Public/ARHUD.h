#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ARMessageSubsystem.h"
#include "ARHUD.generated.h"

class AARPlayerCharacter;

/**
 * Functional Phase-1 HUD drawn on the canvas: health / mana / stamina bars, combat series
 * slots with cooldowns, interaction prompt, clock, weather, region and message feed.
 * Resolution independent (scaled by viewport height). The UMG fantasy UI of Phase 8 will
 * read the same data sources.
 */
UCLASS()
class ANCIENTREALMS_API AARHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleMessage(const FARWorldMessage& Message);

	void DrawBar(float X, float Y, float W, float H, float Fraction, const FLinearColor& Color, const FString& Label);
	void DrawSeries(const AARPlayerCharacter& Player, float Scale);
	void DrawInfo(float Scale);
	void DrawMessages(float Scale);
	void DrawTextCentered(const FString& Text, float CenterX, float Y, const FLinearColor& Color, float Scale);

	struct FTimedMessage { FARWorldMessage Message; double ExpireTime; };
	TArray<FTimedMessage> Messages;
};
