#include "Misc/AutomationTest.h"
#include "ARNPCSchedule.h"
#include "ARGameplayTags.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FARScheduleResolveTest, "AncientRealms.NPC.ScheduleResolve",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FARScheduleResolveTest::RunTest(const FString& Parameters)
{
	TArray<FARScheduleEntry> Entries;
	FARScheduleEntry& Work = Entries.AddDefaulted_GetRef(); Work.StartHour = 8.f; Work.Activity = ARTags::Activity_Work;
	FARScheduleEntry& Sleep = Entries.AddDefaulted_GetRef(); Sleep.StartHour = 22.f; Sleep.Activity = ARTags::Activity_Sleep;
	FARScheduleEntry& Eat = Entries.AddDefaulted_GetRef(); Eat.StartHour = 12.f; Eat.Activity = ARTags::Activity_Eat;

	TestEqual(TEXT("09:00 -> work"), UARNPCSchedule::ResolveEntryIndex(Entries, 9.f), 0);
	TestEqual(TEXT("12:30 -> eat (unsorted input)"), UARNPCSchedule::ResolveEntryIndex(Entries, 12.5f), 2);
	TestEqual(TEXT("23:00 -> sleep"), UARNPCSchedule::ResolveEntryIndex(Entries, 23.f), 1);
	TestEqual(TEXT("03:00 -> still sleeping (wrap)"), UARNPCSchedule::ResolveEntryIndex(Entries, 3.f), 1);
	TestEqual(TEXT("Exactly 08:00 -> work"), UARNPCSchedule::ResolveEntryIndex(Entries, 8.f), 0);
	TestEqual(TEXT("Empty"), UARNPCSchedule::ResolveEntryIndex(TArray<FARScheduleEntry>(), 5.f), INDEX_NONE);

	// Every role has a routine that ends the day asleep somewhere.
	for (int32 Role = 0; Role <= static_cast<int32>(EARNPCRole::Traveler); ++Role)
	{
		const TArray<FARScheduleEntry> Routine = UARNPCSchedule::DefaultEntriesForRole(static_cast<EARNPCRole>(Role));
		TestTrue(TEXT("Routine not empty"), Routine.Num() > 0);
		const int32 AtNight = UARNPCSchedule::ResolveEntryIndex(Routine, 3.f);
		TestTrue(TEXT("Asleep at 03:00"), Routine.IsValidIndex(AtNight) && Routine[AtNight].Activity == ARTags::Activity_Sleep);
	}
	return true;
}

#endif
