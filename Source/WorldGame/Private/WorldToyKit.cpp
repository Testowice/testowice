#include "WorldToyKit.h"
#include "Components/MeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace WorldToy
{
	void MakeMats(UObject* Outer, UMaterialInterface* Base, UMaterialInstanceDynamic*& OutClay, UMaterialInstanceDynamic*& OutDark)
	{
		UMaterialInterface* B = Base ? Base : UMaterial::GetDefaultMaterial(MD_Surface);
		OutClay = UMaterialInstanceDynamic::Create(B, Outer);
		OutClay->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.82f, 0.82f, 0.82f));
		OutClay->SetScalarParameterValue(TEXT("Roughness"), 0.85f);
		OutDark = UMaterialInstanceDynamic::Create(B, Outer);
		OutDark->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.16f, 0.16f, 0.17f));
		OutDark->SetScalarParameterValue(TEXT("Roughness"), 0.55f);
	}

	UMaterialInstanceDynamic* MakeMark(UObject* Outer, UMaterialInterface* Base)
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base ? Base : UMaterial::GetDefaultMaterial(MD_Surface), Outer);
		M->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.42f, 0.41f, 0.40f));
		M->SetScalarParameterValue(TEXT("Roughness"), 0.9f);
		return M;
	}

	void ApplyMats(UMeshComponent* C, UMaterialInstanceDynamic* Clay, UMaterialInstanceDynamic* Dark)
	{
		if (!C) return;
		const TArray<FName> Names = C->GetMaterialSlotNames();
		const int32 N = FMath::Max(C->GetNumMaterials(), Names.Num());
		for (int32 i = 0; i < N; ++i)
		{
			const bool bDark = Names.IsValidIndex(i) && Names[i].ToString().Contains(TEXT("Dark"));
			C->SetMaterial(i, bDark ? Dark : Clay);
		}
	}

	float GroundZ(const UWorld* W, const FVector2D& XY, float FromZ, float Fallback, const AActor* Ignore)
	{
		if (!W) return Fallback;
		FHitResult H;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(WorldToyGround), false, Ignore);
		const FVector A(XY.X, XY.Y, FromZ + 30.f), B(XY.X, XY.Y, FromZ - 4000.f);
		if (W->LineTraceSingleByObjectType(H, A, B, FCollisionObjectQueryParams(ECC_WorldStatic), Q)) return H.ImpactPoint.Z;
		return Fallback;
	}

	float MoveSlide(AActor* A, const FVector& Delta)
	{
		if (!A || Delta.IsNearlyZero()) return 0.f;
		FHitResult Hit;
		A->SetActorLocation(A->GetActorLocation() + Delta, true, &Hit);
		if (!Hit.bBlockingHit) return 0.f;
		if (Hit.bStartPenetrating)
		{
			A->SetActorLocation(A->GetActorLocation() + Delta, false);
			return 0.f;
		}
		FVector N = Hit.ImpactNormal; N.Z = 0.f;
		if (!N.Normalize()) return 0.f;
		const float Square = FMath::Abs(FVector::DotProduct(Delta.GetSafeNormal2D(), N));
		FVector Rest = Delta * (1.f - Hit.Time);
		Rest -= N * FVector::DotProduct(Rest, N);
		Rest.Z = 0.f;
		if (!Rest.IsNearlyZero()) A->SetActorLocation(A->GetActorLocation() + Rest, true);
		return Square;
	}
}
