#include "WorldPerson.h"
#include "WorldToyKit.h"
#include "WorldDiorama.h"
#include "EngineUtils.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AWorldPerson::AWorldPerson()
{
	PrimaryActorTick.bCanEverTick = true;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> B(TEXT("/Game/World/Toys/SM_ToyPersonBody.SM_ToyPersonBody"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> L(TEXT("/Game/World/Toys/SM_ToyPersonLeg.SM_ToyPersonLeg"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> A(TEXT("/Game/World/Toys/SM_ToyPersonArm.SM_ToyPersonArm"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> D(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Toy(TEXT("/Game/World/Materials/M_WorldToy.M_WorldToy"));
	BodyAsset = B.Object; LegAsset = L.Object; ArmAsset = A.Object; DiscAsset = D.Object; ToyMaterial = Toy.Object;

	Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Capsule"));
	RootComponent = Capsule;
	Capsule->SetCapsuleSize(34.f, 70.f);
	Capsule->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);   // the physics car bumps into it
	Capsule->SetCollisionObjectType(ECC_Pawn);
	Capsule->SetCollisionResponseToAllChannels(ECR_Ignore);
	Capsule->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Capsule->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Capsule->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);  // the car
	Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);   // mouse picks the figure

	Body = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
	Body->SetupAttachment(Capsule);
	Body->SetRelativeLocation(FVector(0, 0, -CapZ));

	auto Mesh = [this](const TCHAR* Name, UStaticMesh* M, USceneComponent* Parent, const FVector& At)
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(Parent);
		C->SetStaticMesh(M);
		C->SetRelativeLocation(At);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return C;
	};
	BodyMesh = Mesh(TEXT("BodyMesh"), BodyAsset, Body, FVector::ZeroVector);
	LegL = Mesh(TEXT("LegL"), LegAsset, Body, FVector(0, -12, 88));
	LegR = Mesh(TEXT("LegR"), LegAsset, Body, FVector(0, 12, 88));
	ArmL = Mesh(TEXT("ArmL"), ArmAsset, Body, FVector(0, -33, 136));
	ArmR = Mesh(TEXT("ArmR"), ArmAsset, Body, FVector(0, 33, 136));

	Ring = Mesh(TEXT("Ring"), DiscAsset, Capsule, FVector(0, 0, -CapZ + 2.f));
	Ring->SetUsingAbsoluteRotation(true);
	Ring->SetRelativeScale3D(FVector(1.2f, 1.2f, 0.01f));
	Ring->SetVisibility(false);
	Ring->SetCastShadow(false);

	Marker = Mesh(TEXT("Marker"), DiscAsset, Capsule, FVector::ZeroVector);
	Marker->SetUsingAbsoluteLocation(true);
	Marker->SetUsingAbsoluteRotation(true);
	Marker->SetRelativeScale3D(FVector(0.7f, 0.7f, 0.03f));
	Marker->SetVisibility(false);
	Marker->SetCastShadow(false);
}

void AWorldPerson::BeginPlay()
{
	Super::BeginPlay();
	UMaterialInstanceDynamic *C = nullptr, *D = nullptr;
	WorldToy::MakeMats(this, ToyMaterial, C, D);
	Clay = C; Dark = D;
	for (UStaticMeshComponent* M : { BodyMesh.Get(), LegL.Get(), LegR.Get(), ArmL.Get(), ArmR.Get() }) WorldToy::ApplyMats(M, Clay, Dark);
	UMaterialInstanceDynamic* Mark = WorldToy::MakeMark(this, ToyMaterial);
	Ring->SetMaterial(0, Mark);
	Marker->SetMaterial(0, Mark);
	Yaw = GetActorRotation().Yaw;
	PlaceAt(FVector2D(GetActorLocation()), Yaw);
}

void AWorldPerson::SetTint(const FLinearColor& C) { if (Clay) Clay->SetVectorParameterValue(TEXT("Color"), C); }

void AWorldPerson::SetSelected(bool b) { Ring->SetVisibility(b); if (!b) DirectIn = FVector2D::ZeroVector; }

void AWorldPerson::PlaceAt(const FVector2D& XY, float InYaw)
{
	Yaw = InYaw;
	Ground = WorldToy::GroundZ(GetWorld(), XY, GetActorLocation().Z + 2000.f, 0.f, this);
	bGroundInit = true;
	SetActorLocationAndRotation(FVector(XY.X, XY.Y, Ground + CapZ), FRotator(0, Yaw, 0));
}

bool AWorldPerson::Plan(const FVector2D& To)
{
	Route.Reset();
	TActorIterator<AWorldDiorama> It(GetWorld());
	if (!It) { Route.Add(To); return true; }   // no diorama: straight line
	return It->FindPath(FVector2D(GetActorLocation()), To, Capsule->GetScaledCapsuleRadius() + 6.f, Route);
}

bool AWorldPerson::WalkTo(const FVector& InTarget)
{
	DirectIn = FVector2D::ZeroVector;
	Stuck = 0.f;
	bRepathed = false;
	if (!Plan(FVector2D(InTarget))) { bHasTarget = false; Marker->SetVisibility(false); return false; }
	Target = FVector(Route.Last(), InTarget.Z);
	bHasTarget = true;
	Marker->SetWorldLocation(FVector(Route.Last(), WorldToy::GroundZ(GetWorld(), Route.Last(), InTarget.Z + 200.f, InTarget.Z, this) + 3.f));
	Marker->SetVisibility(true);
	return true;
}

void AWorldPerson::SetInCar(bool bIn)
{
	bInCar = bIn;
	SetActorHiddenInGame(bIn);
	SetActorEnableCollision(!bIn);
	SetActorTickEnabled(!bIn);
	bHasTarget = false; Route.Reset(); DirectIn = FVector2D::ZeroVector;
	Marker->SetVisibility(false);
	Amp = 0.f;
}

void AWorldPerson::SetDirectInput(const FVector2D& Dir, bool bInRun)
{
	bRun = bInRun;
	DirectIn = Dir.GetSafeNormal();
	if (!DirectIn.IsNearlyZero() && bHasTarget) { bHasTarget = false; Route.Reset(); Marker->SetVisibility(false); }
}

void AWorldPerson::Tick(float Dt)
{
	Super::Tick(Dt);
	Dt = FMath::Min(Dt, bNpc ? 0.25f : 0.05f);   // v2.9 far town walkers tick less often (AWorldTown)

	// v2.8 knocked over: slide with the hit, fall flat, lie, get up
	if (KnockT > 0.f)
	{
		KnockT -= Dt;
		const float T = 3.2f - KnockT;   // time since the hit
		KnockVel *= FMath::Max(0.f, 1.f - 4.f * Dt);
		WorldToy::MoveSlide(this, KnockVel * Dt);
		const float Fall = T < 0.3f ? T / 0.3f : KnockT < 0.6f ? FMath::Max(0.f, KnockT / 0.6f) : 1.f;
		FVector L = GetActorLocation();
		const float G = WorldToy::GroundZ(GetWorld(), FVector2D(L), L.Z, Ground, this);
		Ground = FMath::FInterpTo(Ground, G, Dt, 16.f);
		L.Z = Ground + CapZ;
		SetActorLocation(L);
		SetActorRotation(FRotator(0, FallYaw, 0));
		// lying: the body tips over its feet onto its back (pitch -85), arms and legs spread
		Body->SetRelativeRotation(FRotator(-85.f * Fall, 0, 0));
		Body->SetRelativeLocation(FVector(0, 0, -CapZ + 8.f * Fall));
		ArmL->SetRelativeRotation(FRotator(0, 0, -60.f * Fall));
		ArmR->SetRelativeRotation(FRotator(0, 0, 60.f * Fall));
		LegL->SetRelativeRotation(FRotator(0, 0, -12.f * Fall));
		LegR->SetRelativeRotation(FRotator(0, 0, 12.f * Fall));
		if (KnockT <= 0.f) Capsule->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);
		return;
	}
	// where to go this frame
	FVector2D Want = DirectIn;
	bool bRunNow = bRun;
	if (DodgeT > 0.f) { DodgeT -= Dt; Want = DodgeDir; bRunNow = true; }
	if (bHasTarget)
	{
		// next corner of the route; a corner counts as reached a bit earlier than the end (smoother turns)
		while (Route.Num() > 1 && FVector2D::Distance(Route[0], FVector2D(GetActorLocation())) < 45.f) Route.RemoveAt(0);
		const FVector2D To = (Route.Num() > 0 ? Route[0] : FVector2D(Target)) - FVector2D(GetActorLocation());
		if (Route.Num() <= 1 && To.Size() < 25.f) { bHasTarget = false; Route.Reset(); Marker->SetVisibility(false); Want = FVector2D::ZeroVector; }
		else Want = To.GetSafeNormal();
	}
	const bool bMove = !Want.IsNearlyZero();
	const float Spd = bRunNow ? RunSpeed : WalkSpeed;
	float Moved = 0.f;
	if (bMove)
	{
		// turn toward the way we go, then walk (a little while turning hard)
		const float WantYaw = FMath::RadiansToDegrees(FMath::Atan2(Want.Y, Want.X));
		Yaw = FMath::UnwindDegrees(Yaw + FMath::FindDeltaAngleDegrees(Yaw, WantYaw) * FMath::Min(1.f, 12.f * Dt));
		SetActorRotation(FRotator(0, Yaw, 0));
		const float Facing = FMath::Clamp(FVector2D::DotProduct(Want, FVector2D(FRotator(0, Yaw, 0).Vector())), 0.2f, 1.f);
		const FVector Before = GetActorLocation();
		FVector Step = FVector(Want.X, Want.Y, 0) * Spd * Facing * Dt;
		// v2.5: no walking into the river or a pond (bridges and the footbridge are fine: the ground there is high)
		if (!Dio.IsValid()) { TActorIterator<AWorldDiorama> It(GetWorld()); if (It) Dio = *It; }
		if (Dio.IsValid() && !bNpc)   // v2.9 town walkers keep to pavements and bridges: no water check
		{
			const FVector2D Ahead = FVector2D(Before) + Want * 40.f;
			if (Dio->IsWater(Ahead) && WorldToy::GroundZ(GetWorld(), Ahead, Before.Z, -99999.f, this) < Dio->WaterZ + 15.f && Ground > Dio->WaterZ + 15.f)
				Step = FVector::ZeroVector;
		}
		// v2.9 town walkers ignore everything they could bump into (they keep to pavements): no sweep
		if (bNpc) SetActorLocation(Before + Step); else WorldToy::MoveSlide(this, Step);
		Moved = FVector::Dist2D(Before, GetActorLocation());
		// blocked (wall in the way of a clicked target): give up after a moment
		if (bHasTarget)
		{
			Stuck = Moved < Spd * Dt * 0.2f ? Stuck + Dt : 0.f;
			if (Stuck > 0.7f)
			{
				// blocked (the car parked in the way, a corner clipped): one new route, then give up
				Stuck = 0.f;
				if (bRepathed || !Plan(FVector2D(Target))) { bHasTarget = false; Route.Reset(); Marker->SetVisibility(false); }
				bRepathed = true;
			}
		}
	}

	// stay on the diorama, follow the ground
	FVector L = GetActorLocation();
	L.X = FMath::Clamp(L.X, -BoundsHalf, BoundsHalf);
	L.Y = FMath::Clamp(L.Y, -BoundsHalf, BoundsHalf);
	// v2.9 town walkers: the ground from the diorama's own height function (no trace)
	const float G = (bNpc && Dio.IsValid()) ? Dio->SurfaceZ(FVector2D(L)) : WorldToy::GroundZ(GetWorld(), FVector2D(L), L.Z, Ground, this);
	Ground = bGroundInit ? FMath::FInterpTo(Ground, G, Dt, 16.f) : G;
	bGroundInit = true;
	L.Z = Ground + CapZ;
	SetActorLocation(L);

	// walk cycle from the distance walked; swing fades in and out
	Amp = FMath::FInterpTo(Amp, Moved > 0.f ? 1.f : 0.f, Dt, 8.f);
	Phase = FMath::Fmod(Phase + Moved / Stride * 2.f * PI, 2.f * PI);
	const float S = FMath::Sin(Phase) * Amp;
	const float Swing = bRunNow ? 42.f : 30.f;
	LegL->SetRelativeRotation(FRotator(S * Swing, 0, 0));
	LegR->SetRelativeRotation(FRotator(-S * Swing, 0, 0));
	ArmL->SetRelativeRotation(FRotator(-S * Swing * 0.85f, 0, -4.f));
	ArmR->SetRelativeRotation(FRotator(S * Swing * 0.85f, 0, 4.f));
	// bob twice per cycle, lean forward a little when running
	const float Bob = FMath::Abs(FMath::Sin(Phase)) * 6.f * Amp;
	Body->SetRelativeLocation(FVector(0, 0, -CapZ + Bob));
	Body->SetRelativeRotation(FRotator(-(bRunNow ? 8.f : 3.f) * Amp, 0, 0));
}

// ---------------------------------------------------------------- v2.8 reactions

void AWorldPerson::Knock(const FVector& CarVel)
{
	if (KnockT > 0.f || bInCar) return;
	KnockT = 3.2f;
	UE_LOG(LogTemp, Log, TEXT("WORLDPERSON knocked at %.0f km/h"), CarVel.Size() * 0.036f);
	DodgeT = 0.f;
	KnockVel = FVector(CarVel.X, CarVel.Y, 0.f) * 0.6f;
	// falls backward, away from the car: the back points along the car's travel
	FallYaw = FMath::RadiansToDegrees(FMath::Atan2(-CarVel.Y, -CarVel.X));
	Capsule->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Ignore);   // the car drives on (over the toy)
}

void AWorldPerson::Dodge(const FVector2D& Away, float Seconds)
{
	if (KnockT > 0.f || bInCar || Away.IsNearlyZero()) return;
	DodgeDir = Away.GetSafeNormal();
	if (DodgeT <= 0.f) UE_LOG(LogTemp, Log, TEXT("WORLDPERSON dodge %.1f s"), Seconds);
	DodgeT = Seconds;
}
