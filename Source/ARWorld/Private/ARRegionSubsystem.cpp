#include "ARRegionSubsystem.h"
#include "ARRegionVolume.h"
#include "ARRegionDefinition.h"
#include "ARMessageSubsystem.h"

void UARRegionSubsystem::NotifyEntered(AARRegionVolume* Volume)
{
	Stack.Remove(Volume);
	Stack.Add(Volume);
	Reevaluate();
}

void UARRegionSubsystem::NotifyLeft(AARRegionVolume* Volume)
{
	Stack.Remove(Volume);
	Reevaluate();
}

void UARRegionSubsystem::Reevaluate()
{
	Stack.RemoveAll([](const TWeakObjectPtr<AARRegionVolume>& Entry) { return !Entry.IsValid(); });

	const AARRegionVolume* Best = nullptr;
	for (int32 Index = Stack.Num() - 1; Index >= 0; --Index)
	{
		const AARRegionVolume* Candidate = Stack[Index].Get();
		if (!Best || Candidate->Priority > Best->Priority)
		{
			Best = Candidate;
		}
	}

	const UARRegionDefinition* NewRegion = Best ? Best->GetRegion() : nullptr;
	if (NewRegion != ActiveRegion.Get())
	{
		const bool bHadRegion = ActiveRegion.IsValid();
		ActiveRegion = NewRegion;
		OnRegionChanged.Broadcast(NewRegion);
		if (NewRegion && bHadRegion)
		{
			if (UARMessageSubsystem* Messages = UARMessageSubsystem::Get(this))
			{
				Messages->PostMessage(FText::GetEmpty(), NewRegion->DisplayName, 3.5f);
			}
		}
	}
}
