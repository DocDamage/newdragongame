#include "ScalebornHUD.h"

#include "Engine/Canvas.h"
#include "ScalebornFabGameplay.h"
#include "ScalebornPlayerController.h"

void AScalebornHUD::DrawHUD()
{
	Super::DrawHUD();
	const AScalebornPlayerController* Controller = Cast<AScalebornPlayerController>(GetOwningPlayerController());
	if (!Canvas || !Controller)
	{
		return;
	}
	Controller->GetFabGameplay()->DrawStats(*this);
	if (const FString Selection = Controller->GetWeaponPackPrompt(); !Selection.IsEmpty())
	{
		float Width, Height;
		GetTextSize(Selection, Width, Height);
		constexpr float Margin = 20.f;
		const float X = FMath::Max(Margin, Canvas->SizeX - Width - Margin * 2.f);
		const float Y = Canvas->SizeY * 0.88f;
		DrawRect(FLinearColor(0.025f, 0.03f, 0.04f, 0.8f), X - 10.f, Y - 6.f, Width + 20.f, Height + 12.f);
		DrawText(Selection, FLinearColor::White, X, Y);
	}
	FString Prompt = Controller->GetTraversalPrompt();
	if (Prompt.IsEmpty())
	{
		Prompt = Controller->GetAerialPrompt();
	}
	if (!Prompt.IsEmpty())
	{
		float Width, Height;
		GetTextSize(Prompt, Width, Height);
		DrawText(Prompt, FLinearColor::White, (Canvas->SizeX - Width) * 0.5f, Canvas->SizeY * 0.82f - Height);
	}
	if (!Controller->ShouldShowRiderReticle())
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
