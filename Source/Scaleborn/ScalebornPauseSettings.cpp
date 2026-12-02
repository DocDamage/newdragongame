#include "ScalebornPauseMenu.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CheckBox.h"
#include "Components/ComboBoxString.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "ScalebornPlayerController.h"
#include "ScalebornPresentationSettings.h"
#include "Styling/CoreStyle.h"

#define LOCTEXT_NAMESPACE "ScalebornPauseSettings"

namespace
{
	const EWindowMode::Type DisplayModes[] = {EWindowMode::Windowed, EWindowMode::WindowedFullscreen, EWindowMode::Fullscreen};

	UTextBlock* SettingsLabel(UWidgetTree& Tree, const FText& Text)
	{
		auto* Label = Tree.ConstructWidget<UTextBlock>();
		Label->SetText(Text);
		Label->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 17));
		Label->SetAutoWrapText(true);
		return Label;
	}

	UButton* SettingsButton(UWidgetTree& Tree, UVerticalBox& Layout, const FText& Label)
	{
		auto* Button = Tree.ConstructWidget<UButton>();
		Button->AddChild(SettingsLabel(Tree, Label));
		Layout.AddChildToVerticalBox(Button)->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
		return Button;
	}
}

void UScalebornPauseMenu::OpenControls()
{
	auto* Controller = GetOwningPlayer<AScalebornPlayerController>();
	auto* Layout = Controller ? CreateDetailPage(LOCTEXT("Controls", "Controls")) : nullptr;
	if (!Layout) return;
	const auto Key = [Controller](FKey Original) { return Controller->GetContextKey(Original).GetDisplayName(false); };
	const auto Pad = [Controller](FKey Original) { return FText::FromString(Controller->GamepadButtonLabel(Original)); };
	for (const FText& Line : {
		LOCTEXT("Movement", "Move     WASD / Left Stick"),
		FText::Format(LOCTEXT("Interact", "Interact or mount     E / {0}"), Pad(EKeys::Gamepad_FaceButton_Top)),
		FText::Format(LOCTEXT("Combat", "Attack     Left Mouse / {0}     Guard or aim     Right Mouse / {1}"),
			Pad(EKeys::Gamepad_RightTrigger), Pad(EKeys::Gamepad_LeftTrigger)),
		FText::Format(LOCTEXT("HeavyAttack", "Heavy attack     Left Alt / {0}"), Pad(EKeys::Gamepad_RightShoulder)),
		FText::Format(LOCTEXT("Evade", "Evade     Q / {0}     Jump or take off     Space / {1}"),
			Pad(EKeys::Gamepad_FaceButton_Right), Pad(EKeys::Gamepad_FaceButton_Bottom)),
		FText::Format(LOCTEXT("Traversal", "Crawl     {0}     Grapple     Shift+{0}"), Key(EKeys::X)),
		FText::Format(LOCTEXT("Rider", "Psychokinesis     Hold {0}     Unarmed style     Shift+{0}"), Key(EKeys::M)),
		FText::Format(LOCTEXT("Lock", "Lock on     Middle Mouse / {0}     Cycle target     {1} or {2}"),
			Pad(EKeys::Gamepad_RightThumbstick), Key(EKeys::LeftBracket), Key(EKeys::RightBracket)),
		FText::Format(LOCTEXT("Shield", "Sword and shield     Shift+{0}"), Key(EKeys::RightBracket)),
		LOCTEXT("Dragon", "Dragon rest or wake     M     Stomp     [     Wing buffet     ]"),
		LOCTEXT("Pause", "Pause     Esc / F4 / Menu")})
	{
		Layout->AddChildToVerticalBox(SettingsLabel(*WidgetTree, Line))->SetPadding(FMargin(0.f, 3.f));
	}
	KeyboardGroups = WidgetTree->ConstructWidget<UComboBoxString>();
	for (const FText& Group : {LOCTEXT("BindCrawl", "Crawl and grapple"), LOCTEXT("BindForce", "Psychokinesis and unarmed style"),
		LOCTEXT("BindLeft", "Previous target"), LOCTEXT("BindRight", "Next target and sword/shield")})
		KeyboardGroups->AddOption(Group.ToString());
	KeyboardGroups->SetSelectedIndex(0);
	Layout->AddChildToVerticalBox(KeyboardGroups)->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
	KeyboardStatus = SettingsLabel(*WidgetTree, FText::GetEmpty());
	Layout->AddChildToVerticalBox(KeyboardStatus);
	auto* Change = SettingsButton(*WidgetTree, *Layout, LOCTEXT("ChangeKey", "Change keyboard binding"));
	Change->OnClicked.AddDynamic(this, &UScalebornPauseMenu::BeginKeyboardBinding);
	auto* Defaults = SettingsButton(*WidgetTree, *Layout, LOCTEXT("ResetKeys", "Restore keyboard defaults"));
	Defaults->OnClicked.AddDynamic(this, &UScalebornPauseMenu::RestoreKeyboardDefaults);
	auto* Back = SettingsButton(*WidgetTree, *Layout, LOCTEXT("Back", "Back"));
	Back->OnClicked.AddDynamic(this, &UScalebornPauseMenu::CloseDetailPage);
	Back->SetUserFocus(GetOwningPlayer());
}

void UScalebornPauseMenu::BeginKeyboardBinding()
{
	if (!KeyboardGroups || !KeyboardStatus) return;
	const FKey Keys[] = {EKeys::X, EKeys::M, EKeys::LeftBracket, EKeys::RightBracket};
	const int32 Index = KeyboardGroups->GetSelectedIndex();
	if (Index < 0 || Index >= UE_ARRAY_COUNT(Keys)) return;
	PendingKeyboardBinding = Keys[Index];
	KeyboardStatus->SetText(LOCTEXT("AwaitKey", "Press an unused key or mouse button. Esc cancels."));
	SetUserFocus(GetOwningPlayer());
}

void UScalebornPauseMenu::RestoreKeyboardDefaults()
{
	if (auto* Controller = GetOwningPlayer<AScalebornPlayerController>()) Controller->ResetContextKeys();
	CloseDetailPage();
	OpenControls();
	if (KeyboardStatus) KeyboardStatus->SetText(LOCTEXT("DefaultKeysRestored", "Default keyboard bindings restored."));
}

bool UScalebornPauseMenu::HandleKeyboardBinding(FKey Key)
{
	if (!PendingKeyboardBinding.IsValid() || !KeyboardStatus) return false;
	if (Key == EKeys::Escape)
	{
		PendingKeyboardBinding = EKeys::Invalid;
		KeyboardStatus->SetText(FText::GetEmpty());
		return true;
	}
	if (auto* Controller = GetOwningPlayer<AScalebornPlayerController>(); Controller && Controller->SetContextKey(PendingKeyboardBinding, Key))
	{
		CloseDetailPage();
		OpenControls();
		KeyboardStatus->SetText(LOCTEXT("BindingSaved", "Binding saved."));
	}
	else KeyboardStatus->SetText(LOCTEXT("KeyInUse", "That key is reserved or already assigned. Try another key, or press Esc."));
	return true;
}

void UScalebornPauseMenu::OpenAudioVideo()
{
	auto* UserSettings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	auto* Layout = UserSettings ? CreateDetailPage(LOCTEXT("AudioVideo", "Audio and Video")) : nullptr;
	if (!Layout) return;
	Layout->AddChildToVerticalBox(SettingsLabel(*WidgetTree, LOCTEXT("Volume", "Master volume")));
	MasterVolumeSlider = WidgetTree->ConstructWidget<USlider>();
	MasterVolumeSlider->SetValue(ScalebornPresentationSettings::ReadVolume());
	Layout->AddChildToVerticalBox(MasterVolumeSlider)->SetPadding(FMargin(0.f, 6.f, 0.f, 18.f));

	Layout->AddChildToVerticalBox(SettingsLabel(*WidgetTree, LOCTEXT("Graphics", "Graphics quality")));
	QualitySelection = WidgetTree->ConstructWidget<UComboBoxString>();
	for (const TCHAR* Choice : {TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic"), TEXT("Cinematic")})
		QualitySelection->AddOption(Choice);
	const int32 Quality = UserSettings->GetOverallScalabilityLevel();
	if (Quality >= 0 && Quality < QualitySelection->GetOptionCount()) QualitySelection->SetSelectedIndex(Quality);
	Layout->AddChildToVerticalBox(QualitySelection)->SetPadding(FMargin(0.f, 6.f, 0.f, 18.f));

	VSyncCheckBox = WidgetTree->ConstructWidget<UCheckBox>();
	VSyncCheckBox->SetIsChecked(UserSettings->IsVSyncEnabled());
	VSyncCheckBox->AddChild(SettingsLabel(*WidgetTree, LOCTEXT("VSync", "Vertical sync")));
	Layout->AddChildToVerticalBox(VSyncCheckBox);
	// Applying a display mode to the editor's host window is unsuitable for PIE.
	if (GetWorld()->WorldType == EWorldType::Game)
	{
		Layout->AddChildToVerticalBox(SettingsLabel(*WidgetTree, LOCTEXT("DisplayMode", "Display mode")))
			->SetPadding(FMargin(0.f, 18.f, 0.f, 0.f));
		DisplayModeSelection = WidgetTree->ConstructWidget<UComboBoxString>();
		for (const FText& Choice : {LOCTEXT("Windowed", "Windowed"), LOCTEXT("Borderless", "Borderless fullscreen"),
			LOCTEXT("Fullscreen", "Fullscreen")}) DisplayModeSelection->AddOption(Choice.ToString());
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(DisplayModes); ++Index)
			if (DisplayModes[Index] == UserSettings->GetFullscreenMode()) DisplayModeSelection->SetSelectedIndex(Index);
		Layout->AddChildToVerticalBox(DisplayModeSelection)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	}
	auto* Apply = SettingsButton(*WidgetTree, *Layout, LOCTEXT("Apply", "Apply"));
	Apply->OnClicked.AddDynamic(this, &UScalebornPauseMenu::ApplyAudioVideo);
	auto* Back = SettingsButton(*WidgetTree, *Layout, LOCTEXT("Back", "Back"));
	Back->OnClicked.AddDynamic(this, &UScalebornPauseMenu::CloseDetailPage);
	Apply->SetUserFocus(GetOwningPlayer());
}

void UScalebornPauseMenu::ApplyAudioVideo()
{
	if (!GetWorld() || !GEngine || !MasterVolumeSlider || !QualitySelection || !VSyncCheckBox) return;
	auto* UserSettings = GEngine->GetGameUserSettings();
	if (!UserSettings) return;
	const int32 Quality = QualitySelection->GetSelectedIndex();
	if (Quality >= 0) UserSettings->SetOverallScalabilityLevel(Quality);
	UserSettings->SetVSyncEnabled(VSyncCheckBox->IsChecked());
	UserSettings->ApplyNonResolutionSettings();
	UserSettings->SaveSettings();
	const float Volume = MasterVolumeSlider->GetValue();
	ScalebornPresentationSettings::ApplyVolume(*GetWorld(), Volume);
	ScalebornPresentationSettings::SaveVolume(Volume);
	const int32 DisplayIndex = DisplayModeSelection ? DisplayModeSelection->GetSelectedIndex() : INDEX_NONE;
	CloseDetailPage();
	if (DisplayIndex < 0 || DisplayIndex >= UE_ARRAY_COUNT(DisplayModes)
		|| DisplayModes[DisplayIndex] == UserSettings->GetFullscreenMode()) return;

	auto* Layout = CreateDetailPage(LOCTEXT("ConfirmDisplay", "Keep this display mode?"));
	if (!Layout) return;
	Layout->AddChildToVerticalBox(SettingsLabel(*WidgetTree, LOCTEXT("DisplayDeadline", "The previous display mode will return in 15 seconds.")));
	auto* Keep = SettingsButton(*WidgetTree, *Layout, LOCTEXT("KeepDisplay", "Keep display mode"));
	Keep->OnClicked.AddDynamic(this, &UScalebornPauseMenu::KeepDisplayMode);
	auto* Revert = SettingsButton(*WidgetTree, *Layout, LOCTEXT("RevertDisplay", "Restore previous mode"));
	Revert->OnClicked.AddDynamic(this, &UScalebornPauseMenu::CloseDetailPage);
	Revert->SetUserFocus(GetOwningPlayer());
	DisplayModeTimeout = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
	{
		RevertPendingDisplayMode();
		CloseDetailPage();
		return false;
	}), 15.f);
	UserSettings->SetFullscreenMode(DisplayModes[DisplayIndex]);
	UserSettings->ApplyResolutionSettings(false);
}

void UScalebornPauseMenu::KeepDisplayMode()
{
	if (!DisplayModeTimeout.IsValid()) return;
	FTSTicker::RemoveTicker(DisplayModeTimeout);
	DisplayModeTimeout.Reset();
	if (auto* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		Settings->ConfirmVideoMode();
		Settings->SaveSettings();
	}
	CloseDetailPage();
}

void UScalebornPauseMenu::RevertPendingDisplayMode()
{
	if (!DisplayModeTimeout.IsValid()) return;
	FTSTicker::RemoveTicker(DisplayModeTimeout);
	DisplayModeTimeout.Reset();
	if (auto* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		Settings->RevertVideoMode();
		Settings->ApplyResolutionSettings(false);
	}
}

#undef LOCTEXT_NAMESPACE
