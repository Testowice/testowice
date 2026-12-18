#include "WorldCar.h"
#include "WorldToyKit.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const FVector WheelPos[4] = { FVector(135, 82, 38), FVector(135, -82, 38), FVector(-135, 82, 38), FVector(-135, -82, 38) };
}

AWorldCar::AWorldCar()
{
	PrimaryActorTick.bCanEverTick = true;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> B(TEXT("/Game/World/Toys/SM_ToyCarBody.SM_ToyCarBody"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> W(TEXT("/Game/World/Toys/SM_ToyWheel.SM_ToyWheel"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> R(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Toy(TEXT("/Game/World/Materials/M_WorldToy.M_WorldToy"));
	BodyAsset = B.Object; WheelAsset = W.Object; RingAsset = R.Object; ToyMaterial = Toy.Object;

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	RootComponent = Box;
	Box->SetBoxExtent(FVector(222, 100, 55));
	Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Box->SetCollisionObjectType(ECC_Pawn);
	Box->SetCollisionResponseToAllChannels(ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Box->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);   // mouse picks the car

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
	// selection ring: flat dark disc under the car, shown while the car is selected
	Ring = Mesh(TEXT("Ring"), RingAsset, Box);
	Ring->SetUsingAbsoluteRotation(true);
	Ring->SetRelativeLocation(FVector(0, 0, -BoxZ + 2.f));
	Ring->SetRelativeScale3D(FVector(5.0f, 5.0f, 0.01f));
	Ring->SetVisibility(false);
	Ring->SetCastShadow(false);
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
	Yaw = GetActorRotation().Yaw;
	FollowGround(0.f, true);
}

void AWorldCar::SetSelected(bool b) { Ring->SetVisibility(b); if (!b) SetInput(0, 0, false); }

void AWorldCar::PlaceAt(const FVector2D& XY, float InYaw)
{
	Yaw = InYaw;
	Speed = 0.f;
	SetActorLocationAndRotation(FVector(XY.X, XY.Y, GetActorLocation().Z), FRotator(0, Yaw, 0));
	bGroundInit = false;
	FollowGround(0.f, true);
}

void AWorldCar::Tick(float Dt)
{
	Super::Tick(Dt);
	Dt = FMath::Min(Dt, 0.05f);

	// speed: W accelerates (or brakes while rolling back), S brakes then reverses, nothing = coast
	const float Top = bFast ? MaxSpeedFast : MaxSpeed;
	if (Throttle > 0.1f)
		Speed = Speed < 0.f ? Speed + BrakeDecel * Dt : (Speed < Top ? FMath::Min(Speed + Accel * Throttle * (bFast ? 1.5f : 1.f) * Dt, Top) : FMath::Max(Speed - CoastDecel * Dt, Top));
	else if (Throttle < -0.1f)
		Speed = Speed > 0.f ? Speed - BrakeDecel * Dt : FMath::Max(Speed - Accel * 0.7f * Dt, -MaxReverse);
	else
		Speed = FMath::Sign(Speed) * FMath::Max(0.f, FMath::Abs(Speed) - CoastDecel * Dt);

	// steering: less lock at speed so it stays drivable
	const float Lock = MaxSteer * FMath::Lerp(1.f, 0.4f, FMath::Clamp(FMath::Abs(Speed) / MaxSpeedFast, 0.f, 1.f));
	Steer = FMath::FInterpTo(Steer, SteerIn * Lock, Dt, 7.f);
	const float YawRate = FMath::RadiansToDegrees(Speed / WheelBase * FMath::Tan(FMath::DegreesToRadians(Steer)));
	Yaw = FMath::UnwindDegrees(Yaw + YawRate * Dt);
	SetActorRotation(FRotator(0, Yaw, 0));

	// move with a sweep; a square hit bounces back a little (toy bump), a glancing one slides along
	const FVector Delta = FRotator(0, Yaw, 0).Vector() * Speed * Dt;
	const float Hit = WorldToy::MoveSlide(this, Delta);
	if (Hit > 0.f)
		Speed = Hit > 0.75f ? -Speed * 0.25f : Speed * (1.f - 0.7f * Hit);

	// stay on the diorama
	FVector L = GetActorLocation();
	if (FMath::Abs(L.X) > BoundsHalf || FMath::Abs(L.Y) > BoundsHalf)
	{
		L.X = FMath::Clamp(L.X, -BoundsHalf, BoundsHalf);
		L.Y = FMath::Clamp(L.Y, -BoundsHalf, BoundsHalf);
		SetActorLocation(L);
		Speed *= -0.25f;
	}

	FollowGround(Dt, false);

	// wheels: roll with the distance, front ones steer
	Spin = FMath::Fmod(Spin + FMath::RadiansToDegrees(Speed * Dt / WheelR), 360.f);
	for (int32 i = 0; i < Wheels.Num(); ++i)
		Wheels[i]->SetRelativeRotation(FRotator(-Spin, i < 2 ? Steer : 0.f, 0.f));

	// body lean in turns (outward), a toy-like exaggeration
	Lean = FMath::FInterpTo(Lean, FMath::Clamp(-YawRate * Speed * 0.00012f, -7.f, 7.f), Dt, 5.f);
}

void AWorldCar::FollowGround(float Dt, bool bSnap)
{
	// probe the ground under the four wheels (only land/roads, not the car itself)
	const FTransform T(FRotator(0, Yaw, 0), GetActorLocation());
	const float FromZ = GetActorLocation().Z;
	float Z[4];
	for (int32 i = 0; i < 4; ++i)
	{
		const FVector P = T.TransformPosition(FVector(WheelPos[i].X, WheelPos[i].Y, 0));
		Z[i] = WorldToy::GroundZ(GetWorld(), FVector2D(P), FromZ, FromZ - BoxZ, this);
	}
	const float Mid = (Z[0] + Z[1] + Z[2] + Z[3]) * 0.25f;
	const float Front = (Z[0] + Z[1]) * 0.5f, Rear = (Z[2] + Z[3]) * 0.5f;
	const float Left = (Z[1] + Z[3]) * 0.5f, Right = (Z[0] + Z[2]) * 0.5f;
	const float P = FMath::RadiansToDegrees(FMath::Atan2(Front - Rear, WheelPos[0].X * 2.f));
	const float R = FMath::RadiansToDegrees(FMath::Atan2(Left - Right, WheelPos[0].Y * 2.f));
	if (bSnap || !bGroundInit)
	{
		GroundSmooth = Mid; BodyPitch = P; BodyRoll = R; bGroundInit = true;
	}
	else
	{
		GroundSmooth = FMath::FInterpTo(GroundSmooth, Mid, Dt, 14.f);
		BodyPitch = FMath::FInterpTo(BodyPitch, P, Dt, 10.f);
		BodyRoll = FMath::FInterpTo(BodyRoll, R, Dt, 10.f);
	}
	FVector L = GetActorLocation();
	L.Z = GroundSmooth + BoxZ;
	SetActorLocation(L);
	Body->SetRelativeRotation(FRotator(BodyPitch, 0.f, BodyRoll + Lean));
}
