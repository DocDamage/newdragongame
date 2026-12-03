#include "ScalebornResidentDialogue.h"

#include "CometforgeFunctions.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Engine/Level.h"
#include "ScalebornExpedition.h"
#include "ScalebornPlayerController.h"
#include "ScalebornPopulationCharacter.h"
#include "ScalebornResidentMemory.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ScalebornResidentGrounding.h"

#define LOCTEXT_NAMESPACE "ScalebornResidents"

namespace
{
	struct FResidentQuickQuestion
	{
		const TCHAR* Text;
		ScalebornExpedition::EResidentQuestion Topic;
	};

	constexpr FResidentQuickQuestion QuickQuestions[] = {
		{TEXT("What should I know about this place?"), ScalebornExpedition::EResidentQuestion::Local},
		{TEXT("Is there anything dangerous nearby?"), ScalebornExpedition::EResidentQuestion::Hazards},
		{TEXT("Where do travelers usually go from here?"), ScalebornExpedition::EResidentQuestion::Directions},
	};
}

void UScalebornResidentDialogue::SetResident(const AScalebornPopulationCharacter& Resident)
{
	ActiveResident = &Resident;
}

void UScalebornResidentDialogue::NativeConstruct()
{
	// Reuse the vendor panel. Route all three submission inputs through the campaign owner.
	UUserWidget::NativeConstruct();
	if (PlayerInput) PlayerInput->OnTextCommitted.AddUniqueDynamic(this, &UScalebornResidentDialogue::SendCommittedText);
	if (SendButton) SendButton->OnClicked.AddUniqueDynamic(this, &UScalebornResidentDialogue::SendCurrentText);
	if (EndButton) EndButton->OnClicked.AddUniqueDynamic(this, &UScalebornResidentDialogue::EndResidentDialogue);

	if (DialogueScript && !DialogueScript->Entries.IsEmpty() && !DialogueScript->Entries[0].Lines.IsEmpty())
	{
		Transcript = NpcName + TEXT(": ") + DialogueScript->Entries[0].Lines[0];
		RefreshResidentTranscript();
	}
}

void UScalebornResidentDialogue::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	const auto* Resident = ActiveResident.Get();
	const ULevel* Level = Resident ? Resident->GetLevel() : nullptr;
	if (!Level || Resident->IsActorBeingDestroyed() || !Level->bIsVisible) EndResidentDialogue();
}

void UScalebornResidentDialogue::SendCommittedText(const FText& Text, ETextCommit::Type Commit)
{
	if (Commit == ETextCommit::OnEnter) SubmitResidentLine(Text.ToString());
}

void UScalebornResidentDialogue::SendCurrentText()
{
	if (PlayerInput) SubmitResidentLine(PlayerInput->GetText().ToString());
}

void UScalebornResidentDialogue::EndResidentDialogue()
{
	UCometforgeFunctions::CloseDialogue(this);
}

void UScalebornResidentDialogue::SubmitResidentLine(const FString& Text)
{
	const FString Line = Text.TrimStartAndEnd();
	const auto* Resident = ActiveResident.Get();
	if (Line.IsEmpty() || bWaitingForReply || !IsInViewport() || !Resident) return;

	for (const FResidentQuickQuestion& Quick : QuickQuestions)
	{
		if (!Line.Equals(Quick.Text, ESearchCase::IgnoreCase)) continue;
		const FString Reply = ScalebornExpedition::AuthoredResidentAnswer(*Resident, Quick.Topic);
		Transcript += TEXT("\n\n") + Speaker + TEXT(": ") + Line + TEXT("\n") + NpcName + TEXT(": ") + Reply;
		if (PlayerInput) PlayerInput->SetText(FText::GetEmpty());
		RefreshResidentTranscript();
		OnPlayerSaid.Broadcast(Line);
		OnNpcReplied.Broadcast(Reply);
		return;
	}

	FString GroundedAnswer;
	if (ScalebornResidentGrounding::TryGuidance(Line,*Resident,GetOwningPlayer<AScalebornPlayerController>(),GroundedAnswer))
	{
		Transcript += TEXT("\n\n") + Speaker + TEXT(": ") + Line + TEXT("\n") + NpcName + TEXT(": ") + GroundedAnswer;
		if (PlayerInput) PlayerInput->SetText(FText::GetEmpty());
		RefreshResidentTranscript(); OnPlayerSaid.Broadcast(Line); OnNpcReplied.Broadcast(GroundedAnswer); return;
	}

	auto* Memory = UScalebornResidentMemory::Find(GetWorld());
	if (!Memory || !Memory->CanConverse())
	{
		RefreshResidentTranscript(LOCTEXT("Unavailable", "The dialogue model is unavailable. You can end the conversation and try again later."));
		return;
	}
	if (Memory->IsReplyPending())
	{
		RefreshResidentTranscript(LOCTEXT("Busy", "A resident is still answering. Try again shortly."));
		return;
	}
    FString AttributedRecall;
#if UE_BUILD_DEVELOPMENT && !WITH_EDITOR
    if (FParse::Param(FCommandLine::Get(), TEXT("ScalebornAttributedRecall")) &&
        Memory->TryAttributedRecall(NpcId, Speaker, Line, AttributedRecall))
    {
#if UE_BUILD_DEVELOPMENT && !WITH_EDITOR
        Memory->ObserveAttributedResponse();
#endif
        Transcript += TEXT("\n\n") + Speaker + TEXT(": ") + Line + TEXT("\n") + NpcName + TEXT(": ") + AttributedRecall;
        if (PlayerInput) PlayerInput->SetText(FText::GetEmpty());
        RefreshResidentTranscript(); OnPlayerSaid.Broadcast(Line); OnNpcReplied.Broadcast(AttributedRecall); return;
    }
#endif
	if (DialogueScript)
	{
		DialogueScript->AlwaysCanon.Reset();
		const FString Greeting = Resident->GetResidentGreeting();
		DialogueScript->AlwaysCanon.Add(FString(TEXT("Authored local lead: ")) + Greeting);
		if (!DialogueScript->Entries.IsEmpty() && !DialogueScript->Entries[0].Lines.IsEmpty())
		{
			const FString& Opening = DialogueScript->Entries[0].Lines[0];
			if (Opening != Greeting)
				DialogueScript->AlwaysCanon.Add(FString(TEXT("Spoken at this meeting: ")) + Opening);
		}
		if (const auto* Player = GetOwningPlayer<AScalebornPlayerController>())
			ScalebornExpedition::AppendResidentFacts(*Resident, *Player, DialogueScript->AlwaysCanon);
	}

	const FString Previous = Transcript;
	Transcript += TEXT("\n\n") + Speaker + TEXT(": ") + Line;
	bWaitingForReply = true;
	RefreshResidentTranscript(FText::Format(LOCTEXT("Thinking", "{0} is thinking..."), FText::FromString(NpcName)));
	if (PlayerInput)
	{
		PlayerInput->SetText(FText::GetEmpty());
		PlayerInput->SetIsEnabled(false);
	}
	if (SendButton) SendButton->SetIsEnabled(false);

	if (!Memory->RequestReply(*this, Line))
	{
		Transcript = Previous;
		ShowResidentReply(FString(), false);
	}
	else OnPlayerSaid.Broadcast(Line);
}

void UScalebornResidentDialogue::ShowResidentReply(const FString& Reply, bool bSucceeded)
{
	if (!IsInViewport() || !bWaitingForReply) return;
	bWaitingForReply = false;
	if (bSucceeded) Transcript += TEXT("\n") + NpcName + TEXT(": ") + Reply;
	RefreshResidentTranscript(bSucceeded ? FText::GetEmpty() : LOCTEXT("RequestFailed", "The resident could not answer. Try sending your question again."));
	if (PlayerInput)
	{
		PlayerInput->SetIsEnabled(true);
		if (APlayerController* Controller = GetOwningPlayer()) PlayerInput->SetUserFocus(Controller);
	}
	if (SendButton) SendButton->SetIsEnabled(true);
	if (bSucceeded) OnNpcReplied.Broadcast(Reply);
}

void UScalebornResidentDialogue::RefreshResidentTranscript(const FText& Status)
{
	if (NpcReply) NpcReply->SetText(Status.IsEmpty()
		? FText::FromString(Transcript) : FText::FromString(Transcript + TEXT("\n") + Status.ToString()));
	if (ReplyScroll) ReplyScroll->ScrollToEnd();
}

FReply UScalebornResidentDialogue::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	const FKey Key = Event.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
	{
		EndResidentDialogue();
		return FReply::Handled();
	}
	if (Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Gamepad_FaceButton_Bottom)
	{
		constexpr int32 Count = UE_ARRAY_COUNT(QuickQuestions);
		const auto* Player = GetOwningPlayer<AScalebornPlayerController>();
		if (Key == EKeys::Gamepad_FaceButton_Bottom)
			SubmitResidentLine(PlayerInput && !PlayerInput->GetText().IsEmpty() ? PlayerInput->GetText().ToString() : QuickQuestions[Question].Text);
		else
			Question = (Question + Count + (Key == EKeys::Gamepad_DPad_Right ? 1 : -1)) % Count;
		if (PlayerInput)
		{
			const FString Face = Player ? Player->GamepadButtonLabel(EKeys::Gamepad_FaceButton_Bottom) : TEXT("A");
			PlayerInput->SetHintText(FText::FromString(Face + TEXT("  ") + QuickQuestions[Question].Text));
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

#undef LOCTEXT_NAMESPACE
