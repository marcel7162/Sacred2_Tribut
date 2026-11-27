#include "ARTimeOfDaySubsystem.h"

TStatId UARTimeOfDaySubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UARTimeOfDaySubsystem, STATGROUP_Tickables);
}

bool UARTimeOfDaySubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UARTimeOfDaySubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (bPaused)
	{
		return;
	}

	const float HoursPerSecond = 24.f / (FMath::Max(DayLengthMinutes, 1.f) * 60.f);
	Hour += DeltaTime * HoursPerSecond;
	while (Hour >= 24.f)
	{
		Hour -= 24.f;
		++Day;
	}
	Broadcast(false);
}

void UARTimeOfDaySubsystem::SetHour(float NewHour)
{
	Hour = FMath::Fmod(FMath::Max(0.f, NewHour), 24.f);
	Broadcast(true);
}

void UARTimeOfDaySubsystem::Broadcast(bool bForce)
{
	const int32 StepsPerDay = FMath::Max(1, FMath::RoundToInt(24.f / TimeStepHours));
	const int32 StepIndex = Day * StepsPerDay + FMath::FloorToInt(Hour / TimeStepHours);
	if (bForce || StepIndex != LastStepIndex)
	{
		LastStepIndex = StepIndex;
		OnTimeStep.Broadcast(Hour);
	}

	const EARDayPhase Phase = PhaseForHour(Hour);
	if (bForce || Phase != LastPhase)
	{
		LastPhase = Phase;
		OnPhaseChanged.Broadcast(Phase);
	}
}

EARDayPhase UARTimeOfDaySubsystem::PhaseForHour(float InHour)
{
	const float H = FMath::Fmod(FMath::Fmod(InHour, 24.f) + 24.f, 24.f);
	if (H >= 5.f && H < 7.f) return EARDayPhase::Sunrise;
	if (H >= 7.f && H < 11.f) return EARDayPhase::Morning;
	if (H >= 11.f && H < 15.f) return EARDayPhase::Midday;
	if (H >= 15.f && H < 19.f) return EARDayPhase::Evening;
	if (H >= 19.f && H < 21.f) return EARDayPhase::Sunset;
	return EARDayPhase::Night;
}

float UARTimeOfDaySubsystem::SunElevationForHour(float InHour)
{
	// 06:00 -> 0 deg, 12:00 -> 90 deg, 18:00 -> 0 deg, 00:00 -> -90 deg.
	return FMath::RadiansToDegrees(FMath::Asin(FMath::Sin((InHour - 6.f) / 24.f * 2.f * PI)));
}

bool UARTimeOfDaySubsystem::IsHourInRange(float InHour, float Start, float End)
{
	const float H = FMath::Fmod(FMath::Fmod(InHour, 24.f) + 24.f, 24.f);
	if (Start <= End)
	{
		return H >= Start && H < End;
	}
	return H >= Start || H < End;
}
