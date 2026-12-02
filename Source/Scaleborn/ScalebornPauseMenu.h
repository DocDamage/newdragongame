#pragma once

#include "Blueprint/UserWidget.h"
#include "ScalebornPauseMenu.generated.h"

class UButton;
class UOverlay;
class UScaleBox;
class UComboBoxString;
class UCheckBox;
class USlider;
class UScrollBox;
class UTextBlock;
class UVerticalBox;
class UScalebornAppearanceMenu;
class AScalebornHyperSite;

UCLASS()
class UScalebornPauseMenu : public UUserWidget
{
	GENERATED_BODY()

public:
	void FocusResume();

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	friend class AScalebornPlayerController;
	bool bShowScreenMessagesBeforePause = true;

	UFUNCTION()
	void ResumeGame();
	UFUNCTION()
	void SaveGame();
	UFUNCTION()
	void LoadGame();
	UFUNCTION()
	void OpenAppearance();
	UFUNCTION()
	void OpenControllerSettings();
	UFUNCTION()
	void OpenExpeditionJournal();
	void OpenSettlementShop(const FString& Name);
	void OpenStorage(AScalebornHyperSite& Site);
	void RefreshStorage();
	void MoveStorageItem(bool bDeposit);
	void UseProvision(FName Item);
	UFUNCTION()
	void SelectCampGear(FString Selection, ESelectInfo::Type SelectionType);
	UFUNCTION()
	void SelectStorageItem(FString Selection, ESelectInfo::Type SelectionType);
	UFUNCTION()
	void DepositStorageItem();
	UFUNCTION()
	void WithdrawStorageItem();
	UFUNCTION()
	void EatTrailRation();
	UFUNCTION()
	void EatDriedFish();
	UFUNCTION()
	void EatSmokedFish();
	UFUNCTION()
	void SmokeCannabis();
	UFUNCTION()
	void BuyAmmunition();
	UFUNCTION()
	void BuyMedicine();
	void RefreshShopBalance(bool bPurchased, bool bAttempted);
	UFUNCTION()
	void CloseDetailPage();
	UFUNCTION()
	void ChooseGamepadAction(FString Selection, ESelectInfo::Type SelectionType);
	UFUNCTION()
	void ChooseGamepadButton(FString Selection, ESelectInfo::Type SelectionType);
	UFUNCTION()
	void ApplyControllerSettings();
	UVerticalBox* CreateDetailPage(const FText& Title);
	void CloseAppearance();
	void BuildOathChecklist(UVerticalBox& Story);
	void RefreshInventory();
	void RefreshQuickSwap();
	void AssignQuickSwap(int32 Slot, const FString& Selection, ESelectInfo::Type SelectionType);

	UFUNCTION()
	void AssignPrimary(FString Selection, ESelectInfo::Type SelectionType);

	UFUNCTION()
	void AssignSecondary(FString Selection, ESelectInfo::Type SelectionType);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UComboBoxString>> QuickSwapSelectors;
	TMap<FString, FName> QuickSwapOptions;
	TMap<FString, FKey> ControllerActions;
	TMap<FString, FKey> ControllerButtons;
	FKey SelectedAction;
	bool bShopPage = false;
	TWeakObjectPtr<AScalebornHyperSite> StorageSite;
	TMap<FString, FName> StorageItems;

	UPROPERTY(Transient)
	TObjectPtr<UComboBoxString> StorageSelection;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StorageBalance;

	UPROPERTY(Transient)
	TObjectPtr<UScaleBox> DetailPage;
	UPROPERTY(Transient)
	TObjectPtr<UComboBoxString> ButtonSelection;
	UPROPERTY(Transient)
	TObjectPtr<UComboBoxString> PromptSelection;
	UPROPERTY(Transient)
	TObjectPtr<USlider> DeadZoneSlider;
	UPROPERTY(Transient)
	TObjectPtr<USlider> CameraSlider;
	UPROPERTY(Transient)
	TObjectPtr<UCheckBox> InvertCamera;
	UPROPERTY(Transient)
	TObjectPtr<UCheckBox> ToggleAim;
	UPROPERTY(Transient)
	TObjectPtr<UCheckBox> ToggleSprint;
	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> JournalScroll;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ShopBalance;

	UPROPERTY(Transient)
	TObjectPtr<UButton> ResumeButton;
	UPROPERTY(Transient)
	TObjectPtr<UButton> AppearanceButton;
	UPROPERTY(Transient)
	TObjectPtr<UOverlay> RootPanel;
	UPROPERTY(Transient)
	TObjectPtr<UScaleBox> PausePage;
	UPROPERTY(Transient)
	TObjectPtr<UScalebornAppearanceMenu> AppearanceMenu;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Status;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StorySlot;
	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> OathChecklist;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> OathTaskStates;
	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> CarriedItems;
};
