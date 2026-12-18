#include "WorldDiorama.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	struct FSpot { FVector2D P; float R; };
	bool Free(const TArray<FSpot>& Used, const FVector2D& P, float R)
	{
		for (const FSpot& S : Used) if (FVector2D::Distance(S.P, P) < S.R + R) return false;
		return true;
	}
}

AWorldDiorama::AWorldDiorama()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cu(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cy(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Co(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sp(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Toy(TEXT("/Game/World/Materials/M_WorldToy.M_WorldToy"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Pr(TEXT("/Game/World/Toys/SM_ToyRoofPrism.SM_ToyRoofPrism"));
	CubeMesh = Cu.Object; CylinderMesh = Cy.Object; ConeMesh = Co.Object; SphereMesh = Sp.Object; ToyMaterial = Toy.Object; PrismMesh = Pr.Object;

	auto Make = [this](const TCHAR* Name, UStaticMesh* M)
	{
		UInstancedStaticMeshComponent* C = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		C->SetupAttachment(RootComponent);
		C->SetStaticMesh(M);
		C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);   // camera ground traces hit land, roofs, crowns
		C->SetCollisionObjectType(ECC_WorldStatic);             // toys probe the ground and sweep against world-static only
		C->SetCollisionResponseToAllChannels(ECR_Block);
		return C;
	};
	Cubes = Make(TEXT("Cubes"), CubeMesh);
	Cylinders = Make(TEXT("Cylinders"), CylinderMesh);
	Cones = Make(TEXT("Cones"), ConeMesh);
	Spheres = Make(TEXT("Spheres"), SphereMesh);
	Prisms = Make(TEXT("Prisms"), PrismMesh);
}

void AWorldDiorama::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Build();
}

void AWorldDiorama::BeginPlay()
{
	Super::BeginPlay();
	// the cooked game does not run construction for actors loaded with the map: build again here (cheap, instanced)
	Build();
}

void AWorldDiorama::Put(UInstancedStaticMeshComponent* C, const FVector& Pos, const FQuat& Rot, const FVector& ScaleM)
{
	C->AddInstance(FTransform(Rot, Pos, ScaleM), false);
}

void AWorldDiorama::House(const FVector2D& P, float Yaw, float W, float D, float Wh, float Pitch)
{
	// walls: W along local X (ridge direction), D across
	const FQuat Q = FRotator(0, Yaw, 0).Quaternion();
	const FVector X = Q.GetAxisX(), Y = Q.GetAxisY();
	const FVector C(P.X, P.Y, 0);
	Put(Cubes, C + FVector(0, 0, Wh * 0.5f), Q, FVector(W, D, Wh) / 100.f);

	// gable: the unit prism scaled to the house (any pitch, v2). Without the prism mesh: the v1.1 square bar
	// turned 45 deg (only a 45 deg pitch works that way: a non-square bar turned 45 deg is a skewed rhombus).
	const float Half = D * 0.5f;
	if (!PrismMesh || !Prisms) Pitch = 45.f;
	const float RidgeH = Half * FMath::Tan(FMath::DegreesToRadians(Pitch));
	if (PrismMesh && Prisms)
		Put(Prisms, C + FVector(0, 0, Wh), Q, FVector(W / 100.f, D / 100.f, RidgeH / 100.f));
	else
		Put(Cubes, C + FVector(0, 0, Wh), Q * FRotator(0, 0, 45).Quaternion(), FVector(W / 100.f, Half * UE_SQRT_2 / 100.f, Half * UE_SQRT_2 / 100.f));
	// two roof slabs with overhang, lying on the gable faces
	const float Over = 45.f, T = 14.f;
	const float Slope = FMath::Sqrt(Half * Half + RidgeH * RidgeH);
	const float Ang = FMath::RadiansToDegrees(FMath::Atan2(RidgeH, Half));
	for (int32 s = -1; s <= 1; s += 2)
	{
		// built from axes (no roll sign guessing): UpSlope runs from the eave on side s up to the ridge
		const FVector UpSlope = (-s * Y * Half + FVector::UpVector * RidgeH).GetSafeNormal();
		const FVector Normal = (s * Y * RidgeH + FVector::UpVector * Half).GetSafeNormal();
		const FQuat Tilt = FRotationMatrix::MakeFromXY(X, UpSlope).ToQuat();
		const FVector Mid = C + Y * (s * Half * 0.5f) + FVector(0, 0, Wh + RidgeH * 0.5f);
		Put(Cubes, Mid + Normal * (T * 0.5f) - UpSlope * (Over * 0.5f), Tilt, FVector((W + 2 * Over) / 100.f, (Slope + Over) / 100.f, T / 100.f));
	}
	// chimney, door
	Put(Cubes, C + X * (W * 0.28f) + Y * (Half * 0.35f) + FVector(0, 0, Wh + RidgeH * 0.75f), Q, FVector(0.6f, 0.6f, RidgeH / 100.f * 0.9f + 0.6f));
	Put(Cubes, C - Y * (Half + 6) + FVector(0, 0, 110), Q, FVector(1.1f, 0.12f, 2.2f));
}

void AWorldDiorama::Build()
{
	for (UInstancedStaticMeshComponent* C : { Cubes.Get(), Cylinders.Get(), Cones.Get(), Spheres.Get(), Prisms.Get() }) if (C) C->ClearInstances();
	if (!CubeMesh || !CylinderMesh || !ConeMesh || !SphereMesh) return;

	ClayMat = UMaterialInstanceDynamic::Create(ToyMaterial ? ToyMaterial.Get() : UMaterial::GetDefaultMaterial(MD_Surface), this);
	ClayMat->SetVectorParameterValue(TEXT("Color"), Clay);
	ClayMat->SetScalarParameterValue(TEXT("Roughness"), ClayRoughness);
	for (UInstancedStaticMeshComponent* C : { Cubes.Get(), Cylinders.Get(), Cones.Get(), Spheres.Get() }) C->SetMaterial(0, ClayMat);
	if (Prisms) { if (PrismMesh && Prisms->GetStaticMesh() != PrismMesh) Prisms->SetStaticMesh(PrismMesh); Prisms->SetMaterial(0, ClayMat); }

	FRandomStream R(Seed);
	const float H = Size * 0.5f;
	const float S = Size / 100.f;   // basic shapes are 1 m
	const FQuat I = FQuat::Identity;

	// slab, with a thin plinth step near the bottom
	Put(Cubes, FVector(0, 0, -Thickness * 0.5f), I, FVector(S, S, Thickness / 100.f));
	Put(Cubes, FVector(0, 0, -Thickness + 60), I, FVector(S + 1.2f, S + 1.2f, 1.2f));

	// road grid: raised slabs (relief reads well in clay), slightly off a regular spacing
	const float RoadW = RoadWidth;
	TArray<float> RoadsX, RoadsY;   // RoadsX: roads running along X at these Y; RoadsY: along Y at these X
	for (float V = -H + RoadSpacing * 0.6f; V < H - RoadSpacing * 0.4f; V += RoadSpacing)
	{
		RoadsX.Add(V + R.FRandRange(-600, 600));
		RoadsY.Add(V + R.FRandRange(-600, 600));
	}
	RoadsAlongX = RoadsX; RoadsAlongY = RoadsY;
	for (float Y : RoadsX) Put(Cubes, FVector(0, Y, 4), I, FVector(S - 4.f, RoadW / 100.f, 0.16f));
	for (float X : RoadsY) Put(Cubes, FVector(X, 0, 5), I, FVector(RoadW / 100.f, S - 4.f, 0.18f));
	auto OnRoad = [&](const FVector2D& P, float Rad)
	{
		for (float Y : RoadsX) if (FMath::Abs(P.Y - Y) < RoadW * 0.5f + Rad) return true;
		for (float X : RoadsY) if (FMath::Abs(P.X - X) < RoadW * 0.5f + Rad) return true;
		return FMath::Abs(P.X) > H - Rad - 100 || FMath::Abs(P.Y) > H - Rad - 100;
	};

	TArray<FSpot> Used;
	// ponds: shallow rim + flat water disc, slightly sunk
	for (int32 i = 0, Tries = 0; i < Ponds && Tries < 200; ++Tries)
	{
		const float Rad = R.FRandRange(900, 1800);
		const FVector2D P(R.FRandRange(-H, H), R.FRandRange(-H, H));
		if (OnRoad(P, Rad + 200) || !Free(Used, P, Rad + 200)) continue;
		const float Sq = R.FRandRange(0.65f, 1.0f);
		Put(Cylinders, FVector(P.X, P.Y, 4), I, FVector((Rad + 70) / 50.f, (Rad + 70) / 50.f * Sq, 0.08f));
		Put(Cylinders, FVector(P.X, P.Y, -4), I, FVector(Rad / 50.f, Rad / 50.f * Sq, 0.2f));
		Used.Add({ P, Rad + 150 });
		++i;
	}

	// houses beside roads, door facing the road
	for (int32 i = 0, Tries = 0; i < Houses && Tries < Houses * 60; ++Tries)
	{
		const bool bAlongX = R.FRand() < 0.5f;
		const TArray<float>& Lines = bAlongX ? RoadsX : RoadsY;
		if (Lines.Num() == 0) break;
		const float Line = Lines[R.RandRange(0, Lines.Num() - 1)];
		const float Side = R.FRand() < 0.5f ? -1.f : 1.f;
		const float W = R.FRandRange(700, 1200), D = R.FRandRange(550, 800), Wh = R.FRandRange(320, 600);
		const float Off = RoadW * 0.5f + 300 + D * 0.5f;
		const float Along = R.FRandRange(-H + 800, H - 800);
		const FVector2D P = bAlongX ? FVector2D(Along, Line + Side * Off) : FVector2D(Line + Side * Off, Along);
		const float Rad = FMath::Max(W, D) * 0.6f;
		// clear of the other roads (its own road is at Off, further than Rad from the house centre's edge test)
		bool bBad = !Free(Used, P, Rad);
		for (float Y : RoadsX) if (!(bAlongX && Y == Line) && FMath::Abs(P.Y - Y) < RoadW * 0.5f + Rad + 100) bBad = true;
		for (float X : RoadsY) if (!(!bAlongX && X == Line) && FMath::Abs(P.X - X) < RoadW * 0.5f + Rad + 100) bBad = true;
		if (bBad || FMath::Abs(P.X) > H - Rad || FMath::Abs(P.Y) > H - Rad) continue;
		// local -Y faces the road: yaw so that -Y points from the house to the road
		const float Yaw = bAlongX ? (Side > 0 ? 0.f : 180.f) : (Side > 0 ? -90.f : 90.f);
		if (i < 3) UE_LOG(LogTemp, Log, TEXT("WORLDHOUSE %d at %.0f %.0f m yaw %.0f"), i, P.X / 100.f, P.Y / 100.f, Yaw);
		House(P, Yaw, W, D, Wh, R.FRandRange(RoofPitchMin, RoofPitchMax));
		Used.Add({ P, Rad });
		++i;
	}

	// trees: round and pointed, in loose clumps
	for (int32 i = 0, Tries = 0; i < Trees && Tries < Trees * 20; ++Tries)
	{
		FVector2D P(R.FRandRange(-H, H), R.FRandRange(-H, H));
		if (i > 0 && R.FRand() < 0.6f) { FVector2D Q = Used.Last().P; P = Q + FVector2D(R.FRandRange(-700, 700), R.FRandRange(-700, 700)); }
		const float Sz = R.FRandRange(0.8f, 1.6f);
		if (OnRoad(P, 150 * Sz) || !Free(Used, P, 150 * Sz)) continue;
		Put(Cylinders, FVector(P.X, P.Y, 100 * Sz), I, FVector(0.3f, 0.3f, 2.0f) * Sz);
		if (R.FRand() < 0.6f)
			Put(Spheres, FVector(P.X, P.Y, 330 * Sz), I, FVector(3.0f, 3.0f, 3.2f) * Sz);
		else
			Put(Cones, FVector(P.X, P.Y, 380 * Sz), I, FVector(2.6f, 2.6f, 4.4f) * Sz);
		Used.Add({ P, 150 * Sz });
		++i;
	}

	// rocks
	for (int32 i = 0, Tries = 0; i < Rocks && Tries < Rocks * 30; ++Tries)
	{
		const FVector2D P(R.FRandRange(-H, H), R.FRandRange(-H, H));
		const float Sz = R.FRandRange(0.6f, 2.2f);
		if (OnRoad(P, 80 * Sz) || !Free(Used, P, 80 * Sz)) continue;
		Put(Spheres, FVector(P.X, P.Y, 15 * Sz), FRotator(0, R.FRandRange(0, 360), 0).Quaternion(), FVector(1.6f, 1.2f, 0.8f) * Sz);
		Used.Add({ P, 80 * Sz });
		++i;
	}
}
