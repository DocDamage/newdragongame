#include "ScalebornHUD.h"

#include "Engine/Canvas.h"
#include "ScalebornPlayerController.h"

void AScalebornHUD::DrawHUD()
{
	Super::DrawHUD();
	const AScalebornPlayerController* Controller = Cast<AScalebornPlayerController>(GetOwningPlayerController());
	if (!Canvas || !Controller || !Controller->IsRiderAimingBow())
	{
		return;
	}
	const float X = Canvas->SizeX * 0.5f;
	const float Y = Canvas->SizeY * 0.5f;
	const FLinearColor Color(1.f, 0.97f, 0.87f);
	DrawLine(X - 9.f, Y, X - 3.f, Y, Color, 2.f);
	DrawLine(X + 3.f, Y, X + 9.f, Y, Color, 2.f);
	DrawLine(X, Y - 9.f, X, Y - 3.f, Color, 2.f);
	DrawLine(X, Y + 3.f, X, Y + 9.f, Color, 2.f);
}
