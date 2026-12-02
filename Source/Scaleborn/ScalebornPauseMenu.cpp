#include "ScalebornPauseMenu.h"
#include "ScalebornPresentationSettings.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "CometforgeDialogueWidget.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CheckBox.h"
#include "Components/ComboBoxString.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "CoreGlobals.h"
#include "GameFramework/HUD.h"
#include "ItemData.h"
#include "ItemInstance.h"
#include "ScalebornAppearanceMenu.h"
#include "ScalebornCampGear.h"
#include "ScalebornExpedition.h"
#include "ScalebornHomestead.h"
#include "ScalebornHyperSite.h"
#include "ScalebornInventory.h"
#include "ScalebornOathShard.h"
#include "ScalebornOutfitComponent.h"
#include "ScalebornPlayerController.h"
#include "ScalebornResidentMemory.h"
#include "ScalebornFabWeaponWheel.h"
#include "ScalebornFabGameplay.h"
#include "ScalebornRiderActionComponent.h"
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
	AddButton(TEXT("CampaignsButton"), LOCTEXT("Campaigns", "Campaigns"))->OnClicked.AddDynamic(this, &UScalebornPauseMenu::OpenCampaigns);
	AddButton(TEXT("ExpeditionJournalButton"), LOCTEXT("ExpeditionJournal", "Expedition Journal"))->OnClicked.AddDynamic(this, &UScalebornPauseMenu::OpenExpeditionJournal);
	AddButton(TEXT("ControllerSettingsButton"), LOCTEXT("ControllerSettings", "Controller Settings"))->OnClicked.AddDynamic(this, &UScalebornPauseMenu::OpenControllerSettings);
	AddButton(TEXT("ControlsButton"), LOCTEXT("Controls", "Controls"))->OnClicked.AddDynamic(this, &UScalebornPauseMenu::OpenControls);
	AddButton(TEXT("AudioVideoButton"), LOCTEXT("AudioVideo", "Audio and Video"))->OnClicked.AddDynamic(this, &UScalebornPauseMenu::OpenAudioVideo);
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
	auto* QuickSwap = WidgetTree->ConstructWidget<UHorizontalBox>();
	Inventory->AddChildToVerticalBox(QuickSwap)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
	for (int32 Index = 0; Index < 2; ++Index)
	{
		auto* Group = WidgetTree->ConstructWidget<UVerticalBox>();
		QuickSwap->AddChildToHorizontalBox(Group)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Group->AddChildToVerticalBox(AddText(*WidgetTree, FText::Format(LOCTEXT("QuickSwapSlot", "Quick swap {0}"), Index + 1), 15, Muted));
		auto* Selector = WidgetTree->ConstructWidget<UComboBoxString>();
		Group->AddChildToVerticalBox(Selector)->SetPadding(FMargin(0.f, 3.f, 8.f, 0.f));
		QuickSwapSelectors.Add(Selector);
	}
	QuickSwapSelectors[0]->OnSelectionChanged.AddDynamic(this, &UScalebornPauseMenu::AssignPrimary);
	QuickSwapSelectors[1]->OnSelectionChanged.AddDynamic(this, &UScalebornPauseMenu::AssignSecondary);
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
	RefreshQuickSwap();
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
	const auto* Player = GetOwningPlayer<AScalebornPlayerController>();
	const int32 Puffs = Player ? Player->GetCannabisPuffsRemaining() : 0;
	if (Puffs > 0)
	{
		auto* ResumeJoint = WidgetTree->ConstructWidget<UButton>();
		const FText Label = FText::Format(LOCTEXT("ResumeJoint", "Resume joint ({0}/{1} puffs)"), Puffs, ScalebornHomestead::PuffsPerJoint);
		ResumeJoint->AddChild(AddText(*WidgetTree, Label, 16, Ivory));
		ResumeJoint->OnClicked.AddDynamic(this, &UScalebornPauseMenu::SmokeCannabis);
		CarriedItems->AddChild(ResumeJoint);
	}
	TArray<FString> Equipment;
	for (const auto& Gear : ScalebornCampGear::All())
	{
		if (!Controller->GetExpeditionSteps(ScalebornCampGear::RackKey(Gear.Region,Gear.Rack))) continue;
		Equipment.Add(Gear.Label);
	}
	if (!Equipment.IsEmpty())
	{
		Equipment.Sort();
		auto* Selector = WidgetTree->ConstructWidget<UComboBoxString>();
		const FString Title = TEXT("Equip recovered gear");
		Selector->AddOption(Title);
		for (const auto& Label : Equipment) Selector->AddOption(Label);
		Selector->SetSelectedOption(Title);
		Selector->OnSelectionChanged.AddDynamic(this,&UScalebornPauseMenu::SelectCampGear);
		CarriedItems->AddChild(Selector);
	}
	for (const auto& Entry : Carried)
	{
		const FText Label = Entry.Value > 1 ? FText::Format(LOCTEXT("ItemCount", "{0} ×{1}"), Entry.Key->ItemName, Entry.Value)
			: Entry.Key->ItemName;
		const FName Id = Entry.Key->GetPrimaryAssetId().PrimaryAssetName;
		const auto* Supply = ScalebornHomestead::FindSupply(Id);
		if (Supply && (Supply->Healing > 0.f || (Supply->bSmokable && Puffs == 0)))
		{
			auto* Button = WidgetTree->ConstructWidget<UButton>();
			const FText Action = FText::Format(Supply->bSmokable ? LOCTEXT("SmokeSupply", "Smoke {0}") : LOCTEXT("EatSupply", "Eat {0}"), Label);
			Button->AddChild(AddText(*WidgetTree, Action, 16, Ivory));
			if (Id == TEXT("TrailRation")) Button->OnClicked.AddDynamic(this, &UScalebornPauseMenu::EatTrailRation);
			else if (Id == TEXT("DriedFish")) Button->OnClicked.AddDynamic(this, &UScalebornPauseMenu::EatDriedFish);
			else if (Id == TEXT("SmokedFish")) Button->OnClicked.AddDynamic(this, &UScalebornPauseMenu::EatSmokedFish);
			else if (Supply->bSmokable) Button->OnClicked.AddDynamic(this, &UScalebornPauseMenu::SmokeCannabis);
			CarriedItems->AddChild(Button);
		}
		else CarriedItems->AddChild(AddText(*WidgetTree, Label, 16, Ivory));
	}
}

void UScalebornPauseMenu::SelectCampGear(FString Selection, ESelectInfo::Type)
{
	auto* PC = GetOwningPlayer<AScalebornPlayerController>();
	const auto* Gear = ScalebornCampGear::All().FindByPredicate([&](const FCampGear& Item){return Selection==Item.Label;});
	if (!PC || !Gear) return;
	if (PC->EquipRecoveredGear(Gear->Id)) Status->SetText(FText::FromString(TEXT("Selected ")+Selection));
	else Status->SetText(LOCTEXT("CampEquipUnavailable","Stand on foot with your hands free to equip recovered gear."));
}

void UScalebornPauseMenu::UseProvision(FName Item)
{
	const auto* Supply = ScalebornHomestead::FindSupply(Item);
	auto* Player = GetOwningPlayer<AScalebornPlayerController>();
	if (Player && Player->ConsumeHomeSupply(Item))
	{
		if (Supply && Supply->bSmokable) { Player->ClosePauseMenu(); return; }
		RefreshInventory();
		FocusResume();
		Status->SetText(LOCTEXT("ProvisionUsed", "Provision used"));
	}
	else Status->SetText(Supply && Supply->bSmokable
		? LOCTEXT("SmokingUnavailable", "Stand on foot with your weapons stowed to use the joint.")
		: LOCTEXT("ProvisionUnavailable", "Use provisions on foot while idle. Food restores missing health."));
}

void UScalebornPauseMenu::EatTrailRation() { UseProvision(TEXT("TrailRation")); }
void UScalebornPauseMenu::EatDriedFish() { UseProvision(TEXT("DriedFish")); }
void UScalebornPauseMenu::EatSmokedFish() { UseProvision(TEXT("SmokedFish")); }
void UScalebornPauseMenu::SmokeCannabis() { UseProvision(TEXT("CuredCannabis")); }

void UScalebornPauseMenu::RefreshQuickSwap()
{
	const auto* Controller = GetOwningPlayer<AScalebornPlayerController>();
	const auto* Inventory = Controller ? Controller->TrackedInventory.Get() : nullptr;
	QuickSwapOptions.Reset();
	const FString Unassigned = LOCTEXT("QuickSwapUnassigned", "Unassigned").ToString();
	QuickSwapOptions.Add(Unassigned, NAME_None);
	TArray<FString> Labels{Unassigned};
	const auto Add = [&](const FScalebornArmoryItem& Item)
	{
		if (!Inventory || !Inventory->Owns(ScalebornArmory::InventoryItemForLoadout(Item.Id))) return;
		const FString Label(Item.Name);
		Labels.Add(Label);
		QuickSwapOptions.Add(Label, FName(Item.Id));
	};
	Add(*ScalebornArmory::FindLoadout(TEXT("SingleKatana")));
	for (const auto& Item : ScalebornArmory::Items()) Add(Item);
	for (int32 Index = 0; Index < QuickSwapSelectors.Num(); ++Index)
	{
		auto* Selector = QuickSwapSelectors[Index].Get();
		Selector->ClearOptions();
		for (const FString& Label : Labels) Selector->AddOption(Label);
		const FString* Selected = Controller ? QuickSwapOptions.FindKey(Controller->GetQuickSwapSlot(Index)) : nullptr;
		Selector->SetSelectedOption(Selected ? *Selected : Unassigned);
	}
}

void UScalebornPauseMenu::AssignQuickSwap(int32 SlotIndex, const FString& Selection, ESelectInfo::Type SelectionType)
{
	if (SelectionType == ESelectInfo::Direct) return;
	auto* Controller = GetOwningPlayer<AScalebornPlayerController>();
	const FName* Loadout = QuickSwapOptions.Find(Selection);
	if (!Controller || !Loadout || !Controller->SetQuickSwapSlot(SlotIndex, *Loadout)) return;
	const int32 Other = 1 - SlotIndex;
	if (const FString* Label = QuickSwapOptions.FindKey(Controller->GetQuickSwapSlot(Other)))
		QuickSwapSelectors[Other]->SetSelectedOption(*Label);
}

void UScalebornPauseMenu::AssignPrimary(FString Selection, ESelectInfo::Type SelectionType)
{
	AssignQuickSwap(0, Selection, SelectionType);
}

void UScalebornPauseMenu::AssignSecondary(FString Selection, ESelectInfo::Type SelectionType)
{
	AssignQuickSwap(1, Selection, SelectionType);
}

void UScalebornPauseMenu::FocusResume()
{
	ResumeButton->SetUserFocus(GetOwningPlayer());
}

void UScalebornPauseMenu::NativeDestruct()
{
	RevertPendingDisplayMode();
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

UVerticalBox* UScalebornPauseMenu::CreateDetailPage(const FText& Title)
{
	if (DetailPage || !RootPanel || !PausePage) return nullptr;
	DetailPage = WidgetTree->ConstructWidget<UScaleBox>();
	DetailPage->SetStretch(EStretch::ScaleToFit);
	DetailPage->SetStretchDirection(EStretchDirection::DownOnly);
	auto* SlotForPage = RootPanel->AddChildToOverlay(DetailPage);
	SlotForPage->SetHorizontalAlignment(HAlign_Center);
	SlotForPage->SetVerticalAlignment(VAlign_Center);
	SlotForPage->SetPadding(FMargin(24.f));
	auto* Size = WidgetTree->ConstructWidget<USizeBox>();
	Size->SetWidthOverride(620.f);
	DetailPage->SetContent(Size);
	auto* Background = WidgetTree->ConstructWidget<UBorder>();
	StylePanel(*Background, FLinearColor(.028f, .043f, .058f), FMargin(28.f));
	Size->SetContent(Background);
	auto* Layout = WidgetTree->ConstructWidget<UVerticalBox>();
	Background->SetContent(Layout);
	Layout->AddChildToVerticalBox(AddText(*WidgetTree, Title, 30, Gold))->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
	PausePage->SetVisibility(ESlateVisibility::Collapsed);
	return Layout;
}

void UScalebornPauseMenu::OpenExpeditionJournal()
{
	auto* Controller = GetOwningPlayer<AScalebornPlayerController>();
	auto* Layout = Controller ? CreateDetailPage(LOCTEXT("ExpeditionJournal", "Expedition Journal")) : nullptr;
	if (!Layout) return;
	const FString Journal = ScalebornExpedition::Journal(*Controller);
	auto* Size = WidgetTree->ConstructWidget<USizeBox>();
	Size->SetHeightOverride(410.f);
	JournalScroll = WidgetTree->ConstructWidget<UScrollBox>();
	Size->SetContent(JournalScroll);
	Layout->AddChildToVerticalBox(Size);
	auto* Text = AddText(*WidgetTree, Journal.IsEmpty() ? LOCTEXT("JournalEmpty", "Speak with villagers to find local work and learn where to look.")
		: FText::FromString(Journal), 18, Ivory);
	Text->SetAutoWrapText(true);
	JournalScroll->AddChild(Text);
	auto* Back = WidgetTree->ConstructWidget<UButton>();
	Back->AddChild(AddText(*WidgetTree, LOCTEXT("Back", "Back"), 19, Ivory));
	Layout->AddChildToVerticalBox(Back)->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
	Back->OnClicked.AddDynamic(this, &UScalebornPauseMenu::CloseDetailPage);
	Back->SetUserFocus(Controller);
}

void UScalebornPauseMenu::OpenControllerSettings()
{
	auto* Controller = GetOwningPlayer<AScalebornPlayerController>();
	auto* Layout = Controller ? CreateDetailPage(LOCTEXT("ControllerSettings", "Controller Settings")) : nullptr;
	if (!Layout) return;
	const auto AddRow = [this, Layout](FText Label, UWidget* Input)
	{
		auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		Layout->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 3.f));
		auto* LabelSize = WidgetTree->ConstructWidget<USizeBox>();
		LabelSize->SetWidthOverride(260.f);
		LabelSize->SetContent(AddText(*WidgetTree, Label, 17, Ivory));
		Row->AddChildToHorizontalBox(LabelSize)->SetVerticalAlignment(VAlign_Center);
		Row->AddChildToHorizontalBox(Input)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	};
	auto* Action = WidgetTree->ConstructWidget<UComboBoxString>();
	ButtonSelection = WidgetTree->ConstructWidget<UComboBoxString>();
	PromptSelection = WidgetTree->ConstructWidget<UComboBoxString>();
	ControllerActions.Reset();
	ControllerButtons.Reset();
	const TPair<FKey, const TCHAR*> Bindings[] = {
		{EKeys::Gamepad_FaceButton_Bottom, TEXT("Jump, climb, rise")},
		{EKeys::Gamepad_FaceButton_Right, TEXT("Dodge, drop, descend")},
		{EKeys::Gamepad_FaceButton_Left, TEXT("Technique, claw, reload")},
		{EKeys::Gamepad_FaceButton_Top, TEXT("Interact or mount")},
		{EKeys::Gamepad_LeftShoulder, TEXT("Swap, weapon wheel, evade")},
		{EKeys::Gamepad_RightShoulder, TEXT("Heavy attack or fire breath")},
		{EKeys::Gamepad_LeftTrigger, TEXT("Aim, guard, brake")},
		{EKeys::Gamepad_RightTrigger, TEXT("Attack, fire, bite")},
		{EKeys::Gamepad_LeftThumbstick, TEXT("Sprint, charge, boost")},
		{EKeys::Gamepad_RightThumbstick, TEXT("Lock on or recenter")},
		{EKeys::Gamepad_DPad_Up, TEXT("Techniques or aerobatics")},
		{EKeys::Gamepad_DPad_Down, TEXT("Recall, commands, dragon actions")},
		{EKeys::Gamepad_DPad_Left, TEXT("Crouch, crawl, favorite")},
		{EKeys::Gamepad_DPad_Right, TEXT("Pinned technique or saddle combat")},
	};
	for (const auto& Binding : Bindings)
	{
		const FString Physical = Binding.Key.GetDisplayName(false).ToString();
		ControllerActions.Add(Binding.Value, Binding.Key);
		ControllerButtons.Add(Physical, Binding.Key);
		Action->AddOption(Binding.Value);
		ButtonSelection->AddOption(Physical);
	}
	SelectedAction = Bindings[0].Key;
	Action->SetSelectedIndex(0);
	ButtonSelection->SetSelectedOption(Controller->GetBoundGamepadButton(SelectedAction).GetDisplayName(false).ToString());
	Action->OnSelectionChanged.AddDynamic(this, &UScalebornPauseMenu::ChooseGamepadAction);
	ButtonSelection->OnSelectionChanged.AddDynamic(this, &UScalebornPauseMenu::ChooseGamepadButton);
	AddRow(LOCTEXT("GamepadAction", "Remap action"), Action);
	AddRow(LOCTEXT("GamepadButton", "Controller button"), ButtonSelection);
	PromptSelection->AddOption(TEXT("Xbox"));
	PromptSelection->AddOption(TEXT("PlayStation"));
	PromptSelection->SetSelectedIndex(Controller->bPlayStationPrompts ? 1 : 0);
	AddRow(LOCTEXT("GamepadPrompts", "Button prompts"), PromptSelection);

	DeadZoneSlider = WidgetTree->ConstructWidget<USlider>();
	DeadZoneSlider->SetMinValue(.05f);
	DeadZoneSlider->SetMaxValue(.45f);
	DeadZoneSlider->SetStepSize(.05f);
	DeadZoneSlider->SetValue(Controller->GamepadDeadZone);
	AddRow(LOCTEXT("GamepadDeadzone", "Stick deadzone"), DeadZoneSlider);
	CameraSlider = WidgetTree->ConstructWidget<USlider>();
	CameraSlider->SetMinValue(.35f);
	CameraSlider->SetMaxValue(2.25f);
	CameraSlider->SetStepSize(.1f);
	CameraSlider->SetValue(Controller->GamepadLookSensitivity);
	AddRow(LOCTEXT("GamepadCamera", "Camera sensitivity"), CameraSlider);
	InvertCamera = WidgetTree->ConstructWidget<UCheckBox>();
	InvertCamera->SetIsChecked(Controller->bInvertGamepadLook);
	AddRow(LOCTEXT("GamepadCameraInvert", "Invert vertical look"), InvertCamera);
	ToggleAim = WidgetTree->ConstructWidget<UCheckBox>();
	ToggleAim->SetIsChecked(Controller->bToggleGamepadAim);
	AddRow(LOCTEXT("GamepadToggleAim", "Tap to toggle aim or guard"), ToggleAim);
	ToggleSprint = WidgetTree->ConstructWidget<UCheckBox>();
	ToggleSprint->SetIsChecked(Controller->bToggleGamepadSprint);
	AddRow(LOCTEXT("GamepadToggleSprint", "Tap to toggle sprint"), ToggleSprint);
	auto* Apply = WidgetTree->ConstructWidget<UButton>();
	Apply->AddChild(AddText(*WidgetTree, LOCTEXT("GamepadDone", "Apply and go back"), 19, Ivory));
	Apply->OnClicked.AddDynamic(this, &UScalebornPauseMenu::ApplyControllerSettings);
	Layout->AddChildToVerticalBox(Apply)->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
	Action->SetUserFocus(Controller);
}

void UScalebornPauseMenu::OpenSettlementShop(const FString& Name)
{
	auto* Layout = CreateDetailPage(FText::FromString(Name));
	if (!Layout) return;
	bShopPage = true;
	ShopBalance = AddText(*WidgetTree, FText::GetEmpty(), 17, Gold);
	Layout->AddChildToVerticalBox(ShopBalance);
	const auto Add = [this, Layout](const FText& Caption)
	{
		auto* Button = WidgetTree->ConstructWidget<UButton>();
		Button->AddChild(AddText(*WidgetTree, Caption, 20, Ivory));
		Layout->AddChildToVerticalBox(Button)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
		return Button;
	};
	Add(LOCTEXT("PurchaseAmmunition", "Refill ammunition · 1 credit"))->OnClicked.AddDynamic(this, &UScalebornPauseMenu::BuyAmmunition);
	Add(LOCTEXT("PurchaseMedicine", "Healing draught · 1 credit"))->OnClicked.AddDynamic(this, &UScalebornPauseMenu::BuyMedicine);
	auto* Leave = Add(LOCTEXT("LeaveShop", "Leave"));
	Leave->OnClicked.AddDynamic(this, &UScalebornPauseMenu::CloseDetailPage);
	RefreshShopBalance(false, false);
	Leave->SetUserFocus(GetOwningPlayer());
}

void UScalebornPauseMenu::OpenStorage(AScalebornHyperSite& Site)
{
	auto* Layout = CreateDetailPage(LOCTEXT("HomesteadStorage", "Storage chest"));
	if (!Layout) return;
	StorageSite = &Site;
	StorageItems.Reset();
	StorageSelection = WidgetTree->ConstructWidget<UComboBoxString>(UComboBoxString::StaticClass(), TEXT("HomeStorageItem"));
	for (const auto& Supply : ScalebornHomestead::Supplies())
	{
		StorageItems.Add(Supply.Name, Supply.Id);
		StorageSelection->AddOption(Supply.Name);
	}
	StorageSelection->SetSelectedIndex(0);
	StorageSelection->OnSelectionChanged.AddDynamic(this, &UScalebornPauseMenu::SelectStorageItem);
	Layout->AddChildToVerticalBox(StorageSelection)->SetPadding(FMargin(0.f, 6.f, 0.f, 8.f));
	StorageBalance = AddText(*WidgetTree, FText::GetEmpty(), 17, Gold);
	Layout->AddChildToVerticalBox(StorageBalance)->SetPadding(FMargin(0.f, 2.f, 0.f, 8.f));
	const auto Add = [&](FName Name, const FText& Caption)
	{
		auto* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
		Button->AddChild(AddText(*WidgetTree, Caption, 19, Ivory));
		Layout->AddChildToVerticalBox(Button)->SetPadding(FMargin(0.f, 3.f, 0.f, 0.f));
		return Button;
	};
	Add(TEXT("HomeStorageDeposit"), LOCTEXT("StoreOne", "Deposit one"))->OnClicked.AddDynamic(this, &UScalebornPauseMenu::DepositStorageItem);
	Add(TEXT("HomeStorageWithdraw"), LOCTEXT("TakeOne", "Withdraw one"))->OnClicked.AddDynamic(this, &UScalebornPauseMenu::WithdrawStorageItem);
	Add(TEXT("HomeStorageClose"), LOCTEXT("LeaveStorage", "Close chest"))->OnClicked.AddDynamic(this, &UScalebornPauseMenu::CloseDetailPage);
	RefreshStorage();
	StorageSelection->SetUserFocus(GetOwningPlayer());
}

void UScalebornPauseMenu::RefreshStorage()
{
	const auto* Site = StorageSite.Get();
	const auto* Player = GetOwningPlayer<AScalebornPlayerController>();
	const auto* Item = StorageSelection ? StorageItems.Find(StorageSelection->GetSelectedOption()) : nullptr;
	if (!Site || !Player || !Item || !StorageBalance) return;
	const auto State = Site->GetHomeState();
	int32 Total = 0;
	for (const auto& Entry : State.Stored) Total += Entry.Value;
	StorageBalance->SetText(FText::Format(LOCTEXT("StorageCounts", "Carried {0}    Stored {1}\nChest total {2} / 80"),
		Player->GetHomeSupplyCount(*Item), State.Stored.FindRef(*Item), Total));
}

void UScalebornPauseMenu::MoveStorageItem(bool bDeposit)
{
	auto* Player = GetOwningPlayer<AScalebornPlayerController>();
	const auto* Item = StorageSelection ? StorageItems.Find(StorageSelection->GetSelectedOption()) : nullptr;
	if (!Player || !Item || !StorageSite.IsValid()) return;
	const bool bMoved = Player->TransferHomeSupply(*Item, bDeposit);
	RefreshStorage();
	if (!bMoved) StorageBalance->SetText(FText::Format(LOCTEXT("StorageUnavailable", "{0}\nNo item available or the destination is full."), StorageBalance->GetText()));
}

void UScalebornPauseMenu::SelectStorageItem(FString, ESelectInfo::Type) { RefreshStorage(); }
void UScalebornPauseMenu::DepositStorageItem() { MoveStorageItem(true); }
void UScalebornPauseMenu::WithdrawStorageItem() { MoveStorageItem(false); }

void UScalebornPauseMenu::BuyAmmunition()
{
	auto* Controller = GetOwningPlayer<AScalebornPlayerController>();
	RefreshShopBalance(Controller && Controller->BuySettlementSupply(false), true);
}

void UScalebornPauseMenu::BuyMedicine()
{
	auto* Controller = GetOwningPlayer<AScalebornPlayerController>();
	RefreshShopBalance(Controller && Controller->BuySettlementSupply(true), true);
}

void UScalebornPauseMenu::RefreshShopBalance(bool bPurchased, bool bAttempted)
{
	const auto* Controller = GetOwningPlayer<AScalebornPlayerController>();
	FText Balance = FText::Format(LOCTEXT("TradeCredits", "Trade credits  {0}"), Controller ? Controller->GetTradeCredits() : 0);
	if (bAttempted)
	{
		Balance = FText::Format(LOCTEXT("PurchaseDetails", "{0}\n{1}"), Balance,
			bPurchased ? LOCTEXT("Purchased", "Purchase complete") : LOCTEXT("PurchaseUnavailable", "Purchase unavailable"));
	}
	ShopBalance->SetText(Balance);
}

void UScalebornPauseMenu::CloseDetailPage()
{
	if (!DetailPage) return;
	RevertPendingDisplayMode();
	DetailPage->RemoveFromParent();
	DetailPage = nullptr;
	KeyboardGroups = nullptr;
	KeyboardStatus = nullptr;
	CampaignStatus = nullptr;
	PendingKeyboardBinding = EKeys::Invalid;
	DisplayModeSelection = nullptr;
	JournalScroll = nullptr;
	if (bShopPage || StorageSite.IsValid())
	{
		if (auto* Controller = GetOwningPlayer<AScalebornPlayerController>()) Controller->ClosePauseMenu();
		return;
	}
	PausePage->SetVisibility(ESlateVisibility::Visible);
	FocusResume();
}

void UScalebornPauseMenu::ChooseGamepadAction(FString Selection, ESelectInfo::Type SelectionType)
{
	if (SelectionType == ESelectInfo::Direct) return;
	if (const auto* Key = ControllerActions.Find(Selection))
	{
		SelectedAction = *Key;
		if (auto* Controller = GetOwningPlayer<AScalebornPlayerController>())
			ButtonSelection->SetSelectedOption(Controller->GetBoundGamepadButton(*Key).GetDisplayName(false).ToString());
	}
}

void UScalebornPauseMenu::ChooseGamepadButton(FString Selection, ESelectInfo::Type SelectionType)
{
	if (SelectionType == ESelectInfo::Direct) return;
	if (const auto* Key = ControllerButtons.Find(Selection))
		if (auto* Controller = GetOwningPlayer<AScalebornPlayerController>())
			Controller->RebindGamepadButton(SelectedAction, *Key);
}

void UScalebornPauseMenu::ApplyControllerSettings()
{
	if (auto* Controller = GetOwningPlayer<AScalebornPlayerController>())
	{
		Controller->bPlayStationPrompts = PromptSelection->GetSelectedIndex() == 1;
		Controller->GamepadDeadZone = DeadZoneSlider->GetValue();
		Controller->GamepadLookSensitivity = CameraSlider->GetValue();
		Controller->bInvertGamepadLook = InvertCamera->IsChecked();
		Controller->bToggleGamepadAim = ToggleAim->IsChecked();
		Controller->bToggleGamepadSprint = ToggleSprint->IsChecked();
		Controller->SaveGamepadSettings();
	}
	CloseDetailPage();
}

FReply UScalebornPauseMenu::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	const FKey Key = Event.GetKey();
	if (HandleKeyboardBinding(Key)) return FReply::Handled();
	if (JournalScroll && (Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_DPad_Down))
	{
		const float Shift = Key == EKeys::Gamepad_DPad_Up ? -55.f : 55.f;
		JournalScroll->SetScrollOffset(FMath::Clamp(JournalScroll->GetScrollOffset() + Shift, 0.f, JournalScroll->GetScrollOffsetOfEnd()));
		return FReply::Handled();
	}
	if (Key == EKeys::Escape || Key == EKeys::F4 || Key == EKeys::Gamepad_Special_Right || Key == EKeys::Gamepad_FaceButton_Right)
	{
		if (AppearanceMenu) AppearanceMenu->GoBack();
		else if (DetailPage) CloseDetailPage();
		else ResumeGame();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

FReply UScalebornPauseMenu::NativeOnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	return HandleKeyboardBinding(Event.GetEffectingButton()) ? FReply::Handled()
		: Super::NativeOnPreviewMouseButtonDown(Geometry, Event);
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
	else if (const auto* Memory = UScalebornResidentMemory::Find(GetWorld()); Memory && Memory->IsReplyPending())
		Status->SetText(LOCTEXT("ResidentReplyPending", "Wait for the resident to finish answering, then try loading again."));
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
	FabGameplay->EndForce(false);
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

bool AScalebornPlayerController::OpenSettlementShop(const FString& Name)
{
	if (PauseMenu || !IsGamepadGameplayAvailable()) return false;
	TogglePauseMenu();
	if (!PauseMenu) return false;
	PauseMenu->OpenSettlementShop(Name);
	return PauseMenu->bShopPage;
}

bool AScalebornPlayerController::OpenHomeStorage(AScalebornHyperSite& Site)
{
	if (PauseMenu || !Site.IsHomeStorage() || !IsGamepadGameplayAvailable()) return false;
	TogglePauseMenu();
	if (!PauseMenu) return false;
	PauseMenu->OpenStorage(Site);
	return PauseMenu->StorageSite.IsValid();
}

bool AScalebornPlayerController::BuySettlementSupply(bool bMedicine)
{
	auto* Actions = GetRiderActions();
	if (!PauseMenu || !PauseMenu->bShopPage || !OathProgress || GetTradeCredits() <= 0 || !Actions
		|| (bMedicine && FabGameplay->GetHealth() >= FabGameplay->GetMaxHealth())) return false;
	--OathProgress->TradeCredits;
	if (bMedicine) FabGameplay->RestoreAtCamp();
	else Actions->ResupplyFirearms();
	QueueProgressSave();
	return true;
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
