#pragma once

#include "CometforgeDialogueWidget.h"
#include "ScalebornResidentDialogue.generated.h"

class AScalebornPopulationCharacter;

UCLASS()
class UScalebornResidentDialogue : public UCometforgeDialogueWidget
{
	GENERATED_BODY()

public:
	void SetResident(const AScalebornPopulationCharacter& Resident);
	void ShowResidentReply(const FString& Reply, bool bSucceeded);

	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Residents")
	void SubmitResidentLine(const FString& Text);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	UFUNCTION()
	void SendCommittedText(const FText& Text, ETextCommit::Type Commit);

	UFUNCTION()
	void SendCurrentText();

	UFUNCTION()
	void EndResidentDialogue();

	void RefreshResidentTranscript(const FText& Status = FText::GetEmpty());

	TWeakObjectPtr<const AScalebornPopulationCharacter> ActiveResident;
	FString Transcript;
	bool bWaitingForReply = false;
	int32 Question = 0;
};
