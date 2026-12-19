#include "WorldGameMode.h"
#include "WorldCameraPawn.h"
#include "WorldPlayerController.h"
#include "WorldHUD.h"
#include "WorldDiorama.h"
#include "WorldLighting.h"
#include "WorldCar.h"
#include "WorldPerson.h"
#include "WorldTown.h"
#include "WorldDebris.h"
#include "EngineUtils.h"
#include "WorldToyKit.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

AWorldGameMode::AWorldGameMode()
{
	DefaultPawnClass = AWorldCameraPawn::StaticClass();
	PlayerControllerClass = AWorldPlayerController::StaticClass();
	HUDClass = AWorldHUD::StaticClass();
}

void AWorldGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	UWorld* W = GetWorld();
	if (!TActorIterator<AWorldDiorama>(W)) W->SpawnActor<AWorldDiorama>();
	if (!TActorIterator<AWorldLighting>(W)) W->SpawnActor<AWorldLighting>();
}

void AWorldGameMode::StartPlay()
{
	Super::StartPlay();   // actors' BeginPlay ran: the diorama knows its roads now
	UWorld* W = GetWorld();
	TActorIterator<AWorldDiorama> It(W);
	AWorldDiorama* D = It ? *It : nullptr;
	// a road along X near the middle, between two crossing roads, so the car starts on a straight
	FVector2D At(0, 0);
	if (D && D->RoadsAlongX.Num() > 0 && D->RoadsAlongY.Num() > 1)
	{
		float BestY = D->RoadsAlongX[0];
		for (float Y : D->RoadsAlongX) if (FMath::Abs(Y) < FMath::Abs(BestY)) BestY = Y;
		int32 k = 0;
		for (int32 i = 1; i < D->RoadsAlongY.Num(); ++i) if (FMath::Abs(D->RoadsAlongY[i]) < FMath::Abs(D->RoadsAlongY[k])) k = i;
		const int32 k2 = k + 1 < D->RoadsAlongY.Num() ? k + 1 : k - 1;
		At = FVector2D((D->RoadsAlongY[k] + D->RoadsAlongY[k2]) * 0.5f, BestY - D->RoadWidth * 0.2f);
	}
	if (D) UE_LOG(LogTemp, Log, TEXT("WORLDSTART at %.0f %.0f surface %.0f terrain %.0f trace %.0f"), At.X, At.Y, D->SurfaceZ(At), D->TerrainZ(At), WorldToy::GroundZ(W, At, 3000.f, -99999.f, nullptr));
	if (!TActorIterator<AWorldCar>(W))
		if (AWorldCar* Car = W->SpawnActor<AWorldCar>(FVector(At.X, At.Y, 200.f), FRotator::ZeroRotator)) Car->PlaceAt(At, 0.f);
	if (!TActorIterator<AWorldPerson>(W))
	{
		const FVector2D P = At + FVector2D(650.f, D ? D->RoadWidth * 0.42f : 300.f);
		if (AWorldPerson* Pe = W->SpawnActor<AWorldPerson>(FVector(P.X, P.Y, 200.f), FRotator::ZeroRotator)) Pe->PlaceAt(P, -150.f);
	}
	// v2.5: traffic and walkers (after the player's car and figure)
	if (!TActorIterator<AWorldTown>(W) && !FParse::Param(FCommandLine::Get(), TEXT("world_notown"))) W->SpawnActor<AWorldTown>();
	if (!TActorIterator<AWorldDebris>(W)) W->SpawnActor<AWorldDebris>();   // v2.6 broken props and chips
}
