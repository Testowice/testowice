#include "WorldLighting.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"

AWorldLighting::AWorldLighting()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetRelativeRotation(FRotator(-48.f, 125.f, 0.f));
	Sun->SetIntensity(7.f);
	Sun->SetLightColor(FLinearColor::White);   // v2.2: neutral (author: white, not cream)
	Sun->LightSourceAngle = 4.f;           // wide sun = soft shadow edges, toy look
	Sun->SetAtmosphereSunLight(true);

	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(RootComponent);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(RootComponent);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;
	SkyLight->SetIntensity(1.0f);   // v2.3: deeper shadows (was 1.3)

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(RootComponent);
	Fog->SetFogDensity(0.004f);
	Fog->SetStartDistance(30000.f);

	Post = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Post"));
	Post->SetupAttachment(RootComponent);
	Post->bUnbound = true;
	FPostProcessSettings& P = Post->Settings;
	P.bOverride_AutoExposureMethod = true;              P.AutoExposureMethod = AEM_Manual;
	P.bOverride_AutoExposureApplyPhysicalCameraExposure = true; P.AutoExposureApplyPhysicalCameraExposure = false;
	P.bOverride_AutoExposureBias = true;                P.AutoExposureBias = -0.7f;   // v2.2 -0.65 (white), v2.3 -0.7 with tones
	P.bOverride_ColorSaturation = true;                 P.ColorSaturation = FVector4(1.f, 1.f, 1.f, 1.f);
	P.bOverride_WhiteTemp = true;                       P.WhiteTemp = 5800.f;   // cancels the warm tint the atmosphere gives the sun
	P.bOverride_ColorContrast = true;                   P.ColorContrast = FVector4(1.08f, 1.08f, 1.08f, 1.f);   // v2.3 shapes read better
	P.bOverride_VignetteIntensity = true;               P.VignetteIntensity = 0.35f;
	P.bOverride_BloomIntensity = true;                  P.BloomIntensity = 0.3f;
}
