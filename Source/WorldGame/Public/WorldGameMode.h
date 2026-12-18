#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "WorldGameMode.generated.h"

/** Sets the camera pawn, controller and HUD; adds the test diorama, lighting, car and figure if the map has none. */
UCLASS()
class WORLDGAME_API AWorldGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AWorldGameMode();
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	/** v2: puts a toy car and a toy figure on a road (after the diorama has built itself) if the map has none. */
	virtual void StartPlay() override;
};
