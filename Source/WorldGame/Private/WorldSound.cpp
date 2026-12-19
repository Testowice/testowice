#include "WorldSound.h"

namespace
{
	inline float Noise(uint32& S) { S = S * 1664525u + 1013904223u; return (float(S >> 9) / float(1 << 23)) * 2.f - 1.f; }
	inline float Ex(float T, float Tau) { return FMath::Exp(-T / Tau); }
}

// ---------------------------------------------------------------- one-shot sounds

UWorldSfx::UWorldSfx(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	SetSampleRate(Rate);
	NumChannels = 1;
	Duration = INDEFINITELY_LOOPING_DURATION;
	bLooping = true;
	SampleByteSize = 2;
	NumSamplesToGeneratePerCallback = 512;
}

void UWorldSfx::Play(EWorldSfx Type, float Gain) { Pending.Enqueue({ Type, Gain }); }

int32 UWorldSfx::OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples)
{
	FEvent E;
	while (Pending.Dequeue(E))
	{
		if (Voices.Num() >= 10) Voices.RemoveAt(0);
		Voices.Add({ E.Type, E.Gain, 0, uint32(FMath::Rand()) | 1u, 0.f, 0.f, 0.f });
	}
	OutAudio.SetNumUninitialized(NumSamples * 2);
	int16* Out = reinterpret_cast<int16*>(OutAudio.GetData());
	const bool bHornOn = bHorn.load();
	const float Vol = Volume.load();
	const float Dt = 1.f / Rate;
	for (int32 i = 0; i < NumSamples; ++i)
	{
		float S = 0.f;
		for (FVoice& V : Voices)
		{
			const float T = V.Age * Dt;
			const float N = Noise(V.Seed);
			float Y = 0.f;
			switch (V.Type)
			{
			case EWorldSfx::StepSoft:
			{
				// soft crunch on grass: low-passed noise, quick attack, short decay, grainy
				V.Lp += (N - V.Lp) * 0.22f;
				V.Lp2 += (V.Lp - V.Lp2) * 0.5f;
				const float Env = (T < 0.004f ? T / 0.004f : Ex(T - 0.004f, 0.035f));
				Y = V.Lp2 * Env * (0.6f + 0.4f * FMath::Abs(Noise(V.Seed))) * 1.4f;
				break;
			}
			case EWorldSfx::StepHard:
			{
				// heel on hard ground: a click and a small thud
				V.Lp += (N - V.Lp) * 0.35f;
				const float Click = (N - V.Lp) * Ex(T, 0.006f) * 0.5f;
				const float Thud = FMath::Sin(2.f * PI * 120.f * T) * Ex(T, 0.028f) * 0.55f;
				Y = Click + Thud;
				break;
			}
			case EWorldSfx::DoorOpen:
			{
				V.Lp += (N - V.Lp) * 0.3f;
				const float Hp = N - V.Lp;
				Y = Hp * Ex(T, 0.004f) * 0.7f;                                                 // latch
				if (T > 0.055f) Y += Hp * Ex(T - 0.055f, 0.005f) * 0.35f;                         // handle back
				if (T > 0.05f && T < 0.25f) Y += FMath::Sin(2.f * PI * (300.f * T + 400.f * T * T)) * 0.06f * FMath::Sin(PI * (T - 0.05f) / 0.2f);   // hinge
				break;
			}
			case EWorldSfx::DoorClose:
			{
				V.Lp += (N - V.Lp) * 0.12f;
				V.Hp += ((N - V.Lp) - V.Hp) * 0.5f;
				Y = FMath::Sin(2.f * PI * 72.f * T) * Ex(T, 0.07f) * 0.9f + V.Lp * Ex(T, 0.025f) * 1.2f;   // thump
				if (T > 0.012f) Y += V.Hp * Ex(T - 0.012f, 0.004f) * 0.6f;                        // latch catches
				break;
			}
			case EWorldSfx::Crash:
			{
				// v2.6 a dull body thump, then rattly metal-ish noise ringing out
				V.Lp += (N - V.Lp) * 0.08f;
				V.Hp += ((N - V.Lp) - V.Hp) * 0.35f;
				Y = FMath::Sin(2.f * PI * (58.f - 20.f * T) * T) * Ex(T, 0.09f) * 1.1f + V.Lp * Ex(T, 0.05f) * 1.6f;
				Y += V.Hp * Ex(T, 0.11f) * (0.5f + 0.5f * FMath::Sin(2.f * PI * 37.f * T)) * 0.7f;
				Y = FMath::Tanh(Y * 1.4f);
				break;
			}
			case EWorldSfx::Crack:
			{
				// v2.6 dry clay / wood snapping: a few sharp clicks over a short crumbly noise
				V.Hp += ((N - V.Lp) - V.Hp) * 0.6f;
				V.Lp += (N - V.Lp) * 0.3f;
				const float Clicks = (T < 0.004f || (T > 0.021f && T < 0.024f) || (T > 0.047f && T < 0.049f)) ? 1.f : 0.f;
				Y = V.Hp * Clicks * 1.2f + V.Lp * Ex(T, 0.07f) * 0.8f + FMath::Sin(2.f * PI * 140.f * T) * Ex(T, 0.03f) * 0.4f;
				break;
			}
			case EWorldSfx::Tick:
			case EWorldSfx::Tock:
			{
				const float F = V.Type == EWorldSfx::Tick ? 2300.f : 1550.f;
				Y = (FMath::Sin(2.f * PI * F * T) * 0.7f + N * 0.3f) * Ex(T, 0.0035f) * 0.45f;
				break;
			}
			}
			S += Y * V.Gain;
			++V.Age;
		}
		// horn: two slightly rough tones, soft attack and release
		HornEnv += ((bHornOn ? 1.f : 0.f) - HornEnv) * (bHornOn ? 0.004f : 0.0015f);
		if (HornEnv > 0.001f)
		{
			HornPh1 += 2.f * PI * 415.f * Dt; HornPh2 += 2.f * PI * 523.f * Dt;
			if (HornPh1 > 2.f * PI) HornPh1 -= 2.f * PI;
			if (HornPh2 > 2.f * PI) HornPh2 -= 2.f * PI;
			const float H = FMath::Tanh(3.f * FMath::Sin(HornPh1)) + FMath::Tanh(3.f * FMath::Sin(HornPh2)) * 0.85f;
			HornLp += (H - HornLp) * 0.35f;
			S += HornLp * HornEnv * 0.22f;
		}
		Out[i] = int16(FMath::Clamp(S * Vol, -1.f, 1.f) * 30000.f);
	}
	// voices longer than their sound are dropped
	Voices.RemoveAll([](const FVoice& V) { return V.Age > Rate * 0.4f; });
	return NumSamples;
}

// ---------------------------------------------------------------- background

UWorldAmbient::UWorldAmbient(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	SetSampleRate(Rate);
	NumChannels = 1;
	Duration = INDEFINITELY_LOOPING_DURATION;
	bLooping = true;
	SampleByteSize = 2;
	NumSamplesToGeneratePerCallback = 1024;
}

int32 UWorldAmbient::OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples)
{
	OutAudio.SetNumUninitialized(NumSamples * 2);
	int16* Out = reinterpret_cast<int16*>(OutAudio.GetData());
	const float Nt = FMath::Clamp(Night.load(), 0.f, 1.f), Vol = Volume.load(), Wd = FMath::Clamp(Wind.load(), 0.f, 1.f);
	const float Day = 1.f - Nt;
	const float Dt = 1.f / Rate;
	for (int32 i = 0; i < NumSamples; ++i)
	{
		T += Dt;
		const float Tf = float(FMath::Fmod(T, 1000.0));
		// wind: low rumble + softer hiss, in slow gusts
		const float N = Rand() * 2.f - 1.f;
		W1 += (N - W1) * 0.015f;
		W2 += (W1 - W2) * 0.05f;
		W3 += (N - W3) * 0.09f;
		const float Gust = 0.55f + 0.25f * FMath::Sin(2.f * PI * 0.07f * Tf) + 0.2f * FMath::Sin(2.f * PI * 0.19f * Tf + 1.f);
		float S = (W2 * 9.f + (W3 - W1) * 1.2f) * Gust * (0.45f + 0.8f * Wd) * 0.5f;

		// birds by day: groups of 2..6 chirps every few seconds
		NextBird -= Dt;
		if (ChirpsInGroup == 0 && NextBird <= 0.f)
		{
			NextBird = 1.f + Rand() * 6.f;
			if (Day > 0.2f)
			{
				ChirpsInGroup = 2 + int32(Rand() * 5.f);
				BirdGain = 0.04f + Rand() * 0.09f;
				ChirpLeft = 0.f; ChirpGap = 0.f;
			}
		}
		if (ChirpsInGroup > 0)
		{
			if (ChirpLeft <= 0.f)
			{
				ChirpGap -= Dt;
				if (ChirpGap <= 0.f)
				{
					ChirpLen = ChirpLeft = 0.05f + Rand() * 0.09f;
					ChirpF0 = 2400.f + Rand() * 1800.f;
					ChirpF1 = ChirpF0 * (0.7f + Rand() * 0.7f);
				}
			}
			else
			{
				const float X = 1.f - ChirpLeft / ChirpLen;
				const float F = FMath::Lerp(ChirpF0, ChirpF1, X) + 250.f * FMath::Sin(2.f * PI * 32.f * Tf);
				ChirpPh += 2.f * PI * F * Dt;
				if (ChirpPh > 2.f * PI) ChirpPh -= 2.f * PI;
				const float Env = FMath::Square(FMath::Sin(PI * X));
				S += FMath::Sin(ChirpPh) * Env * BirdGain * Day;
				ChirpLeft -= Dt;
				if (ChirpLeft <= 0.f) { --ChirpsInGroup; ChirpGap = 0.04f + Rand() * 0.1f; }
			}
		}

		// crickets at night: trains of three short pulses
		if (Nt > 0.05f)
		{
			auto Cricket = [&](float Period, float Off, float F, float& Ph)
			{
				const float P = FMath::Fmod(Tf + Off, Period);
				float Gate = 0.f;
				for (int32 k = 0; k < 3; ++k)
				{
					const float A = P - k * 0.028f;
					if (A > 0.f && A < 0.016f) Gate = FMath::Sin(PI * A / 0.016f);
				}
				Ph += 2.f * PI * F * Dt;
				if (Ph > 2.f * PI) Ph -= 2.f * PI;
				return FMath::Sin(Ph) * Gate;
			};
			S += (Cricket(0.55f, 0.f, 4400.f, CrPh) * 0.05f + Cricket(0.71f, 0.23f, 4950.f, CrPh2) * 0.035f) * Nt;
		}
		Out[i] = int16(FMath::Clamp(S * Vol, -1.f, 1.f) * 30000.f);
	}
	return NumSamples;
}
