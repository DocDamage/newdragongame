#pragma once

#include "Blueprint/UserWidget.h"
#include "ScalebornColorPlane.generated.h"

UCLASS()
class UScalebornColorPlane : public UUserWidget
{
	GENERATED_BODY()

public:
	void Bind(bool bInHueStrip, TFunction<void(FLinearColor)> InOnChanged);
	void SetSelection(FLinearColor InHSV);

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual void NativeOnFocusLost(const FFocusEvent& Event) override;

private:
	void SelectAt(const FGeometry& Geometry, const FPointerEvent& Event);

	FLinearColor HSV{0.f, 0.f, 0.f, 1.f};
	TFunction<void(FLinearColor)> OnChanged;
	bool bHueStrip = false;
	bool bKeyboardEditing = false;
};
