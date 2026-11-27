#include "ARInputConfig.h"
#include "ARGameplayTags.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "InputCoreTypes.h"

const UInputAction* UARInputConfig::FindNativeAction(const FGameplayTag& Tag) const
{
	for (const FARInputActionBinding& Binding : NativeActions)
	{
		if (Binding.InputTag == Tag)
		{
			return Binding.Action;
		}
	}
	return nullptr;
}

namespace
{
	constexpr double GamepadLookDegreesPerSecond = 160.0;

	UInputAction* MakeAction(UObject* Outer, const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(Outer, Name);
		Action->ValueType = Type;
		return Action;
	}

	void AddSwizzle(UObject* Outer, FEnhancedActionKeyMapping& Mapping)
	{
		UInputModifierSwizzleAxis* Swizzle = NewObject<UInputModifierSwizzleAxis>(Outer);
		Swizzle->Order = EInputAxisSwizzle::YXZ;
		Mapping.Modifiers.Add(Swizzle);
	}

	void AddNegate(UObject* Outer, FEnhancedActionKeyMapping& Mapping, bool bX = true, bool bY = true)
	{
		UInputModifierNegate* Negate = NewObject<UInputModifierNegate>(Outer);
		Negate->bX = bX;
		Negate->bY = bY;
		Negate->bZ = false;
		Mapping.Modifiers.Add(Negate);
	}

	void AddDeadZone(UObject* Outer, FEnhancedActionKeyMapping& Mapping)
	{
		Mapping.Modifiers.Add(NewObject<UInputModifierDeadZone>(Outer));
	}
}

UARInputConfig* UARInputConfig::CreateDefault(UObject* Outer)
{
	UARInputConfig* Config = NewObject<UARInputConfig>(Outer, TEXT("ARInputConfig_Default"));
	UInputMappingContext* Ctx = NewObject<UInputMappingContext>(Config, TEXT("IMC_Default"));
	Config->MappingContext = Ctx;

	auto AddBinding = [](TArray<FARInputActionBinding>& List, UInputAction* Action, FGameplayTag Tag)
	{
		FARInputActionBinding& Binding = List.AddDefaulted_GetRef();
		Binding.Action = Action;
		Binding.InputTag = Tag;
	};
	auto AddNative = [Config, &AddBinding](UInputAction* Action, FGameplayTag Tag) { AddBinding(Config->NativeActions, Action, Tag); };
	auto AddAbility = [Config, &AddBinding](UInputAction* Action, FGameplayTag Tag) { AddBinding(Config->AbilityActions, Action, Tag); };

	// --- Movement: WASD + left stick. Value: X = right, Y = forward. -------------------------
	UInputAction* Move = MakeAction(Config, TEXT("IA_Move"), EInputActionValueType::Axis2D);
	{
		AddSwizzle(Ctx, Ctx->MapKey(Move, EKeys::W));
		FEnhancedActionKeyMapping& S = Ctx->MapKey(Move, EKeys::S);
		AddSwizzle(Ctx, S);
		AddNegate(Ctx, S);
		AddNegate(Ctx, Ctx->MapKey(Move, EKeys::A));
		Ctx->MapKey(Move, EKeys::D);
		AddDeadZone(Ctx, Ctx->MapKey(Move, EKeys::Gamepad_Left2D));
	}
	AddNative(Move, ARTags::Input_Move);

	// --- Look: mouse + right stick (pitch inverted to "mouse up = look up"). ---------------
	UInputAction* Look = MakeAction(Config, TEXT("IA_Look"), EInputActionValueType::Axis2D);
	AddNegate(Ctx, Ctx->MapKey(Look, EKeys::Mouse2D), false, true);
	{
		// Stick deflection -> degrees per second, independent of frame rate.
		FEnhancedActionKeyMapping& Stick = Ctx->MapKey(Look, EKeys::Gamepad_Right2D);
		AddDeadZone(Ctx, Stick);
		AddNegate(Ctx, Stick, false, true);
		UInputModifierScalar* Rate = NewObject<UInputModifierScalar>(Ctx);
		Rate->Scalar = FVector(GamepadLookDegreesPerSecond, GamepadLookDegreesPerSecond * 0.7, 1.0);
		Stick.Modifiers.Add(Rate);
		Stick.Modifiers.Add(NewObject<UInputModifierScaleByDeltaTime>(Ctx));
	}
	AddNative(Look, ARTags::Input_Look);

	UInputAction* Zoom = MakeAction(Config, TEXT("IA_Zoom"), EInputActionValueType::Axis1D);
	Ctx->MapKey(Zoom, EKeys::MouseWheelAxis);
	Ctx->MapKey(Zoom, EKeys::Gamepad_DPad_Up);
	AddNegate(Ctx, Ctx->MapKey(Zoom, EKeys::Gamepad_DPad_Down));
	AddNative(Zoom, ARTags::Input_Zoom);

	UInputAction* Jump = MakeAction(Config, TEXT("IA_Jump"), EInputActionValueType::Boolean);
	Ctx->MapKey(Jump, EKeys::SpaceBar);
	Ctx->MapKey(Jump, EKeys::Gamepad_FaceButton_Bottom);
	AddNative(Jump, ARTags::Input_Jump);

	UInputAction* Sprint = MakeAction(Config, TEXT("IA_Sprint"), EInputActionValueType::Boolean);
	Ctx->MapKey(Sprint, EKeys::LeftShift);
	Ctx->MapKey(Sprint, EKeys::Gamepad_LeftThumbstick);
	AddNative(Sprint, ARTags::Input_Sprint);

	UInputAction* Interact = MakeAction(Config, TEXT("IA_Interact"), EInputActionValueType::Boolean);
	Ctx->MapKey(Interact, EKeys::E);
	Ctx->MapKey(Interact, EKeys::Gamepad_FaceButton_Top);
	AddNative(Interact, ARTags::Input_Interact);

	// --- Combat --------------------------------------------------------------------------
	UInputAction* Attack = MakeAction(Config, TEXT("IA_Attack"), EInputActionValueType::Boolean);
	Ctx->MapKey(Attack, EKeys::LeftMouseButton);
	Ctx->MapKey(Attack, EKeys::Gamepad_FaceButton_Left);
	AddAbility(Attack, ARTags::Input_Attack);

	UInputAction* Block = MakeAction(Config, TEXT("IA_Block"), EInputActionValueType::Boolean);
	Ctx->MapKey(Block, EKeys::RightMouseButton);
	Ctx->MapKey(Block, EKeys::Gamepad_LeftTrigger);
	AddAbility(Block, ARTags::Input_Block);

	UInputAction* Dodge = MakeAction(Config, TEXT("IA_Dodge"), EInputActionValueType::Boolean);
	Ctx->MapKey(Dodge, EKeys::LeftAlt);
	Ctx->MapKey(Dodge, EKeys::C);
	Ctx->MapKey(Dodge, EKeys::Gamepad_FaceButton_Right);
	AddAbility(Dodge, ARTags::Input_Dodge);

	const FKey SeriesKeys[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four };
	const FKey SeriesPad[] = { EKeys::Gamepad_RightShoulder, EKeys::Gamepad_RightTrigger, EKeys::Gamepad_LeftShoulder, EKeys::Gamepad_DPad_Right };
	for (int32 Slot = 0; Slot < ARTags::MaxCombatSeriesSlots; ++Slot)
	{
		UInputAction* Series = MakeAction(Config, *FString::Printf(TEXT("IA_Series%d"), Slot + 1), EInputActionValueType::Boolean);
		Ctx->MapKey(Series, SeriesKeys[Slot]);
		Ctx->MapKey(Series, SeriesPad[Slot]);
		AddAbility(Series, ARTags::GetSeriesInputTag(Slot));
	}

	return Config;
}
