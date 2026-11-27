#pragma once

#include "NativeGameplayTags.h"

/**
 * Native gameplay tags shared by all Ancient Realms modules.
 * Content-only tags (e.g. individual skill identifiers) belong in Config/Tags/*.ini instead.
 */
namespace ARTags
{
	// --- Input -----------------------------------------------------------------------------
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Move);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Look);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Zoom);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Jump);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Sprint);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Interact);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Attack);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Dodge);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Block);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Series_1);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Series_2);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Series_3);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Series_4);

	// --- Abilities -------------------------------------------------------------------------
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Attack_Basic);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Dodge);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Block);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Series);

	// --- Character states ------------------------------------------------------------------
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Dead);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Stunned);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Sprinting);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Blocking);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Invulnerable);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Attacking);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Dodging);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_InCombat);

	// --- Cooldowns -------------------------------------------------------------------------
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cooldown_Dodge);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cooldown_Series_1);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cooldown_Series_2);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cooldown_Series_3);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cooldown_Series_4);

	// --- Damage types (also used as SetByCaller keys for base damage) ----------------------
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Physical);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Fire);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Frost);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Lightning);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Poison);

	// --- Status effects --------------------------------------------------------------------
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Status_Burning);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Status_Chilled);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Status_Poisoned);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Status_Shocked);

	// --- SetByCaller data keys -------------------------------------------------------------
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Cooldown);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Duration);

	// --- Gameplay events -------------------------------------------------------------------
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Death);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Hit);

	// --- NPC activities --------------------------------------------------------------------
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Activity_Sleep);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Activity_Work);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Activity_Eat);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Activity_Wander);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Activity_Patrol);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Activity_Trade);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Activity_Socialize);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Activity_Pray);

	// --- Weather ---------------------------------------------------------------------------
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Weather_Clear);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Weather_Cloudy);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Weather_Rain);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Weather_HeavyRain);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Weather_Fog);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Weather_Storm);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Weather_Snow);

	// --- Regions ---------------------------------------------------------------------------
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Region_GreenLands);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Region_OldForest);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Region_Highlands);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Region_DarkLands);
	ARCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Region_Northlands);

	/** Input tag for combat series slot [0..3]. Returns an empty tag for invalid indices. */
	ARCORE_API FGameplayTag GetSeriesInputTag(int32 SlotIndex);

	/** Cooldown tag for combat series slot [0..3]. Returns an empty tag for invalid indices. */
	ARCORE_API FGameplayTag GetSeriesCooldownTag(int32 SlotIndex);

	/** Number of combat series slots that have native input and cooldown tags. */
	inline constexpr int32 MaxCombatSeriesSlots = 4;
}
