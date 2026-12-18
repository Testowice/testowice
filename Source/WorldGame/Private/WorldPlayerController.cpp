#include "WorldPlayerController.h"
#include "WorldCameraPawn.h"
#include "WorldCar.h"
#include "WorldPerson.h"
#include "EngineUtils.h"
#include "Components/InputComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Framework/Application/SlateApplication.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

AWorldPlayerController::AWorldPlayerController()
{
	bShowMouseCursor = true;
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;
}

void AWorldPlayerController::BeginPlay()
{
	Super::BeginPlay();
	FInputModeGameAndUI InMode;
	InMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	InMode.SetHideCursorDuringCapture(false);
	SetInputMode(InMode);
}

AWorldCameraPawn* AWorldPlayerController::Cam() const { return Cast<AWorldCameraPawn>(GetPawn()); }

FVector2D AWorldPlayerController::Mouse() const
{
	float X = 0, Y = 0;
	GetMousePosition(X, Y);
	return FVector2D(X, Y);
}

FVector2D AWorldPlayerController::ViewSize() const
{
	int32 W = 0, H = 0;
	GetViewportSize(W, H);
	return FVector2D(W, H);
}

void AWorldPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	auto Bind = [this](const FKey& K, EInputEvent E, TFunction<void()> F)
	{
		FInputKeyBinding B(FInputChord(K), E);
		B.KeyDelegate.GetDelegateForManualSet().BindLambda(MoveTemp(F));
		InputComponent->KeyBindings.Add(B);
	};
	Bind(EKeys::MouseScrollUp, IE_Pressed, [this]() { Wheel(1.f); });
	Bind(EKeys::MouseScrollDown, IE_Pressed, [this]() { Wheel(-1.f); });
	Bind(EKeys::RightMouseButton, IE_Pressed, [this]() { bOrbit = true; OrbitLast = Mouse(); });
	Bind(EKeys::RightMouseButton, IE_Released, [this]() { bOrbit = false; });
	Bind(EKeys::MiddleMouseButton, IE_Pressed, [this]()
	{
		if (AWorldCameraPawn* C = Cam()) bGrab = C->GroundAt(Mouse(), ViewSize(), GrabPoint);
	});
	Bind(EKeys::MiddleMouseButton, IE_Released, [this]() { bGrab = false; });
	Bind(EKeys::Home, IE_Pressed, [this]() { Select(EWorldMode::Free); if (AWorldCameraPawn* C = Cam()) C->ResetView(); });
	Bind(EKeys::T, IE_Pressed, [this]() { if (AWorldCameraPawn* C = Cam()) C->bMiniature = !C->bMiniature; });
	Bind(EKeys::H, IE_Pressed, [this]() { bHelp = !bHelp; });
	Bind(EKeys::LeftMouseButton, IE_Pressed, [this]() { Click(); });
	Bind(EKeys::Tab, IE_Pressed, [this]()
	{
		Select(Mode == EWorldMode::Free ? EWorldMode::Car : Mode == EWorldMode::Car ? EWorldMode::Person : EWorldMode::Free);
	});
	Bind(EKeys::V, IE_Pressed, [this]() { bChase = !bChase; });
	Bind(EKeys::Escape, IE_Pressed, [this]()
	{
		if (Mode != EWorldMode::Free) { Select(EWorldMode::Free); return; }
#if !WITH_EDITOR
		UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
#endif
	});
}

void AWorldPlayerController::FindToys()
{
	if (!Car.IsValid()) { TActorIterator<AWorldCar> It(GetWorld()); if (It) Car = *It; }
	if (!Person.IsValid()) { TActorIterator<AWorldPerson> It(GetWorld()); if (It) Person = *It; }
}

void AWorldPlayerController::Select(EWorldMode M)
{
	FindToys();
	if (M == EWorldMode::Car && !Car.IsValid()) M = EWorldMode::Free;
	if (M == EWorldMode::Person && !Person.IsValid()) M = EWorldMode::Free;
	Mode = M;
	if (Car.IsValid()) Car->SetSelected(M == EWorldMode::Car);
	if (Person.IsValid()) Person->SetSelected(M == EWorldMode::Person);
	// come closer when selecting from far away
	if (AWorldCameraPawn* C = Cam())
	{
		if (M == EWorldMode::Car && C->DistGoal > 5000.f) C->DistGoal = 3800.f;
		if (M == EWorldMode::Person && C->DistGoal > 3500.f) C->DistGoal = 2200.f;
	}
}

void AWorldPlayerController::Click()
{
	AWorldCameraPawn* C = Cam();
	if (!C) return;
	FindToys();
	const FVector2D M = Mouse(), V = ViewSize();
	FVector O, D;
	if (!C->RayAt(M, V, O, D)) return;
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(WorldClick), false, C);
	const bool bHit = GetWorld()->LineTraceSingleByChannel(H, O, O + D * 200000.f, ECC_Visibility, Q);
	AActor* A = bHit ? H.GetActor() : nullptr;
	if (A && A == Car.Get()) { Select(EWorldMode::Car); return; }
	if (A && A == Person.Get()) { Select(EWorldMode::Person); return; }
	// the figure is small: a click within 30 px of it on screen picks it too
	if (Person.IsValid())
	{
		FVector2D S;
		if (ProjectWorldLocationToScreen(Person->GetActorLocation(), S) && FVector2D::Distance(S, M) < 30.f) { Select(EWorldMode::Person); return; }
	}
	if (Mode == EWorldMode::Person && Person.IsValid() && bHit) { Person->WalkTo(H.ImpactPoint); return; }
	if (Mode == EWorldMode::Car) Select(EWorldMode::Free);
}

void AWorldPlayerController::Wheel(float Dir)
{
	AWorldCameraPawn* C = Cam();
	if (!C) return;
	FVector Hit;
	const bool bHit = C->GroundAt(Mouse(), ViewSize(), Hit);
	C->ZoomBy(Dir > 0 ? WheelStep : 1.f / WheelStep, bHit ? &Hit : nullptr);
}

void AWorldPlayerController::PlayerTick(float Dt)
{
	Super::PlayerTick(Dt);
	AWorldCameraPawn* C = Cam();
	if (!C) return;

	// test shots: -world_shot=C:/path/file.png [-world_view=yaw,pitch,distM[,focusXm,focusYm]] [-world_nomini]: shot at 6 s, quit at 9 s
	// v2 toy tests: -world_mode=car|person, -world_drive=throttle,steer (held from 1 s), -world_walk=dxM,dyM (figure walks
	// that far from where it stands, at 1 s); the view's distance/pitch still come from -world_view
	static float TestThrottle = 0.f, TestSteer = 0.f;
	static bool bTestDrive = false;
	{
		static FString ShotPath;
		static bool bParsed = false, bShot = false, bToyDone = false;
		if (!bToyDone && GetWorld()->GetRealTimeSeconds() > 1.0)
		{
			bToyDone = true;
			FString S;
			if (FParse::Value(FCommandLine::Get(), TEXT("-world_mode="), S))
			{
				const float KeepDist = C->DistGoal;
				Select(S == TEXT("car") ? EWorldMode::Car : S == TEXT("person") ? EWorldMode::Person : EWorldMode::Free);
				C->DistGoal = KeepDist;
			}
			if (FParse::Value(FCommandLine::Get(), TEXT("-world_drive="), S, false))
			{
				TArray<FString> P; S.ParseIntoArray(P, TEXT(","));
				if (P.Num() >= 2) { bTestDrive = true; TestThrottle = FCString::Atof(*P[0]); TestSteer = FCString::Atof(*P[1]); }
			}
			if (FParse::Value(FCommandLine::Get(), TEXT("-world_walk="), S, false) && Person.IsValid())
			{
				TArray<FString> P; S.ParseIntoArray(P, TEXT(","));
				if (P.Num() >= 2) Person->WalkTo(Person->GetActorLocation() + FVector(FCString::Atof(*P[0]) * 100.f, FCString::Atof(*P[1]) * 100.f, -100.f));
			}
		}
		if (!bParsed)
		{
			bParsed = true;
			FParse::Value(FCommandLine::Get(), TEXT("-world_shot="), ShotPath);
			FString View;
			if (FParse::Value(FCommandLine::Get(), TEXT("-world_view="), View, false))
			{
				TArray<FString> P; View.ParseIntoArray(P, TEXT(","));
				if (P.Num() >= 5) C->SetFocusNow(FVector(FCString::Atof(*P[3]) * 100.f, FCString::Atof(*P[4]) * 100.f, 0.f));
				if (P.Num() >= 3) { C->Yaw = C->YawGoal = FCString::Atof(*P[0]); C->Pitch = C->PitchGoal = FCString::Atof(*P[1]); C->Dist = C->DistGoal = FCString::Atof(*P[2]) * 100.f; }
			}
			if (FParse::Param(FCommandLine::Get(), TEXT("world_nomini"))) C->bMiniature = false;
			if (!ShotPath.IsEmpty()) bHelp = false;
		}
		if (!ShotPath.IsEmpty())
		{
			const double T = GetWorld()->GetRealTimeSeconds();
			static double NextLog = 1.0;
			if (T > NextLog)
			{
				NextLog += 1.0;
				if (Car.IsValid()) UE_LOG(LogTemp, Log, TEXT("WORLDTEST t=%.0f car at %.1f %.1f m yaw %.0f speed %.1f km/h"), T, Car->GetActorLocation().X / 100.f, Car->GetActorLocation().Y / 100.f, Car->Yaw, Car->GetSpeedKmh());
				if (Person.IsValid()) UE_LOG(LogTemp, Log, TEXT("WORLDTEST t=%.0f figure at %.1f %.1f m walking %d leg %.0f"), T, Person->GetActorLocation().X / 100.f, Person->GetActorLocation().Y / 100.f, Person->IsWalking() ? 1 : 0, Person->LegL->GetRelativeRotation().Pitch);
			}
			if (!bShot && T > 6.0) { bShot = true; FScreenshotRequest::RequestScreenshot(ShotPath, false, false); }
			if (T > 9.0) { ShotPath.Empty(); UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false); }
		}
	}

	const float Fast = (IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift)) ? 3.f : 1.f;
	FVector2D Pan(0, 0);
	if (IsInputKeyDown(EKeys::W) || IsInputKeyDown(EKeys::Up)) Pan.Y += 1;
	if (IsInputKeyDown(EKeys::S) || IsInputKeyDown(EKeys::Down)) Pan.Y -= 1;
	if (IsInputKeyDown(EKeys::D) || IsInputKeyDown(EKeys::Right)) Pan.X += 1;
	if (IsInputKeyDown(EKeys::A) || IsInputKeyDown(EKeys::Left)) Pan.X -= 1;

	const FVector2D M = Mouse(), V = ViewSize();
	FindToys();
	if (Mode == EWorldMode::Car && !Car.IsValid()) Mode = EWorldMode::Free;
	if (Mode == EWorldMode::Person && !Person.IsValid()) Mode = EWorldMode::Free;
	if (Mode == EWorldMode::Car)
	{
		// WASD drives; the camera keeps the car in the middle (and turns behind it in chase mode)
		Car->SetInput(bTestDrive ? TestThrottle : Pan.Y, bTestDrive ? TestSteer : Pan.X, Fast > 1.f);
		Pan = FVector2D::ZeroVector;
		C->FocusGoal = Car->GetActorLocation();
		if (bChase && FMath::Abs(Car->Speed) > 150.f && !bOrbit)
		{
			C->YawGoal += FMath::FindDeltaAngleDegrees(C->YawGoal, Car->Yaw) * FMath::Min(1.f, 1.6f * Dt);
		}
	}
	else if (Mode == EWorldMode::Person)
	{
		// WASD walks relative to the camera; the camera follows the figure
		FVector2D Dir(0, 0);
		if (!Pan.IsZero())
		{
			const FRotator R(0.f, C->Yaw, 0.f);
			const FVector W3 = FRotationMatrix(R).GetUnitAxis(EAxis::Y) * Pan.X + R.Vector() * Pan.Y;
			Dir = FVector2D(W3.X, W3.Y);
		}
		Person->SetDirectInput(Dir, Fast > 1.f);
		Pan = FVector2D::ZeroVector;
		C->FocusGoal = Person->GetActorLocation();
	}
	if (bEdgePan && V.X > 0 && !bOrbit && !bGrab && Mode == EWorldMode::Free)
	{
		const float E = 6.f;
		if (M.X <= E) Pan.X -= 1; else if (M.X >= V.X - E) Pan.X += 1;
		if (M.Y <= E) Pan.Y += 1; else if (M.Y >= V.Y - E) Pan.Y -= 1;
	}
	if (!Pan.IsZero()) C->PanBy(Pan.GetSafeNormal() * C->DistGoal * PanSpeed * Fast * Dt);

	float Turn = 0, Tilt = 0;
	if (IsInputKeyDown(EKeys::Q)) Turn += 1;
	if (IsInputKeyDown(EKeys::E)) Turn -= 1;
	if (IsInputKeyDown(EKeys::R)) Tilt -= 1;
	if (IsInputKeyDown(EKeys::F)) Tilt += 1;
	if (Turn != 0 || Tilt != 0) C->OrbitBy(Turn * TurnSpeed * Dt, Tilt * TurnSpeed * 0.6f * Dt);

	if (bOrbit)
	{
		const FVector2D D = M - OrbitLast;
		OrbitLast = M;
		C->OrbitBy(D.X * OrbitPerPixel, -D.Y * OrbitPerPixel);
	}
	if (bGrab)
	{
		// the ground point picked on press stays under the cursor
		FVector Now;
		if (C->GroundAt(M, V, Now, GrabPoint.Z))
		{
			FVector Delta = GrabPoint - Now; Delta.Z = 0;
			C->SetFocusNow(C->Focus + Delta);
		}
	}
}
