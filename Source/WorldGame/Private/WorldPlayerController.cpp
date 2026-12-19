#include "WorldPlayerController.h"
#include "WorldCameraPawn.h"
#include "WorldCar.h"
#include "WorldPerson.h"
#include "WorldToyKit.h"
#include "WorldLighting.h"
#include "WorldDiorama.h"
#include "WorldSound.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/CameraComponent.h"
#include "EngineUtils.h"
#include "RenderCore.h"
#include "RHI.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/InputComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Framework/Application/SlateApplication.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "AudioDevice.h"

AWorldPlayerController::AWorldPlayerController()
{
	bShowMouseCursor = true;
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;
}

void AWorldPlayerController::BeginPlay()
{
	Super::BeginPlay();
	// v2.9.4 test runs skip the start screen (-world_title shows it anyway)
	const TCHAR* Cl = FCommandLine::Get();
	if ((FCString::Strifind(Cl, TEXT("-world_shot=")) || FCString::Strifind(Cl, TEXT("-world_mode=")) || FCString::Strifind(Cl, TEXT("-world_crash="))) && !FParse::Param(Cl, TEXT("world_title"))) bTitle = false;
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
		if (bGrab) bFollow = false;   // free look around; the camera comes back when the player moves
	});
	Bind(EKeys::MiddleMouseButton, IE_Released, [this]() { bGrab = false; });
	Bind(EKeys::Home, IE_Pressed, [this]() { if (AWorldCameraPawn* C = Cam()) { C->ResetView(); C->DistGoal = Mode == EWorldMode::Car ? 3800.f : 2200.f; } bFollow = true; });
	Bind(EKeys::T, IE_Pressed, [this]() { if (AWorldCameraPawn* C = Cam()) C->bMiniature = !C->bMiniature; });
	Bind(EKeys::H, IE_Pressed, [this]() { bHelp = !bHelp; });
	Bind(EKeys::Tab, IE_Pressed, [this]() { ToggleCar(); });   // v2.4: Tab in / out (was Space)
	Bind(EKeys::BackSpace, IE_Pressed, [this]() { if (Mode == EWorldMode::Car && Car.IsValid()) Car->ResetUpright(); });
	Bind(EKeys::G, IE_Pressed, [this]() { if (Mode == EWorldMode::Car && Car.IsValid()) Car->Repair(); });   // v2.6 straighten the dents
	Bind(EKeys::V, IE_Pressed, [this]() { ToggleView(); });   // v2.5: first / third person (chase is always on)
	// v2.5 car keys: Space handbrake (held), B horn (held), Z / C indicators left / right, X hazard lights; N = 12 hours on
	Bind(EKeys::SpaceBar, IE_Pressed, [this]() { if (Mode == EWorldMode::Car && Car.IsValid()) Car->SetHandbrake(true); });
	Bind(EKeys::SpaceBar, IE_Released, [this]() { if (Car.IsValid()) Car->SetHandbrake(false); });
	Bind(EKeys::B, IE_Pressed, [this]() { if (Mode == EWorldMode::Car && Car.IsValid()) Car->SetHorn(true); });
	Bind(EKeys::B, IE_Released, [this]() { if (Car.IsValid()) Car->SetHorn(false); });
	Bind(EKeys::Z, IE_Pressed, [this]() { if (Mode == EWorldMode::Car && Car.IsValid()) Car->ToggleIndicator(-1); });
	Bind(EKeys::C, IE_Pressed, [this]() { if (Mode == EWorldMode::Car && Car.IsValid()) Car->ToggleIndicator(1); });
	Bind(EKeys::X, IE_Pressed, [this]() { if (Mode == EWorldMode::Car && Car.IsValid()) Car->ToggleIndicator(2); });
	Bind(EKeys::N, IE_Pressed, [this]() { TActorIterator<AWorldLighting> It(GetWorld()); if (It) It->SkipHalfDay(); });
	Bind(EKeys::M, IE_Pressed, [this]() { bMinimap = !bMinimap; });
	// v2.9.1 menu (works while paused): Esc open / close, arrows pick and change, Enter changes, LMB on a row changes
	auto BindP = [this](const FKey& K, TFunction<void()> F)
	{
		FInputKeyBinding B(FInputChord(K), IE_Pressed);
		B.bExecuteWhenPaused = true;
		B.KeyDelegate.GetDelegateForManualSet().BindLambda(MoveTemp(F));
		InputComponent->KeyBindings.Add(B);
	};
	BindP(EKeys::Escape, [this]() { SetMenu(!bMenu); });
	BindP(EKeys::Up, [this]() { if (bTitle && !bMenu) { TitleSel = (TitleSel + 2) % 3; return; } if (bMenu) { TArray<TPair<FString, FString>> R; MenuRows(R); MenuSel = (MenuSel + R.Num() - 1) % R.Num(); } });
	BindP(EKeys::Down, [this]() { if (bTitle && !bMenu) { TitleSel = (TitleSel + 1) % 3; return; } if (bMenu) { TArray<TPair<FString, FString>> R; MenuRows(R); MenuSel = (MenuSel + 1) % R.Num(); } });
	BindP(EKeys::Left, [this]() { if (bMenu) MenuChange(MenuSel, -1); });
	BindP(EKeys::Right, [this]() { if (bMenu) MenuChange(MenuSel, 1); });
	BindP(EKeys::Enter, [this]() { if (bMenu) MenuChange(MenuSel, 1); else if (bTitle) TitlePick(TitleSel); });
	BindP(EKeys::LeftMouseButton, [this]()
	{
		if (bTitle && !bMenu)
		{
			const FVector2D Mt = Mouse();
			for (int32 i = 0; i < TitleBoxes.Num(); ++i) if (TitleBoxes[i].IsInside(Mt)) { TitleSel = i; TitlePick(i); }
			return;
		}
		if (!bMenu) { Click(); return; }
		const FVector2D M = Mouse();
		for (int32 i = 0; i < MenuBoxes.Num(); ++i) if (MenuBoxes[i].IsInside(M)) { MenuSel = i; MenuChange(i, 1); return; }
	});
}

void AWorldPlayerController::FindToys()
{
	// v2.5: the town has more cars and people; the player's are the ones not moved by the town
	if (!Car.IsValid()) for (TActorIterator<AWorldCar> It(GetWorld()); It; ++It) if (!It->bKinematic) { Car = *It; break; }
	if (!Person.IsValid()) for (TActorIterator<AWorldPerson> It(GetWorld()); It; ++It) if (!It->bNpc) { Person = *It; break; }
}

bool AWorldPlayerController::NearCar() const
{
	// v2.4 (author): only beside the driver's door, the car's left side
	if (!Car.IsValid() || !Person.IsValid() || Person->IsInCar()) return false;
	const FVector L = Car->GetActorTransform().InverseTransformPosition(Person->GetActorLocation());
	return L.X > -170.f && L.X < 190.f && L.Y < -60.f && L.Y > -EnterRange && FMath::Abs(L.Z) < 250.f;
}

void AWorldPlayerController::ToggleCar()
{
	FindToys();
	if (!Car.IsValid() || !Person.IsValid()) return;
	if (Mode == EWorldMode::Car)
	{
		// get out on the driver's side (left), else the right, else in front / behind
		const FTransform T = Car->GetActorTransform();
		const FVector Tries[4] = { FVector(20, -210, 0), FVector(20, 210, 0), FVector(330, 0, 0), FVector(-330, 0, 0) };
		FVector Out = T.TransformPosition(Tries[0]);
		for (const FVector& L : Tries)
		{
			const FVector P = T.TransformPosition(L);
			FCollisionQueryParams Q(SCENE_QUERY_STAT(WorldExit), false, Car.Get());
			Q.AddIgnoredActor(Person.Get());
			if (!GetWorld()->OverlapAnyTestByChannel(FVector(P.X, P.Y, Car->GetActorLocation().Z + 10.f), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(36.f, 70.f), Q)) { Out = P; break; }
		}
		Car->SetInput(0, 0, false);
		Car->SetHorn(false);
		Car->SwingDoor(0.5f);
		Person->SetInCar(false);
		Car->SetEngine(false);
		Person->PlaceAt(FVector2D(Out), Car->Yaw);
		Select(EWorldMode::Person);
	}
	else if (NearCar())
	{
		Person->SetInCar(true);
		Car->SetEngine(true);
		Car->SwingDoor(0.45f);
		Select(EWorldMode::Car);
	}
	bEnterOnArrive = false;
}

void AWorldPlayerController::Select(EWorldMode M)
{
	FindToys();
	if (M == EWorldMode::Car && !Car.IsValid()) M = EWorldMode::Person;
	if (M == EWorldMode::Person && !Person.IsValid()) M = EWorldMode::Free;
	Mode = M;
	bFollow = true;
	if (Car.IsValid()) Car->SetSelected(false);
	if (Person.IsValid()) Person->SetSelected(false);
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
	if (Mode != EWorldMode::Person || !Person.IsValid() || !bHit) return;
	// on foot: click the car = walk to it and get in; click anywhere else = walk there around the houses
	if (A && A == Car.Get())
	{
		if (NearCar()) { ToggleCar(); return; }
		const FVector L = Car->GetActorTransform().TransformPosition(FVector(20, -210, 0));
		bEnterOnArrive = Person->WalkTo(FVector(L.X, L.Y, H.ImpactPoint.Z));
		return;
	}
	bEnterOnArrive = false;
	Person->WalkTo(H.ImpactPoint);
	bFollow = true;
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
	static bool bTestMenu = FParse::Param(FCommandLine::Get(), TEXT("world_menu"));   // v2.9.1 test shot of the menu (not paused)
	if (bTestMenu) { bTestMenu = false; bMenu = true; MenuSel = 1; }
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
				if (S == TEXT("car") && Person.IsValid()) { Person->SetInCar(true); if (Car.IsValid()) Car->SetEngine(true); Select(EWorldMode::Car); }
				if (S == TEXT("free")) { Select(EWorldMode::Free); bFollow = false; }   // v2.9.1 test: camera stays where -world_view puts it
				C->DistGoal = KeepDist;
			}
			if (FParse::Value(FCommandLine::Get(), TEXT("-world_drive="), S, false))
			{
				TArray<FString> P; S.ParseIntoArray(P, TEXT(","));
				if (P.Num() >= 2) { bTestDrive = true; TestThrottle = FCString::Atof(*P[0]); TestSteer = FCString::Atof(*P[1]); }
			}
			// v2.8 test: -world_crash=Walker drives at the nearest town walker (it should jump aside, or get knocked over)
			if (FParse::Value(FCommandLine::Get(), TEXT("-world_crash="), S, false) && S == TEXT("Walker") && Car.IsValid())
			{
				AWorldPerson* Best = nullptr; float Bd = 1e12f;
				for (TActorIterator<AWorldPerson> It(GetWorld()); It; ++It)
					if (It->bNpc) { const float Dd = FVector::DistSquared2D(It->GetActorLocation(), Car->GetActorLocation()); if (Dd < Bd) { Bd = Dd; Best = *It; } }
				if (Best)
				{
					const FVector2D W(Best->GetActorLocation());
					const FVector2D Fw(Best->GetActorForwardVector());   // toward it along its own way (the pavement)
					Car->PlaceAt(W + Fw * 1400.f, FMath::RadiansToDegrees(FMath::Atan2(-Fw.Y, -Fw.X)));
					if (UPrimitiveComponent* Rb = Cast<UPrimitiveComponent>(Car->GetRootComponent())) Rb->SetPhysicsLinearVelocity(FVector(-Fw * 900.f, 0.f));
					bTestDrive = true; TestThrottle = 1.f; TestSteer = 0.f;
					UE_LOG(LogTemp, Log, TEXT("WORLDTEST crash Walker at %s"), *W.ToString());
				}
			}
			// v2.6 crash test: -world_crash=Lamp|Fence|Bench|Porch|Railing|Wall puts the car 14 m in front of the nearest one, flat out at it
			if (FParse::Value(FCommandLine::Get(), TEXT("-world_crash="), S, false) && Car.IsValid())
			{
				TActorIterator<AWorldDiorama> Di(GetWorld());
				UInstancedStaticMeshComponent* Ism = Di ? (S == TEXT("Wall") ? Di->Cubes.Get() : Di->KitByName(S)) : nullptr;
				const FVector From = Car->GetActorLocation();
				float Best = 1e12f; FTransform Bt;
				for (int32 i = 0; Ism && i < Ism->GetInstanceCount(); ++i)
				{
					FTransform Ti; Ism->GetInstanceTransform(i, Ti, true);
					if (S == TEXT("Wall") && (Ti.GetScale3D().Z < 2.5f || Ti.GetScale3D().X < 5.f || Ti.GetScale3D().Z > 8.f || FMath::Abs(Ti.GetRotation().Rotator().Roll) > 5.f || Ti.GetLocation().Z - Ti.GetScale3D().Z * 50.f > 250.f)) continue;
					const float Dd = FVector::DistSquared2D(Ti.GetLocation(), From);
					if (Dd < Best) { Best = Dd; Bt = Ti; }
				}
				if (Best < 1e12f)
				{
					FVector Ax = Bt.GetRotation().GetAxisX(); Ax.Z = 0; Ax.Normalize();
					const float Back = (S == TEXT("Wall") ? Bt.GetScale3D().X * 50.f : 0.f) + 1400.f;
					const FVector2D St(Bt.GetLocation() + Ax * Back);
					Car->PlaceAt(St, (-Ax).Rotation().Yaw);
					if (UPrimitiveComponent* Rb = Cast<UPrimitiveComponent>(Car->GetRootComponent())) Rb->SetPhysicsLinearVelocity(-Ax * 1100.f);   // already at 40 km/h
					bTestDrive = true; TestThrottle = 1.f; TestSteer = 0.f;
					UE_LOG(LogTemp, Log, TEXT("WORLDTEST crash %s at %s from %s"), *S, *Bt.GetLocation().ToString(), *St.ToString());
				}
			}
			if (FParse::Value(FCommandLine::Get(), TEXT("-world_walkto="), S, false) && Person.IsValid())
			{
				TArray<FString> P; S.ParseIntoArray(P, TEXT(","));
				if (P.Num() >= 2) UE_LOG(LogTemp, Log, TEXT("WORLDTEST walkto %s ok %d"), *S, Person->WalkTo(FVector(FCString::Atof(*P[0]) * 100.f, FCString::Atof(*P[1]) * 100.f, 0.f)) ? 1 : 0);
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
			if (FParse::Param(FCommandLine::Get(), TEXT("world_fp"))) bFirstPerson = true;   // v2.5 test: first person
			if (!ShotPath.IsEmpty()) bHelp = false;
		}
		if (!ShotPath.IsEmpty())
		{
			const double T = GetWorld()->GetRealTimeSeconds();
			static double NextLog = 1.0;
			static int32 Frames = 0; ++Frames;
			if (T > NextLog)
			{
				NextLog += 1.0;
				UE_LOG(LogTemp, Log, TEXT("WORLDTEST t=%.0f fps %d game %.1f ms render %.1f ms gpu %.1f ms"), T, Frames, FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));   // v2.7 frames in the last second; v2.9 thread times
				Frames = 0;
				if (Car.IsValid()) UE_LOG(LogTemp, Log, TEXT("WORLDTEST t=%.0f car at %.1f %.1f %.2f m yaw %.0f speed %.1f km/h wheels %d up %.2f"), T, Car->GetActorLocation().X / 100.f, Car->GetActorLocation().Y / 100.f, Car->GetActorLocation().Z / 100.f, Car->Yaw, Car->GetSpeedKmh(), Car->WheelsOnGround(), Car->GetActorUpVector().Z);
				if (Car.IsValid()) { FHitResult Hc, Hv; const FVector Cl = Car->GetActorLocation(); FCollisionQueryParams Qc(NAME_None, true); GetWorld()->LineTraceSingleByObjectType(Hc, FVector(Cl.X, Cl.Y, 3000), FVector(Cl.X, Cl.Y, -3000), FCollisionObjectQueryParams(ECC_WorldStatic), Qc); GetWorld()->LineTraceSingleByChannel(Hv, FVector(Cl.X, Cl.Y, 3000), FVector(Cl.X, Cl.Y, -3000), ECC_Visibility); UE_LOG(LogTemp, Log, TEXT("WORLDTEST t=%.0f ground trace under the car %.0f complex %.0f %s vis %.0f %s"), T, WorldToy::GroundZ(GetWorld(), FVector2D(Cl), 3000.f, -99999.f, Car.Get()), Hc.ImpactPoint.Z, *GetNameSafe(Hc.GetComponent()), Hv.ImpactPoint.Z, *GetNameSafe(Hv.GetComponent())); }
				if (Person.IsValid()) UE_LOG(LogTemp, Log, TEXT("WORLDTEST t=%.0f figure at %.1f %.1f m walking %d route %d incar %d"), T, Person->GetActorLocation().X / 100.f, Person->GetActorLocation().Y / 100.f, Person->IsWalking() ? 1 : 0, Person->RouteLeft(), Person->IsInCar() ? 1 : 0);
			}
			static float ShotAt = -1.f;
			if (ShotAt < 0.f) { ShotAt = 6.f; FParse::Value(FCommandLine::Get(), TEXT("-world_shottime="), ShotAt); }
			if (!bShot && T > ShotAt) { bShot = true; FScreenshotRequest::RequestScreenshot(ShotPath, false, false); }
			if (T > ShotAt + 3.0) { ShotPath.Empty(); UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false); }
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
	if (Mode == EWorldMode::Free && Person.IsValid() && !bStarted)
	{
		// the game starts on foot, camera near the figure
		bStarted = true;
		const float KeepDist = C->DistGoal;
		if (!FCString::Strifind(FCommandLine::Get(), TEXT("-world_mode=free"))) Select(EWorldMode::Person);
		if (FCString::Strifind(FCommandLine::Get(), TEXT("-world_view="))) C->DistGoal = KeepDist;   // test views keep their distance
		if (!FCString::Strifind(FCommandLine::Get(), TEXT("-world_shot=")) && !FCString::Strifind(FCommandLine::Get(), TEXT("-world_view="))) C->DistGoal = 2600.f;
	}
	// v2.9.4 start screen (author ok 2026-12-19): a slow flight round the town until Graj; nothing else moves the camera
	if (bTitle)
	{
		TitleT += Dt;
		C->FocusGoal = FVector(3000.f * FMath::Cos(TitleT * 0.05f), 3000.f * FMath::Sin(TitleT * 0.05f), 0.f);
		C->YawGoal = C->Yaw = 45.f + TitleT * 3.f;
		C->PitchGoal = -26.f;
		C->DistGoal = 11000.f;
		return;
	}
	if (Mode == EWorldMode::Car && !Car.IsValid()) Mode = EWorldMode::Free;
	if (Mode == EWorldMode::Person && !Person.IsValid()) Mode = EWorldMode::Free;
	if (bEnterOnArrive && Mode == EWorldMode::Person && NearCar() && Person.IsValid() && !Person->IsWalking()) ToggleCar();
	if (Mode == EWorldMode::Car)
	{
		// WASD drives; the camera keeps the car in the middle (and turns behind it in chase mode)
		Car->SetInput(bTestDrive ? TestThrottle : Pan.Y, bTestDrive ? TestSteer : Pan.X, Fast > 1.f);
		Pan = FVector2D::ZeroVector;
		if (FMath::Abs(Car->Speed) > 60.f) bFollow = true;
		if (bFollow) C->FocusGoal = Car->GetActorLocation();
		if (bChase && bFollow && FMath::Abs(Car->Speed) > 150.f && !bOrbit)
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
			const FRotator R(0.f, C->MoveYaw(), 0.f);
			const FVector W3 = FRotationMatrix(R).GetUnitAxis(EAxis::Y) * Pan.X + R.Vector() * Pan.Y;
			Dir = FVector2D(W3.X, W3.Y);
		}
		Person->SetDirectInput(Dir, Fast > 1.f);
		if (!Dir.IsZero()) bEnterOnArrive = false;
		Pan = FVector2D::ZeroVector;
		if (Person->IsWalking()) bFollow = true;
		if (bFollow) C->FocusGoal = Person->GetActorLocation();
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
	SyncView();
	TickSounds(Dt);
	if (bGrab && !C->bFirstPerson)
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

// ---------------------------------------------------------------- v2.5: first person, sounds

void AWorldPlayerController::SyncView()
{
	AWorldCameraPawn* C = Cam();
	if (!C) return;
	const bool bWant = bFirstPerson && ((Mode == EWorldMode::Car && Car.IsValid()) || (Mode == EWorldMode::Person && Person.IsValid()));
	if (!bWant)
	{
		if (C->bFirstPerson)
		{
			// back to the toy view, looking the way the eyes looked
			C->YawGoal = C->Yaw = bFpTargetCar && Car.IsValid() ? Car->Yaw + C->LookYaw : C->LookYaw;
			C->FpTarget = nullptr;
		}
		C->bFirstPerson = false;
	}
	else
	{
		const bool bCar = Mode == EWorldMode::Car;
		AActor* T = bCar ? static_cast<AActor*>(Car.Get()) : static_cast<AActor*>(Person.Get());
		if (!C->bFirstPerson || C->FpTarget.Get() != T)
		{
			const float WorldYaw = C->bFirstPerson ? (C->bFpRelative && Car.IsValid() ? Car->Yaw + C->LookYaw : C->LookYaw) : C->Yaw;
			C->FpTarget = T;
			C->bFpRelative = bCar;
			// driver's eyes (over the bonnet, actor = box centre 95 cm up) or the figure's eyes (actor = capsule centre 100 cm up)
			C->FpOffset = bCar ? FVector(-40.f, -36.f, 42.f) : FVector(0.f, 0.f, 58.f);   // car: driver's head (v2.5.1 inside view)
			C->LookYaw = bCar ? 0.f : (C->bFirstPerson ? WorldYaw : T->GetActorRotation().Yaw);
			C->LookPitch = bCar ? 0.f : -6.f;
			bFpTargetCar = bCar;
		}
		C->bFirstPerson = true;
	}
	// v2.5.1: the car shows its inside when we sit in it in first person
	if (Car.IsValid()) Car->SetInterior(C->bFirstPerson && C->bFpRelative && Mode == EWorldMode::Car);
	// the figure is not drawn when we look out of its eyes
	if (Person.IsValid() && !Person->IsInCar())
	{
		const bool bHide = C->bFirstPerson && Mode == EWorldMode::Person;
		if (Person->IsHidden() != bHide) Person->SetActorHiddenInGame(bHide);
	}
}

void AWorldPlayerController::TickSounds(float Dt)
{
	AWorldCameraPawn* C = Cam();
	if (!C) return;
	if (!Sfx)
	{
		Sfx = NewObject<UWorldSfx>(this);
		SfxComp = UGameplayStatics::CreateSound2D(this, Sfx, 1.f, 1.f, 0.f, nullptr, false, false);
		if (SfxComp) SfxComp->Play();
		Ambient = NewObject<UWorldAmbient>(this);
		AmbientComp = UGameplayStatics::CreateSound2D(this, Ambient, 1.f, 1.f, 0.f, nullptr, false, false);
		if (AmbientComp) AmbientComp->Play();
	}
	// footsteps: a foot lands at walk phase pi/2 and 3pi/2; hard on roads / pavements / bridges, soft on grass
	if (Mode == EWorldMode::Person && Person.IsValid() && !Person->IsInCar())
	{
		const float Ph = Person->GetStepPhase();
		const int32 Foot = int32(FMath::FloorToFloat((Ph + HALF_PI) / PI)) & 1;
		if (Foot != LastFoot && Person->IsWalking())
		{
			bool bHard = false;
			TActorIterator<AWorldDiorama> It(GetWorld());
			if (It)
			{
				const FVector2D P(Person->GetActorLocation());
				bHard = It->SurfaceZ(P) > It->TerrainZ(P) + 2.f || Person->GetActorLocation().Z - 100.f > It->SurfaceZ(P) + 20.f;
			}
			const float Near = C->bFirstPerson ? 1.f : FMath::Clamp(1.f - (C->Dist - 900.f) / 6000.f, 0.15f, 1.f);
			Sfx->Play(bHard ? EWorldSfx::StepHard : EWorldSfx::StepSoft, Near * FMath::FRandRange(0.8f, 1.05f));
		}
		LastFoot = Foot;
	}
	// background: wind grows high up and when driving fast; birds by day, crickets at night
	const float Kmh = Mode == EWorldMode::Car && Car.IsValid() ? FMath::Abs(Car->GetSpeedKmh()) : 0.f;
	Ambient->Night = AWorldLighting::NightNow;
	Ambient->Wind = FMath::Clamp((C->bFirstPerson ? 0.f : (C->Dist - 3000.f) / 30000.f) + Kmh / 120.f, 0.f, 1.f);
	Ambient->Volume = 0.55f;
	// the ears are near the player (not up at the camera), so the town's cars sound right
	const FVector Ear = C->bFirstPerson ? C->Camera->GetComponentLocation() : C->Focus + FVector(0, 0, 250.f);
	SetAudioListenerOverride(nullptr, Ear, C->Camera->GetComponentRotation());
}

// ---------------------------------------------------------------- v2.9.1 options menu (left panel)

namespace
{
	const TCHAR* LookNames[] = { TEXT("dzien"), TEXT("zachod"), TEXT("wieczor"), TEXT("noc") };
	const float LookHours[] = { 12.f, 17.f, 18.4f, 23.f };
	const TCHAR* OnOff(bool b) { return b ? TEXT("wl") : TEXT("wyl"); }
}

void AWorldPlayerController::MenuRows(TArray<TPair<FString, FString>>& Out) const
{
	Out.Reset();
	const AWorldCameraPawn* C = Cast<AWorldCameraPawn>(GetPawn());
	TActorIterator<AWorldLighting> Li(GetWorld());
	Out.Add({ TEXT("Pora dnia"), MenuLook >= 0 ? FString(LookNames[MenuLook]) : (Li ? Li->ClockText() : FString()) });
	Out.Add({ TEXT("Czas plynie"), OnOff(Li ? Li->bClockRuns : true) });
	Out.Add({ TEXT("Widok"), bFirstPerson ? TEXT("z bliska (1. osoba)") : TEXT("z gory (3. osoba)") });
	Out.Add({ TEXT("Minimapa"), OnOff(bMinimap) });
	Out.Add({ TEXT("Pomoc klawiszy"), OnOff(bHelp) });
	Out.Add({ TEXT("Rozmycie miniatury"), OnOff(C && C->bMiniature) });
	Out.Add({ TEXT("Licznik FPS"), OnOff(bShowFps) });
	Out.Add({ TEXT("Glosnosc"), FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Volume * 100.f)) });
	Out.Add({ TEXT("Wroc do gry"), TEXT("Esc") });
	Out.Add({ TEXT("Wyjdz z gry"), TEXT("") });
}

void AWorldPlayerController::TitlePick(int32 i)
{
	if (i == 0)
	{
		bTitle = false;
		bFollow = true;
		if (AWorldCameraPawn* C = Cam()) { C->ResetView(); C->DistGoal = Mode == EWorldMode::Car ? 3800.f : 2200.f; C->PitchGoal = -40.f; }
	}
	else if (i == 1) SetMenu(true);
	else UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}

void AWorldPlayerController::SetMenu(bool b)
{
	bMenu = b;
	if (b) MenuSel = 0;
	SetPause(b);
}

void AWorldPlayerController::MenuChange(int32 Row, int32 Dir)
{
	TActorIterator<AWorldLighting> Li(GetWorld());
	AWorldCameraPawn* C = Cam();
	switch (Row)
	{
	case 0:
		MenuLook = MenuLook < 0 ? (Dir > 0 ? 0 : 3) : (MenuLook + Dir + 4) % 4;
		if (Li) { Li->SetHour(LookHours[MenuLook]); Li->bClockRuns = false; }   // a picked look stays until the clock is let run
		break;
	case 1: if (Li) { Li->bClockRuns = !Li->bClockRuns; if (Li->bClockRuns) MenuLook = -1; } break;
	case 2: ToggleView(); break;
	case 3: bMinimap = !bMinimap; break;
	case 4: bHelp = !bHelp; break;
	case 5: if (C) C->bMiniature = !C->bMiniature; break;
	case 6: bShowFps = !bShowFps; break;
	case 7:
		Volume = FMath::Clamp(FMath::RoundToFloat((Volume + Dir * 0.1f) * 10.f) / 10.f, 0.f, 1.f);
		if (FAudioDeviceHandle A = GetWorld()->GetAudioDevice()) A->SetTransientPrimaryVolume(Volume);
		break;
	case 8: SetMenu(false); break;
	case 9: UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false); break;
	default: break;
	}
}
