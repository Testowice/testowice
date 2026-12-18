#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WorldCar.generated.h"

class UBoxComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UAudioComponent;
class UInstancedStaticMeshComponent;
class UWorldEngineSound;

/**
 * Toy car in white clay (model from tools/v2_toys_blender.py) on real rigid-body physics (v2.1):
 * the box is a simulated body (1200 kg, low centre of mass); each wheel is a ray from its mount down to the
 * ground with a spring + damper (suspension), and the tyre pushes along / across its direction limited by grip
 * (so the car can skid, jump off kerbs, bounce off houses, roll over and fall off the table).
 * Front wheels steer. Upside down and slow for 2 s, or Backspace: it is set back on its wheels.
 * Fallen off the diorama: back to where it started.
 * The actor location is the centre of the box (about BoxZ above the ground at rest); the visual body sits below it.
 */
UCLASS()
class WORLDGAME_API AWorldCar : public AActor
{
	GENERATED_BODY()

public:
	AWorldCar();
	virtual void Tick(float DeltaSeconds) override;
	virtual void BeginPlay() override;

	/** Driver input for this frame: Throttle -1..1 (S..W), Steer -1..1 (A..D), Fast = Shift. Held until changed. */
	void SetInput(float InThrottle, float InSteer, bool bInFast) { Throttle = InThrottle; SteerIn = InSteer; bFast = bInFast; }
	void SetSelected(bool b);
	/** Puts the car on the ground at XY facing Yaw, at rest. */
	void PlaceAt(const FVector2D& XY, float Yaw);
	/** Back on its wheels where it is now (Backspace). */
	void ResetUpright();
	float GetSpeedKmh() const { return Speed * 0.036f; }
	int32 WheelsOnGround() const { return Grounded; }
	/** v2.4: engine runs (sound) while someone sits in the car */
	void SetEngine(bool bOn);
	float GetRpm() const { return Rpm; }
	int32 GetGear() const { return Gear; }

	UPROPERTY(VisibleAnywhere, Category = "World|Car") TObjectPtr<UBoxComponent> Box;
	UPROPERTY(VisibleAnywhere, Category = "World|Car") TObjectPtr<USceneComponent> Body;
	UPROPERTY(VisibleAnywhere, Category = "World|Car") TObjectPtr<UStaticMeshComponent> BodyMesh;
	UPROPERTY(VisibleAnywhere, Category = "World|Car") TObjectPtr<UStaticMeshComponent> Ring;
	UPROPERTY(VisibleAnywhere, Category = "World|Car") TArray<TObjectPtr<UStaticMeshComponent>> Wheels;
	UPROPERTY(VisibleAnywhere, Category = "World|Car") TObjectPtr<UAudioComponent> EngineAudio;
	/** dust puffs from the wheels: clay balls that grow, drift up and shrink away (world space) */
	UPROPERTY(VisibleAnywhere, Category = "World|Car") TObjectPtr<UInstancedStaticMeshComponent> Dust;
	UPROPERTY(EditAnywhere, Category = "World|Car") TObjectPtr<UStaticMesh> PuffAsset;

	UPROPERTY(EditAnywhere, Category = "World|Car") TObjectPtr<UStaticMesh> BodyAsset;
	UPROPERTY(EditAnywhere, Category = "World|Car") TObjectPtr<UStaticMesh> WheelAsset;
	UPROPERTY(EditAnywhere, Category = "World|Car") TObjectPtr<UStaticMesh> RingAsset;
	UPROPERTY(EditAnywhere, Category = "World|Car") TObjectPtr<UMaterialInterface> ToyMaterial;

	// physics (kg, cm, s, deg; forces in kg*cm/s^2 like the engine)
	UPROPERTY(EditAnywhere, Category = "World|Car") float MassKg = 1200.f;
	/** suspension travel at rest (cm); spring = weight / (4 * this) */
	UPROPERTY(EditAnywhere, Category = "World|Car") float SagCm = 14.f;
	/** share of critical damping */
	UPROPERTY(EditAnywhere, Category = "World|Car") float Damping = 0.55f;
	/** tyre grip (friction coefficient) */
	UPROPERTY(EditAnywhere, Category = "World|Car") float Grip = 1.15f;
	UPROPERTY(EditAnywhere, Category = "World|Car") float MaxSpeed = 1400.f;      // ~50 km/h
	UPROPERTY(EditAnywhere, Category = "World|Car") float MaxSpeedFast = 2400.f;  // Shift
	UPROPERTY(EditAnywhere, Category = "World|Car") float MaxReverse = 550.f;
	/** driving push as a share of the weight (0.35 = 3.4 m/s^2) */
	UPROPERTY(EditAnywhere, Category = "World|Car") float EngineG = 0.35f;
	UPROPERTY(EditAnywhere, Category = "World|Car") float BrakeG = 0.9f;
	UPROPERTY(EditAnywhere, Category = "World|Car") float MaxSteer = 34.f;

	float Speed = 0.f;     // cm/s along the nose
	float Steer = 0.f;     // deg, front wheels
	float Yaw = 0.f;

private:
	static constexpr float BoxZ = 95.f;      // box centre above the ground at rest
	static constexpr float WheelR = 38.f;
	static constexpr float MountUp = 30.f;   // ray starts this far above the wheel centre's rest place
	static constexpr float Droop = 22.f;     // the wheel can hang this far below its rest place
	float Throttle = 0.f, SteerIn = 0.f;
	bool bFast = false;
	float Spin[4] = { 0, 0, 0, 0 };
	float Compress[4] = { 0, 0, 0, 0 };     // last suspension compression (cm), for the damper
	float WheelDrop[4] = { 0, 0, 0, 0 };    // visual wheel offset from its rest place (cm, + = down)
	int32 Grounded = 0;
	float UpsideDownTime = 0.f;
	FVector2D Home = FVector2D::ZeroVector;
	float HomeYaw = 0.f;
	UPROPERTY(Transient) TObjectPtr<UWorldEngineSound> EngineWave;
	bool bEngine = false;
	float Rpm = 900.f;
	int32 Gear = 0;
	FVector Contact[4];
	float Slip[4] = { 0, 0, 0, 0 };
	bool bContact[4] = { false, false, false, false };
	struct FPuff { FVector P; FVector V; float Age; float Life; float Size; };
	TArray<FPuff> Puffs;
	float PuffDebt[4] = { 0, 0, 0, 0 };
	void TickSound(float Dt);
	void TickDust(float Dt);
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Clay;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Dark;
	void Physics(float Dt);
};
