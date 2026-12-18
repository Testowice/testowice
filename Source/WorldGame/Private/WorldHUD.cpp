#include "WorldHUD.h"
#include "WorldCameraPawn.h"
#include "WorldPlayerController.h"
#include "WorldCar.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"

void AWorldHUD::DrawHUD()
{
	Super::DrawHUD();
	const AWorldPlayerController* PC = Cast<AWorldPlayerController>(GetOwningPlayerController());
	if (!PC || !PC->bHelp || !Canvas) return;
	const AWorldCameraPawn* C = Cast<AWorldCameraPawn>(PC->GetPawn());
	UFont* F = GEngine->GetSmallFont();
	const TCHAR* Free[] = {
		TEXT("WORLD  v2  (H hides this)"),
		TEXT("LMB on the car / figure  select     Tab  free > car > figure"),
		TEXT("WASD / arrows  pan   (Shift = fast)"),
		TEXT("Q / E  turn     R / F  tilt     RMB drag  orbit"),
		TEXT("MMB drag  move the land     wheel  zoom to cursor"),
		TEXT("Home  reset view     T  miniature blur     Esc  quit"),
	};
	const TCHAR* CarL[] = {
		TEXT("WORLD  v2  CAR  (H hides this)"),
		TEXT("W / S  gas, brake, reverse     A / D  steer     Shift  faster"),
		TEXT("V  chase camera on/off     Q / E  turn camera     wheel  zoom"),
		TEXT("Tab  figure     Esc or LMB on the ground  free camera"),
	};
	const TCHAR* PersonL[] = {
		TEXT("WORLD  v2  FIGURE  (H hides this)"),
		TEXT("LMB on the ground  walk there     WASD  walk     Shift  run"),
		TEXT("Q / E  turn camera     wheel  zoom"),
		TEXT("Tab  free camera     Esc  free camera"),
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
		if (PC->Mode == EWorldMode::Car && PC->GetCar()) S += FString::Printf(TEXT("   car %.0f km/h  chase %s"), FMath::Abs(PC->GetCar()->GetSpeedKmh()), PC->bChase ? TEXT("on") : TEXT("off"));
		Canvas->SetDrawColor(FColor(230, 230, 230));
		Canvas->DrawText(F, S, 16.f, Y + 4.f);
	}
}
