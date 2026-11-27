#include "ARHUD.h"
#include "ARPlayerCharacter.h"
#include "ARAbilitySystemComponent.h"
#include "ARVitalAttributeSet.h"
#include "ARCombatSeriesComponent.h"
#include "ARInteractionComponent.h"
#include "ARSkillDefinition.h"
#include "ARGameplayTags.h"
#include "ARTimeOfDaySubsystem.h"
#include "ARWeatherSubsystem.h"
#include "ARRegionSubsystem.h"
#include "ARRegionDefinition.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "ARHUD"

void AARHUD::BeginPlay()
{
	Super::BeginPlay();
	if (UARMessageSubsystem* Subsystem = UARMessageSubsystem::Get(this))
	{
		Subsystem->OnMessagePosted.AddDynamic(this, &ThisClass::HandleMessage);
	}
}

void AARHUD::HandleMessage(const FARWorldMessage& Message)
{
	Messages.Add({ Message, GetWorld()->GetTimeSeconds() + Message.Duration });
	if (Messages.Num() > 5)
	{
		Messages.RemoveAt(0);
	}
}

void AARHUD::DrawBar(float X, float Y, float W, float H, float Fraction, const FLinearColor& Color, const FString& Label)
{
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), X - 2.f, Y - 2.f, W + 4.f, H + 4.f);
	DrawRect(Color * 0.25f, X, Y, W, H);
	DrawRect(Color, X, Y, W * FMath::Clamp(Fraction, 0.f, 1.f), H);
	float TW = 0.f, TH = 0.f;
	GetTextSize(Label, TW, TH, GEngine->GetSmallFont());
	DrawText(Label, FLinearColor::White, X + 6.f, Y + (H - TH) * 0.5f, GEngine->GetSmallFont());
}

void AARHUD::DrawTextCentered(const FString& Text, float CenterX, float Y, const FLinearColor& Color, float Scale)
{
	UFont* Font = GEngine->GetMediumFont();
	float TW = 0.f, TH = 0.f;
	GetTextSize(Text, TW, TH, Font, Scale);
	DrawText(Text, FLinearColor(0, 0, 0, 0.8f), CenterX - TW * 0.5f + 1.5f, Y + 1.5f, Font, Scale);
	DrawText(Text, Color, CenterX - TW * 0.5f, Y, Font, Scale);
}

void AARHUD::DrawSeries(const AARPlayerCharacter& Player, float Scale)
{
	const UARCombatSeriesComponent* Series = Player.GetCombatSeries();
	const UARAbilitySystemComponent* ASC = Player.GetARAbilitySystemComponent();
	if (!Series || !ASC)
	{
		return;
	}

	const float SlotW = 210.f * Scale;
	const float SlotH = 46.f * Scale;
	const float Gap = 10.f * Scale;
	const int32 Count = FMath::Min(Series->GetNumSeries(), ARTags::MaxCombatSeriesSlots);
	const float TotalW = Count * SlotW + (Count - 1) * Gap;
	float X = (Canvas->ClipX - TotalW) * 0.5f;
	const float Y = Canvas->ClipY - SlotH - 24.f * Scale;

	for (int32 Slot = 0; Slot < Count; ++Slot, X += SlotW + Gap)
	{
		const FARCombatSeries& Entry = Series->GetSeries(Slot);
		DrawRect(FLinearColor(0.05f, 0.04f, 0.03f, 0.75f), X, Y, SlotW, SlotH);
		DrawRect(FLinearColor(0.55f, 0.45f, 0.25f, 0.9f), X, Y, SlotW, 2.f);

		float Remaining = 0.f, Duration = 0.f;
		if (ASC->GetCooldownRemaining(FGameplayTagContainer(ARTags::GetSeriesCooldownTag(Slot)), Remaining, Duration) && Duration > 0.f)
		{
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), X, Y, SlotW * (Remaining / Duration), SlotH);
		}

		FString Title = FString::Printf(TEXT("[%d] %s"), Slot + 1, Entry.Name.IsEmpty() ? TEXT("-") : *Entry.Name.ToString());
		FString Steps;
		for (const TObjectPtr<UARSkillDefinition>& Skill : Entry.Skills)
		{
			if (Skill)
			{
				Steps += Steps.IsEmpty() ? Skill->DisplayName.ToString() : TEXT(" > ") + Skill->DisplayName.ToString();
			}
		}
		float Mana = 0.f, Stamina = 0.f;
		Series->GetSeriesCost(Slot, Mana, Stamina);
		if (Remaining > 0.f)
		{
			Title += FString::Printf(TEXT("  %.1fs"), Remaining);
		}
		else if (Mana > 0.f)
		{
			Title += FString::Printf(TEXT("  %d MP"), FMath::RoundToInt(Mana));
		}

		DrawText(Title, FLinearColor(1.f, 0.9f, 0.7f), X + 6.f * Scale, Y + 4.f * Scale, GEngine->GetSmallFont(), Scale);
		DrawText(Steps, FLinearColor(0.8f, 0.8f, 0.8f), X + 6.f * Scale, Y + 24.f * Scale, GEngine->GetSmallFont(), Scale * 0.9f);
	}
}

void AARHUD::DrawInfo(float Scale)
{
	const UWorld* World = GetWorld();
	FString Line;
	if (const UARTimeOfDaySubsystem* Time = World->GetSubsystem<UARTimeOfDaySubsystem>())
	{
		const float Hour = Time->GetHour();
		const int32 H = FMath::FloorToInt(Hour);
		const int32 M = FMath::FloorToInt((Hour - H) * 60.f);
		Line = FString::Printf(TEXT("Tag %d  %02d:%02d"), Time->GetDay(), H, M);
	}
	if (const UARWeatherSubsystem* Weather = World->GetSubsystem<UARWeatherSubsystem>())
	{
		FString WeatherName = Weather->GetCurrentWeather().GetTagName().ToString();
		WeatherName.RemoveFromStart(TEXT("Weather."));
		Line += TEXT("   ") + WeatherName;
	}
	if (const UARRegionSubsystem* Regions = World->GetSubsystem<UARRegionSubsystem>())
	{
		if (const UARRegionDefinition* Region = Regions->GetActiveRegion())
		{
			Line += TEXT("   ") + Region->DisplayName.ToString();
		}
	}
	float TW = 0.f, TH = 0.f;
	GetTextSize(Line, TW, TH, GEngine->GetSmallFont(), Scale);
	DrawRect(FLinearColor(0, 0, 0, 0.5f), Canvas->ClipX - TW - 30.f * Scale, 16.f * Scale, TW + 16.f * Scale, TH + 8.f * Scale);
	DrawText(Line, FLinearColor::White, Canvas->ClipX - TW - 22.f * Scale, 20.f * Scale, GEngine->GetSmallFont(), Scale);
}

void AARHUD::DrawMessages(float Scale)
{
	const double Now = GetWorld()->GetTimeSeconds();
	Messages.RemoveAll([Now](const FTimedMessage& M) { return M.ExpireTime < Now; });

	float Y = Canvas->ClipY * 0.22f;
	for (const FTimedMessage& Entry : Messages)
	{
		const FString Text = Entry.Message.Speaker.IsEmpty()
			? Entry.Message.Text.ToString()
			: FString::Printf(TEXT("%s: \"%s\""), *Entry.Message.Speaker.ToString(), *Entry.Message.Text.ToString());
		const float Alpha = FMath::Clamp(static_cast<float>(Entry.ExpireTime - Now), 0.f, 1.f);
		DrawTextCentered(Text, Canvas->ClipX * 0.5f, Y, FLinearColor(1.f, 0.95f, 0.8f, Alpha), Scale);
		Y += 30.f * Scale;
	}
}

void AARHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas)
	{
		return;
	}

	const float Scale = FMath::Max(0.6f, Canvas->ClipY / 1080.f);
	const AARPlayerCharacter* Player = Cast<AARPlayerCharacter>(GetOwningPawn());

	if (Player)
	{
		const UARAbilitySystemComponent* ASC = Player->GetARAbilitySystemComponent();
		const UARVitalAttributeSet* Vitals = ASC ? ASC->GetSet<UARVitalAttributeSet>() : nullptr;
		if (Vitals)
		{
			const float X = 28.f * Scale;
			const float W = 320.f * Scale;
			const float H = 20.f * Scale;
			float Y = Canvas->ClipY - 130.f * Scale;
			DrawBar(X, Y, W, H, Vitals->GetHealth() / Vitals->GetMaxHealth(), FLinearColor(0.7f, 0.08f, 0.06f),
				FString::Printf(TEXT("Leben %d / %d"), FMath::RoundToInt(Vitals->GetHealth()), FMath::RoundToInt(Vitals->GetMaxHealth())));
			Y += H + 8.f * Scale;
			DrawBar(X, Y, W, H, Vitals->GetMana() / Vitals->GetMaxMana(), FLinearColor(0.1f, 0.25f, 0.75f),
				FString::Printf(TEXT("Mana %d / %d"), FMath::RoundToInt(Vitals->GetMana()), FMath::RoundToInt(Vitals->GetMaxMana())));
			Y += H + 8.f * Scale;
			DrawBar(X, Y, W, H * 0.7f, Vitals->GetStamina() / Vitals->GetMaxStamina(), FLinearColor(0.75f, 0.6f, 0.1f), TEXT(""));
		}

		DrawSeries(*Player, Scale);

		if (const UARInteractionComponent* Interaction = Player->GetInteraction())
		{
			const FText Prompt = Interaction->GetFocusedPrompt();
			if (!Prompt.IsEmpty())
			{
				DrawTextCentered(FString::Printf(TEXT("[E] %s"), *Prompt.ToString()), Canvas->ClipX * 0.5f, Canvas->ClipY * 0.62f, FLinearColor::White, Scale);
			}
		}
	}

	DrawInfo(Scale);
	DrawMessages(Scale);
}

#undef LOCTEXT_NAMESPACE
