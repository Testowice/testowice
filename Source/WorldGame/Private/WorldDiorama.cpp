#include "WorldDiorama.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "UObject/ConstructorHelpers.h"
#include "Algo/Reverse.h"
#include "PhysicsEngine/BodySetup.h"
#include "Misc/CommandLine.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Texture2D.h"
#include "Misc/Parse.h"

namespace
{
	struct FSpot { FVector2D P; float R; };
	bool Free(const TArray<FSpot>& Used, const FVector2D& P, float R)
	{
		for (const FSpot& S : Used) if (FVector2D::Distance(S.P, P) < S.R + R) return false;
		return true;
	}
	float SStep(float A, float B, float X)
	{
		const float T = FMath::Clamp((X - A) / (B - A), 0.f, 1.f);
		return T * T * (3.f - 2.f * T);
	}
	// kit pieces (order of AWorldDiorama::KitMeshes)
	enum EKit { KWindow, KDoor, KPorch, KFence, KLamp, KBench, KFootbridge, KRailing, KTreeRound, KTreePine, KTreePoplar, KTreeBirch, KBush, KNum };
	const TCHAR* KitNames[KNum] = { TEXT("Window"), TEXT("Door"), TEXT("Porch"), TEXT("Fence"), TEXT("Lamp"), TEXT("Bench"), TEXT("Footbridge"), TEXT("Railing"),
		TEXT("TreeRound"), TEXT("TreePine"), TEXT("TreePoplar"), TEXT("TreeBirch"), TEXT("Bush") };

	/** procedural mesh section being built */
	struct FSection
	{
		TArray<FVector> V; TArray<int32> T; TArray<FVector> N; TArray<FVector2D> UV; TArray<FProcMeshTangent> Tg;
		int32 Add(const FVector& P, const FVector& Nrm)
		{
			N.Add(Nrm); UV.Add(FVector2D(P.X, P.Y) / 400.f);
			// explicit tangent across the normal (the default X tangent breaks on faces that face X)
			const FVector Ref = FMath::Abs(Nrm.Z) < 0.9f ? FVector::UpVector : FVector::ForwardVector;
			Tg.Add(FProcMeshTangent(FVector::CrossProduct(Ref, Nrm).GetSafeNormal(), false));
			return V.Add(P);
		}
		/** triangle drawn facing Nrm (tested in v2.5: drawn front faces have (b-a)x(c-a) AGAINST the normal here) */
		void Tri(int32 A, int32 B, int32 C, const FVector& Nrm)
		{
			if (FVector::DotProduct(FVector::CrossProduct(V[B] - V[A], V[C] - V[A]), Nrm) < 0.f) T.Append({ A, B, C });
			else T.Append({ A, C, B });
		}
		/** flat quad a-b-c-d (in order around it) with its own normal */
		void Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Nrm)
		{
			const int32 a = Add(A, Nrm), b = Add(B, Nrm), c = Add(C, Nrm), d = Add(D, Nrm);
			Tri(a, b, c, Nrm); Tri(a, c, d, Nrm);
		}
	};
}

namespace Tone
{
	// v2.3 (author "dodaj troche odcienia, nic nie widac"): soft greys and light tints on the white clay, multiplied with
	// the clay colour in M_WorldToy (per-instance custom data 0..2), so ground, roads, walls, roofs and trees read apart
	FLinearColor Ground(0.86f, 0.86f, 0.84f);
	FLinearColor Earth(0.70f, 0.66f, 0.60f);      // v2.5 slab sides
	FLinearColor Plinth(0.55f, 0.53f, 0.50f);
	FLinearColor Road(0.62f, 0.62f, 0.63f);
	FLinearColor Pavement(0.84f, 0.83f, 0.81f);   // v2.5
	FLinearColor Wall(1.15f, 1.15f, 1.14f);
	FLinearColor Roof(0.70f, 0.58f, 0.52f);
	FLinearColor Chimney(0.62f, 0.56f, 0.52f);
	FLinearColor Door(0.58f, 0.50f, 0.45f);
	FLinearColor Glass(0.40f, 0.44f, 0.50f);
	FLinearColor Water(0.56f, 0.70f, 0.86f);
	FLinearColor Trunk(0.62f, 0.54f, 0.46f);
	FLinearColor Birch(1.10f, 1.10f, 1.06f);
	FLinearColor Crown(0.74f, 0.88f, 0.70f);
	FLinearColor Pine(0.66f, 0.80f, 0.66f);
	FLinearColor Poplar(0.80f, 0.90f, 0.68f);
	FLinearColor Leaf(0.86f, 0.92f, 0.72f);       // birch leaves
	FLinearColor Bush(0.70f, 0.84f, 0.68f);
	FLinearColor Wood(0.84f, 0.74f, 0.62f);
	FLinearColor Stone(0.80f, 0.78f, 0.74f);
	FLinearColor Rock(0.70f, 0.70f, 0.68f);

	// v2.9.1 (author "kolory?? maja byc biale?"): a bright toy palette by default; -world_clay keeps the white clay.
	// Values multiply the clay (0.82), so a tint of 1.22 is the colour itself.
	bool bColour = true;
	const FLinearColor Walls[] = { {1.18f, 1.08f, 0.88f}, {1.20f, 1.04f, 0.62f}, {0.78f, 0.96f, 1.13f}, {1.17f, 0.85f, 0.82f}, {0.86f, 1.08f, 0.90f}, {1.17f, 1.17f, 1.14f}, {1.20f, 0.92f, 0.66f} };
	const FLinearColor Roofs[] = { {0.92f, 0.38f, 0.26f}, {0.40f, 0.45f, 0.55f}, {0.72f, 0.24f, 0.21f}, {0.56f, 0.38f, 0.28f}, {0.28f, 0.55f, 0.58f} };
	void UseColour()
	{
		Ground = {0.52f, 0.78f, 0.38f}; Earth = {0.70f, 0.52f, 0.36f}; Plinth = {0.62f, 0.60f, 0.58f};
		Road = {0.42f, 0.43f, 0.47f}; Pavement = {0.92f, 0.90f, 0.86f};
		Roof = Roofs[0]; Chimney = {0.74f, 0.40f, 0.31f}; Door = {0.26f, 0.50f, 0.38f}; Glass = {0.42f, 0.56f, 0.72f};
		Water = {0.34f, 0.68f, 1.05f}; Trunk = {0.56f, 0.40f, 0.28f}; Birch = {1.15f, 1.15f, 1.10f};
		Crown = {0.48f, 0.82f, 0.34f}; Pine = {0.26f, 0.56f, 0.32f}; Poplar = {0.64f, 0.88f, 0.32f}; Leaf = {0.76f, 0.98f, 0.40f}; Bush = {0.40f, 0.72f, 0.32f};
		Wood = {0.98f, 0.76f, 0.52f}; Stone = {0.92f, 0.88f, 0.78f}; Rock = {0.72f, 0.70f, 0.66f};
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
	// v2.9.1 town boards (the author's E-17a design, E-18a from it)
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Pl(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Sm(TEXT("/Game/World/Signs/M_Sign.M_Sign"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> Ti(TEXT("/Game/World/Signs/T_Sign_Entry.T_Sign_Entry"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> To(TEXT("/Game/World/Signs/T_Sign_Exit.T_Sign_Exit"));
	PlaneMesh = Pl.Object; SignMat = Sm.Object; SignEntryTex = Ti.Object; SignExitTex = To.Object;

	auto Make = [this](const TCHAR* Name, UStaticMesh* M, bool bCollide = true)
	{
		UInstancedStaticMeshComponent* C = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		C->SetupAttachment(RootComponent);
		C->SetStaticMesh(M);
		C->SetCollisionEnabled(bCollide ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);   // camera ground traces + the physics car (v2.1)
		C->SetCollisionObjectType(ECC_WorldStatic);             // toys probe the ground and sweep against world-static only
		C->SetCollisionResponseToAllChannels(ECR_Block);
		C->NumCustomDataFloats = 4;
		return C;
	};
	Cubes = Make(TEXT("Cubes"), CubeMesh);
	Cylinders = Make(TEXT("Cylinders"), CylinderMesh);
	Cones = Make(TEXT("Cones"), ConeMesh);
	Spheres = Make(TEXT("Spheres"), SphereMesh);
	Prisms = Make(TEXT("Prisms"), PrismMesh);
	PondWater = Make(TEXT("PondWater"), CylinderMesh, false);
	PondWater->SetCastShadow(false);

	for (int32 k = 0; k < KNum; ++k)
	{
		const FString Path = FString::Printf(TEXT("/Game/World/Kit/SM_Kit%s.SM_Kit%s"), KitNames[k], KitNames[k]);
		ConstructorHelpers::FObjectFinder<UStaticMesh> F(*Path);
		KitMeshes.Add(F.Object);
		// windows and doors sit on the walls: no collision of their own (the walls block); v2.6: porches collide (they break)
		const bool bCollide = k != KWindow && k != KDoor;
		Kit.Add(Make(*FString::Printf(TEXT("Kit%s"), KitNames[k]), F.Object, bCollide));
	}

	Land = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Land"));
	Land->SetupAttachment(RootComponent);
	Land->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	for (int32 c = 0; c < 64; ++c)   // v2.7: 8 x 8 collision pieces (1 km map)
	{
		UProceduralMeshComponent* L = CreateDefaultSubobject<UProceduralMeshComponent>(*FString::Printf(TEXT("LandCol%d"), c));
		L->SetupAttachment(RootComponent);
		L->bUseComplexAsSimpleCollision = true;
		L->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		L->SetCollisionObjectType(ECC_WorldStatic);
		L->SetCollisionResponseToAllChannels(ECR_Block);
		L->SetVisibility(false);
		L->SetCastShadow(false);
		LandCol.Add(L);
	}

	Water = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Water"));
	Water->SetupAttachment(RootComponent);
	Water->SetStaticMesh(CubeMesh);
	Water->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Water->SetCastShadow(false);
}

void AWorldDiorama::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Build();
}

void AWorldDiorama::BeginPlay()
{
	Super::BeginPlay();
	// the cooked game does not run construction for actors loaded with the map: build again here
	Build();
}

UMaterialInstanceDynamic* AWorldDiorama::MakeMat(const FLinearColor& T, float Rough)
{
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(ToyMaterial ? ToyMaterial.Get() : UMaterial::GetDefaultMaterial(MD_Surface), this);
	M->SetVectorParameterValue(TEXT("Color"), FLinearColor(Clay.R * T.R, Clay.G * T.G, Clay.B * T.B, 1.f));
	M->SetScalarParameterValue(TEXT("Roughness"), Rough >= 0.f ? Rough : ClayRoughness);
	Mats.Add(M);
	return M;
}

void AWorldDiorama::Put(UInstancedStaticMeshComponent* C, const FVector& Pos, const FQuat& Rot, const FVector& ScaleM, const FLinearColor& T, float Glow)
{
	if (!C || !C->GetStaticMesh()) return;
	const int32 I = C->AddInstance(FTransform(Rot, Pos, ScaleM), false);
	if (C->NumCustomDataFloats >= 4) C->SetCustomData(I, { T.R, T.G, T.B, Glow }, false);
}

void AWorldDiorama::SetNight(float N)
{
	Night = FMath::Clamp(N, 0.f, 1.f);
	if (GlassMat) GlassMat->SetScalarParameterValue(TEXT("NightGlow"), Night * WindowGlow);
	if (LampMat) LampMat->SetScalarParameterValue(TEXT("NightGlow"), Night * LampGlow);
}

// ---------------------------------------------------------------- land shape (v2.5)

float AWorldDiorama::HillsL(float X, float Y) const
{
	// soft rolling land, low in the middle of the town, higher toward the slab edges, plus a few round hills
	const float N = 0.45f * FMath::Sin(X / 5200.f + Ph[0]) * FMath::Sin(Y / 4300.f + Ph[1]) + 0.35f * FMath::Sin((X + Y) / 3100.f + Ph[2]) + 0.20f * FMath::Sin((X - 2.f * Y) / 2300.f + Ph[3]);
	const float Edge = FMath::Max(FMath::Abs(X), FMath::Abs(Y)) / (Size * 0.5f);
	float H = (N * 0.5f + 0.5f) * FMath::Lerp(120.f, 650.f, SStep(0.3f, 0.95f, Edge));
	for (const FHill& G : Hills) H += G.A * FMath::Exp(-FVector2D::DistSquared(FVector2D(X, Y), G.C) / (G.S * G.S));
	return H;
}

float AWorldDiorama::RiverDistL(float X, float Y) const
{
	const float D = X - (RiverX0 + RiverA * FMath::Sin(Y * RiverK + RiverPh));
	const float Slope = RiverA * RiverK * FMath::Cos(Y * RiverK + RiverPh);
	return FMath::Abs(D) / FMath::Sqrt(1.f + Slope * Slope);
}

float AWorldDiorama::NatL(float X, float Y) const
{
	// the river runs in a flat valley at height 0 (hills are all >= 0)
	return HillsL(X, Y) * SStep(900.f, 3500.f, RiverDistL(X, Y));
}

float AWorldDiorama::HumpL(float X, float Y) const
{
	// roads rise over the river (humped bridge)
	const float D = RiverDistL(X, Y);
	return D < 1600.f ? 130.f * 0.5f * (1.f + FMath::Cos(PI * D / 1600.f)) : 0.f;
}

float AWorldDiorama::ProfX(int32 J, float X) const
{
	const float Yr = RoadsAlongX[J];
	float P = NatL(X, Yr);
	int32 Bi = INDEX_NONE; float Bd = TNumericLimits<float>::Max();
	for (int32 i = 0; i < RoadsAlongY.Num(); ++i) { const float D = FMath::Abs(X - RoadsAlongY[i]); if (D < Bd) { Bd = D; Bi = i; } }
	// flat at junctions: both crossing roads have the same height there
	if (Bi != INDEX_NONE) P = FMath::Lerp(P, NodeH[Bi + J * RoadsAlongY.Num()], 1.f - SStep(RoadWidth * 0.5f + 300.f, RoadWidth * 0.5f + 1500.f, Bd));
	return P + HumpL(X, Yr);
}

float AWorldDiorama::ProfY(int32 I, float Y) const
{
	const float Xr = RoadsAlongY[I];
	float P = NatL(Xr, Y);
	int32 Bj = INDEX_NONE; float Bd = TNumericLimits<float>::Max();
	for (int32 j = 0; j < RoadsAlongX.Num(); ++j) { const float D = FMath::Abs(Y - RoadsAlongX[j]); if (D < Bd) { Bd = D; Bj = j; } }
	if (Bj != INDEX_NONE) P = FMath::Lerp(P, NodeH[I + Bj * RoadsAlongY.Num()], 1.f - SStep(RoadWidth * 0.5f + 300.f, RoadWidth * 0.5f + 1500.f, Bd));
	return P + HumpL(Xr, Y);
}

float AWorldDiorama::ProfileL(float X, float Y, bool bPonds) const
{
	float H = NatL(X, Y);
	// roads: the land is flattened across each road (its centre line height), blended out beyond the pavements
	float BestW = 0.f, BestP = 0.f;
	const float A = RoadWidth * 0.5f + PavementWidth + 60.f, B = A + 900.f;
	for (int32 j = 0; j < RoadsAlongX.Num(); ++j)
	{
		const float W = 1.f - SStep(A, B, FMath::Abs(Y - RoadsAlongX[j]));
		if (W > BestW + 1e-4f) { BestW = W; BestP = ProfX(j, X); }
	}
	for (int32 i = 0; i < RoadsAlongY.Num(); ++i)
	{
		const float W = 1.f - SStep(A, B, FMath::Abs(X - RoadsAlongY[i]));
		if (W > BestW + 1e-4f) { BestW = W; BestP = ProfY(i, Y); }
	}
	if (BestW > 0.f) H = FMath::Lerp(H, BestP, BestW);
	if (bPonds)
		for (const FPond& P : PondList)
		{
			const float D = FVector2D(X - P.C.X, (Y - P.C.Y) / P.Sq).Size();
			const float W = 1.f - SStep(P.R * 1.2f, P.R * 1.2f + 900.f, D);
			if (W > 0.f) H = FMath::Lerp(H, P.Level, W);
		}
	return H;
}

float AWorldDiorama::CarveL(float X, float Y) const
{
	float C = 160.f * (1.f - SStep(450.f, 800.f, RiverDistL(X, Y)));
	for (const FPond& P : PondList)
	{
		const float D = FVector2D(X - P.C.X, (Y - P.C.Y) / P.Sq).Size();
		C = FMath::Max(C, 130.f * (1.f - SStep(P.R * 0.55f, P.R * 1.15f, D)));
	}
	return C;
}

bool AWorldDiorama::IsWaterL(float X, float Y) const
{
	if (RiverDistL(X, Y) < 650.f) return true;
	for (const FPond& P : PondList) if (FVector2D(X - P.C.X, (Y - P.C.Y) / P.Sq).Size() < P.R * 0.95f) return true;
	return false;
}

float AWorldDiorama::TerrainZ(const FVector2D& P) const
{
	const FVector O = GetActorLocation();
	return O.Z + TerrainL(P.X - O.X, P.Y - O.Y);
}

float AWorldDiorama::SurfaceZ(const FVector2D& P) const
{
	const FVector O = GetActorLocation();
	const float X = P.X - O.X, Y = P.Y - O.Y;
	const float Hw = RoadWidth * 0.5f, H = Size * 0.5f - RoadEndInset;
	if (FMath::Abs(X) < H && FMath::Abs(Y) < H)
	{
		for (int32 j = 0; j < RoadsAlongX.Num(); ++j)
		{
			const float D = FMath::Abs(Y - RoadsAlongX[j]);
			if (D < Hw) return O.Z + ProfX(j, X) + 4.f;
			if (D < Hw + PavementWidth) return O.Z + ProfX(j, X) + 16.f;
		}
		for (int32 i = 0; i < RoadsAlongY.Num(); ++i)
		{
			const float D = FMath::Abs(X - RoadsAlongY[i]);
			if (D < Hw) return O.Z + ProfY(i, Y) + 4.f;
			if (D < Hw + PavementWidth) return O.Z + ProfY(i, Y) + 16.f;
		}
	}
	return O.Z + TerrainL(X, Y);
}

bool AWorldDiorama::IsWater(const FVector2D& P) const
{
	const FVector O = GetActorLocation();
	const float X = P.X - O.X, Y = P.Y - O.Y;
	const float Hw = RoadWidth * 0.5f + PavementWidth;
	for (float Yr : RoadsAlongX) if (FMath::Abs(Y - Yr) < Hw) return false;   // bridge
	for (const FFoot& F : Footbridges)
	{
		const FVector2D L = (FVector2D(X, Y) - F.C).GetRotated(-F.Yaw);
		if (FMath::Abs(L.X) < 860.f && FMath::Abs(L.Y) < 110.f) return false;
	}
	return IsWaterL(X, Y);
}

float AWorldDiorama::RiverXAt(float Y) const
{
	const FVector O = GetActorLocation();
	return O.X + RiverX0 + RiverA * FMath::Sin((Y - O.Y) * RiverK + RiverPh);
}

float AWorldDiorama::RiverDist(const FVector2D& P) const
{
	const FVector O = GetActorLocation();
	return RiverDistL(P.X - O.X, P.Y - O.Y);
}

void AWorldDiorama::BuildLand()
{
	Land->ClearAllMeshSections();
	// collision: one big trimesh (all sections of one component) silently fails to cook past ~65k triangles (v2.5 test:
	// 80k land triangles = no hits, 800 = fine), so the triangles also go into LandColN hidden components by area
	const int32 CN = FMath::Max(1, FMath::FloorToInt(FMath::Sqrt(float(LandCol.Num()))));   // 8 x 8 since v2.7
	TArray<TArray<FVector>> CV; TArray<TArray<int32>> CT; TArray<TMap<FIntVector, int32>> CW;
	CW.SetNum(CN * CN);
	CV.SetNum(CN * CN); CT.SetNum(CN * CN);
	auto Emit = [&](int32 K, const FSection& S)
	{
		Land->CreateMeshSection(K, S.V, S.T, S.N, S.UV, TArray<FColor>(), S.Tg, false);
		for (int32 i = 0; i + 2 < S.T.Num(); i += 3)
		{
			const FVector C = (S.V[S.T[i]] + S.V[S.T[i + 1]] + S.V[S.T[i + 2]]) / 3.f;
			const int32 cx = FMath::Clamp(FMath::FloorToInt((C.X / Size + 0.5f) * CN), 0, CN - 1), cy = FMath::Clamp(FMath::FloorToInt((C.Y / Size + 0.5f) * CN), 0, CN - 1);
			TArray<FVector>& V = CV[cy * CN + cx]; TArray<int32>& T = CT[cy * CN + cx];
			TMap<FIntVector, int32>& Wm = CW[cy * CN + cx];
			for (int32 k = 0; k < 3; ++k)
			{
				// shared vertices (welded to 1 cm)
				const FVector& P = S.V[S.T[i + k]];
				const FIntVector Key(FMath::RoundToInt(P.X), FMath::RoundToInt(P.Y), FMath::RoundToInt(P.Z));
				if (const int32* Found = Wm.Find(Key)) T.Add(*Found); else T.Add(Wm.Add(Key, V.Add(P)));
			}
		}
	};
	const float H = Size * 0.5f;
	const int32 N = FMath::Max(8, FMath::RoundToInt(Size / LandCell));
	const float Step = Size / N;
	const float Bottom = -Thickness + 120.f;   // the plinth step covers the rest

	// 0: land top (smooth normals from the height function)
	{
		FSection S;
		const float E = Step * 0.5f;
		for (int32 y = 0; y <= N; ++y)
			for (int32 x = 0; x <= N; ++x)
			{
				const float X = -H + x * Step, Y = -H + y * Step;
				const FVector Nrm = FVector(-(TerrainL(X + E, Y) - TerrainL(X - E, Y)) / (2.f * E), -(TerrainL(X, Y + E) - TerrainL(X, Y - E)) / (2.f * E), 1.f).GetSafeNormal();
				S.Add(FVector(X, Y, TerrainL(X, Y)), Nrm);
			}
		for (int32 y = 0; y < N; ++y)
			for (int32 x = 0; x < N; ++x)
			{
				const int32 a = y * (N + 1) + x, b = a + 1, c = a + N + 2, d = a + N + 1;
				S.Tri(a, b, c, FVector::UpVector); S.Tri(a, c, d, FVector::UpVector);
			}
		Emit(0, S);
	}
	// 1: the slab's cut sides (earth), following the land's edge
	{
		FSection S;
		auto Side = [&](const FVector2D& From, const FVector2D& To, const FVector& Out)
		{
			for (int32 i = 0; i < N; ++i)
			{
				const FVector2D A = FMath::Lerp(From, To, float(i) / N), B = FMath::Lerp(From, To, float(i + 1) / N);
				S.Quad(FVector(A, TerrainL(A.X, A.Y)), FVector(B, TerrainL(B.X, B.Y)), FVector(B, Bottom), FVector(A, Bottom), Out);
			}
		};
		Side(FVector2D(-H, -H), FVector2D(H, -H), FVector(0, -1, 0));
		Side(FVector2D(H, -H), FVector2D(H, H), FVector(1, 0, 0));
		Side(FVector2D(H, H), FVector2D(-H, H), FVector(0, 1, 0));
		Side(FVector2D(-H, H), FVector2D(-H, -H), FVector(-1, 0, 0));
		Emit(1, S);
	}
	// 2: roads, 3: pavements: thick strips following the road's centre-line height (flat across), with
	// sides and a bottom so they read as bridge decks over the river
	{
		FSection Rd, Pv;
		const float Hw = RoadWidth * 0.5f, End = H - RoadEndInset;
		// strip along an axis: Along = 0 (X) / 1 (Y); lateral from L0 to L1; along from A to B; top = Prof(t) + Lift
		auto Strip = [&](FSection& S, int32 Along, float L0, float L1, float A, float B, TFunctionRef<float(float)> Prof, float Lift, float Depth)
		{
			if (B - A < 1.f) return;
			auto P = [&](float T, float L, float Z) { return Along == 0 ? FVector(T, L, Z) : FVector(L, T, Z); };
			const FVector Lat = Along == 0 ? FVector(0, 1, 0) : FVector(1, 0, 0), Lon = Along == 0 ? FVector(1, 0, 0) : FVector(0, 1, 0);
			TArray<float> Ts;
			for (float T = A; T < B; T += 150.f) Ts.Add(T);
			Ts.Add(B);
			for (int32 k = 0; k + 1 < Ts.Num(); ++k)
			{
				const float T0 = Ts[k], T1 = Ts[k + 1];
				const float Z0 = Prof(T0) + Lift, Z1 = Prof(T1) + Lift;
				const FVector Up = FVector::CrossProduct(Lon * (T1 - T0) + FVector(0, 0, Z1 - Z0), Lat).GetSafeNormal() * (Along == 0 ? -1.f : 1.f);
				S.Quad(P(T0, L0, Z0), P(T1, L0, Z1), P(T1, L1, Z1), P(T0, L1, Z0), Up.Z > 0 ? Up : -Up);
				S.Quad(P(T0, L0, Z0), P(T1, L0, Z1), P(T1, L0, Z1 - Depth), P(T0, L0, Z0 - Depth), -Lat);
				S.Quad(P(T0, L1, Z0), P(T1, L1, Z1), P(T1, L1, Z1 - Depth), P(T0, L1, Z0 - Depth), Lat);
				S.Quad(P(T0, L0, Z0 - Depth), P(T1, L0, Z1 - Depth), P(T1, L1, Z1 - Depth), P(T0, L1, Z0 - Depth), FVector::DownVector);
			}
			const float ZA = Prof(A) + Lift, ZB = Prof(B) + Lift;
			S.Quad(P(A, L0, ZA), P(A, L1, ZA), P(A, L1, ZA - Depth), P(A, L0, ZA - Depth), -Lon);
			S.Quad(P(B, L0, ZB), P(B, L1, ZB), P(B, L1, ZB - Depth), P(B, L0, ZB - Depth), Lon);
		};
		// cut [A, B] by gaps around Cuts (half width G each) and run F on the pieces
		auto Pieces = [&](float A, float B, const TArray<float>& Cuts, float G, TFunctionRef<void(float, float)> F)
		{
			TArray<float> C = Cuts; C.Sort();
			float From = A;
			for (float X : C)
			{
				if (X - G > From) F(From, FMath::Min(X - G, B));
				From = FMath::Max(From, X + G);
			}
			if (From < B) F(From, B);
		};
		for (int32 j = 0; j < RoadsAlongX.Num(); ++j)
		{
			const float Yr = RoadsAlongX[j];
			auto Prof = [this, j](float T) { return ProfX(j, T); };
			Strip(Rd, 0, Yr - Hw, Yr + Hw, -End, End, Prof, 4.f, 45.f);   // runs through the junctions
			for (int32 s = -1; s <= 1; s += 2)
				Pieces(-End, End, RoadsAlongY, Hw, [&](float A, float B) { Strip(Pv, 0, s < 0 ? Yr - Hw - PavementWidth : Yr + Hw, s < 0 ? Yr - Hw : Yr + Hw + PavementWidth, A, B, Prof, 16.f, 50.f); });
		}
		for (int32 i = 0; i < RoadsAlongY.Num(); ++i)
		{
			const float Xr = RoadsAlongY[i];
			auto Prof = [this, i](float T) { return ProfY(i, T); };
			Pieces(-End, End, RoadsAlongX, Hw, [&](float A, float B) { Strip(Rd, 1, Xr - Hw, Xr + Hw, A, B, Prof, 4.f, 45.f); });
			for (int32 s = -1; s <= 1; s += 2)
				Pieces(-End, End, RoadsAlongX, Hw + PavementWidth, [&](float A, float B) { Strip(Pv, 1, s < 0 ? Xr - Hw - PavementWidth : Xr + Hw, s < 0 ? Xr - Hw : Xr + Hw + PavementWidth, A, B, Prof, 16.f, 50.f); });
		}
		Emit(2, Rd);
		Emit(3, Pv);
	}
	for (int32 c = 0; c < LandCol.Num() && c < CV.Num(); ++c)
	{
		LandCol[c]->ClearAllMeshSections();
		LandCol[c]->CreateMeshSection(0, CV[c], CT[c], TArray<FVector>(), TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), true);
	}
	Land->SetMaterial(0, MakeMat(Tone::Ground));
	Land->SetMaterial(1, MakeMat(Tone::Earth));
	Land->SetMaterial(2, MakeMat(Tone::Road));
	Land->SetMaterial(3, MakeMat(Tone::Pavement));
}

// ---------------------------------------------------------------- houses

void AWorldDiorama::House(const FVector2D& P, float Yaw, float W, float D, float Wh, float Pitch, FRandomStream& R)
{
	// walls: W along local X (ridge direction), D across; local -Y faces the road
	const FQuat Q = FRotator(0, Yaw, 0).Quaternion();
	const FVector X = Q.GetAxisX(), Y = Q.GetAxisY();
	// floor above the highest corner; a plinth down to below the lowest
	float Lo = TNumericLimits<float>::Max(), Hi = -Lo;
	for (int32 sx = -1; sx <= 1; ++sx)
		for (int32 sy = -1; sy <= 1; ++sy)
		{
			const FVector2D C2 = P + FVector2D(X * sx * (W * 0.5f + 40.f) + Y * sy * (D * 0.5f + 40.f));
			const float Z = TerrainL(C2.X, C2.Y);
			Lo = FMath::Min(Lo, Z); Hi = FMath::Max(Hi, Z);
		}
	const float Floor = Hi + 40.f;
	const FVector C(P.X, P.Y, Floor);
	FRandomStream Hc(int32(P.X * 7.f + P.Y * 13.f));   // v2.9.1 colours from the place, not from R (same layout)
	const FLinearColor WallT = Tone::bColour ? Tone::Walls[Hc.RandRange(0, UE_ARRAY_COUNT(Tone::Walls) - 1)] : Tone::Wall;
	const FLinearColor RoofT = Tone::bColour ? Tone::Roofs[Hc.RandRange(0, UE_ARRAY_COUNT(Tone::Roofs) - 1)] : Tone::Roof;
	Put(Cubes, FVector(P.X, P.Y, (Floor + Lo - 40.f) * 0.5f), Q, FVector((W + 24.f) / 100.f, (D + 24.f) / 100.f, (Floor - Lo + 40.f) / 100.f), Tone::Plinth);
	Put(Cubes, C + FVector(0, 0, Wh * 0.5f), Q, FVector(W, D, Wh) / 100.f, WallT);
	Obstacles.Add({ P, FVector2D(W * 0.5f, D * 0.5f), Yaw, false, 0 });

	// gable: the unit prism scaled to the house (any pitch)
	const float Half = D * 0.5f;
	if (!PrismMesh || !Prisms) Pitch = 45.f;
	const float RidgeH = Half * FMath::Tan(FMath::DegreesToRadians(Pitch));
	if (PrismMesh && Prisms)
		Put(Prisms, C + FVector(0, 0, Wh), Q, FVector(W / 100.f, D / 100.f, RidgeH / 100.f), WallT);
	else
		Put(Cubes, C + FVector(0, 0, Wh), Q * FRotator(0, 0, 45).Quaternion(), FVector(W / 100.f, Half * UE_SQRT_2 / 100.f, Half * UE_SQRT_2 / 100.f), WallT);
	const float Over = 45.f, T = 14.f;
	const float Slope = FMath::Sqrt(Half * Half + RidgeH * RidgeH);
	for (int32 s = -1; s <= 1; s += 2)
	{
		const FVector UpSlope = (-s * Y * Half + FVector::UpVector * RidgeH).GetSafeNormal();
		const FVector Normal = (s * Y * RidgeH + FVector::UpVector * Half).GetSafeNormal();
		const FQuat Tilt = FRotationMatrix::MakeFromXY(X, UpSlope).ToQuat();
		const FVector Mid = C + Y * (s * Half * 0.5f) + FVector(0, 0, Wh + RidgeH * 0.5f);
		Put(Cubes, Mid + Normal * (T * 0.5f) - UpSlope * (Over * 0.5f), Tilt, FVector((W + 2 * Over) / 100.f, (Slope + Over) / 100.f, T / 100.f), RoofT);
	}
	Put(Cubes, C + X * (W * 0.28f) + Y * (Half * 0.35f) + FVector(0, 0, Wh + RidgeH * 0.75f), Q, FVector(0.6f, 0.6f, RidgeH / 100.f * 0.9f + 0.6f), Tone::Chimney);

	// v2.5: door, windows (recessed, sill and lintel), porch, front fence
	UInstancedStaticMeshComponent* KWin = Kit[KWindow];
	const FQuat Front = (FRotator(0, Yaw - 90.f, 0)).Quaternion();     // kit +X = local -Y (toward the road)
	const FQuat Back = (FRotator(0, Yaw + 90.f, 0)).Quaternion();
	const FQuat EndPos = Q, EndNeg = (FRotator(0, Yaw + 180.f, 0)).Quaternion();
	const float DoorX = FMath::Clamp(R.FRandRange(-0.25f, 0.25f) * W, -W * 0.5f + 110.f, W * 0.5f - 110.f);
	Put(Kit[KDoor], C - Y * Half + X * DoorX, Front, FVector(1.f));
	const bool bTwo = Wh >= 520.f;
	const float Lit = 0.55f;
	auto Row = [&](const FVector& Base, const FVector& Along, float Len, const FQuat& Face, bool bAvoidDoor, float SillZ)
	{
		const int32 Num = FMath::Clamp(FMath::FloorToInt((Len - 80.f) / 210.f), 1, 5);
		for (int32 k = 0; k < Num; ++k)
		{
			const float A = (k + 0.5f) / Num * Len - Len * 0.5f;
			if (bAvoidDoor && FMath::Abs(A - DoorX) < 135.f) continue;
			Put(KWin, Base + Along * A + FVector(0, 0, SillZ), Face, FVector(1.f), FLinearColor::White, R.FRand() < Lit ? 1.f : 0.f);
		}
	};
	for (int32 f = 0; f < (bTwo ? 2 : 1); ++f)
	{
		const float Sill = 95.f + f * 255.f;
		Row(C - Y * Half, X, W, Front, f == 0, Sill);
		Row(C + Y * Half, X, W, Back, false, Sill);
		if (D >= 600.f)
		{
			Put(KWin, C + X * (W * 0.5f) + FVector(0, 0, Sill), EndPos, FVector(1.f), FLinearColor::White, R.FRand() < Lit ? 1.f : 0.f);
			Put(KWin, C - X * (W * 0.5f) + FVector(0, 0, Sill), EndNeg, FVector(1.f), FLinearColor::White, R.FRand() < Lit ? 1.f : 0.f);
		}
	}
	if (R.FRand() < 0.4f) Put(Kit[KPorch], C - Y * Half + X * DoorX, Front, FVector(1.f));
	if (R.FRand() < 0.6f)
	{
		// front fence along the garden edge (just behind the pavement), with a gap for the gate in front of the door
		const float FY = Half + 115.f;
		const float From = -W * 0.5f - 100.f, To = W * 0.5f + 100.f;
		const FQuat FenceQ = (FRotator(0, Yaw + 90.f, 0)).Quaternion();   // kit fence runs along its Y: turn it to local X
		for (float A = From; A + 1.f < To; A += 200.f)
		{
			const float Len = FMath::Min(200.f, To - A), Mid = A + Len * 0.5f;
			if (FMath::Abs(Mid - DoorX) < 110.f) continue;   // gate
			const FVector2D At = P + FVector2D(X * Mid - Y * FY);
			Put(Kit[KFence], FVector(At, TerrainL(At.X, At.Y) - 3.f), FenceQ, FVector(1.f, Len / 200.f, 1.f));
			Obstacles.Add({ At, FVector2D(Len * 0.5f, 6.f), Yaw, false, 4 });
		}
	}
}

// ---------------------------------------------------------------- build

void AWorldDiorama::Build()
{
	Tone::bColour = !FParse::Param(FCommandLine::Get(), TEXT("world_clay"));
	if (Tone::bColour) Tone::UseColour();
	TArray<UInstancedStaticMeshComponent*> All = { Cubes.Get(), Cylinders.Get(), Cones.Get(), Spheres.Get(), Prisms.Get(), PondWater.Get() };
	for (UInstancedStaticMeshComponent* K : Kit) All.Add(K);
	for (UInstancedStaticMeshComponent* C : All) if (C) { C->ClearInstances(); C->SetNumCustomDataFloats(4); }
	Obstacles.Reset(); LampHeads.Reset(); Footbridges.Reset(); PondList.Reset(); Hills.Reset(); Mats.Reset();
	Nav.Reset(); NavRadius = -1.f;
	if (!CubeMesh || !CylinderMesh || !ConeMesh || !SphereMesh || !Land) return;

	ClayMat = MakeMat(FLinearColor::White);
	for (UInstancedStaticMeshComponent* C : { Cubes.Get(), Cylinders.Get(), Cones.Get(), Spheres.Get() }) C->SetMaterial(0, ClayMat);
	if (Prisms) { if (PrismMesh && Prisms->GetStaticMesh() != PrismMesh) Prisms->SetStaticMesh(PrismMesh); Prisms->SetMaterial(0, ClayMat); }
	UMaterialInstanceDynamic* WaterMat = MakeMat(Tone::Water, 0.12f);
	PondWater->SetMaterial(0, WaterMat);
	Water->SetMaterial(0, WaterMat);
	// glass and lamps glow at night (custom data 3 picks which instances); see SetNight
	GlassMat = MakeMat(Tone::Glass, 0.15f);
	GlassMat->SetVectorParameterValue(TEXT("EmissiveColor"), FLinearColor(1.0f, 0.72f, 0.38f));
	LampMat = MakeMat(FLinearColor(1.1f, 1.1f, 1.05f), 0.3f);
	LampMat->SetVectorParameterValue(TEXT("EmissiveColor"), FLinearColor(1.0f, 0.82f, 0.55f));
	UMaterialInstanceDynamic* DoorMat = MakeMat(Tone::Door);
	UMaterialInstanceDynamic* RoofMat = MakeMat(Tone::Roof);
	UMaterialInstanceDynamic* WoodMat = MakeMat(Tone::Wood);
	UMaterialInstanceDynamic* TrunkMat = MakeMat(Tone::Trunk);
	UMaterialInstanceDynamic* BirchMat = MakeMat(Tone::Birch);
	const FLinearColor Crowns[KNum] = { {}, {}, {}, {}, {}, {}, {}, {}, Tone::Crown, Tone::Pine, Tone::Poplar, Tone::Leaf, Tone::Bush };
	for (int32 k = 0; k < Kit.Num(); ++k)
	{
		UInstancedStaticMeshComponent* C = Kit[k];
		if (!C) continue;
		if (KitMeshes.IsValidIndex(k) && KitMeshes[k] && C->GetStaticMesh() != KitMeshes[k]) C->SetStaticMesh(KitMeshes[k]);
		UMaterialInstanceDynamic* CrownMat = k >= KTreeRound ? MakeMat(Crowns[k]) : nullptr;
		const TArray<FName> Slots = C->GetMaterialSlotNames();
		for (int32 s = 0; s < C->GetNumMaterials(); ++s)
		{
			const FString Nm = Slots.IsValidIndex(s) ? Slots[s].ToString() : FString();
			UMaterialInstanceDynamic* M = ClayMat;
			if (Nm.Contains(TEXT("Glass"))) M = k == KLamp ? LampMat : GlassMat;
			else if (Nm.Contains(TEXT("Door"))) M = DoorMat;
			else if (Nm.Contains(TEXT("Roof"))) M = RoofMat;
			else if (Nm.Contains(TEXT("Wood"))) M = WoodMat;
			else if (Nm.Contains(TEXT("Trunk"))) M = k == KTreeBirch ? BirchMat : TrunkMat;
			else if (Nm.Contains(TEXT("Crown"))) M = CrownMat;
			C->SetMaterial(s, M);
		}
	}

	FRandomStream R(Seed);
	const float H = Size * 0.5f;
	const float S = Size / 100.f;   // basic shapes are 1 m
	const FQuat I = FQuat::Identity;
	const float RoadW = RoadWidth, Hw = RoadW * 0.5f;

	// road grid, slightly off a regular spacing
	TArray<float> RoadsX, RoadsY;   // RoadsX: roads running along X at these Y; RoadsY: along Y at these X
	for (float V = -H + RoadSpacing * 0.6f; V < H - RoadSpacing * 0.4f; V += RoadSpacing)
	{
		RoadsX.Add(V + R.FRandRange(-600, 600));
		RoadsY.Add(V + R.FRandRange(-600, 600));
	}
	RoadsAlongX = RoadsX; RoadsAlongY = RoadsY;

	// land: phases, round hills away from the middle, the river along Y in a gap between two Y-roads (not the
	// middle one, where the car starts)
	for (float& P : Ph) P = R.FRandRange(0.f, 2.f * PI);
	const float AreaK = FMath::Square(Size / 30000.f);   // v2.7: counts that grew with the map (1 on the old 300 m map)
	const float LenK = Size / 30000.f;
	for (int32 i = 0; i < FMath::RoundToInt(4 * AreaK); ++i)
	{
		FVector2D C(R.FRandRange(-H * 0.85f, H * 0.85f), R.FRandRange(-H * 0.85f, H * 0.85f));
		if (C.Size() < 7000.f) C = C.GetSafeNormal() * 9000.f;
		// v2.7: away from the middle some big hills too (the town centre stays gentle)
		const bool bBig = C.Size() > 25000.f && R.FRand() < 0.35f;
		Hills.Add({ C, float(bBig ? R.FRandRange(1300.f, 2400.f) : R.FRandRange(500.f, 1000.f)), float(bBig ? R.FRandRange(5000.f, 8500.f) : R.FRandRange(2500.f, 4000.f)) });
	}
	{
		TArray<float> Xs = RoadsY; Xs.Sort();
		int32 Mid = 0;
		for (int32 i = 1; i < Xs.Num(); ++i) if (FMath::Abs(Xs[i]) < FMath::Abs(Xs[Mid])) Mid = i;
		// gaps between consecutive roads; skip the two gaps beside the middle road
		TArray<int32> Gaps;
		for (int32 g = 0; g + 1 < Xs.Num(); ++g) if (g != Mid && g != Mid - 1) Gaps.Add(g);
		const int32 G = Gaps.Num() > 0 ? Gaps[R.RandRange(0, Gaps.Num() - 1)] : 0;
		RiverX0 = Xs.Num() > 1 ? (Xs[G] + Xs[G + 1]) * 0.5f : 0.f;
		RiverA = 700.f;
		RiverK = 2.f * PI / R.FRandRange(9000.f, 13000.f);
		RiverPh = R.FRandRange(0.f, 2.f * PI);
	}
	NodeH.SetNum(RoadsY.Num() * RoadsX.Num());
	for (int32 j = 0; j < RoadsX.Num(); ++j)
		for (int32 i = 0; i < RoadsY.Num(); ++i) NodeH[i + j * RoadsY.Num()] = NatL(RoadsY[i], RoadsX[j]);

	auto RoadDist = [&](const FVector2D& P)
	{
		float D = TNumericLimits<float>::Max();
		for (float Y : RoadsX) D = FMath::Min(D, FMath::Abs(P.Y - Y));
		for (float X : RoadsY) D = FMath::Min(D, FMath::Abs(P.X - X));
		return D;
	};
	auto OnRoad = [&](const FVector2D& P, float Rad)
	{
		return RoadDist(P) < Hw + PavementWidth + Rad || FMath::Abs(P.X) > H - Rad - 100 || FMath::Abs(P.Y) > H - Rad - 100;
	};

	TArray<FSpot> Used;
	// ponds: bowls in a flattened patch, water disc a little below the rim
	for (int32 i = 0, Tries = 0; i < Ponds && Tries < 300; ++Tries)
	{
		const float Rad = R.FRandRange(900, 1500);
		const FVector2D P(R.FRandRange(-H, H), R.FRandRange(-H, H));
		if (OnRoad(P, Rad * 1.3f + 900) || !Free(Used, P, Rad + 300) || RiverDistL(P.X, P.Y) < Rad * 1.3f + 3000.f) continue;
		const float Sq = R.FRandRange(0.65f, 1.0f);
		PondList.Add({ P, Rad, Sq, ProfileL(P.X, P.Y, false) });
		Put(PondWater, FVector(P.X, P.Y, PondList.Last().Level - 45.f), I, FVector(Rad * 1.2f / 50.f, Rad * 1.2f * Sq / 50.f, 0.2f), FLinearColor::White);
		Obstacles.Add({ P, FVector2D(Rad * 0.95f, Rad * 0.95f * Sq), 0.f, false, 3 });
		Used.Add({ P, Rad * 1.2f + 150 });
		++i;
	}

	BuildLand();
	// slab plinth step and the river water (a box whose top is the water level; the land is above it except in the river)
	Put(Cubes, FVector(0, 0, -Thickness + 60), I, FVector(S + 1.2f, S + 1.2f, 1.2f), Tone::Plinth);
	{
		const float W2 = RiverA + 1400.f, WL = -70.f;   // local water level
		Water->SetRelativeLocation(FVector(RiverX0, 0, (WL - 260.f) * 0.5f));
		Water->SetRelativeScale3D(FVector(W2 * 2.f / 100.f, (Size - 4.f) / 100.f, (WL + 260.f) / 100.f));
		WaterZ = GetActorLocation().Z + WL;
	}

	// bridges where the X-roads cross the river: stone parapets on the pavement edges, piers on the banks
	for (int32 j = 0; j < RoadsX.Num(); ++j)
	{
		const float Yr = RoadsX[j];
		const float Xc = RiverX0 + RiverA * FMath::Sin(Yr * RiverK + RiverPh);
		for (int32 s = -1; s <= 1; s += 2)
		{
			const float Py = Yr + s * (Hw + PavementWidth - 19.f);
			for (float Xa = Xc - 1100.f; Xa < Xc + 1100.f; Xa += 200.f)
			{
				const float Xm = Xa + 100.f;
				const float Z0 = ProfX(j, Xa), Z1 = ProfX(j, Xa + 200.f);
				const float PitchDeg = FMath::RadiansToDegrees(FMath::Atan2(Z1 - Z0, 200.f));
				Put(Kit[KRailing], FVector(Xm, Py, (Z0 + Z1) * 0.5f + 12.f), FRotator(PitchDeg, 0, 0).Quaternion(), FVector(1.f), Tone::Stone);
				Obstacles.Add({ FVector2D(Xm, Py), FVector2D(100.f, 18.f), 0.f, false, 4 });
			}
		}
		for (int32 s = -1; s <= 1; s += 2)
		{
			const float Px = Xc + s * 820.f;
			const float Top = ProfX(j, Px) - 30.f, Bot = -240.f;
			Put(Cubes, FVector(Px, Yr, (Top + Bot) * 0.5f), I, FVector(1.4f, (RoadW + 2 * PavementWidth + 40.f) / 100.f, (Top - Bot) / 100.f), Tone::Stone);
		}
		Used.Add({ FVector2D(Xc, Yr), 1500.f });
	}
	// footbridges: half way between the X-roads (inside the slab), across the river
	{
		TArray<float> Ys = RoadsX; Ys.Sort();
		for (int32 j = 0; j + 1 < Ys.Num() && Footbridges.Num() < FMath::Max(2, FMath::RoundToInt(1.2f * LenK)); ++j)
		{
			if (R.FRand() < 0.35f && j + 2 < Ys.Num()) continue;
			const float Y = (Ys[j] + Ys[j + 1]) * 0.5f;
			const float Xc = RiverX0 + RiverA * FMath::Sin(Y * RiverK + RiverPh);
			const float Sl = RiverA * RiverK * FMath::Cos(Y * RiverK + RiverPh);
			const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(-Sl, 1.f));
			const FVector2D Ax = FVector2D(1.f, 0.f).GetRotated(Yaw);
			const float Zb = FMath::Max(TerrainL(Xc + Ax.X * 800.f, Y + Ax.Y * 800.f), TerrainL(Xc - Ax.X * 800.f, Y - Ax.Y * 800.f));
			Put(Kit[KFootbridge], FVector(Xc, Y, Zb), FRotator(0, Yaw, 0).Quaternion(), FVector(1.f));
			Footbridges.Add({ FVector2D(Xc, Y), Yaw });
			Used.Add({ FVector2D(Xc, Y), 1000.f });
		}
	}

	// houses beside roads, door facing the road; not in the river valley's water nor on a bridge
	for (int32 i = 0, Tries = 0; i < Houses && Tries < Houses * 120; ++Tries)
	{
		const bool bAlongX = R.FRand() < 0.5f;
		const TArray<float>& Lines = bAlongX ? RoadsX : RoadsY;
		if (Lines.Num() == 0) break;
		const float Line = Lines[R.RandRange(0, Lines.Num() - 1)];
		const float Side = R.FRand() < 0.5f ? -1.f : 1.f;
		const float W = R.FRandRange(700, 1200), D = R.FRandRange(550, 800), Wh = R.FRandRange(320, 600);
		const float Off = Hw + 300 + D * 0.5f;
		const float Along = R.FRandRange(-H + 800, H - 800);
		const FVector2D P = bAlongX ? FVector2D(Along, Line + Side * Off) : FVector2D(Line + Side * Off, Along);
		const float Rad = FMath::Max(W, D) * 0.6f;
		bool bBad = !Free(Used, P, Rad) || RiverDistL(P.X, P.Y) < Rad + 1100.f;
		for (float Y : RoadsX) if (!(bAlongX && Y == Line) && FMath::Abs(P.Y - Y) < Hw + PavementWidth + Rad + 100) bBad = true;
		for (float X : RoadsY) if (!(!bAlongX && X == Line) && FMath::Abs(P.X - X) < Hw + PavementWidth + Rad + 100) bBad = true;
		for (const FPond& Pd : PondList) if (FVector2D::Distance(Pd.C, P) < Pd.R * 1.3f + Rad + 200.f) bBad = true;
		if (bBad || FMath::Abs(P.X) > H - Rad - 150 || FMath::Abs(P.Y) > H - Rad - 150) continue;
		// v2.7: a town in the middle, thinning out to scattered farms toward the edges
		if (R.FRand() > FMath::Lerp(1.f, 0.18f, SStep(0.22f, 0.8f, P.Size() / H))) continue;
		const float Yaw = bAlongX ? (Side > 0 ? 0.f : 180.f) : (Side > 0 ? -90.f : 90.f);
		House(P, Yaw, W, D, Wh, R.FRandRange(RoofPitchMin, RoofPitchMax), R);
		Used.Add({ P, Rad });
		++i;
	}

	// street lamps on the pavements, alternating sides every ~26 m, arm over the road; benches behind the pavement
	auto Lamp = [&](const FVector2D& At, float Z, const FVector2D& ToRoad)
	{
		const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(ToRoad.Y, ToRoad.X));
		Put(Kit[KLamp], FVector(At, Z), FRotator(0, Yaw, 0).Quaternion(), FVector(1.f), FLinearColor::White, 1.f);
		LampHeads.Add(GetActorLocation() + FVector(At + ToRoad * 85.f, Z + 360.f));
		Obstacles.Add({ At, FVector2D(16.f, 0.f), 0.f, true, 4 });
		Used.Add({ At, 60.f });
	};
	const float End = H - RoadEndInset;
	for (int32 j = 0; j < RoadsX.Num(); ++j)
		for (float X = -End + 700.f; X < End - 300.f; X += 2600.f)
			for (int32 s = -1; s <= 1; s += 2)
			{
				const float Xs = X + (s > 0 ? 1300.f : 0.f);
				bool bSkip = Xs > End - 300.f || RiverDistL(Xs, RoadsX[j]) < 1400.f;
				for (float Xr : RoadsY) if (FMath::Abs(Xs - Xr) < Hw + PavementWidth + 400.f) bSkip = true;
				if (!bSkip) Lamp(FVector2D(Xs, RoadsX[j] + s * (Hw + 35.f)), ProfX(j, Xs) + 16.f, FVector2D(0, -s));
			}
	for (int32 i = 0; i < RoadsY.Num(); ++i)
		for (float Y = -End + 1500.f; Y < End - 300.f; Y += 2600.f)
			for (int32 s = -1; s <= 1; s += 2)
			{
				const float Ys = Y + (s > 0 ? 1300.f : 0.f);
				bool bSkip = Ys > End - 300.f;
				for (float Yr : RoadsX) if (FMath::Abs(Ys - Yr) < Hw + PavementWidth + 400.f) bSkip = true;
				if (!bSkip) Lamp(FVector2D(RoadsY[i] + s * (Hw + 35.f), Ys), ProfY(i, Ys) + 16.f, FVector2D(-s, 0));
			}
	auto Bench = [&](const FVector2D& At, const FVector2D& Facing)
	{
		Put(Kit[KBench], FVector(At, TerrainL(At.X, At.Y) - 2.f), FRotator(0, FMath::RadiansToDegrees(FMath::Atan2(Facing.Y, Facing.X)), 0).Quaternion(), FVector(1.f));
		Obstacles.Add({ At, FVector2D(30.f, 95.f), float(FMath::RadiansToDegrees(FMath::Atan2(Facing.Y, Facing.X))), false, 4 });
		Used.Add({ At, 120.f });
	};
	for (int32 n = 0, Tries = 0; n < FMath::RoundToInt(14 * AreaK) && Tries < 400 * AreaK; ++Tries)
	{
		const bool bAlongX = R.FRand() < 0.5f;
		const int32 Li = R.RandRange(0, (bAlongX ? RoadsX : RoadsY).Num() - 1);
		const float Line = (bAlongX ? RoadsX : RoadsY)[Li];
		const float Side = R.FRand() < 0.5f ? -1.f : 1.f, Along = R.FRandRange(-End + 500.f, End - 500.f);
		const float Off = Hw + PavementWidth + 75.f;
		const FVector2D At = bAlongX ? FVector2D(Along, Line + Side * Off) : FVector2D(Line + Side * Off, Along);
		if (!Free(Used, At, 130.f) || RiverDistL(At.X, At.Y) < 1500.f || RoadDist(At) < Off - 10.f) continue;
		Bench(At, bAlongX ? FVector2D(0, -Side) : FVector2D(-Side, 0));
		++n;
	}
	for (int32 n = 0, Tries = 0; n < FMath::RoundToInt(5 * LenK) && Tries < 300 * LenK; ++Tries)
	{
		const float Y = R.FRandRange(-End, End), Side = R.FRand() < 0.5f ? -1.f : 1.f;
		const float Xc = RiverX0 + RiverA * FMath::Sin(Y * RiverK + RiverPh);
		const FVector2D At(Xc + Side * 1050.f, Y);
		if (!Free(Used, At, 200.f) || OnRoad(At, 300.f)) continue;
		Bench(At, FVector2D(-Side, 0));
		++n;
	}

	// trees: five kinds, in loose clumps; never on roads, pavements, in the river or on houses
	auto TreeOk = [&](const FVector2D& P, float Rad) { return !OnRoad(P, Rad + 120.f) && Free(Used, P, Rad) && RiverDistL(P.X, P.Y) > 1000.f && !IsWaterL(P.X, P.Y); };
	for (int32 i = 0, Tries = 0; i < Trees && Tries < Trees * 40; ++Tries)
	{
		FVector2D P(R.FRandRange(-H, H), R.FRandRange(-H, H));
		if (i > 0 && R.FRand() < 0.6f) P = Used.Last().P + FVector2D(R.FRandRange(-700, 700), R.FRandRange(-700, 700));
		const float Sz = R.FRandRange(0.75f, 1.3f);
		if (!TreeOk(P, 150 * Sz)) continue;
		// v2.7: few trees in the town, woods toward the edges
		if (R.FRand() > FMath::Lerp(0.3f, 1.f, SStep(0.2f, 0.65f, P.Size() / H))) continue;
		const float Pick = R.FRand();
		const int32 Kind = Pick < 0.38f ? KTreeRound : Pick < 0.62f ? KTreePine : Pick < 0.78f ? KTreePoplar : KTreeBirch;
		const float V = R.FRandRange(0.92f, 1.06f);
		Put(Kit[Kind], FVector(P, TerrainL(P.X, P.Y) - 5.f), FRotator(0, R.FRandRange(0, 360), 0).Quaternion(), FVector(Sz, Sz, Sz * R.FRandRange(0.9f, 1.15f)), FLinearColor(V, V, V));
		Obstacles.Add({ P, FVector2D(18.f * Sz, 0.f), 0.f, true, 1 });
		Used.Add({ P, 150 * Sz });
		++i;
	}
	// v2.7 woods: thick patches of trees out toward the edges of the 1 km map (mostly pines and birches)
	for (int32 w = 0, WTries = 0; w < FMath::RoundToInt(1.1f * AreaK) && WTries < 200; ++WTries)
	{
		const FVector2D Wc(R.FRandRange(-H * 0.9f, H * 0.9f), R.FRandRange(-H * 0.9f, H * 0.9f));
		if (Wc.Size() < H * 0.5f) continue;
		const float Wr = R.FRandRange(1800.f, 3500.f);
		for (int32 t = 0; t < int32(Wr * Wr / 60000.f); ++t)
		{
			const FVector2D P = Wc + FVector2D(R.FRandRange(-1.f, 1.f), R.FRandRange(-1.f, 1.f)) * Wr;
			if (FVector2D::Distance(P, Wc) > Wr) continue;
			const float Sz = R.FRandRange(0.8f, 1.4f);
			if (!TreeOk(P, 110 * Sz)) continue;
			const float Pick = R.FRand();
			const int32 Kind = Pick < 0.5f ? KTreePine : Pick < 0.75f ? KTreeBirch : KTreeRound;
			const float V = R.FRandRange(0.9f, 1.04f);
			Put(Kit[Kind], FVector(P, TerrainL(P.X, P.Y) - 5.f), FRotator(0, R.FRandRange(0, 360), 0).Quaternion(), FVector(Sz, Sz, Sz * R.FRandRange(0.9f, 1.25f)), FLinearColor(V, V, V));
			Obstacles.Add({ P, FVector2D(18.f * Sz, 0.f), 0.f, true, 1 });
			Used.Add({ P, 110 * Sz });
		}
		++w;
	}
	// bushes: mostly in gardens near houses, some on their own
	for (int32 i = 0, Tries = 0; i < Bushes && Tries < Bushes * 25; ++Tries)
	{
		FVector2D P(R.FRandRange(-H, H), R.FRandRange(-H, H));
		if (R.FRand() < 0.7f)
		{
			const FWorldObstacle& O = Obstacles[R.RandRange(0, Obstacles.Num() - 1)];
			if (O.Kind != 0) continue;
			const FVector2D Dir = FVector2D(R.FRandRange(-1.f, 1.f), R.FRandRange(-1.f, 1.f)).GetSafeNormal();
			P = O.C + Dir * (O.Half.Size() + R.FRandRange(120.f, 350.f));
		}
		const float Sz = R.FRandRange(0.6f, 1.1f);
		if (OnRoad(P, 100 * Sz + 60.f) || !Free(Used, P, 90 * Sz) || IsWaterL(P.X, P.Y)) continue;
		bool bInHouse = false;
		for (const FWorldObstacle& O : Obstacles)
			if (O.Kind == 0 && FVector2D::Distance(O.C, P) < O.Half.Size() + 100.f * Sz) { bInHouse = true; break; }
		if (bInHouse) continue;
		const float V = R.FRandRange(0.9f, 1.06f);
		Put(Kit[KBush], FVector(P, TerrainL(P.X, P.Y) - 4.f), FRotator(0, R.FRandRange(0, 360), 0).Quaternion(), FVector(Sz), FLinearColor(V, V, V));
		Obstacles.Add({ P, FVector2D(80.f * Sz, 0.f), 0.f, true, 1 });
		Used.Add({ P, 90 * Sz });
		++i;
	}

	// rocks: scattered, and some on the river banks
	for (int32 i = 0, Tries = 0; i < Rocks + 14 * LenK && Tries < (Rocks + 14 * LenK) * 40; ++Tries)
	{
		FVector2D P(R.FRandRange(-H, H), R.FRandRange(-H, H));
		if (i >= Rocks)
		{
			const float Y = R.FRandRange(-H + 300.f, H - 300.f);
			P = FVector2D(RiverX0 + RiverA * FMath::Sin(Y * RiverK + RiverPh) + (R.FRand() < 0.5f ? -1.f : 1.f) * R.FRandRange(600.f, 850.f), Y);
		}
		const float Sz = R.FRandRange(0.6f, 2.0f);
		if (OnRoad(P, 80 * Sz) || !Free(Used, P, 80 * Sz) || (i < Rocks && IsWaterL(P.X, P.Y))) continue;
		Put(Spheres, FVector(P, TerrainL(P.X, P.Y) + 10 * Sz), FRotator(0, R.FRandRange(0, 360), 0).Quaternion(), FVector(1.6f, 1.2f, 0.8f) * Sz, Tone::Rock);
		Obstacles.Add({ P, FVector2D(80.f * Sz, 0.f), 0.f, true, 2 });
		Used.Add({ P, 80 * Sz });
		++i;
	}
	// v2.9.1 the town name (WorldTownName, author picks the name): boards where the road nearest the
	// middle leaves the town, both ends, on the right-hand side for cars coming in
	for (USceneComponent* T : SignParts) if (T) T->DestroyComponent();
	SignParts.Reset();
	if (RoadsAlongX.Num() > 0)
	{
		float Yr = RoadsAlongX[0];
		for (float V : RoadsAlongX) if (FMath::Abs(V) < FMath::Abs(Yr)) Yr = V;
		for (int32 s = -1; s <= 1; s += 2)
		{
			// a car coming in drives toward the middle (direction -s along X) on its right: the +Y side when s = -1
			// v2.9.1 the author's boards: E-17a (entry, facing cars coming in) and E-18a (end, on the other side, facing cars going out)
			for (int32 e = 0; e < 2; ++e)
			{
				const float Side = e == 0 ? -s : s;   // entry: right of the car coming in; exit: right of the car going out
				const FVector2D P(s * H * 0.42f + (e == 0 ? 0.f : -s * 300.f), Yr + Side * (RoadW * 0.5f + PavementWidth + 60.f));
				const float Z = TerrainL(P.X, P.Y);
				const FQuat Face = FRotator(0, (s > 0) == (e == 0) ? 0.f : 180.f, 0).Quaternion();
				const FVector Fw = Face.GetAxisX();
				const FVector At(P, Z + 230.f);
				Put(Cylinders, FVector(P, Z + 120.f), I, FVector(0.08f, 0.08f, 2.4f), FLinearColor(0.35f, 0.35f, 0.36f));
				Put(Cubes, At - Fw * 4.f, Face, FVector(0.05f, 1.86f, 0.86f), FLinearColor(0.5f, 0.5f, 0.5f));   // back plate
				UTexture2D* Tex = e == 0 ? SignEntryTex.Get() : SignExitTex.Get();
				if (SignMat && PlaneMesh && Tex && WorldTownName() == TEXT("TESTOWICE"))
				{
					// the engine plane: 1 m, normal +Z; turned so the normal faces the car and its X runs to the viewer's left
					UStaticMeshComponent* B = NewObject<UStaticMeshComponent>(this);
					B->SetStaticMesh(PlaneMesh);
					B->SetupAttachment(RootComponent);
					B->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					B->RegisterComponent();
					const FVector Left = FVector::CrossProduct(Fw, FVector::UpVector);
					B->SetWorldLocationAndRotation(At, FRotationMatrix::MakeFromZX(Fw, SignFlipU ? -Left : Left).ToQuat());
					B->SetWorldScale3D(FVector(SignSwap ? 0.80f : 1.80f, SignSwap ? 1.80f : 0.80f, 1.f));
					UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(SignMat, this);
					M->SetTextureParameterValue(TEXT("Tex"), Tex);
					B->SetMaterial(0, M);
					SignParts.Add(B);
				}
				else if (e == 0)
				{
					// another name: plain white board with the name in black
					Put(Cubes, At, Face, FVector(0.05f, 1.76f, 0.76f), FLinearColor(1.20f, 1.20f, 1.20f));
					UTextRenderComponent* T = NewObject<UTextRenderComponent>(this);
					T->SetupAttachment(RootComponent);
					T->RegisterComponent();
					T->SetWorldLocationAndRotation(At + Fw * 4.f, Face);
					T->SetText(FText::FromString(WorldTownName()));
					T->SetHorizontalAlignment(EHTA_Center);
					T->SetVerticalAlignment(EVRTA_TextCenter);
					T->SetWorldSize(32.f);
					T->SetTextRenderColor(FColor(15, 15, 15));
					T->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					SignParts.Add(T);
				}
				UE_LOG(LogTemp, Log, TEXT("WORLDLAND sign %s at %.0f %.0f m"), e == 0 ? TEXT("entry") : TEXT("exit"), P.X / 100.f, P.Y / 100.f);
			}
		}
	}
	SetNight(Night);
	{ UBodySetup* BS = Land->GetBodySetup(); UE_LOG(LogTemp, Log, TEXT("WORLDLAND physics state %d collision %d trimeshes %d flag %d sections %d world %s"), Land->IsPhysicsStateCreated() ? 1 : 0, int32(Land->GetCollisionEnabled()), BS ? BS->TriMeshGeometries.Num() : -1, BS ? int32(BS->CollisionTraceFlag.GetValue()) : -1, Land->GetNumSections(), GetWorld() ? *GetWorld()->GetName() : TEXT("-")); }
	UE_LOG(LogTemp, Log, TEXT("WORLDLAND river x %.0f m, %d ponds, %d lamps, %d footbridges, %d windows, %d obstacles"), RiverX0 / 100.f, PondList.Num(), LampHeads.Num(), Footbridges.Num(), Kit[KWindow]->GetInstanceCount(), Obstacles.Num());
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
	// v2.5: river and pond water, except on the road bridges and the footbridges
	for (int32 I = 0; I < NavN * NavN; ++I)
		if (!Nav[I] && IsWater(NavPoint(I))) Nav[I] = 1;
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
	while (Open.Num() > 0 && Expanded < 1500000)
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

// ---------------------------------------------------------------- v2.6 destruction

FString AWorldDiorama::KitNameOf(int32 K) const { return K >= 0 && K < KNum ? FString(KitNames[K]) : FString(); }

void AWorldDiorama::OnKitBroken(int32 K, int32 Item)
{
	// lamps were put in the same order as LampHeads: a broken lamp gives no more light at night
	if (K == KLamp && LampHeads.IsValidIndex(Item)) LampHeads[Item] = FVector(0, 0, -100000.f);
}

UInstancedStaticMeshComponent* AWorldDiorama::KitByName(const FString& Name) const
{
	for (int32 k = 0; k < Kit.Num(); ++k) if (KitNameOf(k) == Name) return Kit[k];
	return nullptr;
}
