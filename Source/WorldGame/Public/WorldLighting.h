#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WorldLighting.generated.h"

class UDirectionalLightComponent;
class USkyLightComponent;
class USkyAtmosphereComponent;
class UExponentialHeightFogComponent;
class UPostProcessComponent;

/** Soft "toy diorama" lighting in one actor: sun with wide soft shadows, sky, light haze, fixed exposure, mild grade. */
UCLASS()
class WORLDGAME_API AWorldLighting : public AActor
{
	GENERATED_BODY()
public:
	AWorldLighting();

	UPROPERTY(VisibleAnywhere, Category = "World|Light") TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY(VisibleAnywhere, Category = "World|Light") TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY(VisibleAnywhere, Category = "World|Light") TObjectPtr<USkyAtmosphereComponent> Atmosphere;
	UPROPERTY(VisibleAnywhere, Category = "World|Light") TObjectPtr<UExponentialHeightFogComponent> Fog;
	UPROPERTY(VisibleAnywhere, Category = "World|Light") TObjectPtr<UPostProcessComponent> Post;
};
