#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WorldLighting.generated.h"

class UDirectionalLightComponent;
class USkyLightComponent;
class USkyAtmosphereComponent;
class UExponentialHeightFogComponent;
class UPostProcessComponent;
class UPointLightComponent;

/**
 * Soft "toy diorama" lighting in one actor: sun with wide soft shadows, sky, light haze, fixed exposure, mild grade.
 * v2.5: day and night. The clock runs (DayLengthSec real seconds per 24 h, starts at StartHour); the sun rises at 6,
 * sets at 18 and turns warm low in the sky; at night the same light becomes a weak blue moon, a soft blue fill stands
 * in for the dark sky, exposure opens up, windows and street lamps glow (AWorldDiorama::SetNight) and a pool of real
 * lamp lights follows the camera to the nearest street lamps. N skips 12 hours (fast). -world_time=H sets the clock.
 */
UCLASS()
class WORLDGAME_API AWorldLighting : public AActor
{
	GENERATED_BODY()
public:
	AWorldLighting();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, Category = "World|Light") TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY(VisibleAnywhere, Category = "World|Light") TObjectPtr<UDirectionalLightComponent> Fill;
	UPROPERTY(VisibleAnywhere, Category = "World|Light") TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY(VisibleAnywhere, Category = "World|Light") TObjectPtr<USkyAtmosphereComponent> Atmosphere;
	UPROPERTY(VisibleAnywhere, Category = "World|Light") TObjectPtr<UExponentialHeightFogComponent> Fog;
	UPROPERTY(VisibleAnywhere, Category = "World|Light") TObjectPtr<UPostProcessComponent> Post;
	UPROPERTY(VisibleAnywhere, Category = "World|Light") TArray<TObjectPtr<UPointLightComponent>> LampLights;

	UPROPERTY(EditAnywhere, Category = "World|Light") float StartHour = 10.f;
	/** real seconds for a whole day */
	UPROPERTY(EditAnywhere, Category = "World|Light") float DayLengthSec = 960.f;
	UPROPERTY(EditAnywhere, Category = "World|Light") float SunLux = 7.f;
	UPROPERTY(EditAnywhere, Category = "World|Light") float MoonLux = 0.22f;
	UPROPERTY(EditAnywhere, Category = "World|Light") float NightFillLux = 0.07f;
	UPROPERTY(EditAnywhere, Category = "World|Light") float DayExposure = -0.7f;
	UPROPERTY(EditAnywhere, Category = "World|Light") float NightExposure = 0.6f;
	UPROPERTY(EditAnywhere, Category = "World|Light") float LampCandela = 30.f;

	float Hour = 10.f;
	/** 0 = day .. 1 = night (also read by the cars for their lights) */
	static float NightNow;
	/** N: run the clock fast for 12 hours */
	void SkipHalfDay();
	/** v2.9.1 menu: jump to an hour now (works while paused) */
	void SetHour(float H) { Hour = FMath::Fmod(H + 24.f, 24.f); SkipLeft = 0.f; Apply(); }
	/** v2.9.1 menu: the clock runs (false = the hour stays) */
	bool bClockRuns = true;
	FString ClockText() const;

private:
	void Apply();
	float SkipLeft = 0.f;   // hours still to skip fast
	float LampTimer = 0.f;
};
