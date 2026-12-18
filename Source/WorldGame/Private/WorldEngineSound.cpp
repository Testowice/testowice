#include "WorldEngineSound.h"

UWorldEngineSound::UWorldEngineSound(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	SetSampleRate(Rate);
	NumChannels = 1;
	Duration = INDEFINITELY_LOOPING_DURATION;
	bLooping = true;
	SampleByteSize = 2;
	NumSamplesToGeneratePerCallback = 512;
}

int32 UWorldEngineSound::OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples)
{
	OutAudio.SetNumUninitialized(NumSamples * 2);
	int16* Out = reinterpret_cast<int16*>(OutAudio.GetData());
	const float TargetRpm = Rpm.load(), TargetThr = Throttle.load(), TargetVol = Volume.load();
	for (int32 i = 0; i < NumSamples; ++i)
	{
		// glide to the targets (no clicks when rpm jumps at a gear change)
		CurRpm += (TargetRpm - CurRpm) * 0.0012f;
		CurVol += (TargetVol - CurVol) * 0.0008f;
		Smooth += (TargetThr - Smooth) * 0.0010f;

		const double Fire = CurRpm / 30.0;                 // 4 cylinders, 4-stroke: 2 firings per revolution
		Phase += Fire / Rate;
		if (Phase > 1024.0) Phase -= 1024.0;
		const float P = float(Phase - FMath::FloorToDouble(Phase));
		// each firing: a sharp knock that dies away; every other one slightly weaker (uneven, toy-like)
		const float Knock = FMath::Exp(-P * 7.f) * ((int64(Phase) & 1) ? 0.8f : 1.f);
		const float Rumble = FMath::Sin(float(Phase) * PI);             // half the firing rate
		Noise = Noise * 1664525u + 1013904223u;
		const float N = (float(Noise >> 9) / float(1 << 23)) * 2.f - 1.f;
		float S = Knock * 0.9f + Rumble * 0.35f + N * (0.06f + 0.22f * Smooth) * Knock;
		// low-pass (warmer with less throttle)
		const float Cut = 0.18f + 0.25f * Smooth;
		Lp += (S - Lp) * Cut;
		// DC blocker (the knocks are all positive)
		const float Hp = Lp - PrevLp + 0.995f * PrevHp;
		PrevLp = Lp; PrevHp = Hp;
		const float V = FMath::Clamp(Hp * CurVol * (0.55f + 0.45f * Smooth), -1.f, 1.f);
		Out[i] = int16(V * 30000.f);
	}
	return NumSamples;
}
