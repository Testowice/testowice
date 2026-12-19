#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WorldTown.generated.h"

class AWorldDiorama;
class AWorldCar;
class AWorldPerson;

/**
 * v2.5 living town: traffic cars and walkers, spawned by the game mode after the player's car and figure.
 * Cars drive on the right-hand lane of the road grid from junction to junction (a random turn at each: straight,
 * left or right, never back), on smooth curves through the junctions, at the road height (SurfaceZ). They slow down
 * and stop for whatever is in front of them (other cars, the player's car, people on the road); a car that waits too
 * long drives on through (deadlock breaker). Indicators blink before a turn, brake lights when slowing.
 * Walkers go along the pavements from corner to corner and sometimes cross the road. They ignore each other.
 */
UCLASS()
class WORLDGAME_API AWorldTown : public AActor
{
	GENERATED_BODY()

public:
	AWorldTown();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, Category = "World|Town") int32 NumCars = 36;   // v2.7 (1 km map; was 10)
	UPROPERTY(EditAnywhere, Category = "World|Town") int32 NumWalkers = 100;
	/** cm/s on a street (~32 km/h) and through a turn */
	UPROPERTY(EditAnywhere, Category = "World|Town") float Cruise = 900.f;
	UPROPERTY(EditAnywhere, Category = "World|Town") float TurnSpeed = 420.f;
	/** lane centre from the road centre line (cm) */
	UPROPERTY(EditAnywhere, Category = "World|Town") float Lane = 175.f;

private:
	struct FPiece { FVector2D P0, P1, P2; float Len; };
	struct FCar
	{
		TWeakObjectPtr<AWorldCar> Actor;
		int32 FromI, FromJ, ToI, ToJ;   // junction nodes of the street being driven (or just left)
		int32 Turn = 0;                 // next turn at ToI,ToJ: -1 left, 0 straight, 1 right
		TArray<FPiece> Pieces;          // what is still to drive (current first)
		float T = 0.f;                  // 0..1 along Pieces[0]
		float Speed = 0.f, Wait = 0.f, Ghost = 0.f;
		FVector2D Pos = FVector2D::ZeroVector, Dir = FVector2D(1, 0);
		bool bInJunction = false;
		float PlayerBlock = 0.f, HonkCool = 0.f;   // v2.8 waiting behind the player's car: honks
	};
	struct FWalker
	{
		TWeakObjectPtr<AWorldPerson> Actor;
		int32 I, J, Sx, Sy;             // corner: junction node and which of its four corners
		FVector2D Goal = FVector2D::ZeroVector;
		float Stuck = 0.f, LastDist = 0.f;
	};
	TWeakObjectPtr<AWorldDiorama> D;
	TArray<FCar> Cars;
	TArray<FWalker> Walkers;
	FRandomStream R;
	int32 NX = 0, NY = 0;
	float LodT = 0.f;

	FVector2D Node(int32 I, int32 J) const;
	bool Valid(int32 I, int32 J) const { return I >= 0 && J >= 0 && I < NX && J < NY; }
	/** adds the street piece From -> To and the junction piece at To toward the next node; picks the turn */
	void PlanNext(FCar& C);
	static FVector2D Bez(const FPiece& P, float T) { const float U = 1.f - T; return P.P0 * (U * U) + P.P1 * (2.f * U * T) + P.P2 * (T * T); }
	static FPiece MakePiece(const FVector2D& A, const FVector2D& B, const FVector2D& C);
	FVector2D Corner(int32 I, int32 J, int32 Sx, int32 Sy) const;
	void NextCorner(FWalker& W);
	void TickCars(float Dt);
	void TickWalkers(float Dt);
};
