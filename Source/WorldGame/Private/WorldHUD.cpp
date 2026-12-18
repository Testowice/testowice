#include "WorldHUD.h"
#include "WorldCameraPawn.h"
#include "WorldPlayerController.h"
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
	const TCHAR* Lines[] = {
		TEXT("WORLD  v1  (H hides this)"),
		TEXT("WASD / arrows  pan   (Shift = fast)"),
		TEXT("Q / E  turn     R / F  tilt     RMB drag  orbit"),
		TEXT("MMB drag  move the land     wheel  zoom to cursor"),
		TEXT("Home  reset view     T  miniature blur     Esc  quit"),
	};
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
		const FString S = FString::Printf(TEXT("dist %.0f m  yaw %.0f  pitch %.0f  miniature %s"), C->Dist / 100.f, FMath::Fmod(C->Yaw + 3600.f, 360.f), C->Pitch, C->bMiniature ? TEXT("on") : TEXT("off"));
		Canvas->SetDrawColor(FColor(230, 230, 230));
		Canvas->DrawText(F, S, 16.f, Y + 4.f);
	}
}
