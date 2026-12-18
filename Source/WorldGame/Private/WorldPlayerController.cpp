#include "WorldPlayerController.h"
#include "WorldCameraPawn.h"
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
	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	SetInputMode(Mode);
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
	Bind(EKeys::Home, IE_Pressed, [this]() { if (AWorldCameraPawn* C = Cam()) C->ResetView(); });
	Bind(EKeys::T, IE_Pressed, [this]() { if (AWorldCameraPawn* C = Cam()) C->bMiniature = !C->bMiniature; });
	Bind(EKeys::H, IE_Pressed, [this]() { bHelp = !bHelp; });
	Bind(EKeys::Escape, IE_Pressed, [this]()
	{
#if !WITH_EDITOR
		UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
#endif
	});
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
	{
		static FString ShotPath;
		static bool bParsed = false, bShot = false;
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
	if (bEdgePan && V.X > 0 && !bOrbit && !bGrab)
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
