#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "WorldPlayerController.generated.h"

class AWorldCameraPawn;
class AWorldCar;
class AWorldPerson;
class UWorldSfx;
class UWorldAmbient;
class UAudioComponent;

/** what WASD and the left click control */
enum class EWorldMode : uint8 { Free, Car, Person };

/**
 * Camera controls (all in C++, no input assets):
 *   WASD / arrows  pan (Shift fast)          Q / E  turn       R / F  tilt
 *   RMB drag       orbit                     MMB drag  grab and move the land
 *   wheel          zoom toward the cursor    Home  reset view
 *   T  miniature blur on/off   H  help on/off   Esc  quit (packaged game)
 * v2.1 (author): the player is the figure; WASD walks it (Shift run) or drives the car (Shift faster),
 *   Tab gets in (standing at the driver's door, the car's left side) / out (v2.4, was Space), LMB on the ground walks there around houses, LMB on the car walks to it and gets in,
 *   the mouse is the camera (RMB orbit, wheel zoom, MMB drag look around: the camera returns when the player moves),
 *   v2.5: V first / third person, Space handbrake, B horn, Z / C indicators, X hazard lights, N 12 hours on, Backspace puts the car back on its wheels, Home resets the view.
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
	/** v2.4 minimap (M) */
	bool bMinimap = true;
	EWorldMode Mode = EWorldMode::Free;
	/** camera turns to look along the car */
	bool bChase = true;
	/** v2.5 (V): first person on foot and in the car */
	bool bFirstPerson = false;
	AWorldCar* GetCar() const { return Car.Get(); }
	AWorldPerson* GetPerson() const { return Person.Get(); }
	void Select(EWorldMode M);
	void ToggleCar();
	bool NearCar() const;

	// v2.9.1 (author "stworz menu z opcjami - panel po lewej stronie"): options panel on the left, Esc opens / closes, the game pauses
	/** v2.9.4 start screen: Graj, Opcje, Wyjdz over a flight round the town */
	bool bTitle = true;
	int32 TitleSel = 0;
	float TitleT = 0.f;
	mutable TArray<FBox2D> TitleBoxes;
	void TitlePick(int32 i);
	bool bMenu = false;
	int32 MenuSel = 0;
	bool bShowFps = false;
	float Volume = 1.f;
	int32 MenuLook = -1;   // last picked time of day: 0 day, 1 sunset, 2 evening, 3 night (-1 none yet)
	/** rows: label and value text */
	void MenuRows(TArray<TPair<FString, FString>>& Out) const;
	/** HUD writes each row's screen box (for the mouse) */
	mutable TArray<FBox2D> MenuBoxes;
	void MenuChange(int32 Row, int32 Dir);
	void SetMenu(bool b);
	/** how far out from the car's centre line (cm) on the driver's (left) side the figure can get in */
	UPROPERTY(EditAnywhere, Category = "World|Toys") float EnterRange = 330.f;

private:
	AWorldCameraPawn* Cam() const;
	FVector2D Mouse() const;
	FVector2D ViewSize() const;
	void Wheel(float Dir);
	void Click();
	void FindToys();
	bool bFollow = true, bEnterOnArrive = false, bStarted = false;
	// v2.5: first person (V), the player's own sounds (footsteps) and the background (wind, birds, crickets)
	void ToggleView() { bFirstPerson = !bFirstPerson; }
	void SyncView();
	void TickSounds(float Dt);
	UPROPERTY(Transient) TObjectPtr<UWorldSfx> Sfx;
	UPROPERTY(Transient) TObjectPtr<UWorldAmbient> Ambient;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> SfxComp;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> AmbientComp;
	int32 LastFoot = 0;
	bool bFpTargetCar = false;
	TWeakObjectPtr<AWorldCar> Car;
	TWeakObjectPtr<AWorldPerson> Person;

	bool bOrbit = false;
	FVector2D OrbitLast = FVector2D::ZeroVector;
	bool bGrab = false;
	FVector GrabPoint = FVector::ZeroVector;
};
