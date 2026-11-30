#pragma once

#include "Blueprint/UserWidget.h"
#include "ScalebornPauseMenu.generated.h"

class UButton;
class UOverlay;
class UScaleBox;
class UScrollBox;
class UTextBlock;
class UVerticalBox;
class UScalebornAppearanceMenu;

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
	void CloseAppearance();
	void BuildOathChecklist(UVerticalBox& Story);
	void RefreshInventory();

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
