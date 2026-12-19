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
private:
	/** v2.4: map of the area around the player, turned with the camera (camera forward = up), bottom right */
	void DrawMinimap(const class AWorldPlayerController* PC);
	/** v2.9.1 options menu: a panel on the left (Esc) */
	void DrawMenu(const class AWorldPlayerController* PC);
	/** v2.9.4 start screen: the town board and Graj / Opcje / Wyjdz */
	void DrawTitle(const class AWorldPlayerController* PC);
	UPROPERTY(Transient) TObjectPtr<class UTexture2D> SignTex;
public:
	AWorldHUD();
};
