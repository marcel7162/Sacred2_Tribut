#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "ARSkyController.generated.h"

class UDirectionalLightComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class UVolumetricCloudComponent;
class UExponentialHeightFogComponent;
class UNiagaraSystem;
class UNiagaraComponent;
class USoundBase;
class UMaterialInstanceDynamic;

USTRUCT(BlueprintType)
struct FARWeatherVisuals
{
	GENERATED_BODY()

	/** 0..1, written to the cloud material parameter CloudCoverageParameter. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Weather") float CloudCoverage = 0.3f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Weather") float FogDensity = 0.01f;
	/** Multiplies sun intensity (overcast skies are darker). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Weather") float SunScale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Weather") float SkyLightScale = 1.f;
	/** Optional rain / snow effect attached to the player. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Weather") TObjectPtr<UNiagaraSystem> Precipitation;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Weather") bool bLightning = false;
};

/**
 * One actor that provides the complete dynamic sky: sun, moon, physical atmosphere, real-time
 * sky light, volumetric clouds and height fog. Driven by the time-of-day and weather subsystems.
 * Updates at a fixed low rate (UpdateInterval) rather than every frame.
 */
UCLASS()
class ARWORLD_API AARSkyController : public AActor
{
	GENERATED_BODY()

public:
	AARSkyController();

	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Sky")
	TMap<FGameplayTag, FARWeatherVisuals> WeatherVisuals;

	/** Sun illuminance at noon (lux). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Sky") float SunIntensity = 10.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Sky") float MoonIntensity = 0.25f;
	/** Compass direction the sun rises from (yaw, degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Sky") float SunriseYaw = -70.f;
	/** Minimum sky light so nights stay readable (gameplay over realism). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Sky") float NightSkyLightMin = 0.25f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Sky") FName CloudCoverageParameter = TEXT("CloudCoverage");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Sky") TObjectPtr<USoundBase> ThunderSound;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "AR|Sky") TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY(VisibleAnywhere, Category = "AR|Sky") TObjectPtr<UDirectionalLightComponent> Moon;
	UPROPERTY(VisibleAnywhere, Category = "AR|Sky") TObjectPtr<USkyAtmosphereComponent> Atmosphere;
	UPROPERTY(VisibleAnywhere, Category = "AR|Sky") TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY(VisibleAnywhere, Category = "AR|Sky") TObjectPtr<UVolumetricCloudComponent> Clouds;
	UPROPERTY(VisibleAnywhere, Category = "AR|Sky") TObjectPtr<UExponentialHeightFogComponent> Fog;

private:
	FARWeatherVisuals GetBlendedVisuals() const;
	void ApplyTime(float Hour, const FARWeatherVisuals& Visuals);
	void UpdatePrecipitation(const FARWeatherVisuals& Visuals);
	void ScheduleLightning();
	void Lightning();

	UFUNCTION()
	void HandleWeatherChanged(FGameplayTag NewWeather, float TransitionSeconds);

	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> CloudMID;
	UPROPERTY(Transient) TObjectPtr<UNiagaraComponent> PrecipitationComponent;
	TObjectPtr<UNiagaraSystem> ActivePrecipitation;
	FTimerHandle LightningTimer;
	float FlashBoost = 0.f;
};
