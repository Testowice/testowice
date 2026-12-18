#pragma once

#include "CoreMinimal.h"
#include "Sound/SoundWaveProcedural.h"
#include <atomic>
#include "WorldEngineSound.generated.h"

/**
 * Toy car engine made in code (v2.4, no sound files): a 4-cylinder-ish pulse at the firing rate (rpm / 30 Hz),
 * a sub-harmonic rumble and a little intake noise that grows with throttle, gently low-passed.
 * Rpm / Throttle / Volume are set from the game thread; samples are made on the audio thread.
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

private:
	static constexpr int32 Rate = 22050;
	double Phase = 0.0;                  // firing phase, cycles
	float Smooth = 0.f, Lp = 0.f, PrevLp = 0.f, PrevHp = 0.f, CurVol = 0.f, CurRpm = 900.f;
	uint32 Noise = 22222u;
};
