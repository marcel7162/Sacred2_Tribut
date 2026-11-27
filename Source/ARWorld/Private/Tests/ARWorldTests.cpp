#include "Misc/AutomationTest.h"
#include "ARTimeOfDaySubsystem.h"
#include "ARWeatherSubsystem.h"
#include "ARRegionDefinition.h"
#include "ARGameplayTags.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FARTimeOfDayTest, "AncientRealms.World.TimeOfDay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FARTimeOfDayTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("05:30 sunrise"), UARTimeOfDaySubsystem::PhaseForHour(5.5f) == EARDayPhase::Sunrise);
	TestTrue(TEXT("09:00 morning"), UARTimeOfDaySubsystem::PhaseForHour(9.f) == EARDayPhase::Morning);
	TestTrue(TEXT("12:00 midday"), UARTimeOfDaySubsystem::PhaseForHour(12.f) == EARDayPhase::Midday);
	TestTrue(TEXT("17:00 evening"), UARTimeOfDaySubsystem::PhaseForHour(17.f) == EARDayPhase::Evening);
	TestTrue(TEXT("20:00 sunset"), UARTimeOfDaySubsystem::PhaseForHour(20.f) == EARDayPhase::Sunset);
	TestTrue(TEXT("23:00 night"), UARTimeOfDaySubsystem::PhaseForHour(23.f) == EARDayPhase::Night);
	TestTrue(TEXT("02:00 night"), UARTimeOfDaySubsystem::PhaseForHour(2.f) == EARDayPhase::Night);

	TestEqual(TEXT("Sun at noon"), UARTimeOfDaySubsystem::SunElevationForHour(12.f), 90.f, 0.01f);
	TestEqual(TEXT("Sun at 06:00"), UARTimeOfDaySubsystem::SunElevationForHour(6.f), 0.f, 0.01f);
	TestEqual(TEXT("Sun at midnight"), UARTimeOfDaySubsystem::SunElevationForHour(0.f), -90.f, 0.01f);

	TestTrue(TEXT("Range simple"), UARTimeOfDaySubsystem::IsHourInRange(10.f, 8.f, 18.f));
	TestFalse(TEXT("Range simple outside"), UARTimeOfDaySubsystem::IsHourInRange(19.f, 8.f, 18.f));
	TestTrue(TEXT("Range wrap late"), UARTimeOfDaySubsystem::IsHourInRange(23.f, 22.f, 6.f));
	TestTrue(TEXT("Range wrap early"), UARTimeOfDaySubsystem::IsHourInRange(3.f, 22.f, 6.f));
	TestFalse(TEXT("Range wrap outside"), UARTimeOfDaySubsystem::IsHourInRange(12.f, 22.f, 6.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FARWeatherTableTest, "AncientRealms.World.WeatherTable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FARWeatherTableTest::RunTest(const FString& Parameters)
{
	TArray<FARWeatherChance> Table;
	FARWeatherChance& A = Table.AddDefaulted_GetRef(); A.Weather = ARTags::Weather_Clear; A.Weight = 3.f;
	FARWeatherChance& B = Table.AddDefaulted_GetRef(); B.Weather = ARTags::Weather_Rain; B.Weight = 1.f;

	TestTrue(TEXT("Low roll -> first"), UARWeatherSubsystem::PickWeighted(Table, 0.f) == ARTags::Weather_Clear);
	TestTrue(TEXT("0.74 -> first"), UARWeatherSubsystem::PickWeighted(Table, 0.74f) == ARTags::Weather_Clear);
	TestTrue(TEXT("0.76 -> second"), UARWeatherSubsystem::PickWeighted(Table, 0.76f) == ARTags::Weather_Rain);
	TestTrue(TEXT("Roll 1 clamps"), UARWeatherSubsystem::PickWeighted(Table, 1.f) == ARTags::Weather_Rain);
	TestFalse(TEXT("Empty table"), UARWeatherSubsystem::PickWeighted({}, 0.5f).IsValid());

	// Regional rules: temperate lands never roll snow, arctic lands never roll rain.
	for (const FARWeatherChance& Entry : UARRegionDefinition::DefaultWeatherForClimate(EARClimate::Temperate))
	{
		TestFalse(TEXT("No snow in temperate climate"), Entry.Weather == ARTags::Weather_Snow);
	}
	for (const FARWeatherChance& Entry : UARRegionDefinition::DefaultWeatherForClimate(EARClimate::Arctic))
	{
		TestFalse(TEXT("No rain in arctic climate"), Entry.Weather == ARTags::Weather_Rain);
	}
	return true;
}

#endif
