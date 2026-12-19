#include "WorldLighting.h"
#include "WorldDiorama.h"
#include "WorldCameraPawn.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

float AWorldLighting::NightNow = 0.f;

namespace
{
	float SStep(float A, float B, float X) { const float T = FMath::Clamp((X - A) / (B - A), 0.f, 1.f); return T * T * (3.f - 2.f * T); }
}

AWorldLighting::AWorldLighting()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetRelativeRotation(FRotator(-48.f, 125.f, 0.f));
	Sun->SetIntensity(7.f);
	Sun->SetLightColor(FLinearColor::White);   // v2.2: neutral (author: white, not cream)
	Sun->LightSourceAngle = 4.f;           // wide sun = soft shadow edges, toy look
	Sun->SetAtmosphereSunLight(true);

	// v2.5: at night a weak blue light from straight above stands in for the dark sky (no shadows)
	Fill = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Fill"));
	Fill->SetupAttachment(RootComponent);
	Fill->SetMobility(EComponentMobility::Movable);
	Fill->SetRelativeRotation(FRotator(-80.f, 30.f, 0.f));
	Fill->SetIntensity(0.f);
	Fill->SetLightColor(FLinearColor(0.55f, 0.65f, 1.0f));
	Fill->SetCastShadows(false);
	Fill->SetAtmosphereSunLight(false);
	Fill->ForwardShadingPriority = -1;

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
	Fog->SetStartDistance(45000.f);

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

	// v2.5: real lamp lights for the street lamps nearest the camera (the rest only glow)
	for (int32 i = 0; i < 12; ++i)
	{
		UPointLightComponent* L = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("Lamp%d"), i));
		L->SetupAttachment(RootComponent);
		L->SetMobility(EComponentMobility::Movable);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(0.f);
		L->SetAttenuationRadius(1300.f);
		L->SetLightColor(FLinearColor(1.0f, 0.78f, 0.52f));
		L->SetCastShadows(false);
		L->SetSourceRadius(20.f);
		L->SetVisibility(false);
		LampLights.Add(L);
	}
}

void AWorldLighting::BeginPlay()
{
	Super::BeginPlay();
	// v2.9.1 a little more colour with the toy palette (white clay: neutral 1.0)
	if (!FParse::Param(FCommandLine::Get(), TEXT("world_clay"))) { Post->Settings.ColorSaturation = FVector4(1.15f, 1.15f, 1.15f, 1.f); }
	Hour = StartHour;
	FParse::Value(FCommandLine::Get(), TEXT("-world_time="), Hour);
	Apply();
}

void AWorldLighting::SkipHalfDay() { SkipLeft = 12.f; }

FString AWorldLighting::ClockText() const
{
	const int32 Min = FMath::FloorToInt(FMath::Fmod(Hour, 24.f) * 60.f);
	return FString::Printf(TEXT("%02d:%02d"), Min / 60, Min % 60);
}

void AWorldLighting::Tick(float Dt)
{
	Super::Tick(Dt);
	float Adv = bClockRuns ? Dt * 24.f / FMath::Max(10.f, DayLengthSec) : 0.f;
	if (SkipLeft > 0.f)
	{
		const float Fast = FMath::Min(SkipLeft, Dt * 3.f);   // 12 h in 4 s
		SkipLeft -= Fast;
		Adv += Fast;
	}
	Hour = FMath::Fmod(Hour + Adv, 24.f);
	Apply();
}

void AWorldLighting::Apply()
{
	// sun height: up at 6, highest (55 deg) at 12, down at 18
	const float SunSin = FMath::Sin((Hour - 6.f) / 12.f * PI);
	const float Elev = 55.f * SunSin;
	const float Day = SStep(-0.02f, 0.22f, SunSin);
	const float Night = 1.f - SStep(-0.30f, 0.04f, SunSin);   // v2.9.1 a longer evening (was -0.16 .. 0.06)
	NightNow = Night;

	if (SunSin > -0.02f)
	{
		Sun->SetWorldRotation(FRotator(-FMath::Max(Elev, 2.f), 125.f + (Hour - 12.f) * 15.f, 0.f));
		// v2.9.1 (author "kolory?? maja byc biale?", then "dzien zachod wieczor"): sunset stays warm but lighter, colours readable
		const float Low = 1.f - SStep(0.05f, 0.45f, SunSin);
		Sun->SetLightColor(FMath::Lerp(FLinearColor::White, FLinearColor(1.0f, 0.80f, 0.62f), Low));   // warm, not brown
		Sun->SetIntensity(SunLux * Day + MoonLux * Night * 0.2f);
	}
	else
	{
		// moon: high in the opposite part of the sky, weak and blue
		const float MoonSin = FMath::Sin((Hour - 18.f) / 12.f * PI);
		Sun->SetWorldRotation(FRotator(-FMath::Max(20.f, 50.f * FMath::Abs(MoonSin)), 305.f + (Hour - 24.f) * 15.f, 0.f));
		Sun->SetLightColor(FLinearColor(0.62f, 0.72f, 1.0f));
		Sun->SetIntensity(MoonLux * Night);
	}
	Fill->SetIntensity(NightFillLux * Night);
	// v2.9.1 low sun: more sky light, a brighter exposure and a cooler white balance, so evenings keep their colours
	const float Dusk = (1.f - SStep(0.08f, 0.5f, SunSin)) * (1.f - Night);
	SkyLight->SetIntensity(FMath::Lerp(1.0f, 0.6f, Night) + 1.0f * Dusk);
	Post->Settings.AutoExposureBias = FMath::Lerp(DayExposure, NightExposure, Night) + 1.1f * Dusk;
	Post->Settings.WhiteTemp = 5800.f - 600.f * Dusk;
	// evening (sun just down, before full night): blue sky light, a little more exposure so colours still read
	const float Eve = SStep(0.05f, 0.5f, Night) * (1.f - SStep(0.8f, 1.f, Night));
	SkyLight->SetLightColor(FMath::Lerp(FLinearColor::White, FLinearColor(0.70f, 0.80f, 1.0f), Eve));
	Post->Settings.AutoExposureBias += 1.5f * Eve;
	SkyLight->SetIntensity(SkyLight->Intensity + 0.8f * Eve);
	Post->Settings.bOverride_BloomIntensity = true;
	Post->Settings.BloomIntensity = FMath::Lerp(0.3f, 0.9f, Night);
	Fog->SetFogInscatteringColor(FMath::Lerp(FLinearColor(0.45f, 0.55f, 0.75f), FLinearColor(0.02f, 0.03f, 0.06f), Night));

	TActorIterator<AWorldDiorama> It(GetWorld());
	AWorldDiorama* D = It ? *It : nullptr;
	if (D && !FMath::IsNearlyEqual(D->GetNight(), Night, 0.002f)) D->SetNight(Night);

	// lamp lights at the nearest street lamps (checked a few times a second)
	const float LampOn = SStep(0.15f, 0.6f, Night);
	LampTimer -= GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.f;
	if (D && LampTimer <= 0.f)
	{
		LampTimer = 0.3f;
		FVector Focus = FVector::ZeroVector;
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
			if (const AWorldCameraPawn* C = Cast<AWorldCameraPawn>(PC->GetPawn())) Focus = C->Focus;
		TArray<FVector> Near = D->LampHeads;
		Near.Sort([&](const FVector& A, const FVector& B) { return FVector::DistSquared2D(A, Focus) < FVector::DistSquared2D(B, Focus); });
		for (int32 i = 0; i < LampLights.Num(); ++i)
		{
			const bool bUse = i < Near.Num() && LampOn > 0.01f;
			LampLights[i]->SetVisibility(bUse);
			if (bUse) LampLights[i]->SetWorldLocation(Near[i]);
		}
	}
	for (UPointLightComponent* L : LampLights) L->SetIntensity(LampCandela * LampOn);
}
