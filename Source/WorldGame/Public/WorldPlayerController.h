#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "WorldPlayerController.generated.h"

class AWorldCameraPawn;
class AWorldCar;
class AWorldPerson;

/** what WASD and the left click control */
enum class EWorldMode : uint8 { Free, Car, Person };

/**
 * Camera controls (all in C++, no input assets):
 *   WASD / arrows  pan (Shift fast)          Q / E  turn       R / F  tilt
 *   RMB drag       orbit                     MMB drag  grab and move the land
 *   wheel          zoom toward the cursor    Home  reset view
 *   T  miniature blur on/off   H  help on/off   Esc  quit (packaged game)
 * v2 toys:
 *   LMB on the car / figure  select it (camera follows)     Tab  next: free camera > car > figure
 *   car:    WASD / arrows drive (Shift faster), V chase camera on/off, LMB on the ground = back to free camera
 *   figure: LMB on the ground = walk there, WASD walk (Shift run)
 *   Esc  back to free camera (then quits in the packaged game)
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
	EWorldMode Mode = EWorldMode::Free;
	/** camera turns to look along the car */
	bool bChase = true;
	AWorldCar* GetCar() const { return Car.Get(); }
	AWorldPerson* GetPerson() const { return Person.Get(); }
	void Select(EWorldMode M);

private:
	AWorldCameraPawn* Cam() const;
	FVector2D Mouse() const;
	FVector2D ViewSize() const;
	void Wheel(float Dir);
	void Click();
	void FindToys();
	TWeakObjectPtr<AWorldCar> Car;
	TWeakObjectPtr<AWorldPerson> Person;

	bool bOrbit = false;
	FVector2D OrbitLast = FVector2D::ZeroVector;
	bool bGrab = false;
	FVector GrabPoint = FVector::ZeroVector;
};
