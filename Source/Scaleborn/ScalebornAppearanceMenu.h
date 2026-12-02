#pragma once

#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Components/Slider.h"
#include "PreviewScene.h"
#include "ScalebornOutfitComponent.h"
#include "ScalebornAppearanceMenu.generated.h"

class UBorder;
class UEditableTextBox;
class UImage;
class USceneCaptureComponent2D;
class UScalebornColorPlane;
class UScrollBox;
class UTextBlock;
class UTextureRenderTarget2D;
class UVerticalBox;
class UWidgetSwitcher;

UCLASS()
class UScalebornAppearanceButton : public UButton
{
	GENERATED_BODY()

public:
	void Bind(TFunction<void()> InAction);

private:
	UFUNCTION()
	void Activate();

	TFunction<void()> Action;
};

UCLASS()
class UScalebornAppearanceSlider : public USlider
{
	GENERATED_BODY()

public:
	void Bind(TFunction<void(float)> InAction);

private:
	UFUNCTION()
	void ChangeValue(float InValue);

	TFunction<void(float)> Action;
};

UCLASS()
class UScalebornAppearanceMenu : public UUserWidget
{
	GENERATED_BODY()

public:
	bool Open(UScalebornOutfitComponent& InOutfit);
	void GoBack();
	void ClosePreview();

	FSimpleDelegate OnBack;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;

private:
	void CreatePreview(UScalebornOutfitComponent& Source);
	void SelectCategory(int32 Category);
	void BuildShapeControls(UVerticalBox& Face, UVerticalBox& Body);
	void RefreshShapeControls();
	void BuildColorPicker();
	void OpenColorPicker(EScalebornAppearanceField Field);
	void CloseColorPicker(bool bKeep);
	void SelectPickerColor(FLinearColor HSV);
	void ShowPickerColor(FColor Color);
	UFUNCTION()
	void OnColorHexChanged(const FText& Text);
	void BuildSavedLooks();
	void OpenSavedLooks();
	void RebuildSavedLookList();
	void PreviewSavedLook(int32 Index);
	void SaveNamedLook();
	void RefreshSavedLookControls();
	int32 FindSavedLook(const FString& Name) const;
	UFUNCTION()
	void OnLookNameChanged(const FText& Text);
	UFUNCTION()
	void OnLookNameCommitted(const FText& Text, ETextCommit::Type Method);
	void UpdateCamera();
	void Change(EScalebornAppearanceField Field, int32 Direction);
	void RefreshPreview();
	void RefreshControls();
	void Apply();

	TWeakObjectPtr<UScalebornOutfitComponent> Outfit;
	TUniquePtr<FPreviewScene> Scene;
	FScalebornAppearanceParts PreviewParts;
	FScalebornAppearance Draft;
	FScalebornAppearance Displayed;
	FScalebornAppearance Requested;
	FScalebornAppearance BeforePickingColor;
	TArray<FScalebornSavedLook> SavedLooks;
	int32 SelectedLook = INDEX_NONE;
	EScalebornAppearanceField EditingColor = EScalebornAppearanceField::Count;
	FLinearColor PickerHSV;
	bool bUpdatingHex = false;
	bool bPreviewPainted = false;
	bool bSavedBeforePickingColor = false;
	bool bFailed = false;
	bool bCloseUp = false;
	bool bSaved = false;
	float ViewAngle = 0.f;
	int32 CaptureFrames = 0;

	UPROPERTY(Transient)
	TObjectPtr<UScalebornRiderLook> PendingLook;
	UPROPERTY(Transient)
	TObjectPtr<UScalebornRiderLook> DisplayedLook;
	UPROPERTY(Transient)
	TObjectPtr<USceneCaptureComponent2D> Capture;
	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> Portrait;
	UPROPERTY(Transient)
	TObjectPtr<UImage> PreviewImage;
	UPROPERTY(Transient)
	TObjectPtr<UScalebornAppearanceButton> ApplyButton;
	UPROPERTY(Transient)
	TObjectPtr<UScalebornAppearanceButton> FirstOptionButton;
	UPROPERTY(Transient)
	TObjectPtr<UScalebornAppearanceButton> SavedLooksButton;
	UPROPERTY(Transient)
	TObjectPtr<UWidget> AppearanceFooter;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ZoomLabel;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Status;
	UPROPERTY(Transient)
	TObjectPtr<UWidgetSwitcher> OptionsSwitcher;
	UPROPERTY(Transient)
	TObjectPtr<UWidgetSwitcher> CategorySwitcher;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BodyFitNote;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> CategoryLabels;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> ShapeRows;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UScalebornAppearanceSlider>> ShapeSliders;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> ShapeValues;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PickerTitle;
	UPROPERTY(Transient)
	TObjectPtr<UScalebornColorPlane> ColorPlane;
	UPROPERTY(Transient)
	TObjectPtr<UScalebornColorPlane> HueStrip;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> PickerSwatch;
	UPROPERTY(Transient)
	TObjectPtr<UEditableTextBox> ColorHex;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ColorError;
	UPROPERTY(Transient)
	TObjectPtr<UScalebornAppearanceButton> PickerDone;
	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> SavedLookList;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NoSavedLooks;
	UPROPERTY(Transient)
	TObjectPtr<UEditableTextBox> LookName;
	UPROPERTY(Transient)
	TObjectPtr<UScalebornAppearanceButton> SaveLookButton;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LookStatus;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UScalebornAppearanceButton>> CustomColorButtons;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Values;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Swatches;
};
