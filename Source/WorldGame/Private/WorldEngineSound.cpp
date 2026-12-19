#include "WorldEngineSound.h"

void UWorldEngineSound::FBiquad::BandPass(float F, float Q, float R)
{
	const float W = 2.f * PI * FMath::Clamp(F, 20.f, R * 0.45f) / R, Al = FMath::Sin(W) / (2.f * Q), C = FMath::Cos(W), A0 = 1.f + Al;
	B0 = Al / A0; B1 = 0.f; B2 = -Al / A0; A1 = -2.f * C / A0; A2 = (1.f - Al) / A0;
}

void UWorldEngineSound::FBiquad::LowPass(float F, float Q, float R)
{
	const float W = 2.f * PI * FMath::Clamp(F, 20.f, R * 0.45f) / R, Al = FMath::Sin(W) / (2.f * Q), C = FMath::Cos(W), A0 = 1.f + Al;
	B0 = (1.f - C) * 0.5f / A0; B1 = (1.f - C) / A0; B2 = B0; A1 = -2.f * C / A0; A2 = (1.f - Al) / A0;
}

UWorldEngineSound::UWorldEngineSound(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	SetSampleRate(Rate);
	NumChannels = 1;
	Duration = INDEFINITELY_LOOPING_DURATION;
	bLooping = true;
	SampleByteSize = 2;
	NumSamplesToGeneratePerCallback = 512;
	Body.BandPass(150.f, 2.2f, Rate);
	Intake.BandPass(1300.f, 1.2f, Rate);
}

int32 UWorldEngineSound::OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples)
{
	OutAudio.SetNumUninitialized(NumSamples * 2);
	int16* Dst = reinterpret_cast<int16*>(OutAudio.GetData());
	const float TargetRpm = Rpm.load(), TargetThr = Throttle.load(), TargetVol = Volume.load();

	// filters that follow rpm / throttle are re-tuned once per block (they move slowly)
	const float R01 = FMath::Clamp((CurRpm - 800.f) / 5200.f, 0.f, 1.f);
	Bright.BandPass(380.f + 900.f * R01 + 500.f * Smooth, 1.6f, Rate);
	Out.LowPass(1400.f + 2600.f * Smooth + 1500.f * R01, 0.8f, Rate);

	// lifting off the throttle at high rpm: a few pops in the exhaust
	if (PrevThr - TargetThr > 0.5f && CurRpm > 3000.f && PopsLeft == 0) { PopsLeft = 2 + int32(Rnd() * 4.f); PopTimer = 0.05f; }
	PrevThr = TargetThr;

	for (int32 i = 0; i < NumSamples; ++i)
	{
		// glide to the targets (no clicks when rpm jumps at a gear change)
		CurRpm += (TargetRpm - CurRpm) * 0.0012f;
		CurVol += (TargetVol - CurVol) * 0.0008f;
		Smooth += (TargetThr - Smooth) * 0.0010f;

		const double Fire = CurRpm / 30.0;                 // 4 cylinders, 4-stroke: 2 firings per revolution
		Phase += Fire / Rate;
		if (Phase > 1024.0) { Phase -= 1024.0; LastFiring -= 1024; }
		const int64 Firing = int64(Phase);
		if (Firing != LastFiring)
		{
			LastFiring = Firing;
			// uneven firings: idle shakes more than a busy engine
			FireAmp = 1.f + (Rnd() - 0.5f) * (0.28f - 0.18f * Smooth) - ((Firing & 3) == 1 ? 0.08f : 0.f);
		}
		const float P = float(Phase - FMath::FloorToDouble(Phase));
		const float Pulse = FMath::Exp(-P * (9.f - 3.f * Smooth)) * FireAmp;
		const float N = Rnd() * 2.f - 1.f;

		float S = Body.Run(Pulse) * 2.6f;                                  // deep exhaust box
		S += Bright.Run(Pulse) * (0.5f + 1.3f * Smooth) * (0.6f + 0.6f * R01);   // bark that opens with throttle
		S += FMath::Sin(float(Phase) * PI) * 0.22f * (1.f - 0.5f * R01);    // half-rate rumble
		S += Intake.Run(N) * (0.12f + 0.55f * Smooth) * (0.4f + Pulse);    // intake hiss, chopped by the firings
		S += Pulse * 0.35f;

		// pops: short noisy cracks with gaps
		if (PopsLeft > 0)
		{
			PopTimer -= 1.f / Rate;
			if (PopTimer <= 0.f) { PopEnv = 0.9f + Rnd() * 0.6f; PopTimer = 0.05f + Rnd() * 0.12f; --PopsLeft; }
		}
		if (PopEnv > 0.001f) { S += N * PopEnv; PopEnv *= 0.9965f; }

		// soft saturation, then tone and DC block
		S = FMath::Tanh(S * (1.1f + 0.9f * Smooth));
		S = Out.Run(S);
		const float Hp = S - PrevHpIn + 0.995f * PrevHp;
		PrevHpIn = S; PrevHp = Hp;
		const float V = FMath::Clamp(Hp * CurVol * (0.6f + 0.4f * Smooth), -1.f, 1.f);
		Dst[i] = int16(V * 30000.f);
	}
	return NumSamples;
}
