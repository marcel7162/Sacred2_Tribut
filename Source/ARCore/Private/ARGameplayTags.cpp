#include "ARGameplayTags.h"

namespace ARTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Move, "Input.Move", "Movement input (2D axis).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Look, "Input.Look", "Camera look input (2D axis).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Zoom, "Input.Zoom", "Camera zoom input (1D axis).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Jump, "Input.Jump", "Jump.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Sprint, "Input.Sprint", "Hold to sprint.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Interact, "Input.Interact", "Interact with focused object.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Attack, "Input.Attack", "Basic attack / combo.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Dodge, "Input.Dodge", "Dodge roll.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Block, "Input.Block", "Hold to block.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Series_1, "Input.Series.1", "Combat series slot 1.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Series_2, "Input.Series.2", "Combat series slot 2.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Series_3, "Input.Series.3", "Combat series slot 3.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Series_4, "Input.Series.4", "Combat series slot 4.");

	UE_DEFINE_GAMEPLAY_TAG(Ability_Attack_Basic, "Ability.Attack.Basic");
	UE_DEFINE_GAMEPLAY_TAG(Ability_Dodge, "Ability.Dodge");
	UE_DEFINE_GAMEPLAY_TAG(Ability_Block, "Ability.Block");
	UE_DEFINE_GAMEPLAY_TAG(Ability_Series, "Ability.Series");

	UE_DEFINE_GAMEPLAY_TAG(State_Dead, "State.Dead");
	UE_DEFINE_GAMEPLAY_TAG(State_Stunned, "State.Stunned");
	UE_DEFINE_GAMEPLAY_TAG(State_Sprinting, "State.Sprinting");
	UE_DEFINE_GAMEPLAY_TAG(State_Blocking, "State.Blocking");
	UE_DEFINE_GAMEPLAY_TAG(State_Invulnerable, "State.Invulnerable");
	UE_DEFINE_GAMEPLAY_TAG(State_Attacking, "State.Attacking");
	UE_DEFINE_GAMEPLAY_TAG(State_Dodging, "State.Dodging");
	UE_DEFINE_GAMEPLAY_TAG(State_InCombat, "State.InCombat");

	UE_DEFINE_GAMEPLAY_TAG(Cooldown_Dodge, "Cooldown.Dodge");
	UE_DEFINE_GAMEPLAY_TAG(Cooldown_Series_1, "Cooldown.Series.1");
	UE_DEFINE_GAMEPLAY_TAG(Cooldown_Series_2, "Cooldown.Series.2");
	UE_DEFINE_GAMEPLAY_TAG(Cooldown_Series_3, "Cooldown.Series.3");
	UE_DEFINE_GAMEPLAY_TAG(Cooldown_Series_4, "Cooldown.Series.4");

	UE_DEFINE_GAMEPLAY_TAG(Damage, "Damage");
	UE_DEFINE_GAMEPLAY_TAG(Damage_Physical, "Damage.Physical");
	UE_DEFINE_GAMEPLAY_TAG(Damage_Fire, "Damage.Fire");
	UE_DEFINE_GAMEPLAY_TAG(Damage_Frost, "Damage.Frost");
	UE_DEFINE_GAMEPLAY_TAG(Damage_Lightning, "Damage.Lightning");
	UE_DEFINE_GAMEPLAY_TAG(Damage_Poison, "Damage.Poison");

	UE_DEFINE_GAMEPLAY_TAG(Status_Burning, "Status.Burning");
	UE_DEFINE_GAMEPLAY_TAG(Status_Chilled, "Status.Chilled");
	UE_DEFINE_GAMEPLAY_TAG(Status_Poisoned, "Status.Poisoned");
	UE_DEFINE_GAMEPLAY_TAG(Status_Shocked, "Status.Shocked");

	UE_DEFINE_GAMEPLAY_TAG(Data_Cooldown, "Data.Cooldown");
	UE_DEFINE_GAMEPLAY_TAG(Data_Duration, "Data.Duration");

	UE_DEFINE_GAMEPLAY_TAG(Event_Death, "Event.Death");
	UE_DEFINE_GAMEPLAY_TAG(Event_Hit, "Event.Hit");

	UE_DEFINE_GAMEPLAY_TAG(Activity_Sleep, "Activity.Sleep");
	UE_DEFINE_GAMEPLAY_TAG(Activity_Work, "Activity.Work");
	UE_DEFINE_GAMEPLAY_TAG(Activity_Eat, "Activity.Eat");
	UE_DEFINE_GAMEPLAY_TAG(Activity_Wander, "Activity.Wander");
	UE_DEFINE_GAMEPLAY_TAG(Activity_Patrol, "Activity.Patrol");
	UE_DEFINE_GAMEPLAY_TAG(Activity_Trade, "Activity.Trade");
	UE_DEFINE_GAMEPLAY_TAG(Activity_Socialize, "Activity.Socialize");
	UE_DEFINE_GAMEPLAY_TAG(Activity_Pray, "Activity.Pray");

	UE_DEFINE_GAMEPLAY_TAG(Weather_Clear, "Weather.Clear");
	UE_DEFINE_GAMEPLAY_TAG(Weather_Cloudy, "Weather.Cloudy");
	UE_DEFINE_GAMEPLAY_TAG(Weather_Rain, "Weather.Rain");
	UE_DEFINE_GAMEPLAY_TAG(Weather_HeavyRain, "Weather.HeavyRain");
	UE_DEFINE_GAMEPLAY_TAG(Weather_Fog, "Weather.Fog");
	UE_DEFINE_GAMEPLAY_TAG(Weather_Storm, "Weather.Storm");
	UE_DEFINE_GAMEPLAY_TAG(Weather_Snow, "Weather.Snow");

	UE_DEFINE_GAMEPLAY_TAG(Region_GreenLands, "Region.GreenLands");
	UE_DEFINE_GAMEPLAY_TAG(Region_OldForest, "Region.OldForest");
	UE_DEFINE_GAMEPLAY_TAG(Region_Highlands, "Region.Highlands");
	UE_DEFINE_GAMEPLAY_TAG(Region_DarkLands, "Region.DarkLands");
	UE_DEFINE_GAMEPLAY_TAG(Region_Northlands, "Region.Northlands");

	FGameplayTag GetSeriesInputTag(int32 SlotIndex)
	{
		switch (SlotIndex)
		{
		case 0: return Input_Series_1;
		case 1: return Input_Series_2;
		case 2: return Input_Series_3;
		case 3: return Input_Series_4;
		default: return FGameplayTag();
		}
	}

	FGameplayTag GetSeriesCooldownTag(int32 SlotIndex)
	{
		switch (SlotIndex)
		{
		case 0: return Cooldown_Series_1;
		case 1: return Cooldown_Series_2;
		case 2: return Cooldown_Series_3;
		case 3: return Cooldown_Series_4;
		default: return FGameplayTag();
		}
	}
}
