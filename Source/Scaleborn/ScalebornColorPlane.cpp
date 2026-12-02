#include "ScalebornColorPlane.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Rendering/DrawElements.h"

void UScalebornColorPlane::Bind(bool bInHueStrip, TFunction<void(FLinearColor)> InOnChanged)
{
	bHueStrip = bInHueStrip;
	OnChanged = MoveTemp(InOnChanged);
	SetIsFocusable(true);
	SetVisibility(ESlateVisibility::Visible);
	SetCursor(EMouseCursor::Crosshairs);
	auto* InputSurface = WidgetTree->ConstructWidget<UBorder>();
	InputSurface->SetBrushColor(FLinearColor::Transparent);
	WidgetTree->RootWidget = InputSurface;
}

void UScalebornColorPlane::SetSelection(FLinearColor InHSV)
{
	HSV = InHSV;
	if (const auto Slate = GetCachedWidget()) Slate->Invalidate(EInvalidateWidgetReason::Paint);
}

int32 UScalebornColorPlane::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip,
	FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
	const FVector2f Size(Geometry.GetLocalSize());
	if (Size.X < 12.f || Size.Y < 12.f) return Layer;

	const FPaintGeometry Surface = Geometry.ToPaintGeometry();
	const FLinearColor SelectionOutlineColor(.96f, .77f, .43f);
	static const FSlateRoundedBoxBrush Ring(FLinearColor::Transparent, 6.f, FLinearColor::White, 2.f);
	static const FSlateRoundedBoxBrush Outline(FLinearColor::Transparent, 6.f, FLinearColor::Black, 2.f);

	FVector2f Position;
	FVector2f Marker(12.f, 12.f);
	if (bHueStrip)
	{
		TArray<FSlateGradientStop> Stops;
		for (int32 Index = 0; Index <= 6; ++Index)
		{
			Stops.Emplace(FVector2f(Size.X * Index / 6.f, 0.f),
				FLinearColor(60.f * Index, 1.f, 1.f, 1.f).HSVToLinearRGB());
		}
		FSlateDrawElement::MakeGradient(Elements, Layer, Surface, MoveTemp(Stops), Orient_Vertical);
		Marker = FVector2f(10.f, Size.Y - 4.f);
		Position = FVector2f(HSV.R / 360.f * Size.X, Size.Y * .5f);
	}
	else
	{
		const FLinearColor Hue = FLinearColor::FromSRGBColor(FLinearColor(HSV.R, 1.f, 1.f, 1.f).HSVToLinearRGB().ToFColor(false));
		FSlateDrawElement::MakeGradient(Elements, Layer, Surface, {
			{FVector2f::ZeroVector, FLinearColor::White}, {FVector2f(Size.X, 0.f), Hue}}, Orient_Vertical);
		FSlateDrawElement::MakeGradient(Elements, ++Layer, Surface, {
			{FVector2f::ZeroVector, FLinearColor::Transparent}, {FVector2f(0.f, Size.Y), FLinearColor::Black}}, Orient_Horizontal);
		Position = FVector2f(HSV.G * Size.X, (1.f - HSV.B) * Size.Y);
	}

	const FVector2f Half = Marker * .5f;
	Position.X = FMath::Clamp(Position.X, Half.X + 1.f, Size.X - Half.X - 1.f);
	Position.Y = FMath::Clamp(Position.Y, Half.Y + 1.f, Size.Y - Half.Y - 1.f);
	FSlateDrawElement::MakeBox(Elements, ++Layer,
		Geometry.ToPaintGeometry(Marker + FVector2f(2.f, 2.f), FSlateLayoutTransform(Position - Half - FVector2f(1.f, 1.f))),
		&Outline);
	FSlateDrawElement::MakeBox(Elements, ++Layer,
		Geometry.ToPaintGeometry(Marker, FSlateLayoutTransform(Position - Half)), &Ring);
	if (bKeyboardEditing)
	{
		static const FSlateRoundedBoxBrush Active(FLinearColor::Transparent, 2.f, SelectionOutlineColor, 2.f);
		FSlateDrawElement::MakeBox(Elements, ++Layer, Surface, &Active);
	}
	return Layer;
}

void UScalebornColorPlane::SelectAt(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (!OnChanged) return;
	const FVector2D Size = Geometry.GetLocalSize();
	if (Size.X <= 0.f || Size.Y <= 0.f) return;
	const FVector2D Relative = (Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()) / Size).ClampAxes(0., 1.);
	FLinearColor NewHSV = HSV;
	if (bHueStrip) NewHSV.R = Relative.X * 359.999f;
	else
	{
		NewHSV.G = Relative.X;
		NewHSV.B = 1.f - Relative.Y;
	}
	OnChanged(NewHSV);
}

FReply UScalebornColorPlane::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (Event.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled();
	bKeyboardEditing = false;
	SelectAt(Geometry, Event);
	const auto Slate = TakeWidget();
	return FReply::Handled().CaptureMouse(Slate).SetUserFocus(Slate, EFocusCause::Mouse).PreventThrottling();
}

FReply UScalebornColorPlane::NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (Event.GetEffectingButton() != EKeys::LeftMouseButton || !HasMouseCapture()) return FReply::Unhandled();
	SelectAt(Geometry, Event);
	return FReply::Handled().ReleaseMouseCapture();
}

FReply UScalebornColorPlane::NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (!HasMouseCapture()) return FReply::Unhandled();
	SelectAt(Geometry, Event);
	return FReply::Handled();
}

FReply UScalebornColorPlane::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	const FKey Key = Event.GetKey();
	if (Key == EKeys::Enter || Key == EKeys::Gamepad_FaceButton_Bottom || Key == EKeys::SpaceBar)
	{
		if (!Event.IsRepeat()) bKeyboardEditing = !bKeyboardEditing;
		SetSelection(HSV);
		return FReply::Handled();
	}
	if (!bKeyboardEditing || !OnChanged) return Super::NativeOnKeyDown(Geometry, Event);

	const bool bLeft = Key == EKeys::Left || Key == EKeys::Gamepad_DPad_Left;
	const bool bRight = Key == EKeys::Right || Key == EKeys::Gamepad_DPad_Right;
	const bool bUp = Key == EKeys::Up || Key == EKeys::Gamepad_DPad_Up;
	const bool bDown = Key == EKeys::Down || Key == EKeys::Gamepad_DPad_Down;
	if (!(bLeft || bRight || bUp || bDown)) return Super::NativeOnKeyDown(Geometry, Event);

	const float X = bRight ? 1.f : (bLeft ? -1.f : 0.f);
	const float Y = bUp ? 1.f : (bDown ? -1.f : 0.f);
	FLinearColor NewHSV = HSV;
	if (bHueStrip) NewHSV.R = FMath::Fmod(HSV.R + (X + Y) * 3.f + 360.f, 360.f);
	else
	{
		NewHSV.G = FMath::Clamp(HSV.G + X * .02f, 0.f, 1.f);
		NewHSV.B = FMath::Clamp(HSV.B + Y * .02f, 0.f, 1.f);
	}
	OnChanged(NewHSV);
	return FReply::Handled();
}

void UScalebornColorPlane::NativeOnFocusLost(const FFocusEvent& Event)
{
	bKeyboardEditing = false;
	SetSelection(HSV);
	Super::NativeOnFocusLost(Event);
}
