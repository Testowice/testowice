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

	UPROPERTY(EditAnywhere, Category = "World|Diorama") FLinearColor Clay = FLinearColor(0.80f, 0.78f, 0.75f);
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

private:
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ClayMat;
	void Put(UInstancedStaticMeshComponent* C, const FVector& Pos, const FQuat& Rot, const FVector& ScaleM);
	void House(const FVector2D& P, float Yaw, float W, float D, float Wh, float RoofPitchDeg);
};
