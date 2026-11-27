#include "ARNPCSchedule.h"
#include "ARGameplayTags.h"

int32 UARNPCSchedule::ResolveEntryIndex(TConstArrayView<FARScheduleEntry> Entries, float Hour)
{
	if (Entries.IsEmpty())
	{
		return INDEX_NONE;
	}

	const float H = FMath::Fmod(FMath::Fmod(Hour, 24.f) + 24.f, 24.f);
	int32 Best = INDEX_NONE;
	int32 Latest = 0;
	for (int32 Index = 0; Index < Entries.Num(); ++Index)
	{
		const float Start = Entries[Index].StartHour;
		if (Start <= H && (Best == INDEX_NONE || Start > Entries[Best].StartHour))
		{
			Best = Index;
		}
		if (Start > Entries[Latest].StartHour)
		{
			Latest = Index;
		}
	}
	// Before the first entry of the day, the last entry of the previous day is still active.
	return Best != INDEX_NONE ? Best : Latest;
}

namespace
{
	void Add(TArray<FARScheduleEntry>& Out, float Start, const FGameplayTag& Activity, const TCHAR* Slot, bool bHide = false)
	{
		FARScheduleEntry& Entry = Out.AddDefaulted_GetRef();
		Entry.StartHour = Start;
		Entry.Activity = Activity;
		Entry.AnchorSlot = Slot;
		Entry.bHideAtAnchor = bHide;
	}
}

TArray<FARScheduleEntry> UARNPCSchedule::DefaultEntriesForRole(EARNPCRole Role)
{
	using namespace ARTags;
	TArray<FARScheduleEntry> E;
	switch (Role)
	{
	case EARNPCRole::Smith:
		Add(E, 6.0f, Activity_Eat, TEXT("Home"));
		Add(E, 7.0f, Activity_Work, TEXT("Work"));
		Add(E, 12.5f, Activity_Eat, TEXT("Tavern"));
		Add(E, 13.5f, Activity_Work, TEXT("Work"));
		Add(E, 19.0f, Activity_Socialize, TEXT("Tavern"));
		Add(E, 22.0f, Activity_Sleep, TEXT("Home"), true);
		break;
	case EARNPCRole::Merchant:
		Add(E, 6.5f, Activity_Eat, TEXT("Home"));
		Add(E, 8.0f, Activity_Trade, TEXT("Work"));
		Add(E, 18.0f, Activity_Wander, TEXT("Market"));
		Add(E, 20.0f, Activity_Socialize, TEXT("Tavern"));
		Add(E, 22.5f, Activity_Sleep, TEXT("Home"), true);
		break;
	case EARNPCRole::Innkeeper:
		Add(E, 7.0f, Activity_Work, TEXT("Work"));
		Add(E, 15.0f, Activity_Wander, TEXT("Market"));
		Add(E, 16.0f, Activity_Work, TEXT("Work"));
		Add(E, 1.0f, Activity_Sleep, TEXT("Home"), true);
		break;
	case EARNPCRole::Farmer:
		Add(E, 5.5f, Activity_Work, TEXT("Field"));
		Add(E, 12.0f, Activity_Eat, TEXT("Home"));
		Add(E, 13.0f, Activity_Work, TEXT("Field"));
		Add(E, 18.5f, Activity_Socialize, TEXT("Tavern"));
		Add(E, 21.0f, Activity_Sleep, TEXT("Home"), true);
		break;
	case EARNPCRole::Guard:
		Add(E, 6.0f, Activity_Patrol, TEXT("Patrol"));
		Add(E, 14.0f, Activity_Eat, TEXT("Tavern"));
		Add(E, 15.0f, Activity_Patrol, TEXT("Patrol"));
		Add(E, 23.0f, Activity_Sleep, TEXT("Home"), true);
		break;
	case EARNPCRole::Priest:
		Add(E, 6.0f, Activity_Pray, TEXT("Chapel"));
		Add(E, 10.0f, Activity_Wander, TEXT("Market"));
		Add(E, 12.0f, Activity_Pray, TEXT("Chapel"));
		Add(E, 21.0f, Activity_Sleep, TEXT("Home"), true);
		break;
	case EARNPCRole::Traveler:
		Add(E, 7.0f, Activity_Wander, TEXT("Market"));
		Add(E, 12.0f, Activity_Eat, TEXT("Tavern"));
		Add(E, 14.0f, Activity_Wander, TEXT("Patrol"));
		Add(E, 20.0f, Activity_Sleep, TEXT("Tavern"), true);
		break;
	case EARNPCRole::Villager:
	default:
		Add(E, 7.0f, Activity_Wander, TEXT("Market"));
		Add(E, 9.0f, Activity_Work, TEXT("Work"));
		Add(E, 12.0f, Activity_Eat, TEXT("Home"));
		Add(E, 13.0f, Activity_Socialize, TEXT("Market"));
		Add(E, 17.0f, Activity_Wander, TEXT("Market"));
		Add(E, 20.5f, Activity_Sleep, TEXT("Home"), true);
		break;
	}
	return E;
}
