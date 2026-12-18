#include "WorldDiorama.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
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
	// own matte toy material (tools/make_content.py)
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Toy(TEXT("/Game/World/Materials/M_WorldToy.M_WorldToy"));
	CubeMesh = Cu.Object; CylinderMesh = Cy.Object; ConeMesh = Co.Object; SphereMesh = Sp.Object; ToyMaterial = Toy.Object;
}

UMaterialInstanceDynamic* AWorldDiorama::Mat(const FLinearColor& C)
{
	const int32 I = MatColors.IndexOfByKey(C);
	if (I != INDEX_NONE) return Mats[I];
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(ToyMaterial ? ToyMaterial.Get() : UMaterial::GetDefaultMaterial(MD_Surface), this);
	M->SetVectorParameterValue(TEXT("Color"), C);
	Mats.Add(M);
	MatColors.Add(C);
	return M;
}

UStaticMeshComponent* AWorldDiorama::Add(UStaticMesh* Mesh, const FVector& Pos, const FRotator& Rot, const FVector& ScaleM, const FLinearColor& C, bool bCollide)
{
	UStaticMeshComponent* S = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
	S->CreationMethod = EComponentCreationMethod::UserConstructionScript;   // rebuilt by every construction, never saved
	S->SetStaticMesh(Mesh);
	S->SetupAttachment(RootComponent);
	S->SetRelativeLocationAndRotation(Pos, Rot);
	S->SetRelativeScale3D(ScaleM);
	S->SetMaterial(0, Mat(C));
	S->SetCollisionEnabled(bCollide ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	S->SetCollisionResponseToAllChannels(ECR_Block);
	S->RegisterComponent();
	AddInstanceComponent(S);
	return S;
}

void AWorldDiorama::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Build();
}

void AWorldDiorama::BeginPlay()
{
	Super::BeginPlay();
	// a cooked game does not run construction for actors loaded with the map, and the parts are transient: build them here
	if (Mats.Num() == 0) Build();
}

void AWorldDiorama::Build()
{
	Mats.Reset();
	MatColors.Reset();
	UStaticMesh* Cube = CubeMesh; UStaticMesh* Cyl = CylinderMesh; UStaticMesh* Cone = ConeMesh; UStaticMesh* Sphere = SphereMesh;
	if (!Cube || !Cyl || !Cone || !Sphere) return;

	FRandomStream R(Seed);
	const float H = Size * 0.5f;
	const float S = Size / 100.f;   // basic shapes are 1 m

	// slab: grass top (0..-30 cm), earth under it, a darker band at the bottom
	Add(Cube, FVector(0, 0, -15), FRotator::ZeroRotator, FVector(S, S, 0.3f), Grass, true);
	Add(Cube, FVector(0, 0, -30 - (Thickness - 120) * 0.5f), FRotator::ZeroRotator, FVector(S - 0.02f, S - 0.02f, (Thickness - 120) / 100.f), Earth);
	Add(Cube, FVector(0, 0, -Thickness + 45), FRotator::ZeroRotator, FVector(S - 0.04f, S - 0.04f, 0.9f), Earth * 0.6f);

	TArray<FSpot> Used;
	// two roads crossing (slightly off centre), with a dashed middle line
	const float RoadW = 700.f, RoadY = -H * 0.15f, RoadX = H * 0.1f;
	Add(Cube, FVector(0, RoadY, 2), FRotator::ZeroRotator, FVector(S, RoadW / 100.f, 0.04f), Road);
	Add(Cube, FVector(RoadX, 0, 3), FRotator::ZeroRotator, FVector(RoadW / 100.f, S, 0.04f), Road);
	for (float X = -H + 300; X < H - 300; X += 800)
		if (FMath::Abs(X - RoadX) > RoadW) Add(Cube, FVector(X, RoadY, 5), FRotator::ZeroRotator, FVector(3.f, 0.2f, 0.02f), FLinearColor(0.95f, 0.93f, 0.85f));
	for (float X = -H; X < H; X += 400) { Used.Add({ FVector2D(X, RoadY), RoadW * 0.5f + 150 }); Used.Add({ FVector2D(RoadX, X), RoadW * 0.5f + 150 }); }

	// pond
	{
		const FVector2D P(-H * 0.55f, H * 0.45f);
		const float Rad = 1300.f;
		Add(Cyl, FVector(P.X, P.Y, 0), FRotator::ZeroRotator, FVector(Rad / 50.f, Rad / 50.f * 0.8f, 0.03f), Water);
		Add(Cyl, FVector(P.X, P.Y, -1), FRotator::ZeroRotator, FVector(Rad / 50.f + 0.6f, Rad / 50.f * 0.8f + 0.6f, 0.02f), FLinearColor(0.78f, 0.70f, 0.50f));
		Used.Add({ P, Rad + 200 });
	}

	// houses along the roads, facing them
	const FLinearColor Walls[] = { {0.93f,0.87f,0.72f}, {0.95f,0.70f,0.66f}, {0.68f,0.82f,0.92f}, {0.97f,0.86f,0.45f}, {0.85f,0.92f,0.80f}, {0.96f,0.96f,0.94f} };
	const FLinearColor Roofs[] = { {0.75f,0.25f,0.18f}, {0.35f,0.36f,0.42f}, {0.55f,0.30f,0.20f}, {0.20f,0.45f,0.55f} };
	for (int32 i = 0, Tries = 0; i < Houses && Tries < Houses * 40; ++Tries)
	{
		const bool bAlongX = R.FRand() < 0.5f;
		const float Side = R.FRand() < 0.5f ? -1.f : 1.f;
		const float W = R.FRandRange(600, 1000), D = R.FRandRange(600, 900), Wh = R.FRandRange(350, 650);
		const float Off = RoadW * 0.5f + 250 + D * 0.5f;
		const float Along = R.FRandRange(-H + 900, H - 900);
		const FVector2D P = bAlongX ? FVector2D(Along, RoadY + Side * Off) : FVector2D(RoadX + Side * Off, Along);
		const float Rad = FMath::Max(W, D) * 0.6f;
		// keep clear of the crossing road
		if (bAlongX ? FMath::Abs(P.X - RoadX) < RoadW * 0.5f + Rad + 150 : FMath::Abs(P.Y - RoadY) < RoadW * 0.5f + Rad + 150) continue;
		bool bOk = true;
		for (const FSpot& U : Used) if (U.R > RoadW * 0.5f + 100 && U.R < RoadW * 0.5f + 200) continue; else if (FVector2D::Distance(U.P, P) < U.R + Rad) { bOk = false; break; }
		if (!bOk) continue;
		const float Yaw = bAlongX ? 0.f : 90.f;
		const FLinearColor Wc = Walls[R.RandRange(0, UE_ARRAY_COUNT(Walls) - 1)];
		const FLinearColor Rc = Roofs[R.RandRange(0, UE_ARRAY_COUNT(Roofs) - 1)];
		Add(Cube, FVector(P.X, P.Y, Wh * 0.5f), FRotator(0, Yaw, 0), FVector(W, D, Wh) / 100.f, Wc, true);
		// pitched roof: a square bar turned 45 degrees about its length, lower half hidden in the walls
		const float RoofSide = D * 0.5f * 1.414f * 1.08f;
		UStaticMeshComponent* Roof = Add(Cube, FVector(P.X, P.Y, Wh), FRotator(0, Yaw, 0), FVector((W + 60) / 100.f, RoofSide / 100.f, RoofSide / 100.f), Rc);
		Roof->SetRelativeRotation(FRotator(0, Yaw, 0).Quaternion() * FRotator(0, 0, 45).Quaternion());
		// door on the road side
		const FVector2D ToRoad = bAlongX ? FVector2D(0, -Side) : FVector2D(-Side, 0);
		const FVector2D Dp = P + ToRoad * (D * 0.5f + 4);
		Add(Cube, FVector(Dp.X, Dp.Y, 110), FRotator(0, Yaw, 0), FVector(1.1f, 0.1f, 2.2f), FLinearColor(0.30f, 0.20f, 0.14f));
		Used.Add({ P, Rad });
		++i;
	}

	// trees: round (sphere crown) and pointed (cone crown)
	const FLinearColor Leaves[] = { {0.18f,0.45f,0.16f}, {0.26f,0.55f,0.20f}, {0.14f,0.36f,0.18f}, {0.40f,0.60f,0.22f} };
	for (int32 i = 0, Tries = 0; i < Trees && Tries < Trees * 30; ++Tries)
	{
		const FVector2D P(R.FRandRange(-H + 250, H - 250), R.FRandRange(-H + 250, H - 250));
		const float Sz = R.FRandRange(0.8f, 1.5f);
		if (!Free(Used, P, 180 * Sz)) continue;
		const FLinearColor L = Leaves[R.RandRange(0, UE_ARRAY_COUNT(Leaves) - 1)];
		Add(Cyl, FVector(P.X, P.Y, 100 * Sz), FRotator::ZeroRotator, FVector(0.35f, 0.35f, 2.0f) * Sz, FLinearColor(0.40f, 0.26f, 0.16f));
		if (R.FRand() < 0.6f)
			Add(Sphere, FVector(P.X, P.Y, 330 * Sz), FRotator::ZeroRotator, FVector(3.0f, 3.0f, 3.2f) * Sz, L, true);
		else
			Add(Cone, FVector(P.X, P.Y, 380 * Sz), FRotator::ZeroRotator, FVector(2.6f, 2.6f, 4.4f) * Sz, L * 0.85f, true);
		Used.Add({ P, 160 * Sz });
		++i;
	}

	// rocks
	for (int32 i = 0, Tries = 0; i < Rocks && Tries < Rocks * 30; ++Tries)
	{
		const FVector2D P(R.FRandRange(-H + 200, H - 200), R.FRandRange(-H + 200, H - 200));
		const float Sz = R.FRandRange(0.6f, 2.0f);
		if (!Free(Used, P, 80 * Sz)) continue;
		Add(Sphere, FVector(P.X, P.Y, 15 * Sz), FRotator(0, R.FRandRange(0, 360), 0), FVector(1.6f, 1.2f, 0.8f) * Sz, FLinearColor(0.55f, 0.55f, 0.57f) * R.FRandRange(0.8f, 1.1f));
		Used.Add({ P, 80 * Sz });
		++i;
	}
}
