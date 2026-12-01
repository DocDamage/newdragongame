#pragma once

#include "CometforgeDialogueWidget.h"
#include "ScalebornResidentDialogue.generated.h"

UCLASS()
class UScalebornResidentDialogue : public UCometforgeDialogueWidget
{
	GENERATED_BODY()

protected:
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	int32 Question = 0;
};
