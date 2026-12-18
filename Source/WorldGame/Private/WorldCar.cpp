#include "WorldCar.h"
#include "WorldToyKit.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "UObject/ConstructorHelpers.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "WorldEngineSound.h"

namespace
{
	// wheel centres in the model (ground at z = 0); 0,1 front (right, left), 2,3 rear
	const FVector WheelPos[4] = { FVector(135, 82, 38), FVector(135, -82, 38), FVector(-135, 82, 38), FVector(-135, -82, 38) };
	constexpr float G = 980.f;
}

AWorldCar::AWorldCar()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;   // forces added here act in this frame's physics step
	static ConstructorHelpers::FObjectFinder<UStaticMesh> B(TEXT("/Game/World/Toys/SM_ToyCarBody.SM_ToyCarBody"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> W(TEXT("/Game/World/Toys/SM_ToyWheel.SM_ToyWheel"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> R(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Toy(TEXT("/Game/World/Materials/M_WorldToy.M_WorldToy"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Pf(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	BodyAsset = B.Object; WheelAsset = W.Object; RingAsset = R.Object; ToyMaterial = Toy.Object; PuffAsset = Pf.Object;

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	RootComponent = Box;
	Box->SetBoxExtent(FVector(220, 96, 42));   // body from 53 to 137 cm above the ground at rest; wheels do the rest
	Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Box->SetCollisionObjectType(ECC_PhysicsBody);
	Box->SetCollisionResponseToAllChannels(ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Box->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Box->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);
	Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);   // mouse picks the car
	Box->SetSimulatePhysics(true);
	Box->SetLinearDamping(0.05f);
	Box->SetAngularDamping(0.6f);
	Box->BodyInstance.bUseCCD = true;               // fast car vs thin walls

	Body = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
	Body->SetupAttachment(Box);
	Body->SetRelativeLocation(FVector(0, 0, -BoxZ));

	auto Mesh = [this](const TCHAR* Name, UStaticMesh* M, USceneComponent* Parent)
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(Parent);
		C->SetStaticMesh(M);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return C;
	};
	BodyMesh = Mesh(TEXT("BodyMesh"), BodyAsset, Body);
	for (int32 i = 0; i < 4; ++i)
	{
		UStaticMeshComponent* Wh = Mesh(*FString::Printf(TEXT("Wheel%d"), i), WheelAsset, Body);
		Wh->SetRelativeLocation(WheelPos[i]);
		Wheels.Add(Wh);
	}
	// selection ring: flat grey disc on the ground under the car (absolute: stays flat when the car tilts)
	Ring = Mesh(TEXT("Ring"), RingAsset, Box);
	Ring->SetUsingAbsoluteRotation(true);
	Ring->SetUsingAbsoluteLocation(true);
	Ring->SetRelativeScale3D(FVector(5.0f, 5.0f, 0.01f));
	Ring->SetVisibility(false);
	Ring->SetCastShadow(false);

	EngineAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("EngineAudio"));
	EngineAudio->SetupAttachment(Box);
	EngineAudio->bAutoActivate = false;
	EngineAudio->bAllowSpatialization = false;   // the player sits in it: plain stereo

	Dust = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Dust"));
	Dust->SetupAttachment(Box);
	Dust->SetUsingAbsoluteLocation(true);
	Dust->SetUsingAbsoluteRotation(true);
	Dust->SetUsingAbsoluteScale(true);
	Dust->SetStaticMesh(PuffAsset);
	Dust->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Dust->SetCastShadow(false);
}

void AWorldCar::BeginPlay()
{
	Super::BeginPlay();
	UMaterialInstanceDynamic *C = nullptr, *D = nullptr;
	WorldToy::MakeMats(this, ToyMaterial, C, D);
	Clay = C; Dark = D;
	WorldToy::ApplyMats(BodyMesh, Clay, Dark);
	for (UStaticMeshComponent* W : Wheels) WorldToy::ApplyMats(W, Clay, Dark);
	Ring->SetMaterial(0, WorldToy::MakeMark(this, ToyMaterial));
	{
		UMaterialInstanceDynamic* DustMat = UMaterialInstanceDynamic::Create(ToyMaterial ? ToyMaterial.Get() : UMaterial::GetDefaultMaterial(MD_Surface), this);
		DustMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.66f, 0.64f, 0.60f));
		DustMat->SetScalarParameterValue(TEXT("Roughness"), 1.f);
		Dust->SetMaterial(0, DustMat);
		Dust->SetWorldTransform(FTransform::Identity);
	}
	EngineWave = NewObject<UWorldEngineSound>(this);
	EngineAudio->SetSound(EngineWave);
	Box->SetMassOverrideInKg(NAME_None, MassKg, true);
	Box->SetCenterOfMass(FVector(0, 0, -38));          // low, like a toy with a weight in the floor: hard to roll
	Home = FVector2D(GetActorLocation());
	HomeYaw = GetActorRotation().Yaw;
	Yaw = HomeYaw;
	for (float& c : Compress) c = SagCm;
}

void AWorldCar::SetSelected(bool b) { Ring->SetVisibility(b); if (!b) SetInput(0, 0, false); }

void AWorldCar::PlaceAt(const FVector2D& XY, float InYaw)
{
	const float Gz = WorldToy::GroundZ(GetWorld(), XY, 3000.f, 0.f, this);
	Box->SetPhysicsLinearVelocity(FVector::ZeroVector);
	Box->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
	SetActorLocationAndRotation(FVector(XY.X, XY.Y, Gz + BoxZ + 3.f), FRotator(0, InYaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
	Yaw = InYaw;
	Speed = 0.f;
	for (float& c : Compress) c = SagCm;
	Home = XY; HomeYaw = InYaw;
}

void AWorldCar::ResetUpright()
{
	const FVector L = GetActorLocation();
	const float Gz = WorldToy::GroundZ(GetWorld(), FVector2D(L), L.Z + 300.f, L.Z - BoxZ, this);
	Box->SetPhysicsLinearVelocity(FVector::ZeroVector);
	Box->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
	SetActorLocationAndRotation(FVector(L.X, L.Y, Gz + BoxZ + 40.f), FRotator(0, GetActorRotation().Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
	UpsideDownTime = 0.f;
}

void AWorldCar::Tick(float Dt)
{
	Super::Tick(Dt);
	if (Dt <= 0.f) return;
	Physics(FMath::Min(Dt, 0.05f));
	TickSound(Dt);
	TickDust(FMath::Min(Dt, 0.05f));

	// fell off the table: back home; upside down and slow for 2 s: back on the wheels
	if (GetActorLocation().Z < -3000.f) PlaceAt(Home, HomeYaw);
	const bool bUpsideDown = GetActorUpVector().Z < 0.35f;
	UpsideDownTime = bUpsideDown && Box->GetPhysicsLinearVelocity().Size() < 250.f ? UpsideDownTime + Dt : 0.f;
	if (UpsideDownTime > 2.f) ResetUpright();

	// ring on the ground under the car
	if (Ring->IsVisible())
	{
		const FVector L = GetActorLocation();
		Ring->SetWorldLocation(FVector(L.X, L.Y, WorldToy::GroundZ(GetWorld(), FVector2D(L), L.Z - 60.f, L.Z - BoxZ, this) + 1.5f));
	}
}

void AWorldCar::Physics(float Dt)
{
	const FTransform T = Box->GetComponentTransform();
	const FVector Up = T.GetUnitAxis(EAxis::Z), Fwd = T.GetUnitAxis(EAxis::X);
	const FVector V = Box->GetPhysicsLinearVelocity();
	Speed = FVector::DotProduct(V, Fwd);
	Yaw = GetActorRotation().Yaw;

	// steering: less lock at speed so it stays drivable
	const float Lock = MaxSteer * FMath::Lerp(1.f, 0.35f, FMath::Clamp(FMath::Abs(Speed) / MaxSpeedFast, 0.f, 1.f));
	Steer = FMath::FInterpTo(Steer, SteerIn * Lock, Dt, 7.f);

	const float M4 = MassKg * 0.25f;                       // mass per wheel
	const float K = MassKg * G / (4.f * SagCm);            // spring: sags SagCm under the car's weight
	const float C = Damping * 2.f * FMath::Sqrt(K * M4);   // damper
	const float Top = bFast ? MaxSpeedFast : MaxSpeed;
	const float Reach = MountUp + WheelR + SagCm + Droop;

	FCollisionQueryParams Q(SCENE_QUERY_STAT(WorldCarWheel), false, this);
	Grounded = 0;
	for (int32 i = 0; i < 4; ++i)
	{
		// ray from above the wheel's rest place down along the body
		const FVector Rest(WheelPos[i].X, WheelPos[i].Y, WheelPos[i].Z - BoxZ);
		const FVector S = T.TransformPosition(Rest + FVector(0, 0, MountUp));
		FHitResult H;
		const bool bHit = GetWorld()->LineTraceSingleByObjectType(H, S, S - Up * Reach, FCollisionObjectQueryParams(ECC_WorldStatic), Q);
		const float D = bHit ? H.Distance : Reach;
		const float X = MountUp + WheelR + SagCm - D;      // compression (cm), > 0 = wheel pressed on the ground
		// visual: the wheel sits on the ground (or hangs), measured from its place in the model
		WheelDrop[i] = FMath::Clamp(D - WheelR - MountUp, -MountUp + 6.f, SagCm + Droop);

		const bool bFront = i < 2;
		const FVector WFwd0 = bFront ? FQuat(Up, FMath::DegreesToRadians(Steer)).RotateVector(Fwd) : Fwd;
		float VLong = FVector::DotProduct(V, WFwd0);
		bContact[i] = bHit && X > 0.f;
		if (bHit) Contact[i] = H.ImpactPoint;
		if (!bHit || X <= 0.f)
		{
			Compress[i] = 0.f;
			Slip[i] = 0.f;
			Spin[i] = FMath::Fmod(Spin[i] + FMath::RadiansToDegrees(VLong * Dt / WheelR), 360.f);
			continue;
		}
		++Grounded;

		// suspension: spring + damper along the body's up
		const float Vel = (X - Compress[i]) / Dt;
		Compress[i] = X;
		const float Fs = FMath::Max(0.f, K * X + C * Vel);
		Box->AddForceAtLocation(Up * Fs, S);

		// tyre: directions on the ground plane, velocity of the contact point
		const FVector N = H.ImpactNormal;
		const FVector WFwd = (WFwd0 - N * FVector::DotProduct(WFwd0, N)).GetSafeNormal();
		const FVector WRight = FVector::CrossProduct(N, WFwd);
		const FVector Vp = Box->GetPhysicsLinearVelocityAtPoint(H.ImpactPoint);
		VLong = FVector::DotProduct(Vp, WFwd);
		const float VLat = FVector::DotProduct(Vp, WRight);
		Slip[i] = FMath::Abs(VLat);
		const float FMax = Grip * Fs;
		const float Cancel = M4 / Dt;                      // force that would stop this wheel's slip in one frame

		// sideways: kill most of the slip, within grip (more than grip = skid)
		const float FLat = -VLat * Cancel * 0.6f;

		// along: drive, brake, or roll out
		float FLong = 0.f;
		if (Throttle > 0.1f)
		{
			if (VLong < -40.f) FLong = FMath::Min(BrakeG * M4 * G, -VLong * Cancel);
			else if (VLong < Top) FLong = EngineG * (bFast ? 1.5f : 1.f) * M4 * G * Throttle;
		}
		else if (Throttle < -0.1f)
		{
			if (VLong > 40.f) FLong = -FMath::Min(BrakeG * M4 * G, VLong * Cancel);
			else if (VLong > -MaxReverse) FLong = EngineG * 0.7f * M4 * G * Throttle;
		}
		else
		{
			// rolling resistance and engine braking; holds the car still when nearly stopped
			FLong = FMath::Abs(VLong) < 60.f ? -VLong * Cancel * 0.5f : -FMath::Sign(VLong) * 0.08f * M4 * G;
		}
		FVector2D F(FLong, FLat);
		if (F.Size() > FMax) F *= FMax / F.Size();
		// pushed at the wheel centre height, not at the contact: less tipping in hard turns (toy-friendly)
		Box->AddForceAtLocation(WFwd * F.X + WRight * F.Y, H.ImpactPoint + N * WheelR);

		Spin[i] = FMath::Fmod(Spin[i] + FMath::RadiansToDegrees(VLong * Dt / WheelR), 360.f);
	}

	// wheels: follow the suspension, roll, front ones steer
	for (int32 i = 0; i < Wheels.Num(); ++i)
	{
		Wheels[i]->SetRelativeLocation(WheelPos[i] - FVector(0, 0, WheelDrop[i]));
		Wheels[i]->SetRelativeRotation(FRotator(-Spin[i], i < 2 ? Steer : 0.f, 0.f));
	}
}

// ---------------------------------------------------------------- v2.4: engine sound, dust

void AWorldCar::SetEngine(bool bOn)
{
	bEngine = bOn;
	if (bOn && EngineAudio && !EngineAudio->IsPlaying()) EngineAudio->Play();
}

void AWorldCar::TickSound(float Dt)
{
	// a 4-speed box: each gear covers 16 km/h (top gear the rest); rpm climbs through the gear, drops at the change
	const float Kmh = FMath::Abs(Speed) * 0.036f;
	Gear = FMath::Min(3, FMath::FloorToInt(Kmh / 16.f));
	const float Span = Gear < 3 ? 16.f : 40.f;
	const float Frac = FMath::Clamp((Kmh - Gear * 16.f) / Span, 0.f, 1.f);
	const float Thr = FMath::Abs(Throttle);
	const float Want = Grounded > 0 ? 900.f + Frac * 2900.f + Thr * (Kmh < 3.f ? 1400.f : 350.f) : 900.f + Thr * 3500.f;   // in the air: revs freely
	Rpm = FMath::FInterpTo(Rpm, Want, Dt, 6.f);
	if (EngineWave)
	{
		EngineWave->Rpm = Rpm;
		EngineWave->Throttle = Thr;
		EngineWave->Volume = bEngine ? 0.55f : 0.f;
	}
	if (!bEngine && EngineAudio && EngineAudio->IsPlaying() && Rpm < 950.f) EngineAudio->Stop();
}

void AWorldCar::TickDust(float Dt)
{
	// new puffs behind each wheel on the ground: more with speed, many more when sliding sideways
	const float Kmh = FMath::Abs(Speed) * 0.036f;
	const FVector Back = -GetActorForwardVector() * FMath::Sign(Speed == 0.f ? 1.f : Speed);
	for (int32 i = 0; i < 4; ++i)
	{
		if (!bContact[i]) { PuffDebt[i] = 0.f; continue; }
		const float RatePerS = (i >= 2 ? 1.f : 0.4f) * FMath::Clamp((Kmh - 8.f) * 0.5f, 0.f, 18.f) + FMath::Clamp((Slip[i] - 120.f) * 0.06f, 0.f, 30.f);
		PuffDebt[i] += RatePerS * Dt;
		while (PuffDebt[i] >= 1.f && Puffs.Num() < 160)
		{
			PuffDebt[i] -= 1.f;
			FPuff P;
			P.P = Contact[i] + FVector(FMath::FRandRange(-30.f, 30.f), FMath::FRandRange(-30.f, 30.f), 20.f);
			P.V = Back * FMath::FRandRange(40.f, 120.f) + FVector(FMath::FRandRange(-90.f, 90.f), FMath::FRandRange(-90.f, 90.f), FMath::FRandRange(30.f, 80.f));
			P.Age = 0.f;
			P.Life = FMath::FRandRange(0.7f, 1.3f);
			P.Size = FMath::FRandRange(0.7f, 1.15f) * (Slip[i] > 300.f ? 1.35f : 1.f);
			Puffs.Add(P);
		}
		PuffDebt[i] = FMath::Min(PuffDebt[i], 1.f);
	}
	// age them: grow fast, then shrink to nothing; slow down, drift up
	TArray<FTransform> T;
	T.Reserve(Puffs.Num());
	for (int32 k = Puffs.Num() - 1; k >= 0; --k)
	{
		FPuff& P = Puffs[k];
		P.Age += Dt;
		if (P.Age >= P.Life) { Puffs.RemoveAtSwap(k); continue; }
		P.P += P.V * Dt;
		P.V *= FMath::Exp(-2.5f * Dt);
		const float A = P.Age / P.Life;
		const float S = P.Size * FMath::Sin(FMath::Min(A * 1.6f, 1.f) * HALF_PI) * (1.f - A * A);
		T.Add(FTransform(FRotator::ZeroRotator, P.P, FVector(S, S, S * 0.8f)));
	}
	Dust->ClearInstances();
	if (T.Num() > 0) Dust->AddInstances(T, false, false);
}
