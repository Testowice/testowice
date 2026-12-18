#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WorldDiorama.generated.h"

class UStaticMesh;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/**
 * Test diorama: a square slab of land with earth sides (a "model on a table") and theme-neutral toy props
 * (roads, houses, trees, a pond, rocks) made of engine basic shapes. Everything is rebuilt from Seed in
 * OnConstruction, so it shows in the editor too. Placeholder until the scenario is chosen.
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
	UPROPERTY(EditAnywhere, Category = "World|Diorama") float Size = 12000.f;      // cm, square side
	UPROPERTY(EditAnywhere, Category = "World|Diorama") float Thickness = 600.f;   // cm, earth under the grass
	UPROPERTY(EditAnywhere, Category = "World|Diorama") int32 Houses = 14;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") int32 Trees = 90;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") int32 Rocks = 12;

	UPROPERTY(EditAnywhere, Category = "World|Diorama") FLinearColor Grass = FLinearColor(0.30f, 0.56f, 0.22f);
	UPROPERTY(EditAnywhere, Category = "World|Diorama") FLinearColor Earth = FLinearColor(0.42f, 0.27f, 0.16f);
	UPROPERTY(EditAnywhere, Category = "World|Diorama") FLinearColor Road = FLinearColor(0.50f, 0.50f, 0.53f);
	UPROPERTY(EditAnywhere, Category = "World|Diorama") FLinearColor Water = FLinearColor(0.16f, 0.46f, 0.80f);

	// hard references (set in the constructor) so the cook packs them: the built parts are transient and reference nothing
	UPROPERTY(EditAnywhere, Category = "World|Diorama") TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") TObjectPtr<UStaticMesh> CylinderMesh;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") TObjectPtr<UStaticMesh> ConeMesh;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") TObjectPtr<UStaticMesh> SphereMesh;
	UPROPERTY(EditAnywhere, Category = "World|Diorama") TObjectPtr<UMaterialInterface> ToyMaterial;

private:
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> Mats;
	TArray<FLinearColor> MatColors;

	UMaterialInstanceDynamic* Mat(const FLinearColor& C);
	UStaticMeshComponent* Add(UStaticMesh* Mesh, const FVector& Pos, const FRotator& Rot, const FVector& ScaleM, const FLinearColor& C, bool bCollide = false);
};
