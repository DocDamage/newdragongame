#include "ScalebornResidentDialogue.h"

#include "CometforgeFunctions.h"
#include "Components/EditableTextBox.h"
#include "Components/ScrollBox.h"
#include "ScalebornPlayerController.h"

FReply UScalebornResidentDialogue::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	const TCHAR* Questions[] = {
		TEXT("What should I know about this place?"),
		TEXT("Is there anything dangerous nearby?"),
		TEXT("Where do travelers usually go from here?")
	};
	const FKey Key = Event.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
	{
		UCometforgeFunctions::CloseDialogue(this);
		return FReply::Handled();
	}
	if (Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Gamepad_FaceButton_Bottom)
	{
		constexpr int32 Count = UE_ARRAY_COUNT(Questions);
		const auto* Player = GetOwningPlayer<AScalebornPlayerController>();
		if (Key == EKeys::Gamepad_FaceButton_Bottom)
			Submit(PlayerInput && !PlayerInput->GetText().IsEmpty() ? PlayerInput->GetText().ToString() : Questions[Question]);
		else
			Question = (Question + Count + (Key == EKeys::Gamepad_DPad_Right ? 1 : -1)) % Count;
		if (PlayerInput)
		{
			const FString Face = Player ? Player->GamepadButtonLabel(EKeys::Gamepad_FaceButton_Bottom) : TEXT("A");
			PlayerInput->SetHintText(FText::FromString(Face + TEXT("  ") + Questions[Question]));
		}
		return FReply::Handled();
	}
	if (ReplyScroll && (Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_DPad_Down))
	{
		const float Step = Key == EKeys::Gamepad_DPad_Up ? -45.f : 45.f;
		ReplyScroll->SetScrollOffset(FMath::Clamp(ReplyScroll->GetScrollOffset() + Step, 0.f, ReplyScroll->GetScrollOffsetOfEnd()));
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}
