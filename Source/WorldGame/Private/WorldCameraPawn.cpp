#include "WorldCameraPawn.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"

AWorldCameraPawn::AWorldCameraPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Focus"));
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->SetUsingAbsoluteLocation(true);
	Camera->SetUsingAbsoluteRotation(true);
	SetActorEnableCollision(false);
}

void AWorldCameraPawn::BeginPlay()
{
	Super::BeginPlay();
	Focus = FocusGoal = GetActorLocation();
	ResetView();
	Yaw = YawGoal; Pitch = PitchGoal; Dist = DistGoal;
	ApplyCamera();
}

void AWorldCameraPawn::ResetView()
{
	FocusGoal = FVector(0, 0, GroundZ(FVector::ZeroVector));
	YawGoal = StartYaw;
	PitchGoal = StartPitch;
	DistGoal = StartDist;
}

float AWorldCameraPawn::GroundZ(const FVector& P) const
{
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(WorldCamGround), false, this);
	if (GetWorld() && GetWorld()->LineTraceSingleByObjectType(H, P + FVector(0, 0, 50000), P - FVector(0, 0, 50000), FCollisionObjectQueryParams(ECC_WorldStatic), Q))
		return H.ImpactPoint.Z;
	return 0.f;
}

void AWorldCameraPawn::PanBy(const FVector2D& LocalCm)
{
	const FRotator R(0.f, Yaw, 0.f);
	const FVector Fwd = R.Vector();
	const FVector Right = FRotationMatrix(R).GetUnitAxis(EAxis::Y);
	FocusGoal += Right * LocalCm.X + Fwd * LocalCm.Y;
}

void AWorldCameraPawn::ZoomBy(float Factor, const FVector* Toward)
{
	const float Old = DistGoal;
	DistGoal = FMath::Clamp(DistGoal * Factor, MinDist, MaxDist);
	if (Toward && Old > 0.f)
	{
		// keep the point under the cursor roughly in place: move focus toward it by the same share the distance shrank
		const float Share = 1.f - DistGoal / Old;
		FVector D = *Toward - FocusGoal; D.Z = 0.f;
		FocusGoal += D * Share;
	}
}

void AWorldCameraPawn::OrbitBy(float DYaw, float DPitch)
{
	if (bFirstPerson)
	{
		LookYaw += DYaw;
		if (bFpRelative) LookYaw = FMath::Clamp(LookYaw, -150.f, 150.f);
		LookPitch = FMath::Clamp(LookPitch + DPitch, -70.f, 60.f);
		return;
	}
	YawGoal += DYaw;
	PitchGoal = FMath::Clamp(PitchGoal + DPitch, MinPitch, MaxPitch);
}

void AWorldCameraPawn::SetFocusNow(const FVector& P)
{
	FocusGoal = Focus = P;
	ApplyCamera();
}

void AWorldCameraPawn::Tick(float Dt)
{
	Super::Tick(Dt);
	FocusGoal.X = FMath::Clamp(FocusGoal.X, -BoundsHalf, BoundsHalf);
	FocusGoal.Y = FMath::Clamp(FocusGoal.Y, -BoundsHalf, BoundsHalf);
	FocusGoal.Z = GroundZ(FocusGoal);
	const float A = 1.f - FMath::Exp(-Smooth * FMath::Min(Dt, 0.1f));
	Focus = FMath::Lerp(Focus, FocusGoal, A);
	Yaw = FMath::Lerp(Yaw, YawGoal, A);
	Pitch = FMath::Lerp(Pitch, PitchGoal, A);
	Dist = FMath::Exp(FMath::Lerp(FMath::Loge(Dist), FMath::Loge(DistGoal), A));   // zoom glides evenly in log space
	ApplyCamera();
}

void AWorldCameraPawn::ApplyCamera()
{
	SetActorLocation(Focus);
	const FRotator R(Pitch, Yaw, 0.f);
	Camera->SetWorldLocationAndRotation(Focus - R.Vector() * Dist, R);
	Camera->SetFieldOfView(Fov);
	const bool bFp = bFirstPerson && FpTarget.IsValid();
	if (bFp)
	{
		// v2.5 first person: eyes on the target, no miniature blur
		const FTransform T = FpTarget->GetActorTransform();
		if (bFpRelative)
		{
			// in the car: the seat follows the body, the look turns with it (but stays level-ish when the car rolls)
			const FVector Eye = T.TransformPosition(FpOffset);
			const FRotator CarR = T.Rotator();
			const FQuat Q = FRotator(CarR.Pitch * 0.8f, CarR.Yaw, CarR.Roll * 0.5f).Quaternion() * FRotator(LookPitch - 6.f, LookYaw, 0.f).Quaternion();
			Camera->SetWorldLocationAndRotation(Eye, Q.Rotator());
		}
		else Camera->SetWorldLocationAndRotation(T.GetLocation() + FpOffset + FRotator(0.f, LookYaw, 0.f).Vector() * 12.f, FRotator(LookPitch, LookYaw, 0.f));
		Camera->SetFieldOfView(FpFov);
	}

	FPostProcessSettings& PP = Camera->PostProcessSettings;
	const bool bBlur = bMiniature && !bFp;
	PP.bOverride_DepthOfFieldFocalDistance = bBlur;
	PP.bOverride_DepthOfFieldFstop = bBlur;
	PP.bOverride_DepthOfFieldMinFstop = bBlur;
	PP.bOverride_DepthOfFieldSensorWidth = bBlur;
	PP.DepthOfFieldFocalDistance = Dist;
	// a wide sensor + small f-stop makes a far scene look like a small model on a table
	PP.DepthOfFieldSensorWidth = 144.f;
	// close up the blur fades (f-stop grows), so details can be looked at
	const float Dm = FMath::Max(1.f, Dist / 100.f);
	PP.DepthOfFieldFstop = FMath::Max(0.005f, MiniatureStrength / Dm * (1.f + FMath::Square(60.f / Dm)));
	PP.DepthOfFieldMinFstop = 0.f;
	Camera->PostProcessBlendWeight = 1.f;
}

bool AWorldCameraPawn::RayAt(const FVector2D& Pixel, const FVector2D& ViewSize, FVector& Origin, FVector& Dir) const
{
	if (ViewSize.X < 1.0 || ViewSize.Y < 1.0) return false;
	const FRotator R = Camera->GetComponentRotation();
	const FRotationMatrix M(R);
	const float T = FMath::Tan(FMath::DegreesToRadians(Camera->FieldOfView * 0.5f));
	const float X = (2.f * Pixel.X / ViewSize.X - 1.f) * T;
	const float Y = (1.f - 2.f * Pixel.Y / ViewSize.Y) * T * ViewSize.Y / ViewSize.X;
	Origin = Camera->GetComponentLocation();
	Dir = (M.GetUnitAxis(EAxis::X) + M.GetUnitAxis(EAxis::Y) * X + M.GetUnitAxis(EAxis::Z) * Y).GetSafeNormal();
	return true;
}

bool AWorldCameraPawn::GroundAt(const FVector2D& Pixel, const FVector2D& ViewSize, FVector& Hit, float PlaneZ) const
{
	FVector O, D;
	if (!RayAt(Pixel, ViewSize, O, D)) return false;
	if (PlaneZ == TNumericLimits<float>::Max())
	{
		FHitResult H;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(WorldCamRay), false, this);
		if (GetWorld()->LineTraceSingleByChannel(H, O, O + D * 200000.f, ECC_Visibility, Q)) { Hit = H.ImpactPoint; return true; }
		PlaneZ = Focus.Z;
	}
	if (D.Z > -1e-3f) return false;
	Hit = O + D * ((PlaneZ - O.Z) / D.Z);
	return true;
}
