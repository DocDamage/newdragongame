#include "ScalebornPauseMenu.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "CometforgeDialogueWidget.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "CoreGlobals.h"
#include "GameFramework/HUD.h"
#include "ItemData.h"
#include "ItemInstance.h"
#include "ScalebornAppearanceMenu.h"
#include "ScalebornInventory.h"
#include "ScalebornOathShard.h"
#include "ScalebornOutfitComponent.h"
#include "ScalebornPlayerController.h"
#include "ScalebornFabWeaponWheel.h"
#include "Styling/CoreStyle.h"

#define LOCTEXT_NAMESPACE "ScalebornPauseMenu"

namespace
{
	const FLinearColor Gold(.96f, .77f, .43f);
	const FLinearColor Ivory(.96f, .94f, .89f);
	const FLinearColor Muted(.66f, .7f, .74f);
	const FLinearColor Completed(.53f, .85f, .64f);

	UTextBlock* AddText(UWidgetTree& Tree, FText Text, int32 Size, FLinearColor Color, FName Name = NAME_None)
	{
		auto* Label = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		Label->SetText(Text);
		Label->SetFont(FCoreStyle::GetDefaultFontStyle(Size >= 18 ? "Bold" : "Regular", Size));
		Label->SetColorAndOpacity(FSlateColor(Color));
		return Label;
	}

	void StylePanel(UBorder& Border, FLinearColor Color, FMargin Padding)
	{
		Border.SetBrush(FSlateColorBrush(FLinearColor::White));
		Border.SetBrushColor(Color);
		Border.SetPadding(Padding);
	}
}

void UScalebornPauseMenu::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
	RootPanel = WidgetTree->ConstructWidget<UOverlay>();
	WidgetTree->RootWidget = RootPanel;
	auto* Backdrop = WidgetTree->ConstructWidget<UBorder>();
	StylePanel(*Backdrop, FLinearColor(.008f, .013f, .02f, .94f), FMargin());
	auto* BackdropSlot = RootPanel->AddChildToOverlay(Backdrop);
	BackdropSlot->SetHorizontalAlignment(HAlign_Fill);
	BackdropSlot->SetVerticalAlignment(VAlign_Fill);

	PausePage = WidgetTree->ConstructWidget<UScaleBox>();
	PausePage->SetStretch(EStretch::ScaleToFit);
	PausePage->SetStretchDirection(EStretchDirection::DownOnly);
	auto* OverlaySlot = RootPanel->AddChildToOverlay(PausePage);
	OverlaySlot->SetHorizontalAlignment(HAlign_Center);
	OverlaySlot->SetVerticalAlignment(VAlign_Center);
	OverlaySlot->SetPadding(FMargin(24.f));
	auto* Width = WidgetTree->ConstructWidget<USizeBox>();
	Width->SetWidthOverride(830.f);
	PausePage->SetContent(Width);
	auto* Panel = WidgetTree->ConstructWidget<UBorder>();
	StylePanel(*Panel, FLinearColor(.028f, .043f, .058f), FMargin(28.f));
	Width->SetContent(Panel);
	auto* Layout = WidgetTree->ConstructWidget<UVerticalBox>();
	Panel->SetContent(Layout);
	Layout->AddChildToVerticalBox(AddText(*WidgetTree, LOCTEXT("Title", "Paused"), 33, Gold))
		->SetPadding(FMargin(0.f, 0.f, 0.f, 18.f));
	auto* Columns = WidgetTree->ConstructWidget<UHorizontalBox>();
	Layout->AddChildToVerticalBox(Columns);
	auto* ActionsWidth = WidgetTree->ConstructWidget<USizeBox>();
	ActionsWidth->SetWidthOverride(220.f);
	Columns->AddChildToHorizontalBox(ActionsWidth)->SetPadding(FMargin(0.f, 0.f, 24.f, 0.f));
	auto* Actions = WidgetTree->ConstructWidget<UVerticalBox>();
	ActionsWidth->SetContent(Actions);

	const auto AddButton = [this, Actions](FName Name, FText Text)
	{
		auto* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
		FButtonStyle Style = FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button");
		Style.SetNormal(FSlateColorBrush(FLinearColor(.065f, .09f, .12f)))
			.SetHovered(FSlateColorBrush(FLinearColor(.16f, .19f, .22f)))
			.SetPressed(FSlateColorBrush(FLinearColor(.24f, .22f, .16f)));
		Button->SetStyle(Style);
		auto* ButtonSlot = CastChecked<UButtonSlot>(Button->AddChild(AddText(*WidgetTree, Text, 20, Ivory)));
		ButtonSlot->SetPadding(FMargin(16.f, 12.f));
		ButtonSlot->SetHorizontalAlignment(HAlign_Left);
		Actions->AddChildToVerticalBox(Button)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
		return Button;
	};
	ResumeButton = AddButton(TEXT("ResumeButton"), LOCTEXT("Resume", "Resume"));
	ResumeButton->OnClicked.AddDynamic(this, &UScalebornPauseMenu::ResumeGame);
	AddButton(TEXT("SaveButton"), LOCTEXT("Save", "Save Game"))->OnClicked.AddDynamic(this, &UScalebornPauseMenu::SaveGame);
	AddButton(TEXT("LoadButton"), LOCTEXT("Load", "Load Game"))->OnClicked.AddDynamic(this, &UScalebornPauseMenu::LoadGame);
	if (const auto* Controller = GetOwningPlayer<AScalebornPlayerController>(); Controller && IsValid(Controller->Rider))
	{
		const auto* Outfit = Controller->Rider->FindComponentByClass<UScalebornOutfitComponent>();
		if (Outfit && Outfit->CanCustomizeAppearance())
		{
			AppearanceButton = AddButton(TEXT("RiderAppearanceButton"), LOCTEXT("RiderAppearance", "Rider Appearance"));
			AppearanceButton->OnClicked.AddDynamic(this, &UScalebornPauseMenu::OpenAppearance);
		}
	}
	Status = AddText(*WidgetTree, FText::GetEmpty(), 16, Gold, TEXT("SaveStatus"));
	Status->SetAutoWrapText(true);
	Actions->AddChildToVerticalBox(Status);

	auto* Inventory = WidgetTree->ConstructWidget<UVerticalBox>();
	Columns->AddChildToHorizontalBox(Inventory)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	Inventory->AddChildToVerticalBox(AddText(*WidgetTree, LOCTEXT("Inventory", "Inventory"), 23, Ivory));
	Inventory->AddChildToVerticalBox(AddText(*WidgetTree, LOCTEXT("StoryItems", "Story Items"), 17, Gold))
		->SetPadding(FMargin(0.f, 12.f, 0.f, 6.f));
	auto* StoryFrame = WidgetTree->ConstructWidget<UBorder>();
	StylePanel(*StoryFrame, FLinearColor(.061f, .082f, .10f), FMargin(12.f, 9.f));
	auto* Story = WidgetTree->ConstructWidget<UVerticalBox>();
	StorySlot = AddText(*WidgetTree, FText::GetEmpty(), 17, Ivory, TEXT("StorySlot"));
	StorySlot->SetAutoWrapText(true);
	Story->AddChildToVerticalBox(StorySlot);
	BuildOathChecklist(*Story);
	StoryFrame->SetContent(Story);
	Inventory->AddChildToVerticalBox(StoryFrame);
	Inventory->AddChildToVerticalBox(AddText(*WidgetTree, LOCTEXT("CarriedItems", "Carried Items"), 16, Muted))
		->SetPadding(FMargin(0.f, 12.f, 0.f, 5.f));
	auto* ListHeight = WidgetTree->ConstructWidget<USizeBox>();
	ListHeight->SetHeightOverride(164.f);
	CarriedItems = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("CarriedItems"));
	ListHeight->SetContent(CarriedItems);
	Inventory->AddChildToVerticalBox(ListHeight);
	RefreshInventory();
}

void UScalebornPauseMenu::BuildOathChecklist(UVerticalBox& Story)
{
	OathChecklist = WidgetTree->ConstructWidget<UVerticalBox>();
	Story.AddChildToVerticalBox(OathChecklist);
	const auto Tasks = ScalebornOath::Tasks();
	for (int32 Index = 0; Index < Tasks.Num(); ++Index)
	{
		const auto& Task = Tasks[Index];
		auto* Heading = WidgetTree->ConstructWidget<UHorizontalBox>();
		Heading->AddChildToHorizontalBox(AddText(*WidgetTree, Task.Name, 18, Ivory))
			->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		const FName StateName(*FString::Printf(TEXT("OathTaskState%d"), Index));
		auto* State = AddText(*WidgetTree, FText::GetEmpty(), 14, Muted, StateName);
		auto* StateSlot = Heading->AddChildToHorizontalBox(State);
		StateSlot->SetVerticalAlignment(VAlign_Center);
		StateSlot->SetPadding(FMargin(12.f, 0.f, 0.f, 0.f));
		OathTaskStates.Add(State);
		OathChecklist->AddChildToVerticalBox(Heading)->SetPadding(FMargin(0.f, 9.f, 0.f, 0.f));
		const FName ClueName(*FString::Printf(TEXT("OathTaskClue%d"), Index));
		auto* Clue = AddText(*WidgetTree, Task.Clue, 15, Muted, ClueName);
		Clue->SetAutoWrapText(true);
		OathChecklist->AddChildToVerticalBox(Clue);
	}
}

void UScalebornPauseMenu::RefreshInventory()
{
	const auto* Controller = GetOwningPlayer<AScalebornPlayerController>();
	const auto* Inventory = Controller ? Controller->TrackedInventory.Get() : nullptr;
	StorySlot->SetText(LOCTEXT("NoStoryItems", "No story items"));
	OathChecklist->SetVisibility(ESlateVisibility::Collapsed);
	CarriedItems->ClearChildren();
	if (!Inventory) return;

	TMap<const UItemData*, int32> Carried;
	const UItemData* StoryItem = nullptr;
	for (const UItemInstance* Item : Inventory->GetAllItems())
	{
		const UItemData* Data = Item->GetItemData();
		if (!Data || Item->GetCount() <= 0) continue;
		if (Inventory->IsStoryItem(*Data)) StoryItem = Data;
		else Carried.FindOrAdd(Data) += Item->GetCount();
	}
	const int32 Collected = Controller->GetOathShardCount();
	if (StoryItem || Collected == ScalebornOath::ShardCount)
	{
		const FText Title = StoryItem ? StoryItem->ItemName : LOCTEXT("RestoredOathJournal", "Shattered Oath");
		StorySlot->SetText(FText::Format(LOCTEXT("OathStorySlot", "{0}\n{1} / {2} shards collected"),
			Title, Collected, ScalebornOath::ShardCount));
		for (int32 Index = 0; Index < OathTaskStates.Num(); ++Index)
		{
			FText State = LOCTEXT("TaskPending", "Pending");
			FLinearColor Color = Muted;
			if (Controller->HasOathShard(Index))
			{
				State = LOCTEXT("TaskComplete", "Complete");
				Color = Completed;
			}
			else if (Controller->IsOathBossDefeated(ScalebornOath::GateForShard(Index)))
			{
				State = LOCTEXT("TaskReadyToClaim", "Ready to claim");
				Color = Gold;
			}
			OathTaskStates[Index]->SetText(State);
			OathTaskStates[Index]->SetColorAndOpacity(FSlateColor(Color));
		}
		OathChecklist->SetVisibility(ESlateVisibility::Visible);
	}
	Carried.KeySort([](const UItemData& A, const UItemData& B) { return A.ItemName.CompareTo(B.ItemName) < 0; });
	for (const auto& Entry : Carried)
	{
		const FText Label = Entry.Value > 1 ? FText::Format(LOCTEXT("ItemCount", "{0} ×{1}"), Entry.Key->ItemName, Entry.Value)
			: Entry.Key->ItemName;
		CarriedItems->AddChild(AddText(*WidgetTree, Label, 16, Ivory));
	}
}

void UScalebornPauseMenu::FocusResume()
{
	ResumeButton->SetUserFocus(GetOwningPlayer());
}

void UScalebornPauseMenu::NativeDestruct()
{
	if (AppearanceMenu) AppearanceMenu->ClosePreview();
	Super::NativeDestruct();
}

void UScalebornPauseMenu::OpenAppearance()
{
	auto* Controller = GetOwningPlayer<AScalebornPlayerController>();
	if (AppearanceMenu || !Controller || !IsValid(Controller->Rider)) return;
	auto* Outfit = Controller->Rider->FindComponentByClass<UScalebornOutfitComponent>();
	if (!Outfit || !Outfit->CanCustomizeAppearance()) return;

	AppearanceMenu = CreateWidget<UScalebornAppearanceMenu>(Controller, UScalebornAppearanceMenu::StaticClass());
	if (!AppearanceMenu) return;
	AppearanceMenu->OnBack.BindUObject(this, &UScalebornPauseMenu::CloseAppearance);
	auto* PageSlot = RootPanel->AddChildToOverlay(AppearanceMenu);
	PageSlot->SetHorizontalAlignment(HAlign_Fill);
	PageSlot->SetVerticalAlignment(VAlign_Fill);
	PausePage->SetVisibility(ESlateVisibility::Collapsed);
	if (!AppearanceMenu->Open(*Outfit))
	{
		CloseAppearance();
		Status->SetText(LOCTEXT("AppearanceUnavailable", "Could not open Rider Appearance."));
	}
}

void UScalebornPauseMenu::CloseAppearance()
{
	if (!AppearanceMenu) return;
	AppearanceMenu->ClosePreview();
	AppearanceMenu->RemoveFromParent();
	AppearanceMenu = nullptr;
	PausePage->SetVisibility(ESlateVisibility::Visible);
	AppearanceButton->SetUserFocus(GetOwningPlayer());
}

FReply UScalebornPauseMenu::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	const FKey Key = Event.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::F4 || Key == EKeys::Gamepad_Special_Right || Key == EKeys::Gamepad_FaceButton_Right)
	{
		if (AppearanceMenu) AppearanceMenu->GoBack();
		else ResumeGame();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

void UScalebornPauseMenu::ResumeGame()
{
	if (auto* Controller = GetOwningPlayer<AScalebornPlayerController>()) Controller->ClosePauseMenu();
}

void UScalebornPauseMenu::SaveGame()
{
	if (auto* Controller = GetOwningPlayer<AScalebornPlayerController>())
	{
		Status->SetText(Controller->ScalebornSave() ? LOCTEXT("Saved", "Game saved.") : LOCTEXT("SaveFailed", "Could not save the game."));
	}
}

void UScalebornPauseMenu::LoadGame()
{
	auto* Controller = GetOwningPlayer<AScalebornPlayerController>();
	if (!Controller) return;
	if (!Controller->HasProgressSave())
		Status->SetText(LOCTEXT("NoSave", "No saved game yet."));
	else if (!Controller->CanLoadProgress())
		Status->SetText(LOCTEXT("LoadBlocked", "Get Scarlett on foot and finish the current action, then pause again to load."));
	else if (Controller->ScalebornLoad())
	{
		RefreshInventory();
		Status->SetText(LOCTEXT("Loaded", "Game loaded."));
	}
	else Status->SetText(LOCTEXT("LoadFailed", "Could not load the saved game."));
}

void AScalebornPlayerController::TogglePauseMenu()
{
	if (PauseMenu)
	{
		ClosePauseMenu();
		return;
	}
	if (!IsLocalController() || IsPaused() || IsRiderAnimationBrowserOpen()
		|| (ResidentDialogue && ResidentDialogue->IsInViewport())) return;

	auto* Menu = CreateWidget<UScalebornPauseMenu>(this, UScalebornPauseMenu::StaticClass());
	if (!Menu || !SetPause(true)) return;
	Menu->AddToViewport(200);
	if (!Menu->IsInViewport())
	{
		SetPause(false);
		return;
	}
	PauseMenu = Menu;
	Menu->bShowScreenMessagesBeforePause = GAreScreenMessagesEnabled;
	GAreScreenMessagesEnabled = false;
	if (auto* Wheel = URWWheelComponent::FindWheelComponent(GetPawn())) Wheel->CloseWheel(false);
	if (AHUD* Hud = GetHUD())
	{
		bShowHudBeforePause = Hud->bShowHUD;
		Hud->bShowHUD = false;
	}
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(Menu->TakeWidget());
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
	SetShowMouseCursor(true);
	Menu->FocusResume();
}

void AScalebornPlayerController::ClosePauseMenu()
{
	if (!PauseMenu) return;
	GAreScreenMessagesEnabled = PauseMenu->bShowScreenMessagesBeforePause;
	PauseMenu->RemoveFromParent();
	PauseMenu = nullptr;
	SetPause(false);
	if (AHUD* Hud = GetHUD()) Hud->bShowHUD = bShowHudBeforePause;
	SetInputMode(FInputModeGameOnly());
	SetShowMouseCursor(false);
}

#undef LOCTEXT_NAMESPACE
