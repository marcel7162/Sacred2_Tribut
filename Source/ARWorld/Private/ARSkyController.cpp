#include "ARSkyController.h"
#include "ARTimeOfDaySubsystem.h"
#include "ARWeatherSubsystem.h"
#include "ARGameplayTags.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "TimerManager.h"

namespace
{
	FARWeatherVisuals MakeVisuals(float Clouds, float Fog, float Sun, float SkyLight, bool bLightning = false)
	{
		FARWeatherVisuals V;
		V.CloudCoverage = Clouds;
		V.FogDensity = Fog;
		V.SunScale = Sun;
		V.SkyLightScale = SkyLight;
		V.bLightning = bLightning;
		return V;
	}
}

AARSkyController::AARSkyController()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetAtmosphereSunLight(true);
	Sun->SetAtmosphereSunLightIndex(0);
	Sun->SetIntensity(SunIntensity);
	Sun->SetDynamicShadowCascades(4);
	Sun->bUseRayTracedDistanceFieldShadows = true;

	Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moon"));
	Moon->SetupAttachment(RootComponent);
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->SetAtmosphereSunLight(true);
	Moon->SetAtmosphereSunLightIndex(1);
	Moon->SetIntensity(MoonIntensity);
	Moon->SetLightColor(FLinearColor(0.55f, 0.65f, 1.f));
	Moon->SetCastShadows(true);

	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(RootComponent);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(RootComponent);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;

	Clouds = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("Clouds"));
	Clouds->SetupAttachment(RootComponent);

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(RootComponent);
	Fog->SetVolumetricFog(true);
	Fog->SetFogDensity(0.01f);
	Fog->SetFogHeightFalloff(0.15f);

	// Default presentation per weather. Designers can override every entry on the actor.
	WeatherVisuals.Add(ARTags::Weather_Clear, MakeVisuals(0.2f, 0.006f, 1.f, 1.f));
	WeatherVisuals.Add(ARTags::Weather_Cloudy, MakeVisuals(0.65f, 0.012f, 0.55f, 0.8f));
	WeatherVisuals.Add(ARTags::Weather_Rain, MakeVisuals(0.85f, 0.025f, 0.3f, 0.6f));
	WeatherVisuals.Add(ARTags::Weather_HeavyRain, MakeVisuals(0.95f, 0.04f, 0.18f, 0.45f));
	WeatherVisuals.Add(ARTags::Weather_Fog, MakeVisuals(0.5f, 0.12f, 0.45f, 0.7f));
	WeatherVisuals.Add(ARTags::Weather_Storm, MakeVisuals(1.f, 0.045f, 0.12f, 0.35f, true));
	WeatherVisuals.Add(ARTags::Weather_Snow, MakeVisuals(0.9f, 0.05f, 0.35f, 0.75f));
}

void AARSkyController::BeginPlay()
{
	Super::BeginPlay();

	if (UMaterialInterface* CloudMaterial = Clouds->Material.Get())
	{
		CloudMID = UMaterialInstanceDynamic::Create(CloudMaterial, this);
		Clouds->SetMaterial(CloudMID);
	}
	if (UARWeatherSubsystem* Weather = GetWorld()->GetSubsystem<UARWeatherSubsystem>())
	{
		Weather->OnWeatherChanged.AddDynamic(this, &ThisClass::HandleWeatherChanged);
	}
}

FARWeatherVisuals AARSkyController::GetBlendedVisuals() const
{
	const UARWeatherSubsystem* Weather = GetWorld()->GetSubsystem<UARWeatherSubsystem>();
	const FARWeatherVisuals Fallback = MakeVisuals(0.3f, 0.01f, 1.f, 1.f);
	if (!Weather)
	{
		return Fallback;
	}

	const FARWeatherVisuals* From = WeatherVisuals.Find(Weather->GetPreviousWeather());
	const FARWeatherVisuals* To = WeatherVisuals.Find(Weather->GetCurrentWeather());
	const FARWeatherVisuals A = From ? *From : Fallback;
	const FARWeatherVisuals B = To ? *To : Fallback;
	const float Alpha = Weather->GetTransitionAlpha();

	FARWeatherVisuals Result = B;
	Result.CloudCoverage = FMath::Lerp(A.CloudCoverage, B.CloudCoverage, Alpha);
	Result.FogDensity = FMath::Lerp(A.FogDensity, B.FogDensity, Alpha);
	Result.SunScale = FMath::Lerp(A.SunScale, B.SunScale, Alpha);
	Result.SkyLightScale = FMath::Lerp(A.SkyLightScale, B.SkyLightScale, Alpha);
	// Precipitation switches once the new weather is half established.
	Result.Precipitation = Alpha >= 0.5f ? B.Precipitation : A.Precipitation;
	return Result;
}

void AARSkyController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const UARTimeOfDaySubsystem* Time = GetWorld()->GetSubsystem<UARTimeOfDaySubsystem>();
	const float Hour = Time ? Time->GetHour() : 12.f;
	const FARWeatherVisuals Visuals = GetBlendedVisuals();

	FlashBoost = FMath::FInterpTo(FlashBoost, 0.f, DeltaSeconds, 12.f);
	ApplyTime(Hour, Visuals);
	UpdatePrecipitation(Visuals);
}

void AARSkyController::ApplyTime(float Hour, const FARWeatherVisuals& Visuals)
{
	const float Elevation = UARTimeOfDaySubsystem::SunElevationForHour(Hour);
	// Sun travels from SunriseYaw to SunriseYaw + 180 over the day.
	const float Yaw = SunriseYaw + (Hour - 6.f) / 12.f * 180.f;
	Sun->SetWorldRotation(FRotator(-Elevation, Yaw, 0.f));
	Moon->SetWorldRotation(FRotator(Elevation - 10.f, Yaw + 180.f, 0.f));

	// Smooth fade around the horizon to avoid popping at sunrise/sunset.
	const float DayFactor = FMath::SmoothStep(-6.f, 8.f, Elevation);
	const float NightFactor = 1.f - FMath::SmoothStep(-8.f, 2.f, Elevation);

	Sun->SetIntensity(SunIntensity * DayFactor * Visuals.SunScale + FlashBoost * 6.f);
	Sun->SetVisibility(DayFactor > 0.001f || FlashBoost > 0.01f);
	Moon->SetIntensity(MoonIntensity * NightFactor * FMath::Lerp(0.3f, 1.f, Visuals.SunScale));
	Moon->SetVisibility(NightFactor > 0.001f);

	SkyLight->SetIntensity(FMath::Max(NightSkyLightMin, DayFactor) * Visuals.SkyLightScale + FlashBoost);
	Fog->SetFogDensity(Visuals.FogDensity * FMath::Lerp(1.4f, 1.f, DayFactor));

	if (CloudMID)
	{
		CloudMID->SetScalarParameterValue(CloudCoverageParameter, Visuals.CloudCoverage);
	}
}

void AARSkyController::UpdatePrecipitation(const FARWeatherVisuals& Visuals)
{
	if (Visuals.Precipitation == ActivePrecipitation)
	{
		return;
	}
	ActivePrecipitation = Visuals.Precipitation;

	if (PrecipitationComponent)
	{
		PrecipitationComponent->Deactivate();
		PrecipitationComponent->DestroyComponent();
		PrecipitationComponent = nullptr;
	}

	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (ActivePrecipitation && Player)
	{
		PrecipitationComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(ActivePrecipitation, Player->GetRootComponent(),
			NAME_None, FVector(0.f, 0.f, 600.f), FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, false);
	}
}

void AARSkyController::HandleWeatherChanged(FGameplayTag NewWeather, float TransitionSeconds)
{
	const FARWeatherVisuals* Visuals = WeatherVisuals.Find(NewWeather);
	if (Visuals && Visuals->bLightning)
	{
		ScheduleLightning();
	}
	else
	{
		GetWorldTimerManager().ClearTimer(LightningTimer);
	}
}

void AARSkyController::ScheduleLightning()
{
	GetWorldTimerManager().SetTimer(LightningTimer, this, &ThisClass::Lightning, FMath::FRandRange(6.f, 18.f), false);
}

void AARSkyController::Lightning()
{
	FlashBoost = 3.f;
	if (ThunderSound)
	{
		// Thunder follows the flash with a distance delay.
		FTimerHandle ThunderTimer;
		GetWorldTimerManager().SetTimer(ThunderTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			UGameplayStatics::PlaySound2D(this, ThunderSound, FMath::FRandRange(0.6f, 1.f));
		}), FMath::FRandRange(0.5f, 3.f), false);
	}

	const UARWeatherSubsystem* Weather = GetWorld()->GetSubsystem<UARWeatherSubsystem>();
	const FARWeatherVisuals* Visuals = Weather ? WeatherVisuals.Find(Weather->GetCurrentWeather()) : nullptr;
	if (Visuals && Visuals->bLightning)
	{
		ScheduleLightning();
	}
}
