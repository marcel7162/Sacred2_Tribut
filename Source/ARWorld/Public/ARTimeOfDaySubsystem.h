#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ARTimeOfDaySubsystem.generated.h"

UENUM(BlueprintType)
enum class EARDayPhase : uint8
{
	Sunrise,  // 05:00 - 07:00
	Morning,  // 07:00 - 11:00
	Midday,   // 11:00 - 15:00
	Evening,  // 15:00 - 19:00
	Sunset,   // 19:00 - 21:00
	Night     // 21:00 - 05:00
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FARTimeStepEvent, float, Hour);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FARDayPhaseEvent, EARDayPhase, Phase);

/**
 * Authoritative in-game clock. Everything time-based (sky, NPC routines, weather, shops)
 * listens to its events instead of polling.
 *  - OnTimeStep fires every TimeStepHours (default 0.25 h = 15 in-game minutes)
 *  - OnPhaseChanged fires when the day phase changes
 */
UCLASS()
class ARWORLD_API UARTimeOfDaySubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	UFUNCTION(BlueprintPure, Category = "AR|Time")
	float GetHour() const { return Hour; }

	UFUNCTION(BlueprintPure, Category = "AR|Time")
	int32 GetDay() const { return Day; }

	UFUNCTION(BlueprintPure, Category = "AR|Time")
	EARDayPhase GetPhase() const { return PhaseForHour(Hour); }

	UFUNCTION(BlueprintCallable, Category = "AR|Time")
	void SetHour(float NewHour);

	UFUNCTION(BlueprintCallable, Category = "AR|Time")
	void SetPaused(bool bPause) { bPaused = bPause; }

	/** Real-time minutes per in-game day. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Time", meta = (ClampMin = "1"))
	float DayLengthMinutes = 48.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Time", meta = (ClampMin = "0.05", ClampMax = "2"))
	float TimeStepHours = 0.25f;

	UPROPERTY(BlueprintAssignable, Category = "AR|Time")
	FARTimeStepEvent OnTimeStep;

	UPROPERTY(BlueprintAssignable, Category = "AR|Time")
	FARDayPhaseEvent OnPhaseChanged;

	static EARDayPhase PhaseForHour(float InHour);

	/** Sun elevation in degrees (-90 midnight, 0 at 06:00/18:00, 90 noon). */
	static float SunElevationForHour(float InHour);

	/** True if Hour lies in [Start, End) on a 24 h circle (handles wrap past midnight). */
	static bool IsHourInRange(float InHour, float Start, float End);

private:
	void Broadcast(bool bForce);

	float Hour = 8.f;
	int32 Day = 1;
	bool bPaused = false;
	int32 LastStepIndex = INDEX_NONE;
	EARDayPhase LastPhase = EARDayPhase::Morning;
};
