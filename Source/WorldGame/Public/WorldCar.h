#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WorldCar.generated.h"

class UBoxComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/**
 * Toy car in white clay (model from tools/v2_toys_blender.py). Arcade driving, no physics engine:
 * speed with acceleration / braking / coasting, bicycle-model steering, sweep against houses, trees and rocks
 * (slides along walls, bumps back when hitting square on), follows the ground with 4 wheel probes
 * (body pitches and rolls over road kerbs), leans in turns, wheels spin and the front ones steer.
 * The actor location is the centre of the collision box (BoxZ above the ground); the visual body sits below it.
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
	/** Puts the car on the ground at XY facing Yaw (no sweep). */
	void PlaceAt(const FVector2D& XY, float Yaw);
	float GetSpeedKmh() const { return Speed * 0.036f; }

	UPROPERTY(VisibleAnywhere, Category = "World|Car") TObjectPtr<UBoxComponent> Box;
	UPROPERTY(VisibleAnywhere, Category = "World|Car") TObjectPtr<USceneComponent> Body;
	UPROPERTY(VisibleAnywhere, Category = "World|Car") TObjectPtr<UStaticMeshComponent> BodyMesh;
	UPROPERTY(VisibleAnywhere, Category = "World|Car") TObjectPtr<UStaticMeshComponent> Ring;
	UPROPERTY(VisibleAnywhere, Category = "World|Car") TArray<TObjectPtr<UStaticMeshComponent>> Wheels;

	UPROPERTY(EditAnywhere, Category = "World|Car") TObjectPtr<UStaticMesh> BodyAsset;
	UPROPERTY(EditAnywhere, Category = "World|Car") TObjectPtr<UStaticMesh> WheelAsset;
	UPROPERTY(EditAnywhere, Category = "World|Car") TObjectPtr<UStaticMesh> RingAsset;
	UPROPERTY(EditAnywhere, Category = "World|Car") TObjectPtr<UMaterialInterface> ToyMaterial;

	// driving (cm, s, deg)
	UPROPERTY(EditAnywhere, Category = "World|Car") float MaxSpeed = 1400.f;      // ~50 km/h
	UPROPERTY(EditAnywhere, Category = "World|Car") float MaxSpeedFast = 2400.f;  // Shift
	UPROPERTY(EditAnywhere, Category = "World|Car") float MaxReverse = 550.f;
	UPROPERTY(EditAnywhere, Category = "World|Car") float Accel = 650.f;
	UPROPERTY(EditAnywhere, Category = "World|Car") float BrakeDecel = 1600.f;
	UPROPERTY(EditAnywhere, Category = "World|Car") float CoastDecel = 300.f;
	UPROPERTY(EditAnywhere, Category = "World|Car") float MaxSteer = 34.f;
	UPROPERTY(EditAnywhere, Category = "World|Car") float WheelBase = 270.f;
	/** keeps the car on the diorama (half size, cm) */
	UPROPERTY(EditAnywhere, Category = "World|Car") float BoundsHalf = 14700.f;

	float Speed = 0.f;     // cm/s along the nose
	float Steer = 0.f;     // deg, front wheels
	float Yaw = 0.f;

private:
	static constexpr float BoxZ = 95.f;      // box centre above the ground (box bottom 40 cm up: road kerbs pass under)
	static constexpr float WheelR = 38.f;
	float Throttle = 0.f, SteerIn = 0.f;
	bool bFast = false;
	float Spin = 0.f, BodyPitch = 0.f, BodyRoll = 0.f, Lean = 0.f, GroundSmooth = 0.f;
	bool bGroundInit = false;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Clay;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Dark;
	void FollowGround(float Dt, bool bSnap);
};
