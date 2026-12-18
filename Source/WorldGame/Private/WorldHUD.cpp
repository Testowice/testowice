#include "WorldHUD.h"
#include "WorldCameraPawn.h"
#include "WorldPlayerController.h"
#include "WorldCar.h"
#include "WorldPerson.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"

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
	if (!PC->bHelp) return;
	const AWorldCameraPawn* C = Cast<AWorldCameraPawn>(PC->GetPawn());
	UFont* F = GEngine->GetSmallFont();
	const TCHAR* CarL[] = {
		TEXT("WORLD  v2.4  IN THE CAR  (H hides this)"),
		TEXT("W / S  gas, brake, reverse     A / D  steer     Shift  faster"),
		TEXT("Tab  get out     Backspace  back on the wheels     V  chase camera"),
		TEXT("RMB drag  orbit     wheel  zoom     MMB drag  look around     Home  reset view"),
	};
	const TCHAR* PersonL[] = {
		TEXT("WORLD  v2.4  ON FOOT  (H hides this)"),
		TEXT("WASD  walk     Shift  run     LMB on the ground  walk there (around houses)"),
		TEXT("Tab  get in (at the driver's door, left side)     LMB on the car  walk to it and get in"),
		TEXT("RMB drag  orbit     wheel  zoom     MMB drag  look around     Home  reset view"),
		TEXT("T  miniature blur     Esc  quit"),
	};
	const TCHAR* Free[] = {
		TEXT("WORLD  v2.4  (H hides this)"),
		TEXT("WASD / arrows  pan     Q / E  turn     R / F  tilt     RMB drag  orbit     wheel  zoom"),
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
	if (C)
	{
		FString S = FString::Printf(TEXT("dist %.0f m  yaw %.0f  pitch %.0f  miniature %s"), C->Dist / 100.f, FMath::Fmod(C->Yaw + 3600.f, 360.f), C->Pitch, C->bMiniature ? TEXT("on") : TEXT("off"));
		if (PC->Mode == EWorldMode::Car && PC->GetCar()) S += FString::Printf(TEXT("   car %.0f km/h  wheels down %d  chase %s"), FMath::Abs(PC->GetCar()->GetSpeedKmh()), PC->GetCar()->WheelsOnGround(), PC->bChase ? TEXT("on") : TEXT("off"));
		Canvas->SetDrawColor(FColor(230, 230, 230));
		Canvas->DrawText(F, S, 16.f, Y + 4.f);
	}
}
