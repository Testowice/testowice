#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "WorldDiorama.generated.h"

class UStaticMesh;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UInstancedStaticMeshComponent;
class UProceduralMeshComponent;
class UStaticMeshComponent;

/** Footprint of something a figure cannot walk through (house walls, tree trunk, rock, pond, fence, lamp). */
struct FWorldObstacle
{
	FVector2D C;       // centre (cm)
	FVector2D Half;    // half size along its own X / Y (round: Half.X = radius)
	float Yaw = 0.f;
	bool bRound = false;
	uint8 Kind = 0;    // 0 house, 1 tree, 2 rock, 3 pond, 4 small thing (fence, lamp, bench, parapet) (minimap colours)
};

/**
 * Test diorama in white clay (v2.5): a square slab of land with gentle hills (higher toward the edges), a river
 * across it in a flat valley, a road grid with pavements and kerbs that follows the land (flat at junctions,
 * humped stone bridges over the river), houses with recessed windows, doors, porches and front fences,
 * street lamps, benches, two footbridges, five kinds of trees, bushes, ponds and rocks.
 * Land, roads and pavements are one procedural mesh (made from the height function, with collision);
 * everything else is instanced meshes in one clay material with per-instance tones (custom data 0..2) and
 * a glow flag (custom data 3: lit window / lamp at night, see SetNight). Rebuilt from Seed in OnConstruction
 * (editor) and BeginPlay (cooked game). The actor is expected at the origin.
 */
/** v2.9.1 the town's name, the one place to change it (town signs, menu, help); -world_town=Name overrides it */
inline FString WorldTownName()
{
	FString N = TEXT("Testowice");   // author 2026-12-19
	FParse::Value(FCommandLine::Get(), TEXT("-world_town="), N);
	return N.ToUpper();
}

UCLASS()
class WORLDGAME_API AWorldDiorama : public AActor
{
	GENERATED_BODY()

public:
	AWorldDiorama();
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	void Build();

	UPROPERTY(EditAnywhere, Category = "World|Diorama") int32 Seed = 7;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") float Size = 100000.f;     // cm, square side (v2.7: 1 x 1 km; was 300 m)
	UPROPERTY(EditAnywhere, Category = "World|Diorama") float Thickness = 800.f;   // cm, slab under the ground
	UPROPERTY(EditAnywhere, Category = "World|Diorama") float RoadSpacing = 7500.f; // cm between parallel roads
	UPROPERTY(EditAnywhere, Category = "World|Diorama") int32 Houses = 520;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") int32 Trees = 5000;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") int32 Bushes = 1300;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") int32 Rocks = 300;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") int32 Ponds = 6;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") float RoofPitchMin = 25.f;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") float RoofPitchMax = 55.f;
	/** land grid step (cm) */
	UPROPERTY(EditAnywhere, Category = "World|Diorama") float LandCell = 250.f;   // v2.7: 250 on the 1 km map (400 x 400 cells)

	UPROPERTY(EditAnywhere, Category = "World|Diorama") FLinearColor Clay = FLinearColor(0.82f, 0.82f, 0.82f);
	UPROPERTY(EditAnywhere, Category = "World|Diorama") float ClayRoughness = 0.85f;
	/** night glow strengths (v2.5): emissive multiplier at full night */
	UPROPERTY(EditAnywhere, Category = "World|Diorama") float WindowGlow = 5.f;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") float LampGlow = 14.f;

	// hard references (set in the constructor) so the cook packs them
	UPROPERTY(EditAnywhere, Category = "World|Diorama") TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") TObjectPtr<UStaticMesh> CylinderMesh;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") TObjectPtr<UStaticMesh> ConeMesh;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") TObjectPtr<UStaticMesh> SphereMesh;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") TObjectPtr<UMaterialInterface> ToyMaterial;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") TObjectPtr<UStaticMesh> PrismMesh;
	/** v2.5 kit (tools/v25_kit_blender.py): Window, Door, Porch, Fence, Lamp, Bench, Footbridge, Railing, TreeRound, TreePine, TreePoplar, TreeBirch, Bush */
	UPROPERTY(EditAnywhere, Category = "World|Diorama") TArray<TObjectPtr<UStaticMesh>> KitMeshes;

	UPROPERTY(VisibleAnywhere, Category = "World|Diorama") TObjectPtr<UProceduralMeshComponent> Land;
	/** collision of the land in 4 x 4 pieces (hidden; one big trimesh fails to cook) */
	UPROPERTY(VisibleAnywhere, Category = "World|Diorama") TArray<TObjectPtr<UProceduralMeshComponent>> LandCol;
	UPROPERTY(VisibleAnywhere, Category = "World|Diorama") TObjectPtr<UStaticMeshComponent> Water;
	UPROPERTY(VisibleAnywhere, Category = "World|Diorama") TObjectPtr<UInstancedStaticMeshComponent> Cubes;
	UPROPERTY(VisibleAnywhere, Category = "World|Diorama") TObjectPtr<UInstancedStaticMeshComponent> Cylinders;
	UPROPERTY(VisibleAnywhere, Category = "World|Diorama") TObjectPtr<UInstancedStaticMeshComponent> Cones;
	UPROPERTY(VisibleAnywhere, Category = "World|Diorama") TObjectPtr<UInstancedStaticMeshComponent> Spheres;
	UPROPERTY(VisibleAnywhere, Category = "World|Diorama") TObjectPtr<UInstancedStaticMeshComponent> Prisms;
	UPROPERTY(VisibleAnywhere, Category = "World|Diorama") TObjectPtr<UInstancedStaticMeshComponent> PondWater;
	/** one per KitMeshes entry */
	UPROPERTY(VisibleAnywhere, Category = "World|Diorama") TArray<TObjectPtr<UInstancedStaticMeshComponent>> Kit;

	// filled by Build: where the roads are (the game puts the car, the traffic and the people on them)
	TArray<float> RoadsAlongX;   // roads running along X, at these Y
	TArray<float> RoadsAlongY;   // roads running along Y, at these X
	float RoadWidth = 700.f;
	/** pavement width beside each road (cm); its top is 12 cm above the road */
	float PavementWidth = 160.f;
	/** roads end this far inside the slab edge (cm) */
	float RoadEndInset = 200.f;
	/** filled by Build: footprints for walking around things */
	TArray<FWorldObstacle> Obstacles;
	/** street lamp glass positions (world), for the night lights */
	TArray<FVector> LampHeads;
	/** river water level (world Z) */
	float WaterZ = -70.f;
	/** v2.6 destruction: which kit ISM (or INDEX_NONE), its name ("Fence", "Lamp"...), and a broken instance (a lamp stops lighting) */
	int32 KitIndexOf(const UPrimitiveComponent* C) const { for (int32 k = 0; k < Kit.Num(); ++k) if ((const UPrimitiveComponent*)Kit[k].Get() == C) return k; return INDEX_NONE; }
	FString KitNameOf(int32 K) const;
	UInstancedStaticMeshComponent* KitByName(const FString& Name) const;
	void OnKitBroken(int32 K, int32 Item);

	/** Land height (world Z) at a world XY: ground, river bed, pond bowls (not roads, not bridges). */
	float TerrainZ(const FVector2D& P) const;
	/** Top of what you stand or drive on, without tracing: road / pavement where there is one, else the land. */
	float SurfaceZ(const FVector2D& P) const;
	/** True over river or pond water (not on a bridge). */
	bool IsWater(const FVector2D& P) const;
	/** river centre X at world Y, and distance from the river centre line (cm) */
	float RiverXAt(float Y) const;
	float RiverDist(const FVector2D& P) const;
	/** 0 = day .. 1 = night: lit windows and street lamps glow */
	void SetNight(float N);
	float GetNight() const { return Night; }

	/**
	 * Walking route for a figure of this radius from From to To around houses, trees, rocks, ponds, fences and
	 * the river (grid of NavCell cm + A*, then straightened). Out = corner points ending at To (or the nearest
	 * free place to it). False when there is no way.
	 */
	bool FindPath(const FVector2D& From, const FVector2D& To, float Radius, TArray<FVector2D>& Out);
	UPROPERTY(EditAnywhere, Category = "World|Diorama") float NavCell = 50.f;

private:
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ClayMat;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> Mats;   // keeps the extra instances alive
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> GlassMat;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> LampMat;
	float Night = 0.f;

	UMaterialInstanceDynamic* MakeMat(const FLinearColor& Tone, float Rough = -1.f);
	void Put(UInstancedStaticMeshComponent* C, const FVector& Pos, const FQuat& Rot, const FVector& ScaleM, const FLinearColor& Tone = FLinearColor::White, float Glow = 0.f);
	void House(const FVector2D& P, float Yaw, float W, float D, float Wh, float RoofPitchDeg, FRandomStream& R);

	// ---- land shape (local cm; the actor sits at the origin)
	struct FHill { FVector2D C; float A; float S; };
	struct FPond { FVector2D C; float R; float Sq; float Level; };
	TArray<FHill> Hills;
	TArray<FPond> PondList;
	float Ph[4] = { 0, 0, 0, 0 };
	float RiverX0 = 0.f, RiverA = 700.f, RiverK = 0.0001f, RiverPh = 0.f;
	TArray<float> NodeH;   // land height at each junction [i + j * NumY]
	float HillsL(float X, float Y) const;
	float NatL(float X, float Y) const;
	float HumpL(float X, float Y) const;
	float RiverDistL(float X, float Y) const;
	float ProfX(int32 J, float X) const;      // road along X number J: centre line height at X
	float ProfY(int32 I, float Y) const;
	float ProfileL(float X, float Y, bool bPonds = true) const;
	float CarveL(float X, float Y) const;
	float TerrainL(float X, float Y) const { return ProfileL(X, Y) - CarveL(X, Y); }
	bool IsWaterL(float X, float Y) const;
	void BuildLand();

	// walk grid: 1 = blocked; built on the first FindPath for that radius
	TArray<uint8> Nav;
	int32 NavN = 0;
	float NavRadius = -1.f;
	struct FFoot { FVector2D C; float Yaw; };
	TArray<FFoot> Footbridges;
	void BuildNav(float Radius);
	/** v2.9.1 the town sign texts (WorldTownName) */
	UPROPERTY(Transient) TArray<TObjectPtr<USceneComponent>> SignParts;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") TObjectPtr<UStaticMesh> PlaneMesh;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") TObjectPtr<UMaterialInterface> SignMat;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") TObjectPtr<class UTexture2D> SignEntryTex;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") TObjectPtr<class UTexture2D> SignExitTex;
	bool SignFlipU = false, SignSwap = false;   // plane UV orientation (set after a look)
	int32 NavIndex(const FVector2D& P) const;
	FVector2D NavPoint(int32 I) const;
	bool NavLine(const FVector2D& A, const FVector2D& B) const;
};
