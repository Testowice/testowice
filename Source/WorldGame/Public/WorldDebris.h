#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WorldDebris.generated.h"

class AWorldDiorama;
class UBoxComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/**
 * v2.6 destruction (author): town props break into pre-cut pieces when the player's car hits them hard enough, and
 * house walls throw clay chips. Pieces are rigid bodies on the engine's physics (Chaos): a box the size of the piece
 * (simulated) with the piece mesh inside. They stay for good: Chaos puts them to sleep when they stop and wakes them
 * when something hits them. Only above MaxPieces the oldest pieces far from the player are removed.
 * Pieces come from tools/v26_debris_blender.py (/Game/World/Debris/SM_Kit<Prop>_Pnn, SM_KitChunk0..3); each piece keeps
 * the prop's origin, so placed at the instance's transform they look exactly like the prop.
 */
UCLASS()
class WORLDGAME_API AWorldDebris : public AActor
{
	GENERATED_BODY()

public:
	AWorldDebris();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** The car hit this component (instance Item, or INDEX_NONE) at Point going Vel (cm/s). True when a prop broke. */
	bool TryBreak(UPrimitiveComponent* Comp, int32 Item, const FVector& Point, const FVector& Vel, float Closing);
	/** impact speed along the hit normal (cm/s) a prop gives way at: fences and benches easily, lamps and bridge parapets need a real knock */
	static float BreakSpeed(const FString& Kit);
	/** clay chips from a wall: Count bits at Point, thrown out along Normal and with the car */
	void Chips(UPrimitiveComponent* Wall, int32 Item, const FVector& Point, const FVector& Normal, const FVector& Vel, int32 Count);
	int32 NumPieces() const { return Pieces.Num(); }
	static AWorldDebris* Get(const UWorld* W);

	UPROPERTY(EditAnywhere, Category = "World|Debris") int32 MaxPieces = 3000;
	/** pieces nearer than this to the player are not removed by the cap (cm) */
	UPROPERTY(EditAnywhere, Category = "World|Debris") float KeepNear = 5000.f;

private:
	struct FPiece { TWeakObjectPtr<UBoxComponent> Box; TWeakObjectPtr<UStaticMeshComponent> Mesh; };
	TArray<FPiece> Pieces;   // oldest first
	TMap<FString, TArray<TObjectPtr<UStaticMesh>>> Sets;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMesh>> Chunks;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMesh>> Keep;   // keeps the loaded piece meshes alive
	UPROPERTY(Transient) TMap<FString, TObjectPtr<UMaterialInstanceDynamic>> Tinted;
	TWeakObjectPtr<AWorldDiorama> D;
	float CheckT = 0.f;
	void Spawn(UStaticMesh* M, const FTransform& At, const FVector& Vel, const FVector& Spin, UInstancedStaticMeshComponent* From, const FLinearColor& Tint);
	UMaterialInterface* TintOf(UMaterialInterface* Parent, const FLinearColor& Tint);
	FVector PlayerAt() const;
	void Trim();
};
