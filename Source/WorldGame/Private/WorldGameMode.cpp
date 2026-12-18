#include "WorldGameMode.h"
#include "WorldCameraPawn.h"
#include "WorldPlayerController.h"
#include "WorldHUD.h"
#include "WorldDiorama.h"
#include "WorldLighting.h"
#include "EngineUtils.h"
#include "Engine/World.h"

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
