#include "WorldHUD.h"
#include "WorldCameraPawn.h"
#include "WorldPlayerController.h"
#include "WorldCar.h"
#include "WorldPerson.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "WorldDiorama.h"
#include "WorldLighting.h"
#include "EngineUtils.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Misc/App.h"
#include "Engine/Texture2D.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// a polygon clipped to an axis-aligned box (Sutherland-Hodgman), then fanned into triangles
	void ClipPoly(TArray<FVector2D>& P, const FVector2D& Min, const FVector2D& Max)
	{
		for (int32 Edge = 0; Edge < 4 && P.Num() > 0; ++Edge)
		{
			auto Inside = [&](const FVector2D& V)
			{
				switch (Edge) { case 0: return V.X >= Min.X; case 1: return V.X <= Max.X; case 2: return V.Y >= Min.Y; default: return V.Y <= Max.Y; }
			};
			auto Cut = [&](const FVector2D& A, const FVector2D& B)
			{
				float T = 0.f;
				switch (Edge)
				{
				case 0: T = (Min.X - A.X) / (B.X - A.X); break;
				case 1: T = (Max.X - A.X) / (B.X - A.X); break;
				case 2: T = (Min.Y - A.Y) / (B.Y - A.Y); break;
				default: T = (Max.Y - A.Y) / (B.Y - A.Y); break;
				}
				return A + (B - A) * T;
			};
			TArray<FVector2D> Out;
			for (int32 i = 0; i < P.Num(); ++i)
			{
				const FVector2D& A = P[i]; const FVector2D& B = P[(i + 1) % P.Num()];
				const bool bA = Inside(A), bB = Inside(B);
				if (bA) Out.Add(A);
				if (bA != bB) Out.Add(Cut(A, B));
			}
			P = MoveTemp(Out);
		}
	}

	struct FMapDraw
	{
		FVector2D Centre, Min, Max;   // screen
		FVector2D Me;                 // world cm
		float Scale = 1.f;            // px per cm
		FVector2D Fwd, Right;         // camera directions on the ground
		TArray<FCanvasUVTri> Tris;
		FVector2D ToScreen(const FVector2D& W) const
		{
			const FVector2D D = W - Me;
			return Centre + FVector2D(FVector2D::DotProduct(D, Right), -FVector2D::DotProduct(D, Fwd)) * Scale;
		}
		void Poly(TArray<FVector2D> P, const FLinearColor& C)
		{
			ClipPoly(P, Min, Max);
			for (int32 i = 1; i + 1 < P.Num(); ++i)
			{
				FCanvasUVTri T;
				T.V0_Pos = P[0]; T.V1_Pos = P[i]; T.V2_Pos = P[i + 1];
				T.V0_Color = T.V1_Color = T.V2_Color = C;
				Tris.Add(T);
			}
		}
		/** world box: centre, half sizes along its own axes, yaw (deg) */
		void Box(const FVector2D& C, const FVector2D& Half, float Yaw, const FLinearColor& Col)
		{
			const float Cs = FMath::Cos(FMath::DegreesToRadians(Yaw)), Sn = FMath::Sin(FMath::DegreesToRadians(Yaw));
			const FVector2D X(Cs, Sn), Y(-Sn, Cs);
			Poly({ ToScreen(C - X * Half.X - Y * Half.Y), ToScreen(C + X * Half.X - Y * Half.Y), ToScreen(C + X * Half.X + Y * Half.Y), ToScreen(C - X * Half.X + Y * Half.Y) }, Col);
		}
		void Disc(const FVector2D& C, float R, const FLinearColor& Col, int32 N = 8)
		{
			TArray<FVector2D> P;
			for (int32 i = 0; i < N; ++i) P.Add(ToScreen(C + FVector2D(FMath::Cos(2 * PI * i / N), FMath::Sin(2 * PI * i / N)) * R));
			Poly(P, Col);
		}
	};
}

void AWorldHUD::DrawHUD()
{
	Super::DrawHUD();
	const AWorldPlayerController* PC = Cast<AWorldPlayerController>(GetOwningPlayerController());
	if (!PC || !Canvas) return;
	// v2.4: prompt over the figure when it stands at the driver's door (shown even with the help hidden)
	if (PC->Mode == EWorldMode::Person && PC->NearCar() && PC->GetPerson())
	{
		FVector2D At;
		if (PC->ProjectWorldLocationToScreen(PC->GetPerson()->GetActorLocation() + FVector(0, 0, 150.f), At))
		{
			UFont* MF = GEngine->GetMediumFont();
			const FString T = TEXT("Tab - wsiadz");
			float W = 0, H = 0;
			Canvas->StrLen(MF, T, W, H);
			Canvas->SetDrawColor(FColor(30, 30, 30, 200));
			Canvas->DrawText(MF, T, At.X - W * 0.5f + 1.f, At.Y - H + 1.f);
			Canvas->SetDrawColor(FColor::White);
			Canvas->DrawText(MF, T, At.X - W * 0.5f, At.Y - H);
		}
	}
	if (PC->bTitle && !PC->bMenu) { DrawTitle(PC); return; }
	if (PC->bMinimap && !PC->bTitle) DrawMinimap(PC);
	// v2.9.1 fps counter (menu option), top right
	if (PC->bShowFps)
	{
		static float Smooth = 60.f;
		const float Dt = GetWorld()->GetDeltaSeconds() > 0.f ? FApp::GetDeltaTime() : FApp::GetDeltaTime();
		if (Dt > 0.f) Smooth = FMath::Lerp(Smooth, 1.f / Dt, 0.05f);
		const FString T = FString::Printf(TEXT("%.0f FPS"), Smooth);
		float W = 0, H = 0;
		Canvas->StrLen(GEngine->GetMediumFont(), T, W, H);
		Canvas->SetDrawColor(FColor(20, 20, 20, 180));
		Canvas->DrawText(GEngine->GetMediumFont(), T, Canvas->ClipX - W - 15.f, 15.f);
		Canvas->SetDrawColor(FColor::White);
		Canvas->DrawText(GEngine->GetMediumFont(), T, Canvas->ClipX - W - 16.f, 14.f);
	}
	if (PC->bMenu) { DrawMenu(PC); return; }
	if (!PC->bHelp) return;
	const AWorldCameraPawn* C = Cast<AWorldCameraPawn>(PC->GetPawn());
	UFont* F = GEngine->GetSmallFont();
	const TCHAR* CarL[] = {
		TEXT("TESTOWICE  v2.9.4  IN THE CAR  (H hides this)"),
		TEXT("W / S  gas, brake, reverse     A / D  steer     Shift  faster     Space  handbrake     B  horn"),
		TEXT("Z / C  indicator left / right     X  hazard lights     Tab  get out     Backspace  back on the wheels     G  repair dents"),
		TEXT("V  first / third person     RMB drag  look / orbit     wheel  zoom     Home  reset view     N  +12 hours     M  minimap     Esc  menu"),
	};
	const TCHAR* PersonL[] = {
		TEXT("TESTOWICE  v2.9.4  ON FOOT  (H hides this)"),
		TEXT("WASD  walk     Shift  run     LMB on the ground  walk there (around houses)"),
		TEXT("Tab  get in (at the driver's door, left side)     LMB on the car  walk to it and get in"),
		TEXT("V  first / third person     RMB drag  look / orbit     Q / E  turn     wheel  zoom     Home  reset view"),
		TEXT("N  +12 hours     T  miniature blur     M  minimap     Esc  menu"),
	};
	const TCHAR* Free[] = {
		TEXT("TESTOWICE  v2.9.4  (H hides this)"),
		TEXT("WASD / arrows  pan     Q / E  turn     R / F  tilt     RMB drag  orbit     wheel  zoom     N  +12 hours     Esc  menu"),
	};
	TArray<const TCHAR*> Lines;
	if (PC->Mode == EWorldMode::Car) Lines.Append(CarL, UE_ARRAY_COUNT(CarL));
	else if (PC->Mode == EWorldMode::Person) Lines.Append(PersonL, UE_ARRAY_COUNT(PersonL));
	else Lines.Append(Free, UE_ARRAY_COUNT(Free));
	float Y = 16.f;
	for (const TCHAR* L : Lines)
	{
		Canvas->SetDrawColor(FColor(20, 20, 20, 160));
		Canvas->DrawText(F, L, 17.f, Y + 1.f);
		Canvas->SetDrawColor(FColor::White);
		Canvas->DrawText(F, L, 16.f, Y);
		Y += 16.f;
	}
	FString Clock;
	{ TActorIterator<AWorldLighting> Li(GetWorld()); if (Li) Clock = Li->ClockText(); }
	if (C)
	{
		FString S = FString::Printf(TEXT("%s   dist %.0f m  yaw %.0f  pitch %.0f  miniature %s%s"), *Clock, C->Dist / 100.f, FMath::Fmod(C->Yaw + 3600.f, 360.f), C->Pitch, C->bMiniature ? TEXT("on") : TEXT("off"), C->bFirstPerson ? TEXT("   first person") : TEXT(""));
		if (PC->Mode == EWorldMode::Car && PC->GetCar()) { const AWorldCar* Cr = PC->GetCar(); S += FString::Printf(TEXT("   car %.0f km/h  gear %d  wheels down %d%s%s%s"), FMath::Abs(Cr->GetSpeedKmh()), Cr->GetGear() + 1, Cr->WheelsOnGround(), Cr->GetHandbrake() ? TEXT("  HANDBRAKE") : TEXT(""), Cr->GetIndicator() == -1 ? TEXT("  <-") : Cr->GetIndicator() == 1 ? TEXT("  ->") : Cr->GetIndicator() == 2 ? TEXT("  <->") : TEXT(""), Cr->HeadlightsOn() ? TEXT("  lights") : TEXT("")); if (Cr->GetDamage() > 0.01f) S += FString::Printf(TEXT("  dents %.0f%%"), Cr->GetDamage() * 100.f); }
		Canvas->SetDrawColor(FColor(230, 230, 230));
		Canvas->DrawText(F, S, 16.f, Y + 4.f);
	}
}

void AWorldHUD::DrawMinimap(const AWorldPlayerController* PC)
{
	const AWorldCameraPawn* Cam = Cast<AWorldCameraPawn>(PC->GetPawn());
	TActorIterator<AWorldDiorama> It(GetWorld());
	if (!Cam || !It) return;
	const AWorldDiorama* D = *It;

	const float Px = FMath::Clamp(Canvas->ClipY * 0.3f, 200.f, 360.f);   // map size on screen
	const float RangeCm = 6000.f;                                          // 60 m from the centre to the edge
	FMapDraw M;
	M.Min = FVector2D(Canvas->ClipX - Px - 16.f, Canvas->ClipY - Px - 16.f);
	M.Max = M.Min + FVector2D(Px, Px);
	M.Centre = (M.Min + M.Max) * 0.5f;
	M.Scale = Px * 0.5f / RangeCm;
	AActor* Me = PC->Mode == EWorldMode::Car && PC->GetCar() ? static_cast<AActor*>(PC->GetCar()) : static_cast<AActor*>(PC->GetPerson());
	M.Me = Me ? FVector2D(Me->GetActorLocation()) : FVector2D(Cam->Focus);
	const float Yaw = FMath::DegreesToRadians(!Cam->bFirstPerson ? Cam->Yaw : (Cam->bFpRelative && PC->GetCar() ? PC->GetCar()->Yaw + Cam->LookYaw : Cam->LookYaw));
	M.Fwd = FVector2D(FMath::Cos(Yaw), FMath::Sin(Yaw));
	M.Right = FVector2D(-FMath::Sin(Yaw), FMath::Cos(Yaw));

	// frame and the table around the slab, then the slab
	M.Poly({ M.Min - FVector2D(3, 3), FVector2D(M.Max.X + 3, M.Min.Y - 3), M.Max + FVector2D(3, 3), FVector2D(M.Min.X - 3, M.Max.Y + 3) }, FLinearColor(0.02f, 0.02f, 0.03f, 0.75f));
	const FVector2D Org(D->GetActorLocation());
	const float H = D->Size * 0.5f;
	M.Box(Org, FVector2D(H, H), 0.f, FLinearColor(0.80f, 0.80f, 0.78f, 1.f));
	// v2.5 river (under the roads: they cross it on bridges)
	for (float Y = M.Me.Y - RangeCm * 1.5f; Y < M.Me.Y + RangeCm * 1.5f; Y += 300.f)
	{
		if (FMath::Abs(Y - Org.Y) > H) continue;
		M.Box(FVector2D(D->RiverXAt(Y), Y), FVector2D(650.f, 160.f), 0.f, FLinearColor(0.45f, 0.62f, 0.85f, 1.f));
	}
	// roads
	const FLinearColor RoadC(0.55f, 0.55f, 0.56f, 1.f);
	for (float Y : D->RoadsAlongX) M.Box(Org + FVector2D(0, Y), FVector2D(H - 200.f, D->RoadWidth * 0.5f), 0.f, RoadC);
	for (float X : D->RoadsAlongY) M.Box(Org + FVector2D(X, 0), FVector2D(D->RoadWidth * 0.5f, H - 200.f), 0.f, RoadC);
	// ponds, houses, trees, rocks (skipped when far outside the window)
	const float Far = RangeCm * 1.5f + 2000.f;
	for (const FWorldObstacle& O : D->Obstacles)
	{
		const FVector2D C = Org + O.C;
		if (FVector2D::Distance(C, M.Me) > Far) continue;
		switch (O.Kind)
		{
		case 0: M.Box(C, O.Half, O.Yaw, FLinearColor(0.60f, 0.46f, 0.40f, 1.f)); break;
		case 1: M.Disc(C, O.Half.X * 9.f, FLinearColor(0.55f, 0.72f, 0.52f, 1.f), 6); break;
		case 2: M.Disc(C, O.Half.X * 0.8f, FLinearColor(0.62f, 0.62f, 0.60f, 1.f), 6); break;
		case 3: M.Box(C, O.Half * 0.95f, 0.f, FLinearColor(0.45f, 0.62f, 0.85f, 1.f)); break;
		default: M.Box(C, O.Half, O.Yaw, FLinearColor(0.50f, 0.50f, 0.48f, 1.f)); break;
		}
	}
	// v2.5 town: traffic (grey) and walkers (small dots)
	for (TActorIterator<AWorldCar> Ci(GetWorld()); Ci; ++Ci)
	{
		if (!Ci->bKinematic || FVector2D::Distance(FVector2D(Ci->GetActorLocation()), M.Me) > Far) continue;
		M.Box(FVector2D(Ci->GetActorLocation()), FVector2D(210.f, 90.f), Ci->GetActorRotation().Yaw, FLinearColor(0.25f, 0.25f, 0.28f, 1.f));
	}
	for (TActorIterator<AWorldPerson> Pi(GetWorld()); Pi; ++Pi)
	{
		if (!Pi->bNpc || FVector2D::Distance(FVector2D(Pi->GetActorLocation()), M.Me) > Far) continue;
		M.Disc(FVector2D(Pi->GetActorLocation()), 3.f / M.Scale, FLinearColor(0.3f, 0.3f, 0.32f, 1.f), 6);
	}
	// the car (outline + nose) and the figure (arrow)
	if (const AWorldCar* Car = PC->GetCar())
	{
		const FVector2D C(Car->GetActorLocation());
		const float CarYaw = Car->GetActorRotation().Yaw;
		M.Box(C, FVector2D(260.f, 140.f), CarYaw, FLinearColor(0.1f, 0.1f, 0.1f, 1.f));
		M.Box(C, FVector2D(220.f, 100.f), CarYaw, FLinearColor(1.f, 1.f, 1.f, 1.f));
		M.Box(C + FVector2D(FMath::Cos(FMath::DegreesToRadians(CarYaw)), FMath::Sin(FMath::DegreesToRadians(CarYaw))) * 170.f, FVector2D(50.f, 100.f), CarYaw, FLinearColor(0.85f, 0.25f, 0.2f, 1.f));
	}
	if (const AWorldPerson* P = PC->GetPerson())
	{
		if (!P->IsInCar())
		{
			const FVector2D C(P->GetActorLocation());
			const float Py = FMath::DegreesToRadians(P->GetActorRotation().Yaw);
			const FVector2D F(FMath::Cos(Py), FMath::Sin(Py)), R(-F.Y, F.X);
			const float S = 6.f / M.Scale;   // ~6 px whatever the zoom
			M.Poly({ M.ToScreen(C + F * S * 1.6f), M.ToScreen(C - F * S + R * S), M.ToScreen(C - F * S * 0.4f), M.ToScreen(C - F * S - R * S) }, FLinearColor(0.85f, 0.25f, 0.2f, 1.f));
		}
	}
	if (M.Tris.Num() > 0)
	{
		FCanvasTriangleItem Item(M.Tris, GWhiteTexture);
		Item.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Item);
	}
	// north mark on the frame
	const FVector2D N = M.Centre + FVector2D(FVector2D::DotProduct(FVector2D(1, 0), M.Right), -FVector2D::DotProduct(FVector2D(1, 0), M.Fwd)) * (Px * 0.5f - 10.f);
	Canvas->SetDrawColor(FColor(255, 255, 255));
	Canvas->DrawText(GEngine->GetSmallFont(), TEXT("N"), N.X - 4.f, N.Y - 7.f);
	// v2.9.1 the town name above the map
	Canvas->SetDrawColor(FColor(20, 20, 20, 180));
	Canvas->DrawText(GEngine->GetSmallFont(), WorldTownName(), M.Min.X + 1.f, M.Min.Y - 21.f);
	Canvas->SetDrawColor(FColor::White);
	Canvas->DrawText(GEngine->GetSmallFont(), WorldTownName(), M.Min.X, M.Min.Y - 22.f);
}

void AWorldHUD::DrawMenu(const AWorldPlayerController* PC)
{
	const float K = FMath::Max(1.f, Canvas->ClipY / 720.f) * 1.25f;   // text scale: the engine fonts are small on big screens
	// a dark see-through panel down the left side, title, one row per option (label left, value right)
	const float Wd = FMath::Clamp(Canvas->ClipX * 0.28f, 340.f * K, 900.f);
	FCanvasTileItem Bg(FVector2D(0.f, 0.f), FVector2D(Wd, Canvas->ClipY), FLinearColor(0.04f, 0.05f, 0.07f, 0.78f));
	Bg.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Bg);
	UFont* Big = GEngine->GetLargeFont();
	UFont* Mid = GEngine->GetMediumFont();
	UFont* Sm = GEngine->GetSmallFont();
	float X = 32.f * K, Y = 40.f * K;
	Canvas->SetDrawColor(FColor::White);
	Canvas->DrawText(Big, WorldTownName(), X, Y, K, K);
	Y += 40.f * K;
	Canvas->SetDrawColor(FColor(170, 180, 190));
	Canvas->DrawText(Sm, TEXT("MENU  -  gra wstrzymana"), X, Y, K, K);
	Y += 34.f * K;
	TArray<TPair<FString, FString>> Rows;
	PC->MenuRows(Rows);
	PC->MenuBoxes.SetNum(Rows.Num());
	const float RowH = 30.f * K;
	for (int32 i = 0; i < Rows.Num(); ++i)
	{
		if (i == Rows.Num() - 2) Y += 14.f * K;   // a gap before "back" and "quit"
		const FBox2D Box(FVector2D(16.f, Y - 5.f * K), FVector2D(Wd - 16.f, Y + RowH - 8.f * K));
		PC->MenuBoxes[i] = Box;
		if (i == PC->MenuSel)
		{
			FCanvasTileItem Hi(Box.Min, Box.GetSize(), FLinearColor(0.95f, 0.62f, 0.20f, 0.85f));
			Hi.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Hi);
		}
		Canvas->SetDrawColor(i == PC->MenuSel ? FColor(20, 20, 20) : FColor(235, 235, 235));
		Canvas->DrawText(Mid, Rows[i].Key, X, Y, K, K);
		if (!Rows[i].Value.IsEmpty())
		{
			const FString V = i < Rows.Num() - 2 ? FString::Printf(TEXT("<  %s  >"), *Rows[i].Value) : Rows[i].Value;
			float W = 0, H = 0;
			Canvas->StrLen(Mid, V, W, H); W *= K;
			Canvas->SetDrawColor(i == PC->MenuSel ? FColor(20, 20, 20) : FColor(255, 196, 110));
			Canvas->DrawText(Mid, V, Wd - 32.f * K - W, Y, K, K);
		}
		Y += RowH;
	}
	Canvas->SetDrawColor(FColor(150, 160, 170));
	Canvas->DrawText(Sm, TEXT("strzalki gora / dol  wybor     lewo / prawo, Enter  zmiana"), X, Canvas->ClipY - 58.f * K, K, K);
	Canvas->DrawText(Sm, TEXT("klik myszka na wierszu  zmiana     Esc  powrot do gry"), X, Canvas->ClipY - 40.f * K, K, K);
}

AWorldHUD::AWorldHUD()
{
	static ConstructorHelpers::FObjectFinder<UTexture2D> T(TEXT("/Game/World/Signs/T_Sign_Entry.T_Sign_Entry"));
	SignTex = T.Object;
}

void AWorldHUD::DrawTitle(const AWorldPlayerController* PC)
{
	// the town board in the middle (the author's E-17a), three buttons under it, a light veil so they read over the town
	const float K = FMath::Max(1.f, Canvas->ClipY / 720.f);
	FCanvasTileItem Veil(FVector2D(0.f, 0.f), FVector2D(Canvas->ClipX, Canvas->ClipY), FLinearColor(0.f, 0.f, 0.f, 0.18f));
	Veil.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Veil);
	const float Cx = Canvas->ClipX * 0.5f;
	float Y = Canvas->ClipY * 0.16f;
	const FString Name = WorldTownName();
	if (SignTex && Name == TEXT("TESTOWICE"))
	{
		const float W = FMath::Min(Canvas->ClipX * 0.5f, 620.f * K), H = W * 795.f / 1800.f;
		FCanvasTileItem Sh(FVector2D(Cx - W * 0.5f + 6.f * K, Y + 8.f * K), FVector2D(W, H), FLinearColor(0.f, 0.f, 0.f, 0.35f));
		Sh.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Sh);
		FCanvasTileItem S(FVector2D(Cx - W * 0.5f, Y), SignTex->GetResource(), FVector2D(W, H), FLinearColor::White);
		S.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(S);
		Y += H + 44.f * K;
	}
	else
	{
		float W = 0, H = 0;
		Canvas->StrLen(GEngine->GetLargeFont(), Name, W, H);
		Canvas->SetDrawColor(FColor::White);
		Canvas->DrawText(GEngine->GetLargeFont(), Name, Cx - W * K * 1.5f, Y, K * 3.f, K * 3.f);
		Y += H * K * 3.f + 44.f * K;
	}
	const TCHAR* Labels[] = { TEXT("Graj"), TEXT("Opcje"), TEXT("Wyjdz") };
	UFont* F = GEngine->GetMediumFont();
	const float BW = 300.f * K, BH = 52.f * K, Fk = K * 1.6f;
	PC->TitleBoxes.SetNum(3);
	for (int32 i = 0; i < 3; ++i)
	{
		const FBox2D Box(FVector2D(Cx - BW * 0.5f, Y), FVector2D(Cx + BW * 0.5f, Y + BH));
		PC->TitleBoxes[i] = Box;
		const bool bSel = i == PC->TitleSel;
		FCanvasTileItem B(Box.Min, Box.GetSize(), bSel ? FLinearColor(0.0f, 0.53f, 0.28f, 0.95f) : FLinearColor(1.f, 1.f, 1.f, 0.88f));
		B.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(B);
		float W = 0, H = 0;
		Canvas->StrLen(F, Labels[i], W, H);
		Canvas->SetDrawColor(bSel ? FColor::White : FColor(20, 40, 28));
		Canvas->DrawText(F, Labels[i], Cx - W * Fk * 0.5f, Y + (BH - H * Fk) * 0.5f, Fk, Fk);
		Y += BH + 14.f * K;
	}
	Canvas->SetDrawColor(FColor(235, 235, 235));
	const FString Hint = TEXT("strzalki i Enter albo myszka");
	float W = 0, H = 0;
	Canvas->StrLen(GEngine->GetSmallFont(), Hint, W, H);
	Canvas->DrawText(GEngine->GetSmallFont(), Hint, Cx - W * K * 0.5f, Y + 10.f * K, K, K);
}
