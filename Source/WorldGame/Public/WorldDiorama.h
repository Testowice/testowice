#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WorldDiorama.generated.h"

class UStaticMesh;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UInstancedStaticMeshComponent;

/**
 * Test diorama in white clay: a square slab of land (a "model on a table") with a grid of roads, houses with
 * gabled roofs, trees, ponds and rocks, all from engine basic shapes in one clay material. Rebuilt from Seed
 * in OnConstruction (editor) and in BeginPlay (cooked game). Placeholder until the scenario is chosen.
 * One instanced component per shape, so hundreds of houses and trees stay cheap.
 */
/** Footprint of something a figure cannot walk through (house walls, tree trunk, rock, pond). */
struct FWorldObstacle
{
	FVector2D C;       // centre (cm)
	FVector2D Half;    // half size along its own X / Y (round: Half.X = radius)
	float Yaw = 0.f;
	bool bRound = false;
	uint8 Kind = 0;    // 0 house, 1 tree, 2 rock, 3 pond (minimap colours)
};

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
	UPROPERTY(EditAnywhere, Category = "World|Diorama") float Size = 30000.f;      // cm, square side
	UPROPERTY(EditAnywhere, Category = "World|Diorama") float Thickness = 800.f;   // cm, slab under the ground
	UPROPERTY(EditAnywhere, Category = "World|Diorama") float RoadSpacing = 7500.f; // cm between parallel roads
	UPROPERTY(EditAnywhere, Category = "World|Diorama") int32 Houses = 70;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") int32 Trees = 450;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") int32 Rocks = 40;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") int32 Ponds = 3;
	/** roof pitch is random per house in this range (deg); needs the prism mesh, else every roof is 45 */
	UPROPERTY(EditAnywhere, Category = "World|Diorama") float RoofPitchMin = 25.f;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") float RoofPitchMax = 55.f;

	UPROPERTY(EditAnywhere, Category = "World|Diorama") FLinearColor Clay = FLinearColor(0.82f, 0.82f, 0.82f);
	UPROPERTY(EditAnywhere, Category = "World|Diorama") float ClayRoughness = 0.85f;

	// hard references (set in the constructor) so the cook packs them
	UPROPERTY(EditAnywhere, Category = "World|Diorama") TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") TObjectPtr<UStaticMesh> CylinderMesh;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") TObjectPtr<UStaticMesh> ConeMesh;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") TObjectPtr<UStaticMesh> SphereMesh;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") TObjectPtr<UMaterialInterface> ToyMaterial;
	/** unit gable prism (tools/v2_toys_blender.py): scaled to any width / depth / ridge height */
	UPROPERTY(EditAnywhere, Category = "World|Diorama") TObjectPtr<UStaticMesh> PrismMesh;

	UPROPERTY(VisibleAnywhere, Category = "World|Diorama") TObjectPtr<UInstancedStaticMeshComponent> Cubes;
	UPROPERTY(VisibleAnywhere, Category = "World|Diorama") TObjectPtr<UInstancedStaticMeshComponent> Cylinders;
	UPROPERTY(VisibleAnywhere, Category = "World|Diorama") TObjectPtr<UInstancedStaticMeshComponent> Cones;
	UPROPERTY(VisibleAnywhere, Category = "World|Diorama") TObjectPtr<UInstancedStaticMeshComponent> Spheres;
	UPROPERTY(VisibleAnywhere, Category = "World|Diorama") TObjectPtr<UInstancedStaticMeshComponent> Prisms;

	// filled by Build: where the roads are (the game puts the car and the figure on them)
	TArray<float> RoadsAlongX;   // roads running along X, at these Y
	TArray<float> RoadsAlongY;   // roads running along Y, at these X
	float RoadWidth = 700.f;
	/** filled by Build: footprints for walking around things */
	TArray<FWorldObstacle> Obstacles;

	/**
	 * Walking route for a figure of this radius from From to To around houses, trees, rocks and ponds
	 * (grid of NavCell cm + A*, then straightened). Out = corner points ending at To (or the nearest free
	 * place to it). False when there is no way.
	 */
	bool FindPath(const FVector2D& From, const FVector2D& To, float Radius, TArray<FVector2D>& Out);
	UPROPERTY(EditAnywhere, Category = "World|Diorama") float NavCell = 50.f;

private:
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ClayMat;
	void Put(UInstancedStaticMeshComponent* C, const FVector& Pos, const FQuat& Rot, const FVector& ScaleM, const FLinearColor& Tone = FLinearColor::White);
	void House(const FVector2D& P, float Yaw, float W, float D, float Wh, float RoofPitchDeg);
	// walk grid: 1 = blocked; built on the first FindPath for that radius
	TArray<uint8> Nav;
	int32 NavN = 0;
	float NavRadius = -1.f;
	void BuildNav(float Radius);
	int32 NavIndex(const FVector2D& P) const;
	FVector2D NavPoint(int32 I) const;
	bool NavLine(const FVector2D& A, const FVector2D& B) const;
};
