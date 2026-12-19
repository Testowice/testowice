#pragma once

#include "CoreMinimal.h"
#include "Sound/SoundWaveProcedural.h"
#include <atomic>
#include "WorldEngineSound.generated.h"

/**
 * Toy car engine made in code (v2.5, no sound files), stylized but fuller than v2.4:
 * a 4-cylinder firing pulse train (rpm / 30 Hz) with small per-firing jitter, fed through two resonant
 * band-passes (the "exhaust box" ~150 Hz and a brighter one that opens with throttle and rpm),
 * a half-rate rumble, intake hiss shaped by the firings, soft saturation, and a few pops when the throttle
 * is lifted at high rpm. Rpm / Throttle / Volume are set from the game thread; samples are made on the audio thread.
 */
UCLASS()
class WORLDGAME_API UWorldEngineSound : public USoundWaveProcedural
{
	GENERATED_BODY()

public:
	UWorldEngineSound(const FObjectInitializer& ObjectInitializer);
	virtual int32 OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples) override;

	std::atomic<float> Rpm{ 900.f };
	std::atomic<float> Throttle{ 0.f };
	std::atomic<float> Volume{ 0.f };    // 0 = engine off

	struct FBiquad
	{
		float B0 = 0, B1 = 0, B2 = 0, A1 = 0, A2 = 0, Z1 = 0, Z2 = 0;
		void BandPass(float F, float Q, float Rate);
		void LowPass(float F, float Q, float Rate);
		float Run(float X) { const float Y = B0 * X + Z1; Z1 = B1 * X - A1 * Y + Z2; Z2 = B2 * X - A2 * Y; return Y; }
	};

private:
	static constexpr int32 Rate = 24000;
	double Phase = 0.0;                  // firing phase, cycles
	int64 LastFiring = 0;
	float FireAmp = 1.f;
	float Smooth = 0.f, CurVol = 0.f, CurRpm = 900.f, PrevHpIn = 0.f, PrevHp = 0.f;
	float PrevThr = 0.f, PopTimer = 0.f, PopEnv = 0.f;
	int32 PopsLeft = 0;
	uint32 Noise = 22222u;
	FBiquad Body, Bright, Intake, Out;
	float Rnd() { Noise = Noise * 1664525u + 1013904223u; return float(Noise >> 8) / float(1 << 24); }
};
