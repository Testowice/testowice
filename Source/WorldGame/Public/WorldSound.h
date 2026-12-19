#pragma once

#include "CoreMinimal.h"
#include "Sound/SoundWaveProcedural.h"
#include "Containers/Queue.h"
#include <atomic>
#include "WorldSound.generated.h"

/** one-shot sounds of the player (v2.5, all made in code) */
enum class EWorldSfx : uint8 { StepSoft, StepHard, DoorOpen, DoorClose, Tick, Tock, Crash, Crack };   // v2.6 Crash (car hits), Crack (a prop breaks)

/**
 * The player's short sounds, made in code (v2.5): footsteps on grass / hard ground, car door open / shut,
 * indicator tick-tock, and the horn (held). Game thread: Play() / bHorn; audio thread mixes up to 10 voices.
 */
UCLASS()
class WORLDGAME_API UWorldSfx : public USoundWaveProcedural
{
	GENERATED_BODY()
public:
	UWorldSfx(const FObjectInitializer& ObjectInitializer);
	virtual int32 OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples) override;
	void Play(EWorldSfx Type, float Gain = 1.f);
	std::atomic<bool> bHorn{ false };
	std::atomic<float> Volume{ 0.8f };

private:
	static constexpr int32 Rate = 24000;
	struct FEvent { EWorldSfx Type; float Gain; };
	TQueue<FEvent, EQueueMode::Mpsc> Pending;
	struct FVoice { EWorldSfx Type; float Gain; int32 Age; uint32 Seed; float Lp, Lp2, Hp; };
	TArray<FVoice> Voices;
	float HornEnv = 0.f, HornPh1 = 0.f, HornPh2 = 0.f, HornLp = 0.f;
};

/**
 * Background sound made in code (v2.5): wind (soft noise with gusts), birds by day (chirp groups), crickets at night.
 * Night 0..1 and Volume are set from the game thread.
 */
UCLASS()
class WORLDGAME_API UWorldAmbient : public USoundWaveProcedural
{
	GENERATED_BODY()
public:
	UWorldAmbient(const FObjectInitializer& ObjectInitializer);
	virtual int32 OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples) override;
	std::atomic<float> Night{ 0.f };
	std::atomic<float> Volume{ 0.5f };
	/** 0..1 more wind (camera high up / driving fast) */
	std::atomic<float> Wind{ 0.f };

private:
	static constexpr int32 Rate = 24000;
	uint32 Rng = 12345u;
	double T = 0.0;
	float W1 = 0.f, W2 = 0.f, W3 = 0.f;    // wind filter states
	// birds: a group of chirps
	float NextBird = 1.5f, ChirpLeft = 0.f, ChirpLen = 0.f, ChirpF0 = 0.f, ChirpF1 = 0.f, ChirpPh = 0.f, ChirpGap = 0.f, BirdGain = 0.f;
	int32 ChirpsInGroup = 0;
	// crickets
	float CrPh = 0.f, CrPh2 = 0.f;
	float Rand() { Rng = Rng * 1664525u + 1013904223u; return float(Rng >> 8) / float(1 << 24); }
};
