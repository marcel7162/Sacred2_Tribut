#include "ARRegionDefinition.h"
#include "ARGameplayTags.h"

namespace
{
	void Add(TArray<FARWeatherChance>& Table, const FGameplayTag& Tag, float Weight)
	{
		FARWeatherChance& Entry = Table.AddDefaulted_GetRef();
		Entry.Weather = Tag;
		Entry.Weight = Weight;
	}
}

TArray<FARWeatherChance> UARRegionDefinition::DefaultWeatherForClimate(EARClimate InClimate)
{
	TArray<FARWeatherChance> Table;
	switch (InClimate)
	{
	case EARClimate::Temperate:
		Add(Table, ARTags::Weather_Clear, 5.f);
		Add(Table, ARTags::Weather_Cloudy, 3.f);
		Add(Table, ARTags::Weather_Rain, 2.f);
		Add(Table, ARTags::Weather_Storm, 0.5f);
		Add(Table, ARTags::Weather_Fog, 0.8f);
		break;
	case EARClimate::Forest:
		Add(Table, ARTags::Weather_Clear, 3.f);
		Add(Table, ARTags::Weather_Cloudy, 3.f);
		Add(Table, ARTags::Weather_Fog, 2.5f);
		Add(Table, ARTags::Weather_Rain, 2.f);
		Add(Table, ARTags::Weather_HeavyRain, 0.7f);
		break;
	case EARClimate::Alpine:
		Add(Table, ARTags::Weather_Clear, 3.f);
		Add(Table, ARTags::Weather_Cloudy, 3.f);
		Add(Table, ARTags::Weather_Snow, 2.f);
		Add(Table, ARTags::Weather_Fog, 1.5f);
		Add(Table, ARTags::Weather_Storm, 0.7f);
		break;
	case EARClimate::Swamp:
		Add(Table, ARTags::Weather_Fog, 4.f);
		Add(Table, ARTags::Weather_Cloudy, 3.f);
		Add(Table, ARTags::Weather_Rain, 2.5f);
		Add(Table, ARTags::Weather_Storm, 1.f);
		break;
	case EARClimate::Arctic:
		Add(Table, ARTags::Weather_Snow, 4.f);
		Add(Table, ARTags::Weather_Cloudy, 3.f);
		Add(Table, ARTags::Weather_Clear, 2.f);
		Add(Table, ARTags::Weather_Fog, 1.f);
		break;
	}
	return Table;
}

TArray<FARWeatherChance> UARRegionDefinition::GetWeatherTable() const
{
	return Weather.IsEmpty() ? DefaultWeatherForClimate(Climate) : Weather;
}

FPrimaryAssetId UARRegionDefinition::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("ARRegion"), GetFName());
}
