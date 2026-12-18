#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "WorldHUD.generated.h"

/** Minimal text HUD: controls help (H) and camera numbers. Real UI comes later. */
UCLASS()
class WORLDGAME_API AWorldHUD : public AHUD
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;
};
