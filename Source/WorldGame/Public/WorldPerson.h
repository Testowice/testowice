#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WorldPerson.generated.h"

class UCapsuleComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/**
 * Toy figure in white clay (peg-doll body, separate legs and arms from tools/v2_toys_blender.py).
 * Walks to a clicked point along a route around houses, trees, rocks and ponds (AWorldDiorama::FindPath, v2.1;
 * slides along walls, finds a new route once when stuck) or by WASD direction;
 * the walk cycle is procedural: legs and arms swing with the distance walked, the body bobs.
 * The actor location is the centre of the capsule (CapZ above the ground); the visual body sits below it.
 */
UCLASS()
class WORLDGAME_API AWorldPerson : public AActor
{
	GENERATED_BODY()

public:
	AWorldPerson();
	virtual void Tick(float DeltaSeconds) override;
	virtual void BeginPlay() override;

	/** Walks there around obstacles; false when there is no way (then it stays). */
	bool WalkTo(const FVector& Target);
	/** In the car: hidden, no collision, no ticking. Out: shown again where PlaceAt puts it. */
	void SetInCar(bool bIn);
	bool IsInCar() const { return bInCar; }
	/** route corners still to walk (for the HUD / tests) */
	int32 RouteLeft() const { return Route.Num(); }
	/** WASD walking: world direction (zero = stop); cancels a clicked target. */
	void SetDirectInput(const FVector2D& Dir, bool bRun);
	void SetSelected(bool b);
	void PlaceAt(const FVector2D& XY, float Yaw);
	bool IsWalking() const { return bHasTarget || !DirectIn.IsNearlyZero(); }
	/** v2.5: walk cycle angle (rad, 0..2pi; a foot lands at 0 and pi) for footstep sounds */
	float GetStepPhase() const { return Phase; }
	/** v2.5 town walker (moved by AWorldTown; the player never controls it) */
	bool bNpc = false;
	void SetTint(const FLinearColor& C);
	/** v2.8 reactions: knocked over by a car (falls, lies, gets up; the car passes) */
	void Knock(const FVector& CarVel);
	/** v2.8 jump out of the way: runs that way for Seconds */
	void Dodge(const FVector2D& Away, float Seconds);
	bool IsBusy() const { return KnockT > 0.f || DodgeT > 0.f; }
	bool IsKnocked() const { return KnockT > 0.f; }

	UPROPERTY(VisibleAnywhere, Category = "World|Person") TObjectPtr<UCapsuleComponent> Capsule;
	UPROPERTY(VisibleAnywhere, Category = "World|Person") TObjectPtr<USceneComponent> Body;
	UPROPERTY(VisibleAnywhere, Category = "World|Person") TObjectPtr<UStaticMeshComponent> BodyMesh;
	UPROPERTY(VisibleAnywhere, Category = "World|Person") TObjectPtr<UStaticMeshComponent> LegL;
	UPROPERTY(VisibleAnywhere, Category = "World|Person") TObjectPtr<UStaticMeshComponent> LegR;
	UPROPERTY(VisibleAnywhere, Category = "World|Person") TObjectPtr<UStaticMeshComponent> ArmL;
	UPROPERTY(VisibleAnywhere, Category = "World|Person") TObjectPtr<UStaticMeshComponent> ArmR;
	UPROPERTY(VisibleAnywhere, Category = "World|Person") TObjectPtr<UStaticMeshComponent> Ring;
	/** flat disc that marks where the figure is going */
	UPROPERTY(VisibleAnywhere, Category = "World|Person") TObjectPtr<UStaticMeshComponent> Marker;

	UPROPERTY(EditAnywhere, Category = "World|Person") TObjectPtr<UStaticMesh> BodyAsset;
	UPROPERTY(EditAnywhere, Category = "World|Person") TObjectPtr<UStaticMesh> LegAsset;
	UPROPERTY(EditAnywhere, Category = "World|Person") TObjectPtr<UStaticMesh> ArmAsset;
	UPROPERTY(EditAnywhere, Category = "World|Person") TObjectPtr<UStaticMesh> DiscAsset;
	UPROPERTY(EditAnywhere, Category = "World|Person") TObjectPtr<UMaterialInterface> ToyMaterial;

	UPROPERTY(EditAnywhere, Category = "World|Person") float WalkSpeed = 280.f;   // cm/s
	UPROPERTY(EditAnywhere, Category = "World|Person") float RunSpeed = 650.f;
	UPROPERTY(EditAnywhere, Category = "World|Person") float Stride = 140.f;      // cm per full leg cycle
	UPROPERTY(EditAnywhere, Category = "World|Person") float BoundsHalf = 49850.f;   // v2.7 1 km map

private:
	static constexpr float CapZ = 100.f;   // capsule centre above the ground (capsule bottom 30 cm up: kerbs pass under)
	FVector Target = FVector::ZeroVector;
	TArray<FVector2D> Route;
	bool bHasTarget = false, bRun = false, bInCar = false, bRepathed = false;
	bool Plan(const FVector2D& To);
	FVector2D DirectIn = FVector2D::ZeroVector;
	float Yaw = 0.f, Phase = 0.f, Amp = 0.f, Ground = 0.f, Stuck = 0.f;
	bool bGroundInit = false;
	float KnockT = 0.f, DodgeT = 0.f, FallYaw = 0.f;
	FVector KnockVel = FVector::ZeroVector;
	FVector2D DodgeDir = FVector2D::ZeroVector;
	TWeakObjectPtr<class AWorldDiorama> Dio;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Clay;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Dark;
};
