#include "ScalebornAppearanceMenu.h"
#include "ScalebornCampGear.h"
#include "ScalebornPlayerController.h"

#include "Animation/AnimSequence.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/ButtonSlot.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/TextureCube.h"
#include "GameFramework/Character.h"
#include "ScalebornColorPlane.h"
#include "Styling/CoreStyle.h"

#define LOCTEXT_NAMESPACE "ScalebornAppearanceMenu"

namespace
{
	using EField = EScalebornAppearanceField;
	enum EAppearancePage { OptionsPage, ColorPickerPage, SavedLooksPage };
	enum EAppearanceCategory { WardrobeCategory, FaceCategory, BodyCategory, CategoryCount };

	const FLinearColor Gold(.96f, .77f, .43f);
	const FLinearColor Ivory(.96f, .94f, .89f);
	const FLinearColor Muted(.66f, .70f, .75f);
	const FLinearColor Panel(.028f, .043f, .058f);
	const FLinearColor Row(.043f, .065f, .084f);
	const FRotator StudioKey(-34.f, -122.f, 0.f);
	constexpr int32 PortraitResolveFrames = 8;
	constexpr int32 MaxLookNameLength = 32;

	UTextBlock* Text(UWidgetTree& Tree, const FText& Label, int32 Size, FLinearColor Color, FName Name = NAME_None)
	{
		auto* Widget = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		Widget->SetText(Label);
		Widget->SetFont(FCoreStyle::GetDefaultFontStyle(Size >= 18 ? "Bold" : "Regular", Size));
		Widget->SetColorAndOpacity(FSlateColor(Color));
		return Widget;
	}

	UBorder* Frame(UWidgetTree& Tree, FLinearColor Color, const FMargin& Padding = FMargin())
	{
		auto* Widget = Tree.ConstructWidget<UBorder>();
		Widget->SetBrush(FSlateColorBrush(FLinearColor::White));
		Widget->SetBrushColor(Color);
		Widget->SetPadding(Padding);
		return Widget;
	}

	UScalebornAppearanceButton* Button(UWidgetTree& Tree, UTextBlock* Label, FName Name, TFunction<void()> Action, bool bPrimary = false)
	{
		auto* Widget = Tree.ConstructWidget<UScalebornAppearanceButton>(UScalebornAppearanceButton::StaticClass(), Name);
		FButtonStyle Style = FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button");
		Style.SetNormal(FSlateColorBrush(bPrimary ? FLinearColor(.32f, .23f, .11f) : FLinearColor(.075f, .104f, .132f)))
			.SetHovered(FSlateColorBrush(bPrimary ? FLinearColor(.47f, .33f, .15f) : FLinearColor(.15f, .19f, .23f)))
			.SetPressed(FSlateColorBrush(FLinearColor(.25f, .23f, .17f)))
			.SetDisabled(FSlateColorBrush(FLinearColor(.045f, .062f, .075f)));
		Widget->SetStyle(Style);
		auto* Slot = CastChecked<UButtonSlot>(Widget->AddChild(Label));
		Slot->SetPadding(FMargin(13.f, 8.f));
		Slot->SetHorizontalAlignment(HAlign_Center);
		Slot->SetVerticalAlignment(VAlign_Center);
		Widget->Bind(MoveTemp(Action));
		return Widget;
	}

	void StyleTextEntry(UEditableTextBox& Entry)
	{
		FEditableTextBoxStyle Style = FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox");
		FTextBlockStyle TextStyle = Style.TextStyle;
		TextStyle.SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 16));
		Style.SetBackgroundImageNormal(FSlateColorBrush(Panel))
			.SetBackgroundImageHovered(FSlateColorBrush(FLinearColor(.075f, .104f, .132f)))
			.SetBackgroundImageFocused(FSlateColorBrush(FLinearColor(.11f, .15f, .19f)))
			.SetForegroundColor(FSlateColor(Ivory))
			.SetTextStyle(TextStyle);
		Entry.SetWidgetStyle(Style);
	}

	FText LookNameError(const FString& Name)
	{
		if (Name.Len() > MaxLookNameLength)
		{
			return FText::Format(LOCTEXT("LookNameTooLong", "Use {0} characters or fewer."), MaxLookNameLength);
		}
		for (const TCHAR Character : Name)
		{
			if (FChar::IsControl(Character)) return LOCTEXT("LookNameSingleLine", "Use a single-line name.");
		}
		return FText::GetEmpty();
	}
}

void UScalebornAppearanceButton::Bind(TFunction<void()> InAction)
{
	Action = MoveTemp(InAction);
	OnClicked.AddDynamic(this, &UScalebornAppearanceButton::Activate);
}

void UScalebornAppearanceButton::Activate()
{
	if (Action) Action();
}

void UScalebornAppearanceSlider::Bind(TFunction<void(float)> InAction)
{
	Action = MoveTemp(InAction);
	OnValueChanged.AddDynamic(this, &UScalebornAppearanceSlider::ChangeValue);
}

void UScalebornAppearanceSlider::ChangeValue(float InValue)
{
	if (Action) Action(InValue);
}

void UScalebornAppearanceMenu::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
	auto& Tree = *WidgetTree;
	auto* Root = Tree.ConstructWidget<UOverlay>();
	Tree.RootWidget = Root;
	auto* Backdrop = Root->AddChildToOverlay(Frame(Tree, FLinearColor(.008f, .013f, .02f, .97f)));
	Backdrop->SetHorizontalAlignment(HAlign_Fill);
	Backdrop->SetVerticalAlignment(VAlign_Fill);
	auto* Scale = Tree.ConstructWidget<UScaleBox>();
	Scale->SetStretch(EStretch::ScaleToFit);
	Scale->SetStretchDirection(EStretchDirection::DownOnly);
	auto* ScreenSlot = Root->AddChildToOverlay(Scale);
	ScreenSlot->SetHorizontalAlignment(HAlign_Center);
	ScreenSlot->SetVerticalAlignment(VAlign_Center);
	ScreenSlot->SetPadding(FMargin(24.f));

	auto* Width = Tree.ConstructWidget<USizeBox>();
	Width->SetWidthOverride(970.f);
	Scale->SetContent(Width);
	auto* Background = Frame(Tree, Panel, FMargin(25.f, 20.f));
	Width->SetContent(Background);
	auto* Layout = Tree.ConstructWidget<UVerticalBox>();
	Background->SetContent(Layout);

	auto* Header = Tree.ConstructWidget<UHorizontalBox>();
	Layout->AddChildToVerticalBox(Header)->SetPadding(FMargin(0.f, 0.f, 0.f, 16.f));
	auto* TitleSlot = Header->AddChildToHorizontalBox(Text(Tree, LOCTEXT("Title", "Rider Appearance"), 30, Gold));
	TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	TitleSlot->SetVerticalAlignment(VAlign_Center);
	SavedLooksButton = Button(Tree, Text(Tree, LOCTEXT("SavedLooks", "Saved Looks"), 15, Ivory), TEXT("SavedLooksButton"),
		[this] { OpenSavedLooks(); });
	Header->AddChildToHorizontalBox(SavedLooksButton)->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
	Header->AddChildToHorizontalBox(Button(Tree, Text(Tree, LOCTEXT("Back", "Back"), 15, Ivory), TEXT("AppearanceBack"),
		[this] { GoBack(); }));

	auto* Columns = Tree.ConstructWidget<UHorizontalBox>();
	Layout->AddChildToVerticalBox(Columns);
	auto* Left = Tree.ConstructWidget<UVerticalBox>();
	Columns->AddChildToHorizontalBox(Left)->SetPadding(FMargin(0.f, 0.f, 22.f, 0.f));
	auto* PortraitSize = Tree.ConstructWidget<USizeBox>();
	PortraitSize->SetWidthOverride(352.f);
	PortraitSize->SetHeightOverride(438.f);
	Left->AddChildToVerticalBox(PortraitSize);
	PreviewImage = Tree.ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ScarlettPreview"));
	PreviewImage->SetColorAndOpacity(FLinearColor::Black);
	PortraitSize->SetContent(PreviewImage);
	auto* CameraBar = Tree.ConstructWidget<UHorizontalBox>();
	Left->AddChildToVerticalBox(CameraBar)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
	auto* RotateLeft = Button(Tree, Text(Tree, LOCTEXT("RotateLeft", "Rotate left"), 13, Ivory), TEXT("RotateLeft"), [this]
	{
		ViewAngle -= 45.f;
		UpdateCamera();
	});
	auto* RotateRight = Button(Tree, Text(Tree, LOCTEXT("RotateRight", "Rotate right"), 13, Ivory), TEXT("RotateRight"), [this]
	{
		ViewAngle += 45.f;
		UpdateCamera();
	});
	ZoomLabel = Text(Tree, LOCTEXT("CloseUp", "Close-up"), 13, Ivory);
	auto* Zoom = Button(Tree, ZoomLabel, TEXT("PortraitZoom"), [this]
	{
		bCloseUp = !bCloseUp;
		ZoomLabel->SetText(bCloseUp ? LOCTEXT("FullBody", "Full body") : LOCTEXT("CloseUp", "Close-up"));
		UpdateCamera();
	});
	for (auto* Control : {RotateLeft, Zoom, RotateRight})
	{
		auto* ControlSlot = CameraBar->AddChildToHorizontalBox(Control);
		ControlSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		ControlSlot->SetPadding(FMargin(2.f, 0.f));
	}

	auto* SettingsColumn = Tree.ConstructWidget<UVerticalBox>();
	Columns->AddChildToHorizontalBox(SettingsColumn)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	OptionsSwitcher = Tree.ConstructWidget<UWidgetSwitcher>();
	SettingsColumn->AddChildToVerticalBox(OptionsSwitcher);
	auto* Options = Tree.ConstructWidget<UVerticalBox>();
	OptionsSwitcher->AddChild(Options);
	auto* Categories = Tree.ConstructWidget<UHorizontalBox>();
	Options->AddChildToVerticalBox(Categories)->SetPadding(FMargin(0.f, 0.f, 0.f, 9.f));
	CategorySwitcher = Tree.ConstructWidget<UWidgetSwitcher>();
	Options->AddChildToVerticalBox(CategorySwitcher);
	UVerticalBox* CategoryFields[CategoryCount]{};
	const FText CategoryNames[] = {LOCTEXT("WardrobeTab", "Wardrobe"), LOCTEXT("FaceTab", "Face"), LOCTEXT("BodyTab", "Body")};
	const FName CategoryButtons[] = {TEXT("AppearanceWardrobe"), TEXT("AppearanceFace"), TEXT("AppearanceBody")};
	for (int32 Category = 0; Category < CategoryCount; ++Category)
	{
		auto* Label = Text(Tree, CategoryNames[Category], 15, Category == WardrobeCategory ? Gold : Ivory);
		CategoryLabels.Add(Label);
		auto* Tab = Button(Tree, Label, CategoryButtons[Category], [this, Category] { SelectCategory(Category); });
		auto* TabSlot = Categories->AddChildToHorizontalBox(Tab);
		TabSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		TabSlot->SetPadding(FMargin(0.f, 0.f, Category + 1 < CategoryCount ? 6.f : 0.f, 0.f));

		auto* Size = Tree.ConstructWidget<USizeBox>();
		Size->SetHeightOverride(365.f);
		CategorySwitcher->AddChild(Size);
		auto* Scroll = Tree.ConstructWidget<UScrollBox>();
		Scroll->SetScrollWhenFocusChanges(EScrollWhenFocusChanges::AnimatedScroll);
		Size->SetContent(Scroll);
		CategoryFields[Category] = Tree.ConstructWidget<UVerticalBox>();
		Scroll->AddChild(CategoryFields[Category]);
	}
	for (int32 Index = 0; Index < FScalebornAppearance::FieldCount; ++Index)
	{
		const EField Field = static_cast<EField>(Index);
		auto* Strip = Frame(Tree, Row, FMargin(12.f, 7.f, 7.f, 7.f));
		CategoryFields[Field >= EField::SkinColor ? FaceCategory : WardrobeCategory]
			->AddChildToVerticalBox(Strip)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
		auto* Line = Tree.ConstructWidget<UHorizontalBox>();
		Strip->SetContent(Line);
		auto* Heading = Tree.ConstructWidget<USizeBox>();
		Heading->SetWidthOverride(119.f);
		Heading->SetContent(Text(Tree, FScalebornAppearance::FieldName(Field), 17, Ivory));
		Line->AddChildToHorizontalBox(Heading)->SetVerticalAlignment(VAlign_Center);
		const FName PreviousName(*FString::Printf(TEXT("AppearancePrevious%d"), Index));
		auto* Previous = Button(Tree, Text(Tree, LOCTEXT("PreviousArrow", "‹"), 18, Gold), PreviousName, [this, Field] { Change(Field, -1); });
		Previous->SetToolTipText(LOCTEXT("Previous", "Previous option"));
		Line->AddChildToHorizontalBox(Previous);
		if (Index == 0) FirstOptionButton = Previous;

		auto* ValueRow = Tree.ConstructWidget<UHorizontalBox>();
		auto* ValueSlot = Line->AddChildToHorizontalBox(ValueRow);
		ValueSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		ValueSlot->SetHorizontalAlignment(HAlign_Center);
		ValueSlot->SetVerticalAlignment(VAlign_Center);
		const FName ValueName(*FString::Printf(TEXT("AppearanceValue%d"), Index));
		auto* Value = Text(Tree, FText::GetEmpty(), 16, Ivory, ValueName);
		Values.Add(Value);
		if (FScalebornAppearance::IsColorField(Field))
		{
			auto* Swatch = Frame(Tree, Draft.Swatch(Field));
			auto* SwatchSize = Tree.ConstructWidget<USizeBox>();
			SwatchSize->SetWidthOverride(12.f);
			SwatchSize->SetHeightOverride(12.f);
			SwatchSize->SetContent(Swatch);
			auto* SwatchSlot = ValueRow->AddChildToHorizontalBox(SwatchSize);
			SwatchSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
			SwatchSlot->SetVerticalAlignment(VAlign_Center);
			Swatches.Add(Swatch);
		}
		else
		{
			Swatches.Add(nullptr);
		}
		ValueRow->AddChildToHorizontalBox(Value)->SetVerticalAlignment(VAlign_Center);

		const FName NextName(*FString::Printf(TEXT("AppearanceNext%d"), Index));
		auto* Next = Button(Tree, Text(Tree, LOCTEXT("NextArrow", "›"), 18, Gold), NextName, [this, Field] { Change(Field, 1); });
		Next->SetToolTipText(LOCTEXT("Next", "Next option"));
		Line->AddChildToHorizontalBox(Next);

		if (FScalebornAppearance::IsColorField(Field))
		{
			const FName CustomName(*FString::Printf(TEXT("AppearanceCustom%d"), Index));
			auto* Custom = Button(Tree, Text(Tree, LOCTEXT("Custom", "Custom…"), 14, Ivory), CustomName,
				[this, Field] { OpenColorPicker(Field); });
			Line->AddChildToHorizontalBox(Custom)->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
			CustomColorButtons.Add(Custom);
		}
		else
		{
			CustomColorButtons.Add(nullptr);
		}
	}
	BuildShapeControls(*CategoryFields[FaceCategory], *CategoryFields[BodyCategory]);

	auto* Footer = Tree.ConstructWidget<UHorizontalBox>();
	AppearanceFooter = Footer;
	SettingsColumn->AddChildToVerticalBox(Footer)->SetPadding(FMargin(0.f, 9.f, 0.f, 0.f));
	Status = Text(Tree, FText::GetEmpty(), 14, Muted, TEXT("AppearanceStatus"));
	Status->SetAutoWrapText(true);
	auto* StatusSlot = Footer->AddChildToHorizontalBox(Status);
	StatusSlot->SetVerticalAlignment(VAlign_Center);
	StatusSlot->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
	StatusSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	ApplyButton = Button(Tree, Text(Tree, LOCTEXT("Apply", "Apply"), 17, Ivory), TEXT("AppearanceApply"), [this] { Apply(); }, true);
	Footer->AddChildToHorizontalBox(ApplyButton);
	BuildColorPicker();
	BuildSavedLooks();
}

void UScalebornAppearanceMenu::SelectCategory(int32 Category)
{
	CategorySwitcher->SetActiveWidgetIndex(Category);
	for (int32 Index = 0; Index < CategoryLabels.Num(); ++Index)
		CategoryLabels[Index]->SetColorAndOpacity(FSlateColor(Index == Category ? Gold : Ivory));
	bCloseUp = Category == FaceCategory;
	ZoomLabel->SetText(bCloseUp ? LOCTEXT("FullBody", "Full body") : LOCTEXT("CloseUp", "Close-up"));
	UpdateCamera();
}

void UScalebornAppearanceMenu::BuildShapeControls(UVerticalBox& Face, UVerticalBox& Body)
{
	auto& Tree = *WidgetTree;
	BodyFitNote = Text(Tree, LOCTEXT("BodyFit", "The Warrior outfit follows all body controls. Some other outfits use a fixed fit."), 14, Muted);
	BodyFitNote->SetAutoWrapText(true);
	Body.AddChildToVerticalBox(BodyFitNote)->SetPadding(FMargin(4.f, 0.f, 10.f, 9.f));
	for (const bool bBody : {false, true})
	{
		auto& Page = bBody ? Body : Face;
		auto* Reset = Button(Tree, Text(Tree, bBody ? LOCTEXT("ResetBody", "Reset body sliders")
			: LOCTEXT("ResetFace", "Reset face sliders"), 14, Ivory),
			bBody ? TEXT("ResetBodyShape") : TEXT("ResetFaceShape"), [this, bBody]
		{
			Draft.ResetShapes(bBody);
			bSaved = false;
			RefreshPreview();
		});
		Page.AddChildToVerticalBox(Reset)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
	}
	for (const auto& Shape : FScalebornAppearance::ShapeControls())
	{
		auto& Page = Shape.bBody ? Body : Face;
		auto* Strip = Frame(Tree, Row, FMargin(12.f, 8.f));
		Page.AddChildToVerticalBox(Strip)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
		ShapeRows.Add(Strip);
		auto* Line = Tree.ConstructWidget<UHorizontalBox>();
		Strip->SetContent(Line);
		auto* Heading = Tree.ConstructWidget<USizeBox>();
		Heading->SetWidthOverride(146.f);
		Heading->SetContent(Text(Tree, Shape.Name, 15, Ivory));
		Line->AddChildToHorizontalBox(Heading)->SetVerticalAlignment(VAlign_Center);
		auto* Slider = Tree.ConstructWidget<UScalebornAppearanceSlider>(
			UScalebornAppearanceSlider::StaticClass(), FName(*(TEXT("CreatorShape") + Shape.Key.ToString())));
		Slider->SetToolTipText(Shape.Name);
		Slider->SetStepSize(.05f);
		Slider->SetSliderBarColor(Muted);
		Slider->SetSliderHandleColor(Gold);
		Slider->Bind([this, Key = Shape.Key](float Value)
		{
			Draft.SetShape(Key, Value);
			bSaved = false;
			RefreshPreview();
		});
		auto* SliderSlot = Line->AddChildToHorizontalBox(Slider);
		SliderSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		SliderSlot->SetVerticalAlignment(VAlign_Center);
		auto* Percent = Tree.ConstructWidget<USizeBox>();
		Percent->SetWidthOverride(56.f);
		auto* Value = Text(Tree, FText::GetEmpty(), 14, Muted);
		Value->SetJustification(ETextJustify::Right);
		Percent->SetContent(Value);
		Line->AddChildToHorizontalBox(Percent)->SetVerticalAlignment(VAlign_Center);
		ShapeSliders.Add(Slider);
		ShapeValues.Add(Value);
	}
}

void UScalebornAppearanceMenu::RefreshShapeControls()
{
	const auto* Source = Outfit.Get();
	if (!Source) return;
	const auto* Torso = PreviewParts.Torso ? PreviewParts.Torso->GetSkeletalMeshAsset() : nullptr;
	BodyFitNote->SetVisibility(Torso && !Torso->FindMorphTarget(TEXT("Body_WeightPos"))
		? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	FNumberFormattingOptions WholePercent;
	WholePercent.SetMaximumFractionalDigits(0);
	const auto Shapes = FScalebornAppearance::ShapeControls();
	for (int32 Index = 0; Index < Shapes.Num(); ++Index)
	{
		const auto& Shape = Shapes[Index];
		const auto Range = Source->GetShapeRange(Shape);
		ShapeRows[Index]->SetVisibility(Range ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (!Range) continue;
		auto* Slider = ShapeSliders[Index].Get();
		Slider->SetMinValue(Range->X);
		Slider->SetMaxValue(Range->Y);
		const float Value = FMath::Clamp(Draft.GetShape(Shape.Key).Get(Source->GetOriginalShape(Shape)), Range->X, Range->Y);
		Slider->SetValue(Value);
		ShapeValues[Index]->SetText(FText::AsPercent(Value, &WholePercent));
	}
}

void UScalebornAppearanceMenu::BuildColorPicker()
{
	auto& Tree = *WidgetTree;
	auto* FrameWidget = Frame(Tree, Row, FMargin(15.f, 12.f));
	OptionsSwitcher->AddChild(FrameWidget);
	auto* Picker = Tree.ConstructWidget<UVerticalBox>();
	FrameWidget->SetContent(Picker);
	PickerTitle = Text(Tree, FText::GetEmpty(), 21, Gold, TEXT("AppearanceColorTitle"));
	Picker->AddChildToVerticalBox(PickerTitle)->SetPadding(FMargin(0.f, 0.f, 0.f, 11.f));

	ColorPlane = Tree.ConstructWidget<UScalebornColorPlane>(UScalebornColorPlane::StaticClass(), TEXT("AppearanceColorPlane"));
	ColorPlane->SetToolTipText(LOCTEXT("ColorPlaneHelp", "Drag to change saturation and brightness. Press Enter or A to adjust with the arrow buttons."));
	ColorPlane->Bind(false, [this](FLinearColor HSV) { SelectPickerColor(HSV); });
	HueStrip = Tree.ConstructWidget<UScalebornColorPlane>(UScalebornColorPlane::StaticClass(), TEXT("AppearanceHueStrip"));
	HueStrip->SetToolTipText(LOCTEXT("HueHelp", "Drag to choose a hue. Press Enter or A to adjust with the arrow buttons."));
	HueStrip->Bind(true, [this](FLinearColor HSV) { SelectPickerColor(HSV); });
	auto AddColorSurface = [&Tree, Picker](UWidget& Surface, float Height, float Margin)
	{
		auto* Size = Tree.ConstructWidget<USizeBox>();
		Size->SetHeightOverride(Height);
		Size->SetContent(&Surface);
		Picker->AddChildToVerticalBox(Size)->SetPadding(FMargin(0.f, 0.f, 0.f, Margin));
	};
	AddColorSurface(*ColorPlane, 177.f, 9.f);
	AddColorSurface(*HueStrip, 24.f, 15.f);

	auto* HexRow = Tree.ConstructWidget<UHorizontalBox>();
	Picker->AddChildToVerticalBox(HexRow);
	PickerSwatch = Frame(Tree, FLinearColor::White);
	auto* SwatchSize = Tree.ConstructWidget<USizeBox>();
	SwatchSize->SetWidthOverride(34.f);
	SwatchSize->SetHeightOverride(32.f);
	SwatchSize->SetContent(PickerSwatch);
	auto* SampleSlot = HexRow->AddChildToHorizontalBox(SwatchSize);
	SampleSlot->SetVerticalAlignment(VAlign_Center);
	SampleSlot->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
	auto* HexLabel = HexRow->AddChildToHorizontalBox(Text(Tree, LOCTEXT("Hex", "Hex"), 15, Muted));
	HexLabel->SetVerticalAlignment(VAlign_Center);
	HexLabel->SetPadding(FMargin(0.f, 0.f, 7.f, 0.f));

	ColorHex = Tree.ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("AppearanceColorHex"));
	StyleTextEntry(*ColorHex);
	ColorHex->SetHintText(FText::AsCultureInvariant(TEXT("#RRGGBB")));
	ColorHex->SetSelectAllTextWhenFocused(true);
	ColorHex->OnTextChanged.AddDynamic(this, &UScalebornAppearanceMenu::OnColorHexChanged);
	auto* InputSize = Tree.ConstructWidget<USizeBox>();
	InputSize->SetWidthOverride(116.f);
	InputSize->SetHeightOverride(34.f);
	InputSize->SetContent(ColorHex);
	HexRow->AddChildToHorizontalBox(InputSize);

	ColorError = Text(Tree, FText::GetEmpty(), 14, FLinearColor(1.f, .46f, .34f), TEXT("AppearanceColorError"));
	Picker->AddChildToVerticalBox(ColorError)->SetPadding(FMargin(0.f, 7.f, 0.f, 8.f));
	auto* Actions = Tree.ConstructWidget<UHorizontalBox>();
	Picker->AddChildToVerticalBox(Actions)->SetHorizontalAlignment(HAlign_Right);
	Actions->AddChildToHorizontalBox(Button(Tree, Text(Tree, LOCTEXT("CancelColor", "Cancel"), 15, Ivory), TEXT("AppearanceColorCancel"),
		[this] { CloseColorPicker(false); }))->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
	PickerDone = Button(Tree, Text(Tree, LOCTEXT("DoneColor", "Done"), 15, Ivory), TEXT("AppearanceColorDone"),
		[this] { CloseColorPicker(true); }, true);
	Actions->AddChildToHorizontalBox(PickerDone);
}

void UScalebornAppearanceMenu::OpenColorPicker(EScalebornAppearanceField Field)
{
	if (EditingColor != EField::Count || !FScalebornAppearance::IsColorField(Field)) return;
	EditingColor = Field;
	BeforePickingColor = Draft;
	bSavedBeforePickingColor = bSaved;
	PickerTitle->SetText(FScalebornAppearance::FieldName(Field));
	const FColor Color = Draft.Swatch(Field).ToFColorSRGB();
	PickerHSV = Color.ReinterpretAsLinear().LinearRGBToHSV();
	ShowPickerColor(Color);
	{
		TGuardValue<bool> Updating(bUpdatingHex, true);
		ColorHex->SetText(FText::AsCultureInvariant(FScalebornAppearance::FormatColor(Color)));
	}
	OptionsSwitcher->SetActiveWidgetIndex(ColorPickerPage);
	AppearanceFooter->SetVisibility(ESlateVisibility::Collapsed);
	SavedLooksButton->SetVisibility(ESlateVisibility::Collapsed);
	ColorPlane->SetUserFocus(GetOwningPlayer());
	if (Field == EField::Cape && FMath::Abs(FMath::UnwindDegrees(ViewAngle)) < 90.f)
	{
		ViewAngle += 180.f;
		UpdateCamera();
	}
}

void UScalebornAppearanceMenu::SelectPickerColor(FLinearColor HSV)
{
	if (EditingColor == EField::Count) return;
	PickerHSV = HSV;
	const FColor Color = PickerHSV.HSVToLinearRGB().ToFColor(false);
	{
		TGuardValue<bool> Updating(bUpdatingHex, true);
		ColorHex->SetText(FText::AsCultureInvariant(FScalebornAppearance::FormatColor(Color)));
	}
	ShowPickerColor(Color);
	if (Color != Draft.Swatch(EditingColor).ToFColorSRGB())
	{
		Draft.SetCustomColor(EditingColor, Color);
		bSaved = false;
		RefreshPreview();
	}
}

void UScalebornAppearanceMenu::OnColorHexChanged(const FText& Label)
{
	if (bUpdatingHex || EditingColor == EField::Count) return;
	if (const TOptional<FColor> Color = FScalebornAppearance::ParseColor(Label.ToString()); Color.IsSet())
	{
		PickerHSV = Color.GetValue().ReinterpretAsLinear().LinearRGBToHSV();
		ShowPickerColor(Color.GetValue());
		Draft.SetCustomColor(EditingColor, Color.GetValue());
		bSaved = false;
		RefreshPreview();
	}
	else
	{
		ColorError->SetText(LOCTEXT("InvalidHex", "Enter six hex digits."));
		PickerDone->SetIsEnabled(false);
	}
}

void UScalebornAppearanceMenu::ShowPickerColor(FColor Color)
{
	ColorPlane->SetSelection(PickerHSV);
	HueStrip->SetSelection(PickerHSV);
	PickerSwatch->SetBrushColor(FLinearColor::FromSRGBColor(Color));
	ColorError->SetText(FText::GetEmpty());
	PickerDone->SetIsEnabled(true);
}

void UScalebornAppearanceMenu::CloseColorPicker(bool bKeep)
{
	if (EditingColor == EField::Count || (bKeep && !PickerDone->GetIsEnabled())) return;
	const int32 Index = static_cast<int32>(EditingColor);
	EditingColor = EField::Count;
	OptionsSwitcher->SetActiveWidgetIndex(OptionsPage);
	AppearanceFooter->SetVisibility(ESlateVisibility::Visible);
	SavedLooksButton->SetVisibility(ESlateVisibility::Visible);
	CustomColorButtons[Index]->SetUserFocus(GetOwningPlayer());
	if (!bKeep)
	{
		Draft = BeforePickingColor;
		bSaved = bSavedBeforePickingColor;
		RefreshPreview();
	}
}

void UScalebornAppearanceMenu::BuildSavedLooks()
{
	auto& Tree = *WidgetTree;
	auto* PanelFrame = Frame(Tree, Row, FMargin(15.f, 12.f));
	OptionsSwitcher->AddChild(PanelFrame);
	auto* Layout = Tree.ConstructWidget<UVerticalBox>();
	PanelFrame->SetContent(Layout);
	Layout->AddChildToVerticalBox(Text(Tree, LOCTEXT("SavedLooks", "Saved Looks"), 21, Gold))
		->SetPadding(FMargin(0.f, 0.f, 0.f, 11.f));

	auto* ListSize = Tree.ConstructWidget<USizeBox>();
	ListSize->SetHeightOverride(176.f);
	Layout->AddChildToVerticalBox(ListSize);
	auto* ListFrame = Frame(Tree, Panel, FMargin(7.f));
	ListSize->SetContent(ListFrame);
	auto* ListOverlay = Tree.ConstructWidget<UOverlay>();
	ListFrame->SetContent(ListOverlay);
	SavedLookList = Tree.ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("SavedLookList"));
	SavedLookList->SetAnimateWheelScrolling(true);
	auto* ListSlot = ListOverlay->AddChildToOverlay(SavedLookList);
	ListSlot->SetHorizontalAlignment(HAlign_Fill);
	ListSlot->SetVerticalAlignment(VAlign_Fill);
	NoSavedLooks = Text(Tree, LOCTEXT("NoSavedLooks", "No saved looks yet."), 15, Muted, TEXT("NoSavedLooks"));
	auto* EmptySlot = ListOverlay->AddChildToOverlay(NoSavedLooks);
	EmptySlot->SetHorizontalAlignment(HAlign_Center);
	EmptySlot->SetVerticalAlignment(VAlign_Center);

	auto* SaveRow = Tree.ConstructWidget<UHorizontalBox>();
	Layout->AddChildToVerticalBox(SaveRow)->SetPadding(FMargin(0.f, 13.f, 0.f, 0.f));
	LookName = Tree.ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("SavedLookName"));
	StyleTextEntry(*LookName);
	LookName->SetHintText(LOCTEXT("LookName", "Look name"));
	LookName->SetSelectAllTextWhenFocused(true);
	LookName->OnTextChanged.AddDynamic(this, &UScalebornAppearanceMenu::OnLookNameChanged);
	LookName->OnTextCommitted.AddDynamic(this, &UScalebornAppearanceMenu::OnLookNameCommitted);
	auto* NameSlot = SaveRow->AddChildToHorizontalBox(LookName);
	NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	NameSlot->SetVerticalAlignment(VAlign_Fill);
	NameSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
	SaveLookButton = Button(Tree, Text(Tree, LOCTEXT("SaveLook", "Save Look"), 15, Ivory), TEXT("SavedLookSave"),
		[this] { SaveNamedLook(); }, true);
	SaveRow->AddChildToHorizontalBox(SaveLookButton);
	LookStatus = Text(Tree, FText::GetEmpty(), 14, Muted, TEXT("SavedLookStatus"));
	LookStatus->SetAutoWrapText(true);
	Layout->AddChildToVerticalBox(LookStatus)->SetPadding(FMargin(0.f, 7.f, 0.f, 0.f));
}

void UScalebornAppearanceMenu::OpenSavedLooks()
{
	if (OptionsSwitcher->GetActiveWidgetIndex() != OptionsPage) return;
	OptionsSwitcher->SetActiveWidgetIndex(SavedLooksPage);
	SavedLooksButton->SetVisibility(ESlateVisibility::Collapsed);
	if (!SavedLooks.IsValidIndex(SelectedLook) || !(SavedLooks[SelectedLook].Appearance == Draft))
	{
		SelectedLook = SavedLooks.IndexOfByPredicate([this](const FScalebornSavedLook& Look) { return Look.Appearance == Draft; });
	}
	RebuildSavedLookList();
	RefreshSavedLookControls();
	const int32 FocusIndex = SelectedLook == INDEX_NONE ? 0 : SelectedLook;
	if (auto* Entry = SavedLookList->GetChildAt(FocusIndex)) Entry->SetUserFocus(GetOwningPlayer());
	else LookName->SetUserFocus(GetOwningPlayer());
}

void UScalebornAppearanceMenu::RebuildSavedLookList()
{
	SavedLookList->ClearChildren();
	NoSavedLooks->SetVisibility(SavedLooks.IsEmpty() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	for (int32 Index = 0; Index < SavedLooks.Num(); ++Index)
	{
		const FText Name = FText::AsCultureInvariant(SavedLooks[Index].Name);
		auto* RowButton = Button(*WidgetTree, Text(*WidgetTree, Name, 16, Ivory), NAME_None,
			[this, Index] { PreviewSavedLook(Index); });
		RowButton->SetToolTipText(FText::Format(LOCTEXT("PreviewSavedLook", "Preview {0}"), Name));
		CastChecked<UButtonSlot>(RowButton->GetChildAt(0)->Slot)->SetHorizontalAlignment(HAlign_Left);
		SavedLookList->AddChild(RowButton);
	}
}

void UScalebornAppearanceMenu::PreviewSavedLook(int32 Index)
{
	if (!SavedLooks.IsValidIndex(Index) || OptionsSwitcher->GetActiveWidgetIndex() != SavedLooksPage) return;
	SelectedLook = Index;
	if (!(SavedLooks[Index].Appearance == Draft))
	{
		Draft = SavedLooks[Index].Appearance;
		bSaved = false;
	}
	RefreshPreview();
}

int32 UScalebornAppearanceMenu::FindSavedLook(const FString& Name) const
{
	return SavedLooks.IndexOfByPredicate([&Name](const FScalebornSavedLook& Look)
	{
		return Look.Name.Equals(Name, ESearchCase::IgnoreCase);
	});
}

void UScalebornAppearanceMenu::SaveNamedLook()
{
	if (OptionsSwitcher->GetActiveWidgetIndex() != SavedLooksPage || !SaveLookButton->GetIsEnabled()) return;
	const FString Name = LookName->GetText().ToString().TrimStartAndEnd();
	int32 Index = FindSavedLook(Name);
	const bool bUpdate = Index != INDEX_NONE;
	TArray<FScalebornSavedLook> UpdatedLooks = SavedLooks;
	if (bUpdate) UpdatedLooks[Index].Appearance = Draft;
	else Index = UpdatedLooks.Add({Name, Draft});
	if (!FScalebornSavedLook::SaveAll(UpdatedLooks))
	{
		LookStatus->SetText(LOCTEXT("SaveLookFailed", "Could not save this look."));
		return;
	}
	SavedLooks = MoveTemp(UpdatedLooks);
	SelectedLook = Index;
	RebuildSavedLookList();
	LookName->SetText(FText::GetEmpty());
	LookStatus->SetText(FText::Format(bUpdate ? LOCTEXT("UpdatedLook", "Updated {0}.") : LOCTEXT("SavedLook", "Saved {0}."),
		FText::AsCultureInvariant(SavedLooks[Index].Name)));
	RefreshSavedLookControls();
	SavedLookList->GetChildAt(Index)->SetUserFocus(GetOwningPlayer());
}

void UScalebornAppearanceMenu::OnLookNameChanged(const FText& Label)
{
	LookStatus->SetText(LookNameError(Label.ToString().TrimStartAndEnd()));
	RefreshSavedLookControls();
}

void UScalebornAppearanceMenu::OnLookNameCommitted(const FText& Label, ETextCommit::Type Method)
{
	if (Method == ETextCommit::OnEnter) SaveNamedLook();
}

void UScalebornAppearanceMenu::RefreshSavedLookControls()
{
	const FString Name = LookName->GetText().ToString().TrimStartAndEnd();
	const bool bReady = DisplayedLook && Displayed == Draft && !bFailed;
	SaveLookButton->SetIsEnabled(bReady && !Name.IsEmpty() && LookNameError(Name).IsEmpty());
	CastChecked<UTextBlock>(SaveLookButton->GetChildAt(0))->SetText(
		FindSavedLook(Name) == INDEX_NONE ? LOCTEXT("SaveLook", "Save Look") : LOCTEXT("UpdateLook", "Update Look"));
	for (int32 Index = 0; Index < SavedLookList->GetChildrenCount(); ++Index)
	{
		auto* Entry = CastChecked<UScalebornAppearanceButton>(SavedLookList->GetChildAt(Index));
		CastChecked<UTextBlock>(Entry->GetChildAt(0))->SetColorAndOpacity(FSlateColor(Index == SelectedLook ? Gold : Ivory));
	}
}

void UScalebornAppearanceMenu::GoBack()
{
	if (EditingColor != EField::Count) CloseColorPicker(false);
	else if (OptionsSwitcher->GetActiveWidgetIndex() == SavedLooksPage)
	{
		OptionsSwitcher->SetActiveWidgetIndex(OptionsPage);
		SavedLooksButton->SetVisibility(ESlateVisibility::Visible);
		SavedLooksButton->SetUserFocus(GetOwningPlayer());
	}
	else OnBack.ExecuteIfBound();
}

bool UScalebornAppearanceMenu::Open(UScalebornOutfitComponent& InOutfit)
{
	Outfit = &InOutfit;
	Draft = InOutfit.GetAppearance();
	SavedLooks = FScalebornSavedLook::LoadAll();
	DisplayedLook = InOutfit.GetAppliedLook();
	Displayed = Draft;
	CreatePreview(InOutfit);
	if (!PreviewParts.IsComplete()) return false;
	RefreshPreview();
	FirstOptionButton->SetUserFocus(GetOwningPlayer());
	return true;
}

void UScalebornAppearanceMenu::CreatePreview(UScalebornOutfitComponent& Source)
{
	const auto* Character = Cast<ACharacter>(Source.GetOwner());
	auto* SourceDriver = Character ? Character->GetMesh() : nullptr;
	if (!SourceDriver || !Source.GetOutfitActor()) return;

	Scene = MakeUnique<FPreviewScene>(FPreviewScene::ConstructionValues()
		.SetEditor(false).SetTransactional(false).SetCreatePhysicsScene(false).SetForceMipsResident(false)
		.SetLightBrightness(2.75f).SetLightRotation(StudioKey).SetSkyBrightness(.55f));
	Scene->DirectionalLight->SetMobility(EComponentMobility::Movable);
	if (auto* StudioSky = LoadObject<UTextureCube>(nullptr,
		TEXT("/Engine/EngineMaterials/DefaultCubemap.DefaultCubemap")))
	{
		Scene->SetSkyCubemap(StudioSky);
		Scene->UpdateCaptureContents();
	}
	auto* Fill = NewObject<UDirectionalLightComponent>(GetTransientPackage());
	Fill->SetMobility(EComponentMobility::Movable);
	Fill->SetIntensity(1.1f);
	Fill->SetLightColor(FLinearColor(.79f, .87f, 1.f));
	Fill->SetCastShadows(false);
	Scene->AddComponent(Fill, FTransform(FRotator(-23.f, 44.f, 0.f)));

	auto* Driver = NewObject<USkeletalMeshComponent>(GetTransientPackage());
	Driver->SetSkeletalMeshAsset(SourceDriver->GetSkeletalMeshAsset());
	Driver->SetVisibility(false);
	Driver->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Scene->AddComponent(Driver, FTransform::Identity);
	if (auto* Idle = LoadObject<UAnimSequence>(nullptr,
		TEXT("/Game/Scaleborn/Rider/Appearance/A_ScarlettPreviewIdle.A_ScarlettPreviewIdle")))
	{
		Driver->PlayAnimation(Idle, false);
		Driver->SetPosition(.25f, false);
		Driver->TickAnimation(0.f, false);
		Driver->RefreshBoneTransforms();
	}

	const auto Original = Source.GetAppearanceParts();
	auto ClonePart = [this, Driver, SourceDriver](USkeletalMeshComponent& Template, bool bCape)
	{
		auto* Clone = NewObject<USkeletalMeshComponent>(GetTransientPackage());
		Clone->SetSkeletalMeshAsset(Template.GetSkeletalMeshAsset());
		Clone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Clone->bDisableClothSimulation = true;
		Clone->SetVisibility(Template.IsVisible());
		if (bCape)
		{
			Clone->SetupAttachment(Driver, Template.GetAttachSocketName());
			Clone->SetRelativeTransform(Template.GetRelativeTransform());
		}
		const FTransform LocalTransform = Template.GetComponentTransform().GetRelativeTransform(SourceDriver->GetComponentTransform());
		Scene->AddComponent(Clone, LocalTransform);
		if (!bCape) Clone->SetLeaderPoseComponent(Driver, true);
		for (int32 Slot = 0; Slot < Template.GetNumMaterials(); ++Slot)
		{
			Clone->SetMaterial(Slot, Template.GetMaterial(Slot));
		}
		return Clone;
	};

	for (USkeletalMeshComponent* Part : TInlineComponentArray<USkeletalMeshComponent*>(Source.GetOutfitActor()))
	{
		if (!Part->GetSkeletalMeshAsset()) continue;
		auto* Clone = ClonePart(*Part, false);
		if (Part == Original.Torso) PreviewParts.Torso = Clone;
		else if (Part == Original.Hair) PreviewParts.Hair = Clone;
		else if (Part == Original.Shoulders) PreviewParts.Shoulders = Clone;
		else if (Part == Original.Boots) PreviewParts.Boots = Clone;
		else if (Part == Original.Belt) PreviewParts.Belt = Clone;
		else if (Part == Original.Hands) PreviewParts.Hands = Clone;
		else if (Part == Original.Face) PreviewParts.Face = Clone;
		else if (Part == Original.Legs) PreviewParts.Legs = Clone;
	}
	PreviewParts.Cape = ClonePart(*Original.Cape, true);
	PreviewParts.Headwear = ClonePart(*Original.Headwear, false);
	Portrait = NewObject<UTextureRenderTarget2D>(this);
	Portrait->RenderTargetFormat = RTF_RGBA8_SRGB;
	Portrait->ClearColor = FLinearColor::Black;
	Portrait->InitAutoFormat(576, 716);
	PreviewImage->SetBrushResourceObject(Portrait);
	PreviewImage->SetColorAndOpacity(FLinearColor::White);

	Capture = NewObject<USceneCaptureComponent2D>(GetTransientPackage());
	Capture->bCaptureEveryFrame = false;
	Capture->bCaptureOnMovement = false;
	Capture->bAlwaysPersistRenderingState = true;
	Capture->CaptureSource = SCS_FinalColorLDR;
	Capture->TextureTarget = Portrait;
	Capture->FOVAngle = 40.f;
	Capture->ShowFlags.SetMotionBlur(false);
	Capture->ShowFlags.SetTemporalAA(true);
	Capture->ShowFlags.SetGrain(false);
	Capture->ShowFlags.SetFog(false);
	Capture->ShowFlags.SetAtmosphere(false);
	Capture->ShowFlags.SetVolumetricFog(false);
	Capture->PostProcessBlendWeight = 1.f;
	auto& Post = Capture->PostProcessSettings;
	Post.bOverride_AutoExposureMethod = true;
	Post.AutoExposureMethod = AEM_Manual;
	Post.bOverride_AutoExposureBias = true;
	Post.AutoExposureBias = .35f;
	Post.bOverride_DynamicGlobalIlluminationMethod = true;
	Post.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
	Post.bOverride_ReflectionMethod = true;
	Post.ReflectionMethod = EReflectionMethod::None;
	Post.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Post.AutoExposureApplyPhysicalCameraExposure = false;
	Scene->AddComponent(Capture, FTransform::Identity);
	UpdateCamera();
}

void UScalebornAppearanceMenu::UpdateCamera()
{
	if (!Capture) return;
	const FVector Center(0.f, 0.f, bCloseUp ? 158.f : 95.f);
	const FVector Offset(bCloseUp ? 14.f : 28.f, bCloseUp ? 106.f : 260.f, bCloseUp ? 7.f : 12.f);
	const FVector Direction = Offset.RotateAngleAxis(ViewAngle, FVector::UpVector);
	Capture->SetWorldLocationAndRotation(Center + Direction, (-Direction).Rotation());
	Scene->SetLightDirection(StudioKey + FRotator(0.f, ViewAngle, 0.f));
	CaptureFrames = PortraitResolveFrames;
}

void UScalebornAppearanceMenu::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
	Super::NativeTick(Geometry, DeltaSeconds);
	if (Capture && CaptureFrames > 0)
	{
		--CaptureFrames;
		Capture->CaptureScene();
	}
}

void UScalebornAppearanceMenu::Change(EScalebornAppearanceField Field, int32 Direction)
{
	const auto* Player = GetOwningPlayer<AScalebornPlayerController>();
	do
	{
		Draft.Step(Field, Direction);
		if (Field != EField::Outfit && Field != EField::Headwear) break;
		const FName Kind = Field==EField::Outfit ? FName(TEXT("Outfit")) : FName(TEXT("Headwear"));
		const int32 Index = Draft.Get(Field);
		const auto* Gear = ScalebornCampGear::All().FindByPredicate([Kind,Index](const FCampGear& G)
		{
			return Kind==G.Loadout && G.AppearanceIndex==Index && FCString::Strstr(G.Package,TEXT("/World/CampArmory/"));
		});
		if (!Gear || (Player && Player->GetExpeditionSteps(ScalebornCampGear::RackKey(Gear->Region,Gear->Rack)))) break;
	} while (true);
	bSaved = false;
	RefreshPreview();
}

void UScalebornAppearanceMenu::RefreshPreview()
{
	auto* Source = Outfit.Get();
	if (!Source || !Scene || !Source->CanCustomizeAppearance()) return;
	bFailed = false;

	if (DisplayedLook && Displayed.HasSameMeshes(Draft))
	{
		Source->PaintAppearance(PreviewParts, *DisplayedLook, Draft, bPreviewPainted ? &Displayed : nullptr);
		Displayed = Draft;
		bPreviewPainted = true;
		CaptureFrames = PortraitResolveFrames;
	}
	else if (!PendingLook)
	{
		PendingLook = NewObject<UScalebornRiderLook>(this);
		Requested = Draft;
		Source->BuildAppearance(*PendingLook, Requested, [WeakThis = TWeakObjectPtr<UScalebornAppearanceMenu>(this)](bool bSuccess)
		{
			auto* Menu = WeakThis.Get();
			if (!Menu || !Menu->PendingLook || !Menu->Scene) return;
			const bool bCurrent = Menu->Requested.HasSameMeshes(Menu->Draft);
			if (bSuccess && bCurrent)
			{
				Menu->DisplayedLook = Menu->PendingLook;
				Menu->Displayed = Menu->Requested;
				Menu->bPreviewPainted = false;
			}
			Menu->PendingLook = nullptr;
			if (!bSuccess && bCurrent)
			{
				Menu->bFailed = true;
				Menu->RefreshControls();
				return;
			}
			Menu->RefreshPreview();
		});
	}
	RefreshControls();
}

void UScalebornAppearanceMenu::RefreshControls()
{
	for (int32 Index = 0; Index < Values.Num(); ++Index)
	{
		const auto Field = static_cast<EField>(Index);
		Values[Index]->SetText(Draft.ChoiceName(Field));
		if (Swatches[Index]) Swatches[Index]->SetBrushColor(Draft.Swatch(Field));
	}

	const auto* Source = Outfit.Get();
	RefreshShapeControls();
	const bool bReady = DisplayedLook && Displayed == Draft;
	const bool bDirty = Source && !(Source->GetAppearance() == Draft);
	if (OptionsSwitcher->GetActiveWidgetIndex() == SavedLooksPage) RefreshSavedLookControls();
	ApplyButton->SetIsEnabled(bReady && bDirty && !bFailed);
	if (bFailed) Status->SetText(LOCTEXT("PreviewFailed", "This look could not be previewed."));
	else if (!bReady) Status->SetText(LOCTEXT("Preparing", "Updating preview…"));
	else if (bSaved) Status->SetText(LOCTEXT("Saved", "Appearance saved."));
	else if (bDirty) Status->SetText(LOCTEXT("Unapplied", "Unapplied changes"));
	else Status->SetText(FText::GetEmpty());
}

void UScalebornAppearanceMenu::Apply()
{
	if (EditingColor != EField::Count) return;
	auto* Source = Outfit.Get();
	if (!Source || !DisplayedLook || !(Displayed == Draft) || !Source->CommitAppearance(*DisplayedLook, Draft)) return;
	bSaved = true;
	RefreshControls();
}

void UScalebornAppearanceMenu::ClosePreview()
{
	PendingLook = nullptr;
	DisplayedLook = nullptr;
	Outfit.Reset();
	Capture = nullptr;
	PreviewParts = {};
	Scene.Reset();
	if (PreviewImage) PreviewImage->SetBrushResourceObject(nullptr);
	Portrait = nullptr;
}

void UScalebornAppearanceMenu::NativeDestruct()
{
	ClosePreview();
	Super::NativeDestruct();
}

#undef LOCTEXT_NAMESPACE
