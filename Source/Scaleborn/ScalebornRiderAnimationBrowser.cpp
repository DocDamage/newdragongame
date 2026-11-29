#include "ScalebornPlayerController.h"

#include "Algo/AllOf.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/Paths.h"
#include "ScalebornRiderActionComponent.h"
#include "ScalebornRiderAnimationComponent.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Input/SSearchBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SListView.h"

class SScalebornRiderAnimationBrowser final : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SScalebornRiderAnimationBrowser) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AScalebornPlayerController>, Controller)
		SLATE_ARGUMENT(TArray<FName>, ClipIds)
		SLATE_ARGUMENT(FName, LastPlayed)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args)
	{
		Controller = Args._Controller;
		AllClips.Reserve(Args._ClipIds.Num());
		Groups.Add(MakeShared<FName>(NAME_None));
		TSet<FName> GroupNames;
		for (const FName Id : Args._ClipIds)
		{
			AllClips.Add(MakeShared<FName>(Id));
			GroupNames.Add(GroupFor(Id));
			if (Id == Args._LastPlayed)
			{
				Selected = AllClips.Last();
			}
		}
		TArray<FName> SortedGroups = GroupNames.Array();
		SortedGroups.Sort(FNameLexicalLess());
		for (const FName Group : SortedGroups)
		{
			Groups.Add(MakeShared<FName>(Group));
		}
		VisibleClips = AllClips;
		if (!Selected && !VisibleClips.IsEmpty())
		{
			Selected = VisibleClips[0];
		}

		const FSlateBrush* Background = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
		SearchStyle = FCoreStyle::Get().GetWidgetStyle<FSearchBoxStyle>(TEXT("SearchBox"));
		SearchStyle.TextBoxStyle.SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 13));
		ChildSlot
		[
			SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SNew(SBorder).BorderImage(Background).BorderBackgroundColor(FLinearColor(0.015f, 0.019f, 0.018f, 0.25f))
			]
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Fill).Padding(20.f)
			[
				SNew(SBox).WidthOverride(660.f)
				[
					SNew(SBorder).Padding(16.f).BorderImage(Background)
					.BorderBackgroundColor(FLinearColor(0.025f, 0.038f, 0.035f, 0.97f))
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 12.f)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
							[
								SNew(STextBlock)
								.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 22))
								.Text(FText::FromString(TEXT("Rider animations")))
							]
							+ SHorizontalBox::Slot().AutoWidth()
							[
								SNew(SButton).OnClicked(this, &SScalebornRiderAnimationBrowser::Close)
								[
									SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 12))
									.Text(FText::FromString(TEXT("Close")))
								]
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 10.f)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 8.f, 0.f)
							[
								SAssignNew(Search, SSearchBox)
								.Style(&SearchStyle)
								.DelayChangeNotificationsWhileTyping(false)
								.HintText(FText::FromString(TEXT("Search by move, pack, or weapon")))
								.OnTextChanged(this, &SScalebornRiderAnimationBrowser::UpdateSearch)
							]
							+ SHorizontalBox::Slot().AutoWidth().MinWidth(135.f)
							[
								SNew(SComboBox<FItem>).OptionsSource(&Groups).InitiallySelectedItem(Groups[0])
								.OnGenerateWidget(this, &SScalebornRiderAnimationBrowser::GroupItem)
								.OnSelectionChanged(this, &SScalebornRiderAnimationBrowser::ChangeGroup)
								[
									SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 12))
								.Text(this, &SScalebornRiderAnimationBrowser::GroupLabel)
								]
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
						[
							SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 12))
								.Text(this, &SScalebornRiderAnimationBrowser::ResultsLabel)
						]
						+ SVerticalBox::Slot().FillHeight(1.f)
						[
							SAssignNew(List, SListView<FItem>)
							.ListItemsSource(&VisibleClips).SelectionMode(ESelectionMode::Single)
							.OnGenerateRow(this, &SScalebornRiderAnimationBrowser::MakeRow)
							.OnSelectionChanged(this, &SScalebornRiderAnimationBrowser::Select)
							.OnMouseButtonDoubleClick(this, &SScalebornRiderAnimationBrowser::Play)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 10.f, 0.f, 8.f)
						[
							SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 12))
								.Text(this, &SScalebornRiderAnimationBrowser::SelectionLabel).AutoWrapText(true)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
						[
							SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 12))
							.Text(this, &SScalebornRiderAnimationBrowser::GameplayHint).AutoWrapText(true)
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
							[
								SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 12))
								.Text(this, &SScalebornRiderAnimationBrowser::StatusLabel).AutoWrapText(true)
							]
							+ SHorizontalBox::Slot().AutoWidth().Padding(10.f, 0.f, 0.f, 0.f)
							[
								SNew(SButton)
								.Visibility_Lambda([this] { return Selected && Controller.IsValid()
									&& Controller->CanAssignRiderGameplayAnimation(*Selected)
									? EVisibility::Visible : EVisibility::Collapsed; })
								.OnClicked(this, &SScalebornRiderAnimationBrowser::AssignVariant)
								[
									SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 12))
									.Text(this, &SScalebornRiderAnimationBrowser::AssignmentLabel)
								]
							]
							+ SHorizontalBox::Slot().AutoWidth().Padding(10.f, 0.f, 0.f, 0.f)
							[
								SNew(SButton).IsEnabled_Lambda([this] { return Selected.IsValid(); })
								.OnClicked(this, &SScalebornRiderAnimationBrowser::PlaySelected)
								[
									SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 13))
									.Text(FText::FromString(TEXT("Play animation")))
								]
							]
						]
					]
				]
			]
		];
		FocusSelection();
	}

	TSharedRef<SWidget> GetSearchWidget() const { return Search.ToSharedRef(); }

	virtual FReply OnPreviewKeyDown(const FGeometry&, const FKeyEvent& Event) override
	{
		const FKey Key = Event.GetKey();
		if (Key == EKeys::Escape || Key == EKeys::F2)
		{
			return Close();
		}
		if (Key == EKeys::Enter && (!FSlateApplication::Get().GetKeyboardFocusedWidget().IsValid() || Search->HasFocusedDescendants()
			|| List->HasKeyboardFocus() || List->HasFocusedDescendants()))
		{
			return PlaySelected();
		}
		if ((Key == EKeys::Up || Key == EKeys::Down) && Search->HasFocusedDescendants() && !VisibleClips.IsEmpty())
		{
			const int32 Current = VisibleClips.IndexOfByKey(Selected);
			const int32 Next = FMath::Clamp(Current + (Key == EKeys::Down ? 1 : -1), 0, VisibleClips.Num() - 1);
			Selected = VisibleClips[Next];
			FocusSelection();
			return FReply::Handled();
		}
		return FReply::Unhandled();
	}

private:
	using FItem = TSharedPtr<FName>;

	static FName GroupFor(FName Id)
	{
		const FString Path = Id.ToString();
		FString First;
		FString Rest;
		return Path.Split(TEXT("/"), &First, &Rest) ? FName(*First) : FName(TEXT("Locomotion"));
	}

	static FText GroupText(FName Group)
	{
		return Group.IsNone() ? FText::FromString(TEXT("All groups")) : FText::FromName(Group);
	}

	TSharedRef<SWidget> GroupItem(FItem Item) const
	{
		return SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 12)).Text(GroupText(*Item));
	}

	FText GroupLabel() const { return GroupText(ActiveGroup); }

	FText ResultsLabel() const
	{
		return FText::Format(FText::FromString(TEXT("{0} of {1} animations")),
			FText::AsNumber(VisibleClips.Num()), FText::AsNumber(AllClips.Num()));
	}

	FText SelectionLabel() const
	{
		return Selected ? FText::FromName(*Selected) : FText::FromString(TEXT("No matching animations"));
	}

	FText GameplayHint() const
	{
		const AScalebornPlayerController* PC = Controller.Get();
		const FString Hint = PC && Selected ? PC->GetRiderGameplayAnimationHint(*Selected) : FString();
		return Hint.IsEmpty() ? FText::GetEmpty() : FText::FromString(Hint);
	}

	FText AssignmentLabel() const
	{
		const AScalebornPlayerController* PC = Controller.Get();
		return FText::FromString(PC && Selected && PC->HasRiderGameplayAnimationBinding(*Selected)
			? TEXT("Restore default") : TEXT("Use in gameplay"));
	}

	FReply AssignVariant()
	{
		AScalebornPlayerController* PC = Controller.Get();
		if (!PC || !Selected)
		{
			return FReply::Handled();
		}
		if (PC->HasRiderGameplayAnimationBinding(*Selected))
		{
			PC->ClearRiderGameplayAnimationBinding(*Selected);
			Status = TEXT("Default move restored");
		}
		else if (PC->SetRiderGameplayAnimationBinding(*Selected))
		{
			Status = TEXT("Animation assigned");
		}
		else
		{
			Status = TEXT("This animation is unavailable");
		}
		return FReply::Handled();
	}

	FText StatusLabel() const
	{
		return Status.IsEmpty() ? FText::FromString(TEXT("F3 replays the last animation in-game")) : FText::FromString(Status);
	}

	TSharedRef<ITableRow> MakeRow(FItem Item, const TSharedRef<STableViewBase>& Owner)
	{
		const FString Path = Item->ToString();
		const FString Group = FPaths::GetPath(Path);
		FString Name = FPaths::GetCleanFilename(Path);
		Name.ReplaceInline(TEXT("_"), TEXT(" "));
		return SNew(STableRow<FItem>, Owner).Padding(FMargin(9.f, 6.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 15)).Text(FText::FromString(Name))
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 11)).Text(FText::FromString(Group))
				.ColorAndOpacity(FSlateColor(FLinearColor(0.64f, 0.74f, 0.70f, 1.f)))
			]
		];
	}

	void ChangeGroup(FItem Item, ESelectInfo::Type)
	{
		ActiveGroup = Item ? *Item : NAME_None;
		Filter();
	}

	void UpdateSearch(const FText& Text)
	{
		SearchText = Text.ToString();
		Filter();
	}

	void Filter()
	{
		TArray<FString> Terms;
		SearchText.ParseIntoArrayWS(Terms);
		VisibleClips.Reset();
		for (const FItem& Item : AllClips)
		{
			if (!ActiveGroup.IsNone() && GroupFor(*Item) != ActiveGroup)
			{
				continue;
			}
			FString Words = Item->ToString();
			Words.ReplaceInline(TEXT("_"), TEXT(" "));
			if (Algo::AllOf(Terms, [&Words](const FString& Term) { return Words.Contains(Term); }))
			{
				VisibleClips.Add(Item);
			}
		}
		if (!VisibleClips.Contains(Selected))
		{
			Selected = VisibleClips.IsEmpty() ? nullptr : VisibleClips[0];
		}
		Status.Reset();
		List->RequestListRefresh();
		FocusSelection();
	}

	void Select(FItem Item, ESelectInfo::Type)
	{
		Selected = Item;
		Status.Reset();
	}

	void FocusSelection()
	{
		if (Selected)
		{
			List->SetSelection(Selected);
			List->RequestScrollIntoView(Selected);
		}
		else
		{
			List->ClearSelection();
		}
	}

	void Play(FItem Item)
	{
		if (AScalebornPlayerController* PC = Controller.Get(); PC && Item && !PC->PlayRiderCatalogAnimation(*Item))
		{
			Status = TEXT("Scarlett cannot play this animation right now. Finish the current action and try again.");
		}
	}

	FReply PlaySelected()
	{
		Play(Selected);
		return FReply::Handled();
	}

	FReply Close()
	{
		if (AScalebornPlayerController* PC = Controller.Get())
		{
			PC->ToggleRiderAnimationBrowser();
		}
		return FReply::Handled();
	}

	TWeakObjectPtr<AScalebornPlayerController> Controller;
	TArray<FItem> AllClips;
	TArray<FItem> VisibleClips;
	TArray<FItem> Groups;
	FItem Selected;
	FSearchBoxStyle SearchStyle;
	TSharedPtr<SSearchBox> Search;
	TSharedPtr<SListView<FItem>> List;
	FName ActiveGroup;
	FString SearchText;
	FString Status;
};

TArray<FName> AScalebornPlayerController::GetRiderAnimationCatalog() const
{
	const UScalebornRiderAnimationComponent* Animation = GetRiderAnimation();
	return Animation ? Animation->GetRiderAnimationIds() : TArray<FName>();
}

void AScalebornPlayerController::ToggleRiderAnimationBrowser()
{
	if (RiderAnimationBrowser)
	{
		CloseRiderAnimationBrowser();
		return;
	}
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	if (!IsLocalController() || !LocalPlayer || !LocalPlayer->ViewportClient || !FSlateApplication::IsInitialized())
	{
		return;
	}

	TArray<FName> ClipIds = GetRiderAnimationCatalog();
	if (ClipIds.IsEmpty())
	{
		return;
	}

	const TSharedRef<SScalebornRiderAnimationBrowser> Browser = SNew(SScalebornRiderAnimationBrowser)
		.Controller(TWeakObjectPtr<AScalebornPlayerController>(this)).ClipIds(MoveTemp(ClipIds)).LastPlayed(LastRiderCatalogAnimation);
	RiderAnimationBrowser = Browser;
	bShowCursorBeforeAnimationBrowser = bShowMouseCursor;
	bShowMouseCursor = true;
	LocalPlayer->ViewportClient->AddViewportWidgetForPlayer(LocalPlayer, Browser, 50);
	FInputModeUIOnly MenuInput;
	MenuInput.SetWidgetToFocus(Browser->GetSearchWidget());
	MenuInput.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(MenuInput);
}

void AScalebornPlayerController::CloseRiderAnimationBrowser()
{
	if (!RiderAnimationBrowser)
	{
		return;
	}
	if (ULocalPlayer* LocalPlayer = GetLocalPlayer(); LocalPlayer && LocalPlayer->ViewportClient)
	{
		LocalPlayer->ViewportClient->RemoveViewportWidgetForPlayer(LocalPlayer, RiderAnimationBrowser.ToSharedRef());
	}
	RiderAnimationBrowser.Reset();
	bShowMouseCursor = bShowCursorBeforeAnimationBrowser;
	FInputModeGameOnly GameInput;
	GameInput.SetConsumeCaptureMouseDown(true);
	SetInputMode(GameInput);
}

bool AScalebornPlayerController::PlayRiderCatalogAnimation(FName Clip)
{
	if (UScalebornRiderActionComponent* Actions = GetRiderActions(); Actions && Actions->PlayCatalogAnimation(Clip))
	{
		LastRiderCatalogAnimation = Clip;
		CloseRiderAnimationBrowser();
		return true;
	}
	return false;
}

void AScalebornPlayerController::ReplayRiderCatalogAnimation()
{
	if (UScalebornRiderActionComponent* Actions = GetRiderActions(); Actions && Actions->StopCatalogAnimation())
	{
		return;
	}
	if (LastRiderCatalogAnimation.IsNone())
	{
		ToggleRiderAnimationBrowser();
		return;
	}
	PlayRiderCatalogAnimation(LastRiderCatalogAnimation);
}
