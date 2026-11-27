#include "ARWeatherSubsystem.h"
#include "ARTimeOfDaySubsystem.h"
#include "ARRegionSubsystem.h"
#include "ARGameplayTags.h"
#include "ARLog.h"
#include "Engine/World.h"

void UARWeatherSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	ActiveTable = UARRegionDefinition::DefaultWeatherForClimate(EARClimate::Temperate);
	Current = ARTags::Weather_Clear;
	Previous = Current;
	TransitionStart = InWorld.GetTimeSeconds();
	HoursRemaining = FMath::FRandRange(DurationHours.X, DurationHours.Y);

	if (UARTimeOfDaySubsystem* Time = InWorld.GetSubsystem<UARTimeOfDaySubsystem>())
	{
		Time->OnTimeStep.AddDynamic(this, &ThisClass::HandleTimeStep);
		LastHour = Time->GetHour();
	}
	if (UARRegionSubsystem* Regions = InWorld.GetSubsystem<UARRegionSubsystem>())
	{
		Regions->OnRegionChanged.AddDynamic(this, &ThisClass::HandleRegionChanged);
	}
}

void UARWeatherSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		if (UARTimeOfDaySubsystem* Time = World->GetSubsystem<UARTimeOfDaySubsystem>())
		{
			Time->OnTimeStep.RemoveAll(this);
		}
		if (UARRegionSubsystem* Regions = World->GetSubsystem<UARRegionSubsystem>())
		{
			Regions->OnRegionChanged.RemoveAll(this);
		}
	}
	Super::Deinitialize();
}

float UARWeatherSubsystem::GetTransitionAlpha() const
{
	const UWorld* World = GetWorld();
	if (!World || TransitionLength <= 0.f)
	{
		return 1.f;
	}
	return FMath::Clamp(static_cast<float>((World->GetTimeSeconds() - TransitionStart) / TransitionLength), 0.f, 1.f);
}

void UARWeatherSubsystem::ForceWeather(FGameplayTag Weather, float InTransitionSeconds)
{
	if (!Weather.IsValid() || Weather == Current)
	{
		return;
	}
	Previous = Current;
	Current = Weather;
	TransitionStart = GetWorld()->GetTimeSeconds();
	TransitionLength = FMath::Max(InTransitionSeconds, 0.f);
	HoursRemaining = FMath::FRandRange(DurationHours.X, DurationHours.Y);
	UE_LOG(LogAR, Log, TEXT("Weather -> %s"), *Weather.ToString());
	OnWeatherChanged.Broadcast(Current, TransitionLength);
}

void UARWeatherSubsystem::HandleTimeStep(float Hour)
{
	float Delta = Hour - LastHour;
	if (Delta < 0.f)
	{
		Delta += 24.f;
	}
	LastHour = Hour;

	HoursRemaining -= Delta;
	if (HoursRemaining <= 0.f)
	{
		RollNext(TransitionSeconds);
	}
}

void UARWeatherSubsystem::HandleRegionChanged(const UARRegionDefinition* Region)
{
	ActiveTable = Region ? Region->GetWeatherTable() : UARRegionDefinition::DefaultWeatherForClimate(EARClimate::Temperate);
	if (!IsAllowed(Current))
	{
		// e.g. walking from the snowy north into the green lands: let the snow fade quickly.
		RollNext(TransitionSeconds * 0.5f);
	}
}

bool UARWeatherSubsystem::IsAllowed(const FGameplayTag& Weather) const
{
	return ActiveTable.ContainsByPredicate([&Weather](const FARWeatherChance& Entry) { return Entry.Weather == Weather && Entry.Weight > 0.f; });
}

void UARWeatherSubsystem::RollNext(float InTransitionSeconds)
{
	const FGameplayTag Next = PickWeighted(ActiveTable, FMath::FRand());
	if (Next.IsValid() && Next != Current)
	{
		ForceWeather(Next, InTransitionSeconds);
	}
	else
	{
		HoursRemaining = FMath::FRandRange(DurationHours.X, DurationHours.Y);
	}
}

FGameplayTag UARWeatherSubsystem::PickWeighted(const TArray<FARWeatherChance>& Table, float Roll)
{
	float Total = 0.f;
	for (const FARWeatherChance& Entry : Table)
	{
		Total += FMath::Max(0.f, Entry.Weight);
	}
	if (Total <= 0.f)
	{
		return FGameplayTag();
	}

	float Threshold = FMath::Clamp(Roll, 0.f, 0.99999f) * Total;
	for (const FARWeatherChance& Entry : Table)
	{
		const float Weight = FMath::Max(0.f, Entry.Weight);
		if (Threshold < Weight)
		{
			return Entry.Weather;
		}
		Threshold -= Weight;
	}
	return Table.Last().Weather;
}
