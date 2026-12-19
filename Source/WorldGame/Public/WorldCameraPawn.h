#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "WorldCameraPawn.generated.h"

class UCameraComponent;

/**
 * Strategy-style camera: looks at a focus point on the ground from Dist away, turned by Yaw, tilted by Pitch.
 * Every value has a goal; the visible value glides to the goal (frame-rate independent), so input only sets goals.
 * The camera transform is computed here (no spring arm), so mouse rays can be built from it at once (see RayAt).
 */
UCLASS()
class WORLDGAME_API AWorldCameraPawn : public APawn
{
	GENERATED_BODY()

public:
	AWorldCameraPawn();

	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, Category = "World|Camera")
	TObjectPtr<UCameraComponent> Camera;

	// limits (cm, degrees)
	UPROPERTY(EditAnywhere, Category = "World|Camera") float MinDist = 800.f;
	UPROPERTY(EditAnywhere, Category = "World|Camera") float MaxDist = 140000.f;
	UPROPERTY(EditAnywhere, Category = "World|Camera") float MinPitch = -85.f;
	UPROPERTY(EditAnywhere, Category = "World|Camera") float MaxPitch = -15.f;
	/** focus may not leave this square around the origin (half size, cm) */
	UPROPERTY(EditAnywhere, Category = "World|Camera") float BoundsHalf = 51000.f;   // v2.7 1 km map
	/** how fast values reach their goals (higher = snappier) */
	UPROPERTY(EditAnywhere, Category = "World|Camera") float Smooth = 10.f;
	UPROPERTY(EditAnywhere, Category = "World|Camera") float Fov = 40.f;

	// start view, also used by ResetView
	UPROPERTY(EditAnywhere, Category = "World|Camera") float StartYaw = 30.f;
	UPROPERTY(EditAnywhere, Category = "World|Camera") float StartPitch = -34.f;
	UPROPERTY(EditAnywhere, Category = "World|Camera") float StartDist = 22000.f;

	/** miniature (tilt-shift) look: shallow depth of field focused on the focus point */
	UPROPERTY(EditAnywhere, Category = "World|Camera") bool bMiniature = true;
	/** blur: f-stop = MiniatureStrength / distance in m (same look at every zoom); HIGHER = LESS blur */
	UPROPERTY(EditAnywhere, Category = "World|Camera") float MiniatureStrength = 5.0f;

	// state: current values and goals
	FVector Focus = FVector::ZeroVector, FocusGoal = FVector::ZeroVector;
	float Yaw = 45.f, YawGoal = 45.f;
	float Pitch = -40.f, PitchGoal = -40.f;
	float Dist = 9000.f, DistGoal = 9000.f;

	void ResetView();
	void PanBy(const FVector2D& LocalCm);            // x = screen right, y = screen up (along the ground)
	void ZoomBy(float Factor, const FVector* Toward);  // Factor < 1 zooms in; Toward = ground point that should stay under the cursor
	void OrbitBy(float DYaw, float DPitch);
	/** Moves focus at once (no glide): used while the mouse holds the ground. */
	void SetFocusNow(const FVector& P);

	/** World ray through a viewport pixel, built from the camera as it is right now. */
	bool RayAt(const FVector2D& Pixel, const FVector2D& ViewSize, FVector& Origin, FVector& Dir) const;
	/** Ray hit on the ground (trace on visibility, else the horizontal plane at the focus height). */
	bool GroundAt(const FVector2D& Pixel, const FVector2D& ViewSize, FVector& Hit, float PlaneZ = TNumericLimits<float>::Max()) const;

	void ApplyCamera();

	/**
	 * v2.5 first person (V): the camera sits at FpOffset on FpTarget (the figure's eyes, or the driver's seat).
	 * LookYaw / LookPitch: absolute on foot; relative to the car when bFpRelative. Mouse orbit / Q E R F turn the look.
	 */
	bool bFirstPerson = false;
	bool bFpRelative = false;
	TWeakObjectPtr<AActor> FpTarget;
	FVector FpOffset = FVector::ZeroVector;
	float LookYaw = 0.f, LookPitch = 0.f;
	UPROPERTY(EditAnywhere, Category = "World|Camera") float FpFov = 78.f;
	/** direction WASD walks along (the look in first person, the camera yaw otherwise) */
	float MoveYaw() const { return bFirstPerson && !bFpRelative ? LookYaw : Yaw; }

protected:
	virtual void BeginPlay() override;
	float GroundZ(const FVector& P) const;
};
