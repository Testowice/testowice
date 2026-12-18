#include "WorldDiorama.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "UObject/ConstructorHelpers.h"
#include "Algo/Reverse.h"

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
		C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);   // camera ground traces + the physics car (v2.1)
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

namespace Tone
{
	// v2.3 (author "dodaj troche odcienia, nic nie widac"): soft greys and light tints on the white clay, multiplied with
	// the clay colour in M_WorldToy (per-instance custom data 0..2), so ground, roads, walls, roofs and trees read apart
	const FLinearColor Ground(0.86f, 0.86f, 0.84f);
	const FLinearColor Plinth(0.55f, 0.53f, 0.50f);
	const FLinearColor Road(0.62f, 0.62f, 0.63f);
	const FLinearColor Wall(1.15f, 1.15f, 1.14f);
	const FLinearColor Roof(0.70f, 0.58f, 0.52f);
	const FLinearColor Chimney(0.62f, 0.56f, 0.52f);
	const FLinearColor Door(0.42f, 0.40f, 0.38f);
	const FLinearColor Rim(0.66f, 0.66f, 0.64f);
	const FLinearColor Water(0.56f, 0.70f, 0.86f);
	const FLinearColor Trunk(0.62f, 0.54f, 0.46f);
	const FLinearColor Crown(0.74f, 0.88f, 0.70f);
	const FLinearColor Pine(0.66f, 0.80f, 0.66f);
	const FLinearColor Rock(0.70f, 0.70f, 0.68f);
}

void AWorldDiorama::Put(UInstancedStaticMeshComponent* C, const FVector& Pos, const FQuat& Rot, const FVector& ScaleM, const FLinearColor& T)
{
	const int32 I = C->AddInstance(FTransform(Rot, Pos, ScaleM), false);
	if (C->NumCustomDataFloats >= 3) C->SetCustomData(I, { T.R, T.G, T.B }, false);
}

void AWorldDiorama::House(const FVector2D& P, float Yaw, float W, float D, float Wh, float Pitch)
{
	// walls: W along local X (ridge direction), D across
	const FQuat Q = FRotator(0, Yaw, 0).Quaternion();
	const FVector X = Q.GetAxisX(), Y = Q.GetAxisY();
	const FVector C(P.X, P.Y, 0);
	Put(Cubes, C + FVector(0, 0, Wh * 0.5f), Q, FVector(W, D, Wh) / 100.f, Tone::Wall);
	Obstacles.Add({ P, FVector2D(W * 0.5f, D * 0.5f), Yaw, false, 0 });

	// gable: the unit prism scaled to the house (any pitch, v2). Without the prism mesh: the v1.1 square bar
	// turned 45 deg (only a 45 deg pitch works that way: a non-square bar turned 45 deg is a skewed rhombus).
	const float Half = D * 0.5f;
	if (!PrismMesh || !Prisms) Pitch = 45.f;
	const float RidgeH = Half * FMath::Tan(FMath::DegreesToRadians(Pitch));
	if (PrismMesh && Prisms)
		Put(Prisms, C + FVector(0, 0, Wh), Q, FVector(W / 100.f, D / 100.f, RidgeH / 100.f), Tone::Wall);
	else
		Put(Cubes, C + FVector(0, 0, Wh), Q * FRotator(0, 0, 45).Quaternion(), FVector(W / 100.f, Half * UE_SQRT_2 / 100.f, Half * UE_SQRT_2 / 100.f), Tone::Wall);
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
		Put(Cubes, Mid + Normal * (T * 0.5f) - UpSlope * (Over * 0.5f), Tilt, FVector((W + 2 * Over) / 100.f, (Slope + Over) / 100.f, T / 100.f), Tone::Roof);
	}
	// chimney, door
	Put(Cubes, C + X * (W * 0.28f) + Y * (Half * 0.35f) + FVector(0, 0, Wh + RidgeH * 0.75f), Q, FVector(0.6f, 0.6f, RidgeH / 100.f * 0.9f + 0.6f), Tone::Chimney);
	Put(Cubes, C - Y * (Half + 6) + FVector(0, 0, 110), Q, FVector(1.1f, 0.12f, 2.2f), Tone::Door);
}

void AWorldDiorama::Build()
{
	for (UInstancedStaticMeshComponent* C : { Cubes.Get(), Cylinders.Get(), Cones.Get(), Spheres.Get(), Prisms.Get() }) if (C) { C->ClearInstances(); C->SetNumCustomDataFloats(3); }
	Obstacles.Reset();
	Nav.Reset(); NavRadius = -1.f;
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
	Put(Cubes, FVector(0, 0, -Thickness * 0.5f), I, FVector(S, S, Thickness / 100.f), Tone::Ground);
	Put(Cubes, FVector(0, 0, -Thickness + 60), I, FVector(S + 1.2f, S + 1.2f, 1.2f), Tone::Plinth);

	// road grid: raised slabs (relief reads well in clay), slightly off a regular spacing
	const float RoadW = RoadWidth;
	TArray<float> RoadsX, RoadsY;   // RoadsX: roads running along X at these Y; RoadsY: along Y at these X
	for (float V = -H + RoadSpacing * 0.6f; V < H - RoadSpacing * 0.4f; V += RoadSpacing)
	{
		RoadsX.Add(V + R.FRandRange(-600, 600));
		RoadsY.Add(V + R.FRandRange(-600, 600));
	}
	RoadsAlongX = RoadsX; RoadsAlongY = RoadsY;
	for (float Y : RoadsX) Put(Cubes, FVector(0, Y, 4), I, FVector(S - 4.f, RoadW / 100.f, 0.16f), Tone::Road);
	for (float X : RoadsY) Put(Cubes, FVector(X, 0, 5), I, FVector(RoadW / 100.f, S - 4.f, 0.18f), Tone::Road);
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
		Put(Cylinders, FVector(P.X, P.Y, 4), I, FVector((Rad + 70) / 50.f, (Rad + 70) / 50.f * Sq, 0.08f), Tone::Rim);
		Put(Cylinders, FVector(P.X, P.Y, -4), I, FVector(Rad / 50.f, Rad / 50.f * Sq, 0.2f), Tone::Water);
		Obstacles.Add({ P, FVector2D(Rad + 70, (Rad + 70) * Sq), 0.f, false, 3 });   // pond: oval, kept as its box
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
		Put(Cylinders, FVector(P.X, P.Y, 100 * Sz), I, FVector(0.3f, 0.3f, 2.0f) * Sz, Tone::Trunk);
		Obstacles.Add({ P, FVector2D(15.f * Sz, 0.f), 0.f, true, 1 });
		if (R.FRand() < 0.6f)
			Put(Spheres, FVector(P.X, P.Y, 330 * Sz), I, FVector(3.0f, 3.0f, 3.2f) * Sz, Tone::Crown);
		else
			Put(Cones, FVector(P.X, P.Y, 380 * Sz), I, FVector(2.6f, 2.6f, 4.4f) * Sz, Tone::Pine);
		Used.Add({ P, 150 * Sz });
		++i;
	}

	// rocks
	for (int32 i = 0, Tries = 0; i < Rocks && Tries < Rocks * 30; ++Tries)
	{
		const FVector2D P(R.FRandRange(-H, H), R.FRandRange(-H, H));
		const float Sz = R.FRandRange(0.6f, 2.2f);
		if (OnRoad(P, 80 * Sz) || !Free(Used, P, 80 * Sz)) continue;
		Put(Spheres, FVector(P.X, P.Y, 15 * Sz), FRotator(0, R.FRandRange(0, 360), 0).Quaternion(), FVector(1.6f, 1.2f, 0.8f) * Sz, Tone::Rock);
		Obstacles.Add({ P, FVector2D(80.f * Sz, 0.f), 0.f, true, 2 });
		Used.Add({ P, 80 * Sz });
		++i;
	}
}

// ---------------------------------------------------------------- walking routes (v2.1)

int32 AWorldDiorama::NavIndex(const FVector2D& P) const
{
	const FVector2D L = P - FVector2D(GetActorLocation());
	const int32 X = FMath::FloorToInt((L.X + Size * 0.5f) / NavCell), Y = FMath::FloorToInt((L.Y + Size * 0.5f) / NavCell);
	return (X < 0 || Y < 0 || X >= NavN || Y >= NavN) ? INDEX_NONE : Y * NavN + X;
}

FVector2D AWorldDiorama::NavPoint(int32 I) const
{
	return FVector2D(GetActorLocation()) + FVector2D((I % NavN + 0.5f) * NavCell - Size * 0.5f, (I / NavN + 0.5f) * NavCell - Size * 0.5f);
}

void AWorldDiorama::BuildNav(float Radius)
{
	NavN = FMath::Max(1, FMath::CeilToInt(Size / NavCell));
	Nav.Init(0, NavN * NavN);
	NavRadius = Radius;
	const FVector2D Org = FVector2D(GetActorLocation());
	// the slab's edge
	const int32 Edge = FMath::CeilToInt((Radius + 60.f) / NavCell);
	for (int32 y = 0; y < NavN; ++y)
		for (int32 x = 0; x < NavN; ++x)
			if (x < Edge || y < Edge || x >= NavN - Edge || y >= NavN - Edge) Nav[y * NavN + x] = 1;
	// footprints, grown by the walker's radius
	for (const FWorldObstacle& O : Obstacles)
	{
		const float Reach = (O.bRound ? O.Half.X : O.Half.Size()) + Radius;
		auto Cell = [&](float V, float O0) { return FMath::Clamp(FMath::FloorToInt((V - O0 + Size * 0.5f) / NavCell), 0, NavN - 1); };
		const int32 xs = Cell(O.C.X - Reach, Org.X), x1 = Cell(O.C.X + Reach, Org.X);
		const int32 y0 = Cell(O.C.Y - Reach, Org.Y), y1 = Cell(O.C.Y + Reach, Org.Y);
		const float Cs = FMath::Cos(FMath::DegreesToRadians(O.Yaw)), Sn = FMath::Sin(FMath::DegreesToRadians(O.Yaw));
		for (int32 y = y0; y <= y1; ++y)
			for (int32 x = xs; x <= x1; ++x)
			{
				const FVector2D D = NavPoint(y * NavN + x) - O.C;
				bool bIn;
				if (O.bRound) bIn = D.Size() < O.Half.X + Radius;
				else
				{
					const float Lx = D.X * Cs + D.Y * Sn, Ly = -D.X * Sn + D.Y * Cs;   // into the footprint's own axes
					bIn = FMath::Abs(Lx) < O.Half.X + Radius && FMath::Abs(Ly) < O.Half.Y + Radius;
				}
				if (bIn) Nav[y * NavN + x] = 1;
			}
	}
}

bool AWorldDiorama::NavLine(const FVector2D& A, const FVector2D& B) const
{
	// straight walk possible? sample every third of a cell
	const float L = FVector2D::Distance(A, B);
	const int32 Steps = FMath::Max(1, FMath::CeilToInt(L / (NavCell * 0.33f)));
	for (int32 i = 0; i <= Steps; ++i)
	{
		const int32 I = NavIndex(FMath::Lerp(A, B, float(i) / Steps));
		if (I == INDEX_NONE || Nav[I]) return false;
	}
	return true;
}

bool AWorldDiorama::FindPath(const FVector2D& From, const FVector2D& To, float Radius, TArray<FVector2D>& Out)
{
	Out.Reset();
	if (Nav.Num() == 0 || !FMath::IsNearlyEqual(NavRadius, Radius)) BuildNav(Radius);
	int32 S = NavIndex(From), Goal = NavIndex(To);
	if (S == INDEX_NONE || Goal == INDEX_NONE) return false;

	// a start or goal inside something: use the nearest free cell (rings outward)
	auto NearestFree = [this](int32 I) -> int32
	{
		if (!Nav[I]) return I;
		const int32 X = I % NavN, Y = I / NavN;
		for (int32 R = 1; R < 40; ++R)
		{
			int32 Best = INDEX_NONE; float BestD = TNumericLimits<float>::Max();
			for (int32 dy = -R; dy <= R; ++dy)
				for (int32 dx = -R; dx <= R; ++dx)
				{
					if (FMath::Max(FMath::Abs(dx), FMath::Abs(dy)) != R) continue;
					const int32 x = X + dx, y = Y + dy;
					if (x < 0 || y < 0 || x >= NavN || y >= NavN || Nav[y * NavN + x]) continue;
					const float D = float(dx * dx + dy * dy);
					if (D < BestD) { BestD = D; Best = y * NavN + x; }
				}
			if (Best != INDEX_NONE) return Best;
		}
		return INDEX_NONE;
	};
	const bool bGoalFree = !Nav[Goal];
	S = NearestFree(S); Goal = NearestFree(Goal);
	if (S == INDEX_NONE || Goal == INDEX_NONE) return false;
	const FVector2D End = bGoalFree ? To : NavPoint(Goal);
	if (NavLine(From, End) || S == Goal) { Out.Add(End); return true; }

	// A* on 8 neighbours, no corner cutting, octile distance
	const int32 Num = NavN * NavN;
	TArray<float> Gc; Gc.Init(TNumericLimits<float>::Max(), Num);
	TArray<int32> Parent; Parent.Init(INDEX_NONE, Num);
	TArray<uint8> Closed; Closed.Init(0, Num);
	struct FNode { int32 I; float F; };
	TArray<FNode> Open;
	auto Less = [](const FNode& A, const FNode& B) { return A.F < B.F; };
	const int32 GX = Goal % NavN, GY = Goal / NavN;
	auto Hc = [&](int32 I) { const float dx = FMath::Abs(I % NavN - GX), dy = FMath::Abs(I / NavN - GY); return (dx + dy) + (UE_SQRT_2 - 2.f) * FMath::Min(dx, dy); };
	Gc[S] = 0.f;
	Open.HeapPush({ S, Hc(S) }, Less);
	static const int32 DX[8] = { 1, -1, 0, 0, 1, 1, -1, -1 }, DY[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
	int32 Expanded = 0;
	bool bFound = false;
	while (Open.Num() > 0 && Expanded < 250000)
	{
		FNode N; Open.HeapPop(N, Less);
		if (Closed[N.I]) continue;
		Closed[N.I] = 1; ++Expanded;
		if (N.I == Goal) { bFound = true; break; }
		const int32 X = N.I % NavN, Y = N.I / NavN;
		for (int32 k = 0; k < 8; ++k)
		{
			const int32 x = X + DX[k], y = Y + DY[k];
			if (x < 0 || y < 0 || x >= NavN || y >= NavN) continue;
			const int32 J = y * NavN + x;
			if (Nav[J] || Closed[J]) continue;
			if (k >= 4 && (Nav[Y * NavN + x] || Nav[y * NavN + X])) continue;   // no squeezing past a corner
			const float Ng = Gc[N.I] + (k >= 4 ? UE_SQRT_2 : 1.f);
			if (Ng < Gc[J]) { Gc[J] = Ng; Parent[J] = N.I; Open.HeapPush({ J, Ng + Hc(J) }, Less); }
		}
	}
	if (!bFound) return false;

	TArray<FVector2D> Cells;
	for (int32 I = Goal; I != INDEX_NONE; I = Parent[I]) Cells.Add(NavPoint(I));
	Algo::Reverse(Cells);
	Cells[0] = From;
	Cells.Last() = End;
	// straighten: from each corner go to the furthest point still in a straight line
	int32 A = 0;
	while (A < Cells.Num() - 1)
	{
		int32 B = Cells.Num() - 1;
		while (B > A + 1 && !NavLine(Cells[A], Cells[B])) --B;
		Out.Add(Cells[B]);
		A = B;
	}
	return true;
}
