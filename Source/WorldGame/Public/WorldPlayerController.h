#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "WorldPlayerController.generated.h"

class AWorldCameraPawn;

/**
 * Camera controls (all in C++, no input assets):
 *   WASD / arrows  pan (Shift fast)          Q / E  turn       R / F  tilt
 *   RMB drag       orbit                     MMB drag  grab and move the land
 *   wheel          zoom toward the cursor    Home  reset view
 *   T  miniature blur on/off   H  help on/off   Esc  quit (packaged game)
 */
UCLASS()
class WORLDGAME_API AWorldPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AWorldPlayerController();

	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;
	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, Category = "World|Camera") float PanSpeed = 1.0f;        // share of the camera distance per second
	UPROPERTY(EditAnywhere, Category = "World|Camera") float TurnSpeed = 90.f;       // deg/s for Q/E
	UPROPERTY(EditAnywhere, Category = "World|Camera") float OrbitPerPixel = 0.25f;  // deg per mouse pixel (RMB)
	UPROPERTY(EditAnywhere, Category = "World|Camera") float WheelStep = 0.85f;
	UPROPERTY(EditAnywhere, Category = "World|Camera") bool bEdgePan = false;        // off by default (LOCO experience)

	bool bHelp = true;

private:
	AWorldCameraPawn* Cam() const;
	FVector2D Mouse() const;
	FVector2D ViewSize() const;
	void Wheel(float Dir);

	bool bOrbit = false;
	FVector2D OrbitLast = FVector2D::ZeroVector;
	bool bGrab = false;
	FVector GrabPoint = FVector::ZeroVector;
};
