#include "WorldDebris.h"
#include "WorldDiorama.h"
#include "WorldCar.h"
#include "WorldPerson.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"

AWorldDebris::AWorldDebris()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 1.f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

AWorldDebris* AWorldDebris::Get(const UWorld* W)
{
	TActorIterator<AWorldDebris> It(W);
	return It ? *It : nullptr;
}

void AWorldDebris::BeginPlay()
{
	Super::BeginPlay();
	TActorIterator<AWorldDiorama> It(GetWorld());
	if (It) D = *It;
	// piece sets by prop name: SM_Kit<Prop>_P00.. until one is missing
	for (const TCHAR* Name : { TEXT("Fence"), TEXT("Lamp"), TEXT("Bench"), TEXT("Porch"), TEXT("Railing") })
	{
		TArray<TObjectPtr<UStaticMesh>>& Set = Sets.Add(Name);
		for (int32 i = 0; i < 64; ++i)
		{
			const FString P = FString::Printf(TEXT("/Game/World/Debris/SM_Kit%s_P%02d.SM_Kit%s_P%02d"), Name, i, Name, i);
			UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *P, nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!M) break;
			Set.Add(M);
			Keep.Add(M);
		}
	}
	for (int32 i = 0; i < 4; ++i)
		if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/World/Debris/SM_KitChunk%d.SM_KitChunk%d"), i, i), nullptr, LOAD_NoWarn | LOAD_Quiet)) Chunks.Add(M);
	UE_LOG(LogTemp, Log, TEXT("WORLDDEBRIS sets fence %d lamp %d bench %d porch %d railing %d chunks %d"), Sets[TEXT("Fence")].Num(), Sets[TEXT("Lamp")].Num(), Sets[TEXT("Bench")].Num(), Sets[TEXT("Porch")].Num(), Sets[TEXT("Railing")].Num(), Chunks.Num());
}

FVector AWorldDebris::PlayerAt() const
{
	if (const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
		if (const APawn* P = PC->GetPawn()) return P->GetActorLocation();   // the camera focus follows the player
	return FVector::ZeroVector;
}

UMaterialInterface* AWorldDebris::TintOf(UMaterialInterface* Parent, const FLinearColor& Tint)
{
	if (!Parent || Tint.Equals(FLinearColor::White, 0.01f)) return Parent;
	const FString Key = FString::Printf(TEXT("%s_%.2f_%.2f_%.2f"), *Parent->GetName(), Tint.R, Tint.G, Tint.B);
	if (TObjectPtr<UMaterialInstanceDynamic>* Found = Tinted.Find(Key)) return *Found;
	// the diorama tints instances with per-instance data; a loose piece gets the same colour baked into its own instance
	FLinearColor Base(1, 1, 1);
	Parent->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("Color")), Base);
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Parent, this);
	M->SetVectorParameterValue(TEXT("Color"), FLinearColor(Base.R * Tint.R, Base.G * Tint.G, Base.B * Tint.B));
	Tinted.Add(Key, M);
	return M;
}

void AWorldDebris::Spawn(UStaticMesh* M, const FTransform& At, const FVector& Vel, const FVector& Spin, UInstancedStaticMeshComponent* From, const FLinearColor& Tint)
{
	if (!M) return;
	// the piece's own box, in the prop's space, scaled with the instance
	const FBox B = M->GetBoundingBox();
	const FVector S = At.GetScale3D().GetAbs();
	const FVector C = B.GetCenter(), E = (B.GetExtent() * S).ComponentMax(FVector(2.f));

	UBoxComponent* Bx = NewObject<UBoxComponent>(this);
	Bx->SetBoxExtent(E, false);
	Bx->SetWorldTransform(FTransform(At.GetRotation(), At.TransformPosition(C)));
	Bx->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Bx->SetCollisionObjectType(ECC_PhysicsBody);
	Bx->SetCollisionResponseToAllChannels(ECR_Ignore);
	Bx->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Bx->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	Bx->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);   // the car and other pieces
	Bx->SetHiddenInGame(true);
	Bx->SetupAttachment(RootComponent);
	Bx->RegisterComponent();
	Bx->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);

	UStaticMeshComponent* Mc = NewObject<UStaticMeshComponent>(this);
	Mc->SetStaticMesh(M);
	Mc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mc->SetupAttachment(Bx);
	Mc->SetRelativeLocation(-C * S);
	Mc->SetRelativeScale3D(At.GetScale3D());
	for (int32 s = 0; s < Mc->GetNumMaterials(); ++s)
	{
		UMaterialInterface* Mat = nullptr;
		if (From)
		{
			// same material as the prop had on the slot of this name
			const FName Slot = M->GetStaticMaterials().IsValidIndex(s) ? M->GetStaticMaterials()[s].MaterialSlotName : NAME_None;
			const int32 Fi = From->GetMaterialIndex(Slot);
			Mat = From->GetMaterial(Fi != INDEX_NONE ? Fi : 0);
		}
		Mc->SetMaterial(s, TintOf(Mat, Tint));
	}
	Mc->RegisterComponent();

	Bx->SetLinearDamping(0.1f);
	Bx->SetAngularDamping(0.3f);
	Bx->SetSimulatePhysics(true);
	Bx->SetPhysicsLinearVelocity(Vel);
	Bx->SetPhysicsAngularVelocityInDegrees(Spin);
	Pieces.Add({ Bx, Mc });
}

float AWorldDebris::BreakSpeed(const FString& Kit)
{
	if (Kit == TEXT("Fence")) return 220.f;     // 8 km/h
	if (Kit == TEXT("Bench")) return 250.f;
	if (Kit == TEXT("Porch")) return 330.f;
	if (Kit == TEXT("Lamp")) return 420.f;      // 15 km/h
	if (Kit == TEXT("Railing")) return 600.f;   // 22 km/h: a slow car still stops at the bridge edge
	return 1e9f;
}

bool AWorldDebris::TryBreak(UPrimitiveComponent* Comp, int32 Item, const FVector& Point, const FVector& Vel, float Closing)
{
	UInstancedStaticMeshComponent* Ism = Cast<UInstancedStaticMeshComponent>(Comp);
	if (!Ism || !D.IsValid()) return false;
	const int32 K = D->KitIndexOf(Ism);
	if (K == INDEX_NONE) return false;
	const TArray<TObjectPtr<UStaticMesh>>* Set = Sets.Find(D->KitNameOf(K));
	if (!Set || Set->Num() == 0) return false;
	if (Closing < BreakSpeed(D->KitNameOf(K))) return false;
	// which instance: the hit's own index if it is near, else the nearest one around the impact
	FTransform T;
	auto Near = [&](int32 I) { return I >= 0 && I < Ism->GetInstanceCount() && Ism->GetInstanceTransform(I, T, true) && FVector::Dist(T.GetLocation(), Point) < 600.f && T.GetScale3D().X > 0.01f; };
	if (!Near(Item))
	{
		Item = INDEX_NONE;
		float Best = 1e9f;
		for (int32 I : Ism->GetInstancesOverlappingSphere(Point, 80.f, true))
		{
			FTransform Ti;
			if (!Ism->GetInstanceTransform(I, Ti, true) || Ti.GetScale3D().X < 0.01f) continue;
			const float Dd = FVector::Dist(Ti.GetLocation(), Point);
			if (Dd < Best) { Best = Dd; Item = I; }
		}
		if (Item == INDEX_NONE || !Ism->GetInstanceTransform(Item, T, true)) return false;
	}
	FLinearColor Tint = FLinearColor::White;
	if (Ism->NumCustomDataFloats >= 3 && Ism->PerInstanceSMCustomData.IsValidIndex(Item * Ism->NumCustomDataFloats + 2))
	{
		const int32 O = Item * Ism->NumCustomDataFloats;
		Tint = FLinearColor(Ism->PerInstanceSMCustomData[O], Ism->PerInstanceSMCustomData[O + 1], Ism->PerInstanceSMCustomData[O + 2]);
	}
	// the prop is gone (tiny, far under the table: keeps the instance numbers), its pieces take its place
	Ism->UpdateInstanceTransform(Item, FTransform(FQuat::Identity, FVector(0, 0, -100000.f), FVector(0.001f)), true, true, true);
	D->OnKitBroken(K, Item);
	UE_LOG(LogTemp, Log, TEXT("WORLDDEBRIS broke %s #%d pieces %d (all %d)"), *D->KitNameOf(K), Item, Set->Num(), Pieces.Num() + Set->Num());
	const FVector Push = Vel * 0.75f;
	for (UStaticMesh* M : *Set)
	{
		const FVector Rnd(FMath::FRandRange(-180.f, 180.f), FMath::FRandRange(-180.f, 180.f), FMath::FRandRange(80.f, 380.f));
		const FVector Spin(FMath::FRandRange(-360.f, 360.f), FMath::FRandRange(-360.f, 360.f), FMath::FRandRange(-360.f, 360.f));
		Spawn(M, T, Push * FMath::FRandRange(0.5f, 1.f) + Rnd, Spin, Ism, Tint);
	}
	Trim();
	return true;
}

void AWorldDebris::Chips(UPrimitiveComponent* Wall, int32 Item, const FVector& Point, const FVector& Normal, const FVector& Vel, int32 Count)
{
	if (Chunks.Num() == 0) return;
	UInstancedStaticMeshComponent* Ism = Cast<UInstancedStaticMeshComponent>(Wall);
	FLinearColor Tint = FLinearColor::White;
	if (Ism && Ism->NumCustomDataFloats >= 3 && Ism->PerInstanceSMCustomData.IsValidIndex(Item * Ism->NumCustomDataFloats + 2))
	{
		const int32 O = Item * Ism->NumCustomDataFloats;
		Tint = FLinearColor(Ism->PerInstanceSMCustomData[O], Ism->PerInstanceSMCustomData[O + 1], Ism->PerInstanceSMCustomData[O + 2]);
	}
	// v2.9 the clay inside is white: chips from the dark plinth or roof are never darker than this
	Tint = FLinearColor(FMath::Max(Tint.R, 0.85f), FMath::Max(Tint.G, 0.85f), FMath::Max(Tint.B, 0.85f));
	UE_LOG(LogTemp, Log, TEXT("WORLDDEBRIS chips %d at %s from %s item %d tint %s mat %s"), Count, *Point.ToString(), *Wall->GetName(), Item, *Tint.ToString(), Wall->GetMaterial(0) ? *Wall->GetMaterial(0)->GetName() : TEXT("-"));
	for (int32 i = 0; i < Count; ++i)
	{
		const FVector At = Point + Normal * 25.f + FVector(FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(0.f, 80.f));
		const FVector V = Normal * FMath::FRandRange(150.f, 450.f) + Vel * FMath::FRandRange(0.1f, 0.35f) + FVector(0, 0, FMath::FRandRange(100.f, 300.f));
		const FVector Spin(FMath::FRandRange(-500.f, 500.f), FMath::FRandRange(-500.f, 500.f), FMath::FRandRange(-500.f, 500.f));
		Spawn(Chunks[FMath::RandRange(0, Chunks.Num() - 1)], FTransform(FRotator(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f), 0.f).Quaternion(), At), V, Spin, Ism, Tint);
	}
	Trim();
}

void AWorldDebris::Trim()
{
	if (Pieces.Num() <= MaxPieces) return;
	// over the cap: the oldest pieces far from the player go first (near ones stay as they are)
	const FVector P = PlayerAt();
	int32 Over = Pieces.Num() - MaxPieces;
	for (int32 i = 0; i < Pieces.Num() && Over > 0;)
	{
		UBoxComponent* B = Pieces[i].Box.Get();
		if (!B || FVector::Dist2D(B->GetComponentLocation(), P) > KeepNear)
		{
			if (UStaticMeshComponent* M = Pieces[i].Mesh.Get()) M->DestroyComponent();
			if (B) B->DestroyComponent();
			Pieces.RemoveAt(i);
			--Over;
		}
		else ++i;
	}
	// all near: then simply the oldest
	while (Over-- > 0 && Pieces.Num() > 0)
	{
		if (UStaticMeshComponent* M = Pieces[0].Mesh.Get()) M->DestroyComponent();
		if (UBoxComponent* B = Pieces[0].Box.Get()) B->DestroyComponent();
		Pieces.RemoveAt(0);
	}
}

void AWorldDebris::Tick(float Dt)
{
	Super::Tick(Dt);
	// pieces that fell off the table are gone for good
	for (int32 i = Pieces.Num() - 1; i >= 0; --i)
	{
		UBoxComponent* B = Pieces[i].Box.Get();
		if (B && B->GetComponentLocation().Z > -3000.f) continue;
		if (UStaticMeshComponent* M = Pieces[i].Mesh.Get()) M->DestroyComponent();
		if (B) B->DestroyComponent();
		Pieces.RemoveAt(i);
	}
}
