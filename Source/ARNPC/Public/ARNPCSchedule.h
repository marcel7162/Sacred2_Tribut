#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "ARNPCSchedule.generated.h"

UENUM(BlueprintType)
enum class EARNPCRole : uint8
{
	Villager,
	Farmer,
	Smith,
	Innkeeper,
	Merchant,
	Guard,
	Priest,
	Traveler
};

/** One block of a daily routine. Active from StartHour until the next entry's StartHour. */
USTRUCT(BlueprintType)
struct FARScheduleEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR|Schedule", meta = (ClampMin = "0", ClampMax = "23.99"))
	float StartHour = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR|Schedule", meta = (Categories = "Activity"))
	FGameplayTag Activity;

	/** Anchor slot on the NPC ("Home", "Work", "Market", "Tavern", "Patrol", "Field", "Chapel"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR|Schedule")
	FName AnchorSlot = TEXT("Home");

	/** NPC disappears inside a building once it arrives (sleeping at home, working indoors). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR|Schedule")
	bool bHideAtAnchor = false;
};

/** Reusable daily routine, typically one per role. */
UCLASS(BlueprintType)
class ARNPC_API UARNPCSchedule : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR|Schedule")
	TArray<FARScheduleEntry> Entries;

	/** Index of the entry active at Hour (entries need not be sorted). INDEX_NONE if empty. */
	static int32 ResolveEntryIndex(TConstArrayView<FARScheduleEntry> Entries, float Hour);

	/** Built-in routine for a role (used when no asset is assigned). */
	static TArray<FARScheduleEntry> DefaultEntriesForRole(EARNPCRole Role);
};
