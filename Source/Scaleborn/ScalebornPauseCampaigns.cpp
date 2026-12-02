#include "ScalebornPauseMenu.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "ScalebornCampaignSlots.h"
#include "ScalebornPlayerController.h"
#include "ScalebornResidentMemory.h"
#include "Styling/CoreStyle.h"

#define LOCTEXT_NAMESPACE "ScalebornCampaigns"

void UScalebornPauseMenu::OpenCampaigns()
{
	auto* Controller = GetOwningPlayer<AScalebornPlayerController>();
	auto* Layout = Controller ? CreateDetailPage(LOCTEXT("Title", "Campaigns")) : nullptr;
	if (!Layout) return;

	const auto AddButton = [this, Layout](FName Name, const FText& Text)
	{
		auto* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
		auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
		Label->SetText(Text);
		Label->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 20));
		Label->SetColorAndOpacity(FSlateColor(FLinearColor(.96f, .94f, .89f)));
		auto* Slot = CastChecked<UButtonSlot>(Button->AddChild(Label));
		Slot->SetPadding(FMargin(16.f, 10.f));
		Slot->SetHorizontalAlignment(HAlign_Left);
		Layout->AddChildToVerticalBox(Button)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
		return Button;
	};
	const auto AddCampaign = [Controller, AddButton](int32 Campaign, FName Name)
	{
		const bool bActive = Controller->ActiveCampaign == Campaign;
		FText Action = LOCTEXT("New", "New Game");
		if (bActive) Action = LOCTEXT("Playing", "Playing");
		else if (Controller->HasCampaignSave(Campaign)) Action = LOCTEXT("Continue", "Continue");
		auto* Button = AddButton(Name, FText::Format(LOCTEXT("Campaign", "Campaign {0}  ·  {1}"), FText::AsNumber(Campaign), Action));
		Button->SetIsEnabled(!bActive);
		return Button;
	};

	auto* First = AddCampaign(1, TEXT("Campaign1"));
	auto* Second = AddCampaign(2, TEXT("Campaign2"));
	auto* Third = AddCampaign(3, TEXT("Campaign3"));
	First->OnClicked.AddDynamic(this, &UScalebornPauseMenu::OpenFirstCampaign);
	Second->OnClicked.AddDynamic(this, &UScalebornPauseMenu::OpenSecondCampaign);
	Third->OnClicked.AddDynamic(this, &UScalebornPauseMenu::OpenThirdCampaign);

	CampaignStatus = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("CampaignStatus"));
	CampaignStatus->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 16));
	CampaignStatus->SetColorAndOpacity(FSlateColor(FLinearColor(.96f, .77f, .43f)));
	CampaignStatus->SetAutoWrapText(true);
	Layout->AddChildToVerticalBox(CampaignStatus);
	auto* Back = AddButton(TEXT("CampaignBack"), LOCTEXT("Back", "Back"));
	Back->OnClicked.AddDynamic(this, &UScalebornPauseMenu::CloseDetailPage);
	(First->GetIsEnabled() ? First : Second)->SetUserFocus(Controller);
}

void UScalebornPauseMenu::OpenFirstCampaign()
{
	TravelToCampaign(1);
}

void UScalebornPauseMenu::OpenSecondCampaign()
{
	TravelToCampaign(2);
}

void UScalebornPauseMenu::OpenThirdCampaign()
{
	TravelToCampaign(3);
}

void UScalebornPauseMenu::TravelToCampaign(int32 Campaign)
{
	auto* Controller = GetOwningPlayer<AScalebornPlayerController>();
	if (!Controller || !CampaignStatus || Controller->OpenCampaign(Campaign)) return;
	const auto* Memory = UScalebornResidentMemory::Find(GetWorld());
	FText Failure = LOCTEXT("CouldNotOpen", "Could not open this campaign. Your saves were kept.");
	if (Memory && Memory->IsReplyPending())
		Failure = LOCTEXT("WaitForReply", "Wait for the resident to finish answering, then try again.");
	else if (!Controller->CanLoadProgress())
		Failure = LOCTEXT("FinishAction", "Stand on foot and finish the current action before opening a campaign.");
	CampaignStatus->SetText(Failure);
}

#undef LOCTEXT_NAMESPACE
