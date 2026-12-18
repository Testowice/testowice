#pragma once

#include "CoreMinimal.h"

class AActor;
class UMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UWorld;

/** Small helpers shared by the toys (car, person): clay materials, ground height, sliding moves. */
namespace WorldToy
{
	/** Clay and dark instances of the toy material (same values as the diorama clay). */
	void MakeMats(UObject* Outer, UMaterialInterface* Base, UMaterialInstanceDynamic*& OutClay, UMaterialInstanceDynamic*& OutDark);
	/** Soft grey for the selection ring and the walk target disc (visible on clay, not as heavy as Dark). */
	UMaterialInstanceDynamic* MakeMark(UObject* Outer, UMaterialInterface* Base);
	/** Puts Dark on slots whose name contains "Dark", Clay on the rest. */
	void ApplyMats(UMeshComponent* C, UMaterialInstanceDynamic* Clay, UMaterialInstanceDynamic* Dark);
	/** Ground height (top of land, roads, ponds; only world-static things) at XY, probing down from FromZ + 30 cm
	 *  (so tree crowns and roofs above are not taken for ground), or Fallback when nothing is there. */
	float GroundZ(const UWorld* W, const FVector2D& XY, float FromZ, float Fallback, const AActor* Ignore);
	/**
	 * Moves the actor's root by Delta with a sweep; on a hit it slides along the wall (one retry).
	 * Returns how square the hit was (0 = no hit or grazing, 1 = straight into it).
	 * When it starts stuck inside something, it moves without a sweep so it can get out.
	 */
	float MoveSlide(AActor* A, const FVector& Delta);
}
