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
#include "WorldSound.h"
#include "WorldDebris.h"
#include "WorldPerson.h"
#include "KismetProceduralMeshLibrary.h"
#include "StaticMeshResources.h"
#include "WorldDiorama.h"
#include "WorldLighting.h"
#include "EngineUtils.h"
#include "Components/SpotLightComponent.h"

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
	DentMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("DentMesh"));
	DentMesh->SetupAttachment(Body);
	DentMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DentMesh->SetVisibility(false);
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

	// v2.5 lamp lenses: thin discs just in front of the lamps of the model (engine cylinder: 100 cm, axis Z -> X)
	{
		struct FL { FVector P; float D; };
		const FL L[10] = {
			{ FVector(219, 62, 84), 30.f }, { FVector(219, -62, 84), 30.f },       // head
			{ FVector(-217, 66, 86), 22.f }, { FVector(-217, -66, 86), 22.f },     // tail / brake
			{ FVector(-217, 40, 86), 13.f }, { FVector(-217, -40, 86), 13.f },     // reverse
			{ FVector(214, 78, 64), 12.f }, { FVector(214, -78, 64), 12.f },       // indicators front R, L
			{ FVector(-217, 80, 66), 12.f }, { FVector(-217, -80, 66), 12.f } };   // rear R, L
		for (int32 i = 0; i < 10; ++i)
		{
			UStaticMeshComponent* C = Mesh(*FString::Printf(TEXT("Lens%d"), i), RingAsset, Body);
			C->SetRelativeLocation(L[i].P);
			C->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
			C->SetRelativeScale3D(FVector(L[i].D / 100.f, L[i].D / 100.f, 0.03f));
			C->SetCastShadow(false);
			Lenses.Add(C);
		}
		for (int32 s = 0; s < 2; ++s)
		{
			USpotLightComponent* Hb = CreateDefaultSubobject<USpotLightComponent>(*FString::Printf(TEXT("HeadBeam%d"), s));
			Hb->SetupAttachment(Body);
			Hb->SetRelativeLocation(FVector(226, s ? -62.f : 62.f, 84));
			Hb->SetRelativeRotation(FRotator(-7.f, 0.f, 0.f));
			Hb->SetIntensityUnits(ELightUnits::Candelas);
			Hb->SetIntensity(260.f);
			Hb->SetAttenuationRadius(4200.f);
			Hb->SetInnerConeAngle(14.f);
			Hb->SetOuterConeAngle(30.f);
			Hb->SetLightColor(FLinearColor(1.f, 0.9f, 0.72f));
			Hb->SetCastShadows(false);
			Hb->SetVisibility(false);
			HeadBeams.Add(Hb);
		}
		static ConstructorHelpers::FObjectFinder<UStaticMesh> Dm(TEXT("/Game/World/Kit/SM_KitCarDoor.SM_KitCarDoor"));
		static ConstructorHelpers::FObjectFinder<UStaticMesh> Cu(TEXT("/Engine/BasicShapes/Cube.Cube"));
		Door = Mesh(TEXT("Door"), Dm.Object, Body);
		Door->SetRelativeLocation(FVector(55, -86, 0));
		Doorway = Mesh(TEXT("Doorway"), Cu.Object, Body);
		Doorway->SetRelativeLocation(FVector(-10, -80, 102));
		Doorway->SetRelativeScale3D(FVector(1.15f, 0.02f, 0.82f));
		Doorway->SetVisibility(false);
		Doorway->SetCastShadow(false);
		// v2.5.1 inside view
		static ConstructorHelpers::FObjectFinder<UStaticMesh> Sh(TEXT("/Game/World/Cockpit/SM_KitCarShell.SM_KitCarShell"));
		static ConstructorHelpers::FObjectFinder<UStaticMesh> Ck(TEXT("/Game/World/Cockpit/SM_KitCockpit.SM_KitCockpit"));
		static ConstructorHelpers::FObjectFinder<UMaterialInterface> Gl(TEXT("/Game/World/Materials/M_WorldGlass.M_WorldGlass"));
		GlassMaterial = Gl.Object;
		Shell = Mesh(TEXT("Shell"), Sh.Object, Body);
		Cockpit = Mesh(TEXT("Cockpit"), Ck.Object, Body);
		Shell->SetVisibility(false);
		Cockpit->SetVisibility(false);
		static ConstructorHelpers::FObjectFinder<UStaticMesh> Sw(TEXT("/Game/World/Cockpit/SM_KitSteeringWheel.SM_KitSteeringWheel"));
		SteeringWheel = Mesh(TEXT("SteeringWheel"), Sw.Object, Body);
		SteeringWheel->SetRelativeLocation(FVector(24.f, -36.f, 99.f));
		SteeringWheel->SetRelativeRotation(FRotator(25.f, 0.f, 0.f));
		SteeringWheel->SetVisibility(false);
		static ConstructorHelpers::FObjectFinder<UStaticMesh> HandM(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		static ConstructorHelpers::FObjectFinder<UStaticMesh> ArmM(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		for (int32 s = 0; s < 2; ++s)
		{
			// wheel space: ring in the YZ plane, radius 17 cm; 10 and 2 o'clock, just on the driver's side of the rim
			UStaticMeshComponent* Hd = Mesh(s ? TEXT("HandR") : TEXT("HandL"), HandM.Object, SteeringWheel);
			Hd->SetRelativeLocation(FVector(-2.5f, (s ? 1.f : -1.f) * 14.7f, 8.5f));
			Hd->SetRelativeRotation(FRotator(0.f, 0.f, (s ? -1.f : 1.f) * 30.f));
			Hd->SetRelativeScale3D(FVector(0.08f, 0.07f, 0.11f));
			Hd->SetVisibility(false);
			Hd->SetCastShadow(false);
			Hands.Add(Hd);
			UStaticMeshComponent* Am = Mesh(s ? TEXT("ArmR") : TEXT("ArmL"), ArmM.Object, Body);
			Am->SetCastShadow(false);
			Am->SetVisibility(false);
			Am->SetCastShadow(false);
			Arms.Add(Am);
		}
	}

	EngineAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("EngineAudio"));
	EngineAudio->SetupAttachment(Box);
	EngineAudio->bAutoActivate = false;
	EngineAudio->bAllowSpatialization = false;   // the player sits in it: plain stereo
	SfxAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("SfxAudio"));
	SfxAudio->SetupAttachment(Box);
	SfxAudio->bAutoActivate = false;
	SfxAudio->bAllowSpatialization = false;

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
	// v2.5 lenses: head (warm white), tail/brake (red), reverse (white), indicators (amber, R then L)
	{
		const FLinearColor Base[5] = { FLinearColor(0.95f, 0.93f, 0.85f), FLinearColor(0.55f, 0.08f, 0.06f), FLinearColor(0.85f, 0.85f, 0.85f), FLinearColor(0.85f, 0.45f, 0.08f), FLinearColor(0.85f, 0.45f, 0.08f) };
		const FLinearColor Emit[5] = { FLinearColor(1.f, 0.9f, 0.7f), FLinearColor(1.f, 0.05f, 0.02f), FLinearColor(1.f, 1.f, 1.f), FLinearColor(1.f, 0.45f, 0.05f), FLinearColor(1.f, 0.45f, 0.05f) };
		for (int32 k = 0; k < 5; ++k)
		{
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(ToyMaterial ? ToyMaterial.Get() : UMaterial::GetDefaultMaterial(MD_Surface), this);
			M->SetVectorParameterValue(TEXT("Color"), Base[k]);
			M->SetScalarParameterValue(TEXT("Roughness"), 0.25f);
			M->SetVectorParameterValue(TEXT("EmissiveColor"), Emit[k]);
			M->SetScalarParameterValue(TEXT("Glow"), 0.f);
			LensMats.Add(M);
		}
		const int32 Which[10] = { 0, 0, 1, 1, 2, 2, 3, 4, 3, 4 };
		for (int32 i = 0; i < Lenses.Num(); ++i) Lenses[i]->SetMaterial(0, LensMats[Which[i]]);
	}
	WorldToy::ApplyMats(Door, Clay, Dark);
	WorldToy::ApplyMats(Shell, Clay, Dark);
	WorldToy::ApplyMats(Cockpit, Clay, Dark);
	WorldToy::ApplyMats(SteeringWheel, Clay, Dark);
	for (UStaticMeshComponent* Hd : Hands) Hd->SetMaterial(0, Clay);   // clay hands like the figure's
	for (UStaticMeshComponent* Am : Arms) Am->SetMaterial(0, Dark);   // dark sleeves read against the white dash
	// v2.9.1 the player's car is painted red outside (body and door; the cabin, wheels and hands stay clay)
	if (!bKinematic && !FParse::Param(FCommandLine::Get(), TEXT("world_clay")))
	{
		UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(Clay->Parent, this);
		Paint->CopyParameterOverrides(Clay);
		Paint->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.78f, 0.13f, 0.10f));
		Paint->SetScalarParameterValue(TEXT("Roughness"), 0.45f);
		for (UStaticMeshComponent* Pm : { BodyMesh.Get(), Door.Get() })
			for (int32 s = 0; s < Pm->GetNumMaterials(); ++s) if (Pm->GetMaterial(s) == Clay) Pm->SetMaterial(s, Paint);
	}
	if (GlassMaterial)
	{
		const int32 Gi = Cockpit->GetMaterialIndex(TEXT("Glass"));
		UMaterialInstanceDynamic* Gm = UMaterialInstanceDynamic::Create(GlassMaterial, this);
		Gm->SetScalarParameterValue(TEXT("Opacity"), 0.24f);
		if (Gi != INDEX_NONE) Cockpit->SetMaterial(Gi, Gm);
	}
	Doorway->SetMaterial(0, Dark);
	Sfx = NewObject<UWorldSfx>(this);
	SfxAudio->SetSound(Sfx);
	if (!bKinematic) SfxAudio->Play();
	{
		TActorIterator<AWorldDiorama> It(GetWorld());
		if (It) Diorama = *It;
	}
	if (bKinematic)
	{
		// town traffic: moved by hand, heard from where it is
		// v2.9 traffic cars never show the inside: drop those parts (fewer components to move every frame)
		for (UStaticMeshComponent* Cm : { Shell.Get(), Cockpit.Get(), SteeringWheel.Get() }) if (Cm) Cm->DestroyComponent();
		Shell = nullptr; Cockpit = nullptr; SteeringWheel = nullptr;
		for (UStaticMeshComponent* Cm : Hands) if (Cm) Cm->DestroyComponent();
		for (UStaticMeshComponent* Cm : Arms) if (Cm) Cm->DestroyComponent();
		Hands.Reset(); Arms.Reset();
		if (DentMesh) DentMesh->DestroyComponent();
		DentMesh = nullptr;
		for (USpotLightComponent* Hb : HeadBeams) if (Hb) Hb->DestroyComponent();
		HeadBeams.Reset();
		Box->SetSimulatePhysics(false);
		Box->SetCollisionObjectType(ECC_WorldDynamic);
		Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
		EngineAudio->bAllowSpatialization = true;
		EngineAudio->bOverrideAttenuation = true;
		EngineAudio->AttenuationOverrides.bAttenuate = true;
		EngineAudio->AttenuationOverrides.bSpatialize = true;
		EngineAudio->AttenuationOverrides.AttenuationShapeExtents = FVector(400.f);
		EngineAudio->AttenuationOverrides.FalloffDistance = 3200.f;
		SfxAudio->bAllowSpatialization = true;
		SfxAudio->bOverrideAttenuation = true;
		SfxAudio->AttenuationOverrides = EngineAudio->AttenuationOverrides;
		SfxAudio->AttenuationOverrides.FalloffDistance = 4500.f;
		Dust->SetVisibility(false);
		bEngine = true;
		EngineAudio->Play();
		SetActorTickEnabled(true);
		return;
	}
	Box->SetMassOverrideInKg(NAME_None, MassKg, true);
	Box->SetCenterOfMass(FVector(0, 0, -38));          // low, like a toy with a weight in the floor: hard to roll
	Home = FVector2D(GetActorLocation());
	HomeYaw = GetActorRotation().Yaw;
	Yaw = HomeYaw;
	for (float& c : Compress) c = SagCm;
	BuildDentMesh();
	Box->SetNotifyRigidBodyCollision(true);
	Box->OnComponentHit.AddDynamic(this, &AWorldCar::OnBoxHit);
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
	if (bKinematic)
	{
		TickSound(Dt);
		TickLights(Dt);
		if (HonkT > 0.f) { HonkT -= Dt; if (HonkT <= 0.f && Sfx) Sfx->bHorn = false; }
		else if (HonkT > -1.f) { HonkT -= Dt; if (HonkT <= -1.f) SfxAudio->Stop(); }   // let the horn fade, then stop the stream
		return;
	}
	Physics(FMath::Min(Dt, 0.05f));
	LastVel = Box->GetPhysicsLinearVelocity();   // v2.6 speed going into this frame's physics step (hits judge by it)
	HitCool = FMath::Max(0.f, HitCool - Dt);
	TickSound(Dt);
	TickDust(FMath::Min(Dt, 0.05f));
	TickLights(Dt);
	TickDoor(Dt);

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
		const bool bLocked = bHandbrake && !bFront;     // v2.5 handbrake: rear wheels locked, they slide
		float FLat = -VLat * Cancel * (bLocked ? 0.25f : 0.6f);

		// along: drive, brake, or roll out
		float FLong = 0.f;
		if (bLocked)
		{
			FLong = -FMath::Sign(VLong) * FMath::Min(BrakeG * 0.8f * M4 * G, FMath::Abs(VLong) * Cancel * 0.5f);
		}
		else if (Throttle > 0.1f)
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
		const float FCap = bLocked ? FMax * 0.6f : FMax;
		if (F.Size() > FCap) F *= FCap / F.Size();
		// pushed at the wheel centre height, not at the contact: less tipping in hard turns (toy-friendly)
		Box->AddForceAtLocation(WFwd * F.X + WRight * F.Y, H.ImpactPoint + N * WheelR);

		Spin[i] = FMath::Fmod(Spin[i] + FMath::RadiansToDegrees(VLong * Dt / WheelR), 360.f);
	}

	// v2.5 brake / reverse lights
	bBraking = bHandbrake || (Throttle > 0.1f && Speed < -40.f) || (Throttle < -0.1f && Speed > 40.f);
	bReversing = Throttle < -0.1f && Speed < 40.f;

	// v2.5 in the river or a pond: the water holds the car back hard (it can still crawl out)
	if (Diorama.IsValid())
	{
		const FVector L = GetActorLocation();
		if (L.Z - BoxZ < Diorama->WaterZ + 20.f && Diorama->IsWater(FVector2D(L)))
			Box->AddForce(-V * MassKg * 1.6f);
	}

	// v2.5.2 the steering wheel in the cabin turns with the front wheels (top goes right when steering right)
	if (bInterior) SteeringWheel->SetRelativeRotation(FRotator(25.f, 0.f, Steer * WheelTurnRatio));
	if (bInterior) TickHands();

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
		EngineWave->Volume = bEngine ? (bKinematic ? 0.4f : 0.55f) : 0.f;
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

// ---------------------------------------------------------------- v2.5: horn, indicators, lights, door, traffic

void AWorldCar::SetHorn(bool b) { if (Sfx) Sfx->bHorn = b; }
bool AWorldCar::GetHorn() const { return Sfx && Sfx->bHorn; }

void AWorldCar::Honk(float Seconds)
{
	if (!Sfx) return;
	if (!SfxAudio->IsPlaying()) SfxAudio->Play();
	HonkT = Seconds;
	Sfx->bHorn = true;
}

void AWorldCar::ToggleIndicator(int32 Which)
{
	Indicator = Indicator == Which ? 0 : Which;
	BlinkT = 0.f;
	IndicatorTurn = 0.f;
	LastYaw = GetActorRotation().Yaw;
}

void AWorldCar::SwingDoor(float Hold)
{
	bDoorOpening = true;
	DoorHold = Hold;
	if (bDoorShut && Sfx) Sfx->Play(EWorldSfx::DoorOpen, 0.9f);
	bDoorShut = false;
}

void AWorldCar::SetTint(const FLinearColor& C)
{
	if (Clay) Clay->SetVectorParameterValue(TEXT("Color"), C);
}

void AWorldCar::TickDoor(float Dt)
{
	if (bDoorOpening && DoorAngle >= 64.f)
	{
		DoorHold -= Dt;
		if (DoorHold <= 0.f) bDoorOpening = false;
	}
	DoorAngle = FMath::FInterpConstantTo(DoorAngle, bDoorOpening ? 65.f : 0.f, Dt, bDoorOpening ? 160.f : 220.f);
	if (!bDoorOpening && !bDoorShut && DoorAngle <= 0.f)
	{
		bDoorShut = true;
		if (Sfx) Sfx->Play(EWorldSfx::DoorClose, 1.f);
	}
	Door->SetRelativeRotation(FRotator(0.f, DoorAngle, 0.f));
	Doorway->SetVisibility(DoorAngle > 3.f && !bInterior);
}

void AWorldCar::TickLights(float Dt)
{
	const float Night = AWorldLighting::NightNow;
	bHeadOn = bEngine && Night > 0.35f;
	const bool bBeams = bHeadOn && !bKinematic;   // town cars: glowing lamps only (no light, cheaper)
	// glowing lenses must read in daylight too (the day exposure is darker)
	const float Lit = FMath::Lerp(16.f, 5.f, Night);
	for (USpotLightComponent* B : HeadBeams) if (B->IsVisible() != bBeams) B->SetVisibility(bBeams);

	// indicators: 1.5 blinks a second; a turn of more than 50 deg with the wheel back straight cancels left / right
	if (Indicator != 0)
	{
		BlinkT += Dt;
		const bool bOn = FMath::Fmod(BlinkT, 0.7f) < 0.36f;
		if (bOn != bBlinkOn && Sfx && !bKinematic) Sfx->Play(bOn ? EWorldSfx::Tick : EWorldSfx::Tock, 0.7f);
		bBlinkOn = bOn;
		const float Y = GetActorRotation().Yaw;
		IndicatorTurn += FMath::FindDeltaAngleDegrees(LastYaw, Y);
		LastYaw = Y;
		if (!bKinematic && Indicator != 2 && FMath::Abs(IndicatorTurn) > 50.f && FMath::Abs(SteerIn) < 0.2f && FMath::Abs(Steer) < 6.f) { Indicator = 0; bBlinkOn = false; }
	}
	else bBlinkOn = false;

	if (LensMats.Num() < 5) return;
	LensMats[0]->SetScalarParameterValue(TEXT("Glow"), bHeadOn ? Lit * 0.9f : 0.f);
	LensMats[1]->SetScalarParameterValue(TEXT("Glow"), bBraking && bEngine ? Lit * 1.2f : (bHeadOn ? Lit * 0.3f : 0.f));
	LensMats[2]->SetScalarParameterValue(TEXT("Glow"), bReversing && bEngine ? Lit : 0.f);
	const bool bR = bBlinkOn && (Indicator == 1 || Indicator == 2), bL = bBlinkOn && (Indicator == -1 || Indicator == 2);
	LensMats[3]->SetScalarParameterValue(TEXT("Glow"), bR ? Lit * 1.1f : 0.f);
	LensMats[4]->SetScalarParameterValue(TEXT("Glow"), bL ? Lit * 1.1f : 0.f);
}

void AWorldCar::DriveKinematic(const FVector& BoxCentre, const FRotator& Rot, float InSpeed, float InSteer, bool bBrake, float Dt)
{
	SetActorLocationAndRotation(BoxCentre, Rot);
	Speed = InSpeed;
	Yaw = Rot.Yaw;
	Steer = InSteer;
	SteerIn = InSteer / MaxSteer;
	Throttle = bBrake ? 0.f : (InSpeed > KinSpeed + 1.f ? 0.7f : 0.25f);
	KinSpeed = InSpeed;
	bBraking = bBrake;
	bReversing = false;
	Grounded = 4;
	for (int32 i = 0; i < Wheels.Num(); ++i)
	{
		Spin[i] = FMath::Fmod(Spin[i] + FMath::RadiansToDegrees(InSpeed * Dt / WheelR), 360.f);
		Wheels[i]->SetRelativeLocation(WheelPos[i]);
		Wheels[i]->SetRelativeRotation(FRotator(-Spin[i], i < 2 ? Steer : 0.f, 0.f));
	}
}

void AWorldCar::SetInterior(bool b)
{
	if (b == bInterior) return;
	bInterior = b;
	(Dents.Num() > 0 ? (UPrimitiveComponent*)DentMesh : (UPrimitiveComponent*)BodyMesh)->SetVisibility(!b);
	Door->SetVisibility(!b);
	if (b) Doorway->SetVisibility(false);
	Shell->SetVisibility(b);
	Cockpit->SetVisibility(b);
	SteeringWheel->SetVisibility(b);
	for (UStaticMeshComponent* Hd : Hands) Hd->SetVisibility(b);
	for (UStaticMeshComponent* Am : Arms) Am->SetVisibility(b);
}

// ---------------------------------------------------------------- v2.6 dents and breaking things

void AWorldCar::BuildDentMesh()
{
	UStaticMesh* M = BodyMesh->GetStaticMesh();
	if (!M || !M->bAllowCPUAccess) { UE_LOG(LogTemp, Warning, TEXT("WORLDCAR body has no CPU access: no dents")); return; }
	const int32 NumSec = M->GetNumSections(0);
	for (int32 s = 0; s < NumSec; ++s)
	{
		FDentSection& S = Dents.AddDefaulted_GetRef();
		UKismetProceduralMeshLibrary::GetSectionFromStaticMesh(M, 0, s, S.Base, S.Tris, S.Normals, S.UV, S.Tangents);
		S.Now = S.Base;
		DentMesh->CreateMeshSection(s, S.Now, S.Tris, S.Normals, S.UV, TArray<FColor>(), S.Tangents, false);
		const FStaticMeshRenderData* Rd = M->GetRenderData();
		const int32 Mi = Rd && Rd->LODResources.Num() > 0 && Rd->LODResources[0].Sections.IsValidIndex(s) ? Rd->LODResources[0].Sections[s].MaterialIndex : s;
		DentMesh->SetMaterial(s, BodyMesh->GetMaterial(Mi));
	}
	if (Dents.Num() == 0) return;
	DentMesh->SetRelativeTransform(BodyMesh->GetRelativeTransform());
	DentMesh->SetCastShadow(true);
	DentMesh->SetVisibility(!bInterior);
	BodyMesh->SetVisibility(false);
}

void AWorldCar::Dent(const FVector& WorldPoint, const FVector& WorldDirIn, float DepthCm, float RadiusCm)
{
	if (Dents.Num() == 0 || DepthCm <= 0.f) return;
	const FTransform T = DentMesh->GetComponentTransform();
	const FVector P = T.InverseTransformPosition(WorldPoint);
	const FVector Dir = T.InverseTransformVectorNoScale(WorldDirIn).GetSafeNormal();
	const float MaxPush = 32.f;   // a toy car crumples a bit, never folds up
	for (int32 s = 0; s < Dents.Num(); ++s)
	{
		FDentSection& S = Dents[s];
		bool bAny = false;
		for (int32 i = 0; i < S.Now.Num(); ++i)
		{
			// distance measured across the hit direction counts fully, along it half: dents spread over the panel
			const FVector D = S.Now[i] - P;
			const float Along = FVector::DotProduct(D, Dir);
			const float Dd = (D - Dir * Along).Size() + FMath::Abs(Along) * 0.5f;
			if (Dd >= RadiusCm) continue;
			const float W = FMath::Square(1.f - Dd / RadiusCm);
			FVector N = S.Now[i] + Dir * DepthCm * W;
			// a little crumple noise so it does not look like a smooth press
			N += FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f)) * DepthCm * W * 0.12f;
			const FVector Off = (N - S.Base[i]).GetClampedToMaxSize(MaxPush);
			S.Now[i] = S.Base[i] + Off;
			bAny = true;
		}
		if (bAny)
		{
			// v2.9 dents catch the light: face normals of the bent triangles (the toy body is flat-shaded anyway)
			TArray<FVector> Nn; Nn.Init(FVector::ZeroVector, S.Now.Num());
			for (int32 t = 0; t + 2 < S.Tris.Num(); t += 3)
			{
				const int32 a = S.Tris[t], b = S.Tris[t + 1], c = S.Tris[t + 2];
				const FVector Fn = FVector::CrossProduct(S.Now[c] - S.Now[a], S.Now[b] - S.Now[a]);
				Nn[a] += Fn; Nn[b] += Fn; Nn[c] += Fn;
			}
			for (int32 i = 0; i < Nn.Num(); ++i)
			{
				const FVector N1 = Nn[i].GetSafeNormal();
				// keep the original side (winding may be either way): flip to agree with the old normal
				Nn[i] = N1.IsNearlyZero() ? S.Normals[i] : (FVector::DotProduct(N1, S.Normals[i]) < 0.f ? -N1 : N1);
			}
			DentMesh->UpdateMeshSection(s, S.Now, Nn, S.UV, TArray<FColor>(), S.Tangents);
		}
	}
	Damage = FMath::Min(1.f, Damage + DepthCm / 120.f);
	UE_LOG(LogTemp, Log, TEXT("WORLDCAR dent %.1f cm r %.0f damage %.2f"), DepthCm, RadiusCm, Damage);
}

void AWorldCar::Repair()
{
	for (int32 s = 0; s < Dents.Num(); ++s)
	{
		FDentSection& S = Dents[s];
		S.Now = S.Base;
		DentMesh->UpdateMeshSection(s, S.Now, S.Normals, S.UV, TArray<FColor>(), S.Tangents);
	}
	Damage = 0.f;
}

void AWorldCar::OnBoxHit(UPrimitiveComponent* HitComp, AActor* Other, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	if (bKinematic || !OtherComp) return;
	const FVector N = Hit.ImpactNormal.GetSafeNormal();     // from what we hit toward the car
	FVector V = LastVel;
	// another moving thing (a traffic car, a flying piece): what counts is how fast we close on each other
	if (OtherComp->IsSimulatingPhysics()) V -= OtherComp->GetPhysicsLinearVelocity();
	const float Closing = -FVector::DotProduct(V, N);
	if (Closing < 200.f) return;   // below this nothing breaks or bends
	// ground under the wheels is not a crash: only hits from the side (normal mostly level)
	if (N.Z > 0.75f) return;

	// loose debris is light: it never dents the car
	if (Other && Other->IsA<AWorldDebris>()) return;
	// v2.8 a walker: knocked over, the car drives on
	if (AWorldPerson* Pe = Cast<AWorldPerson>(Other))
	{
		if (Pe->bNpc && Closing > 150.f)
		{
			Pe->Knock(LastVel);
			Box->SetPhysicsLinearVelocity(LastVel * 0.93f);
			if (Sfx) Sfx->Play(EWorldSfx::Crash, 0.3f);
		}
		return;
	}
	// v2.8 a traffic car: it stops with its hazard lights on (AWorldTown) and honks
	if (AWorldCar* Tc = Cast<AWorldCar>(Other))
		if (Tc->bKinematic && Closing > 200.f) { Tc->Rammed = 7.f; Tc->Honk(0.9f); }

	AWorldDebris* Deb = AWorldDebris::Get(GetWorld());
	if (Deb && Deb->TryBreak(OtherComp, Hit.Item, Hit.ImpactPoint, LastVel, Closing))
	{
		// the prop gave way: the car keeps most of its speed and gets a small knock
		Box->SetPhysicsLinearVelocity(LastVel * 0.82f);
		if (Sfx) Sfx->Play(EWorldSfx::Crack, FMath::Clamp(Closing / 1500.f, 0.4f, 1.f));
		Dent(Hit.ImpactPoint, -N, FMath::Clamp((Closing - DentSpeed) / 220.f, 0.f, 6.f), 45.f);
		return;
	}
	if (Closing < DentSpeed) return;
	if (HitCool > 0.f) return;
	HitCool = 0.2f;
	UE_LOG(LogTemp, Log, TEXT("WORLDCAR hit %s / %s at %.0f cm/s"), Other ? *Other->GetName() : TEXT("-"), *OtherComp->GetName(), Closing);
	if (Sfx) Sfx->Play(EWorldSfx::Crash, FMath::Clamp(Closing / 2000.f, 0.25f, 1.f));
	Dent(Hit.ImpactPoint, -N, FMath::Clamp((Closing - DentSpeed) / 90.f, 0.f, 24.f), FMath::Clamp(30.f + Closing / 50.f, 40.f, 80.f));
	// a hard hit on a house wall knocks clay off it
	if (Deb && Closing > 700.f && Other && Other == Diorama.Get() && OtherComp->GetCollisionObjectType() == ECC_WorldStatic && !OtherComp->IsA<UProceduralMeshComponent>())
		Deb->Chips(OtherComp, Hit.Item, Hit.ImpactPoint, N, LastVel, FMath::Clamp(int32(Closing / 220.f), 2, 12));
}

void AWorldCar::TickHands()
{
	// forearms: from the shoulders (fixed in the seat) to the hands, which turn with the wheel
	const FTransform Bt = Body->GetComponentTransform();
	for (int32 s = 0; s < Hands.Num() && s < Arms.Num(); ++s)
	{
		const FVector Sh(-52.f, -36.f + (s ? 1.f : -1.f) * 19.f, 100.f);   // body space; the driver's head is at (-40, -36, 137)
		const FVector Hn = Bt.InverseTransformPosition(Hands[s]->GetComponentLocation()) - FVector(4.f, 0.f, 0.f);   // the sleeve ends just behind the hand
		const FVector Dv = Hn - Sh;
		const float L = Dv.Size();
		Arms[s]->SetRelativeLocation((Sh + Hn) * 0.5f);
		Arms[s]->SetRelativeRotation(FRotationMatrix::MakeFromZ(Dv / FMath::Max(L, 1.f)).Rotator());
		Arms[s]->SetRelativeScale3D(FVector(0.045f, 0.045f, L / 100.f));
	}
}

void AWorldCar::SetEngineAudible(bool b)
{
	if (!EngineAudio) return;
	if (b && !EngineAudio->IsPlaying()) EngineAudio->Play();
	else if (!b && EngineAudio->IsPlaying()) EngineAudio->Stop();
}
