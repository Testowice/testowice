#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ProceduralMeshComponent.h"
#include "WorldCar.generated.h"

class UBoxComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UAudioComponent;
class UInstancedStaticMeshComponent;
class UWorldEngineSound;
class UWorldSfx;
class USpotLightComponent;
class AWorldDiorama;
class UProceduralMeshComponent;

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

	// v2.5: handbrake (Space), horn (B), indicators (Z left, C right, X hazard), lights, door
	void SetHandbrake(bool b) { bHandbrake = b; }
	bool GetHandbrake() const { return bHandbrake; }
	void SetHorn(bool b);
	bool GetHorn() const;
	/** v2.8 traffic car: a short honk (spatial sound), e.g. when the player blocks it */
	void Honk(float Seconds);
	/** v2.9 traffic: engine sound only near the camera */
	void SetEngineAudible(bool b);
	/** v2.8 a traffic car the player rammed: AWorldTown stops it with hazard lights for a while */
	float Rammed = 0.f;
	/** 0 off, -1 left, 1 right, 2 hazard; pressing the same one again turns it off */
	void ToggleIndicator(int32 Which);
	int32 GetIndicator() const { return Indicator; }
	void SetIndicator(int32 Which) { if (Which != Indicator) { Indicator = Which; BlinkT = 0.f; IndicatorTurn = 0.f; } }
	bool IndicatorLit() const { return bBlinkOn; }
	bool HeadlightsOn() const { return bHeadOn; }
	/** door opens, stays open Hold seconds, then shuts (getting in / out) */
	void SwingDoor(float Hold = 0.7f);
	void SetTint(const FLinearColor& C);
	/** v2.5.1 first person in the car: the body without the cabin + the cabin seen from inside (dashboard, wheel, pillars, glass) */
	void SetInterior(bool b);
	/** v2.6 dents: straighten the body again (G) */
	void Repair();
	/** 0..1 how bent the body is (HUD) */
	float GetDamage() const { return Damage; }
	/** v2.6 the dentable copy of the body (player car only; the static body is hidden) */
	UPROPERTY(VisibleAnywhere, Category = "World|Car") TObjectPtr<UProceduralMeshComponent> DentMesh;
	/** impact speed (cm/s) along the hit normal below which nothing breaks or bends */
	UPROPERTY(EditAnywhere, Category = "World|Car") float DentSpeed = 250.f;
	/**
	 * v2.5 town traffic: a car moved by AWorldTown (no physics; it still has lights, wheels and engine sound).
	 * Set before BeginPlay (SpawnActorDeferred).
	 */
	bool bKinematic = false;
	/** traffic car for this frame: box centre, facing, speed (cm/s, for the wheels and engine), steer (deg), braking */
	void DriveKinematic(const FVector& BoxCentre, const FRotator& Rot, float InSpeed, float InSteer, bool bBrake, float Dt);
	static constexpr float RestBoxZ = 95.f;

	UPROPERTY(VisibleAnywhere, Category = "World|Car") TObjectPtr<UBoxComponent> Box;
	UPROPERTY(VisibleAnywhere, Category = "World|Car") TObjectPtr<USceneComponent> Body;
	UPROPERTY(VisibleAnywhere, Category = "World|Car") TObjectPtr<UStaticMeshComponent> BodyMesh;
	UPROPERTY(VisibleAnywhere, Category = "World|Car") TObjectPtr<UStaticMeshComponent> Ring;
	UPROPERTY(VisibleAnywhere, Category = "World|Car") TArray<TObjectPtr<UStaticMeshComponent>> Wheels;
	UPROPERTY(VisibleAnywhere, Category = "World|Car") TObjectPtr<UAudioComponent> EngineAudio;
	UPROPERTY(VisibleAnywhere, Category = "World|Car") TObjectPtr<UAudioComponent> SfxAudio;
	/** v2.5 lamp lenses: 0,1 head, 2,3 tail/brake, 4,5 reverse, 6..9 indicators (front R, front L, rear R, rear L) */
	UPROPERTY(VisibleAnywhere, Category = "World|Car") TArray<TObjectPtr<UStaticMeshComponent>> Lenses;
	UPROPERTY(VisibleAnywhere, Category = "World|Car") TArray<TObjectPtr<USpotLightComponent>> HeadBeams;
	/** driver's door (left), hinge at its front edge, and the dark doorway behind it */
	UPROPERTY(VisibleAnywhere, Category = "World|Car") TObjectPtr<UStaticMeshComponent> Door;
	UPROPERTY(VisibleAnywhere, Category = "World|Car") TObjectPtr<UStaticMeshComponent> Doorway;
	UPROPERTY(VisibleAnywhere, Category = "World|Car") TObjectPtr<UStaticMeshComponent> Shell;
	UPROPERTY(VisibleAnywhere, Category = "World|Car") TObjectPtr<UStaticMeshComponent> Cockpit;
	/** v2.5.2 steering wheel of the inside view: turns WheelTurnRatio x the front wheels' angle */
	UPROPERTY(VisibleAnywhere, Category = "World|Car") TObjectPtr<UStaticMeshComponent> SteeringWheel;
	UPROPERTY(EditAnywhere, Category = "World|Car") float WheelTurnRatio = 4.f;
	/** v2.8 the driver's hands on the wheel (10 and 2) and forearms to the shoulders, inside view only */
	UPROPERTY(VisibleAnywhere, Category = "World|Car") TArray<TObjectPtr<UStaticMeshComponent>> Hands;
	UPROPERTY(VisibleAnywhere, Category = "World|Car") TArray<TObjectPtr<UStaticMeshComponent>> Arms;
	UPROPERTY(EditAnywhere, Category = "World|Car") TObjectPtr<UMaterialInterface> GlassMaterial;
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
	// v2.5
	bool bHandbrake = false, bBraking = false, bReversing = false, bHeadOn = false, bBlinkOn = false;
	int32 Indicator = 0;
	float BlinkT = 0.f, IndicatorTurn = 0.f, LastYaw = 0.f;
	float DoorAngle = 0.f, DoorHold = 0.f;
	bool bDoorOpening = false, bDoorShut = true;
	bool bInterior = false;
	// v2.6 destruction
	struct FDentSection { TArray<FVector> Base, Now; TArray<FVector> Normals; TArray<FVector2D> UV; TArray<int32> Tris; TArray<FProcMeshTangent> Tangents; };
	TArray<FDentSection> Dents;
	FVector LastVel = FVector::ZeroVector;
	float HitCool = 0.f;
	float HonkT = -2.f;
	void TickHands();
	float Damage = 0.f;
	void BuildDentMesh();
	void Dent(const FVector& WorldPoint, const FVector& WorldDirIn, float DepthCm, float RadiusCm);
	UFUNCTION() void OnBoxHit(UPrimitiveComponent* HitComp, AActor* Other, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);
	float KinSpeed = 0.f;
	TWeakObjectPtr<AWorldDiorama> Diorama;
	UPROPERTY(Transient) TObjectPtr<UWorldSfx> Sfx;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> LensMats;   // head, tail, reverse, ind R, ind L
	void TickLights(float Dt);
	void TickDoor(float Dt);
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Clay;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Dark;
	void Physics(float Dt);
};
