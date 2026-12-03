#include "ScalebornResidentMemory.h"

#include "Async/Async.h"
#include "CometforgeDialogueScript.h"
#include "CometforgeSettings.h"
#include "CometforgeSubsystem.h"
#include "Containers/StringConv.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "ScalebornPlayerController.h"
#include "ScalebornResidentDialogue.h"
#include "ScalebornResidentGrounding.h"

void UScalebornResidentMemory::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UCometforgeSubsystem>();
	Brain = GetGameInstance()->GetSubsystem<UCometforgeSubsystem>();
	BrainPrefix = TEXT("Scaleborn_") + FGuid::NewGuid().ToString(EGuidFormats::Digits) + TEXT("_");
}

UScalebornResidentMemory* UScalebornResidentMemory::Find(const UWorld* World)
{
	const UGameInstance* Instance = World ? World->GetGameInstance() : nullptr;
	return Instance ? Instance->GetSubsystem<UScalebornResidentMemory>() : nullptr;
}

bool UScalebornResidentMemory::IsSupportedCheckpoint(const FCometforgeMemorySnapshot& Snapshot)
{
	if (Snapshot.DataVersion != 1) return false;
	for (const auto& Entry : Snapshot.Npcs)
	{
		if (Entry.Key.IsEmpty()) return false;
		for (const FCometMemoryRecordData& Record : Entry.Value.Records)
		{
			if (Record.Tier > 3 || !FMath::IsFinite(Record.Ts) || !FMath::IsFinite(Record.LastAccessed)
				|| !FMath::IsFinite(Record.Salience) || !FMath::IsFinite(Record.DecayRate)) return false;
			for (float Coordinate : Record.Vector)
				if (!FMath::IsFinite(Coordinate)) return false;
		}
	}
	return true;
}

bool UScalebornResidentMemory::CanConverse() const
{
	const auto* Settings = GetDefault<UCometforgeSettings>();
	return Brain && Settings && (Settings->BrainMode != ECometBrainMode::OnDevice || Brain->IsModelLoaded());
}

FString UScalebornResidentMemory::GetOrAddBrainId(const FString& ResidentId)
{
	if (const FString* Existing = BrainIds.Find(ResidentId)) return *Existing;
	const FTCHARToUTF8 Bytes(*ResidentId);
	return BrainIds.Add(ResidentId, BrainPrefix + BytesToHex(reinterpret_cast<const uint8*>(Bytes.Get()), Bytes.Length()));
}

void UScalebornResidentMemory::RestoreCheckpoint(const FCometforgeMemorySnapshot& Snapshot, int32 Campaign)
{
	check(IsInGameThread() && !bReplyPending);
	if (!Brain) return;

	// Save files keep region/population identity. Cometforge sees flat, instance-specific scratch keys.
	for (const auto& Entry : Snapshot.Npcs) GetOrAddBrainId(Entry.Key);
	FCometforgeMemorySnapshot Scoped;
	for (const auto& Entry : BrainIds)
	{
		if (const FCometNpcMemoryData* Data = Snapshot.Npcs.Find(Entry.Key)) Scoped.Npcs.Add(Entry.Value, *Data);
		else Scoped.Npcs.Add(Entry.Value);
	}
	// Include empty entries for known residents. The vendor restore only clears flags for supplied keys.
	Brain->RestoreMemorySnapshot(Scoped);
	ActiveCampaign = Campaign;
}

FCometforgeMemorySnapshot UScalebornResidentMemory::NormalizeScoped(const FCometforgeMemorySnapshot& Raw) const
{
	FCometforgeMemorySnapshot Captured;
	for (const auto& Entry : BrainIds)
	{
		const FCometNpcMemoryData* Original = Raw.Npcs.Find(Entry.Value);
		if (!Original || (Original->Records.IsEmpty() && Original->StoryFlags.IsEmpty())) continue;
		FCometNpcMemoryData Data = *Original;
		for (FCometMemoryRecordData& Record : Data.Records)
		{
			const FString BrainSpeaker = Entry.Value + TEXT(": ");
			if (Record.Content.RemoveFromStart(BrainSpeaker, ESearchCase::CaseSensitive)) Record.Content = Entry.Key + TEXT(": ") + Record.Content;
		}
		Captured.Npcs.Add(Entry.Key, MoveTemp(Data));
	}
	return Captured;
}

FCometforgeMemorySnapshot UScalebornResidentMemory::CaptureCompletedTurns() const
{
	return Brain ? NormalizeScoped(Brain->GetMemorySnapshot()) : FCometforgeMemorySnapshot{};
}

FCometforgeMemorySnapshot UScalebornResidentMemory::CaptureCheckpoint() const
{
	return bReplyPending ? BeforeReply : CaptureCompletedTurns();
}

bool UScalebornResidentMemory::TryAttributedRecall(const FString& ResidentId, const FString& Speaker,
    const FString& RecallQuery, FString& Answer) const
{
    check(IsInGameThread());
    // A deliberately narrow request for a previous player statement, not general semantic retrieval.
    const FString Q = RecallQuery.TrimStartAndEnd();
    if (!Brain || ActiveCampaign == 0 || bReplyPending || ResidentId.IsEmpty() || Speaker.IsEmpty() ||
        !Q.Contains(TEXT("what"), ESearchCase::IgnoreCase) ||
        !Q.Contains(TEXT("remember"), ESearchCase::IgnoreCase) ||
        !Q.Contains(TEXT("did I"), ESearchCase::IgnoreCase)) return false;
    const FCometforgeMemorySnapshot Snapshot = CaptureCompletedTurns();
    const FCometNpcMemoryData* Resident = Snapshot.Npcs.Find(ResidentId);
    if (!Resident) return false;
    const FString Prefix = Speaker + TEXT(": ");
    TSet<FString> Distinct;
    for (const FCometMemoryRecordData& Record : Resident->Records)
    {
        if (Record.Tier != 1 || !Record.Tags.Contains(TEXT("role:player")) || Record.Id.IsEmpty() ||
            !Record.Content.StartsWith(Prefix, ESearchCase::CaseSensitive)) continue;
        FString Spoken = Record.Content.Mid(Prefix.Len()).TrimStartAndEnd();
        if (Spoken.Len() < 8 || Spoken.Len() > 512 || Spoken.Contains(TEXT("\n")) ||
            Spoken.Contains(TEXT("\r")) || !Spoken.Contains(TEXT("remember"), ESearchCase::IgnoreCase)) continue;
        Distinct.Add(MoveTemp(Spoken));
    }
    if (Distinct.IsEmpty()) return false;
    if (Distinct.Num() != 1)
    {
        Answer = TEXT("You asked me to remember more than one thing. Which earlier message do you mean?");
        return true;
    }
    Answer = TEXT("Earlier, you said: \"") + *Distinct.CreateConstIterator() + TEXT("\"");
    return true;
}

bool UScalebornResidentMemory::RequestReply(UScalebornResidentDialogue& Dialogue, const FString& PlayerLine)
{
	check(IsInGameThread());
	if (ActiveCampaign == 0 || bReplyPending || !CanConverse() || Dialogue.NpcId.IsEmpty()) return false;

	const FString Key = GetOrAddBrainId(Dialogue.NpcId);
	const FCometforgeMemorySnapshot RawBefore = Brain->GetMemorySnapshot();
	BeforeReply = NormalizeScoped(RawBefore);
	BeforeTargetVendor.Reset();
	if (const auto* Prior = RawBefore.Npcs.Find(Key)) BeforeTargetVendor = *Prior;
	PendingBrainId = Key;
	PendingPlayerText = Dialogue.Speaker + TEXT(": ") + PlayerLine;
	ReplyDialogue = &Dialogue;
	bReplyPending = true;
	const bool bRememberStatement = !PlayerLine.Contains(TEXT("?")) &&
		(PlayerLine.StartsWith(TEXT("Please remember "), ESearchCase::IgnoreCase) ||
		 PlayerLine.StartsWith(TEXT("Remember "), ESearchCase::IgnoreCase));
	if (bRememberStatement)
	{
		// Use the vendor's scripted conversation path so the original player statement and its
		// acknowledgement receive ordinary memory records without adding invented context.
		auto* Acknowledgement = NewObject<UCometforgeDialogueScript>(this);
		Acknowledgement->DeflectionLines.Add(TEXT("I'll remember what you said."));
		Brain->RegisterDialogue(Key, Acknowledgement, ECometTightness::ScriptedOnly, Dialogue.Persona);
		bool bWasScripted = false;
		FString Reply = Brain->Converse(Key, Dialogue.Speaker, PlayerLine, bWasScripted);
		Brain->RegisterDialogue(Key, Dialogue.DialogueScript, Dialogue.Tightness, Dialogue.Persona);
		AsyncTask(ENamedThreads::GameThread, [WeakThis = TWeakObjectPtr<UScalebornResidentMemory>(this), Reply = MoveTemp(Reply)]()
		{
			if (auto* Memory = WeakThis.Get()) Memory->CompleteReply(Reply);
		});
		return true;
	}
	Brain->RegisterDialogue(Key, Dialogue.DialogueScript, Dialogue.Tightness, Dialogue.Persona);
	FCometforgeReplyDelegate ReplyCallback;
	ReplyCallback.BindDynamic(this, &UScalebornResidentMemory::ReceiveReply);
#if UE_BUILD_DEVELOPMENT && !WITH_EDITOR
    ++RecallProbeDispatchCount;
#endif
	Brain->ConverseAsync(Key, Dialogue.Speaker, PlayerLine, ReplyCallback);
	return true;
}

void UScalebornResidentMemory::ReceiveReply(const FString& Reply)
{
	check(IsInGameThread());
	if (!bReplyPending) return;
#if UE_BUILD_DEVELOPMENT && !WITH_EDITOR
    ++RecallProbeGeneratedCallbackCount;
#endif
	CompleteReply(Reply);
}

void UScalebornResidentMemory::CompleteReply(const FString& Reply)
{
	check(IsInGameThread());
	if (!bReplyPending) return;
	const TWeakObjectPtr<UScalebornResidentDialogue> Dialogue = ReplyDialogue;
	ReplyDialogue.Reset();
	const bool bSucceeded = !Reply.IsEmpty() && !Reply.StartsWith(TEXT("[Cometforge]"));
	bool bRejected = !bSucceeded || !Brain;
	FCometforgeMemorySnapshot Current;
	FString RawNpcText, PlayerId, NpcId;
	bool bUnique = false;
	TMap<FString,FString> PriorContent;
	if (Brain)
	{
		Current = Brain->GetMemorySnapshot();
		bool bPriorValid = true;
		if (BeforeTargetVendor.IsSet()) for (const auto& R : BeforeTargetVendor->Records)
		{
			if (R.Id.IsEmpty() || PriorContent.Contains(R.Id)) bPriorValid = false;
			else PriorContent.Add(R.Id, R.Content);
		}
		const auto* After = Current.Npcs.Find(PendingBrainId);
		int32 PlayerCount=0, NpcCount=0; TSet<FString> Seen;
		if (After) for (const auto& R : After->Records)
		{
			if (R.Id.IsEmpty() || Seen.Contains(R.Id)) { bPriorValid=false; continue; }
			Seen.Add(R.Id);
			if (const FString* Prior = PriorContent.Find(R.Id)) { if (*Prior != R.Content) bPriorValid=false; continue; }
			if (R.Tier == 1 && R.Tags.Contains(TEXT("role:player")) && R.Content == PendingPlayerText) { ++PlayerCount; PlayerId=R.Id; }
			if (R.Tier == 1 && R.Tags.Contains(TEXT("role:npc")) && R.Content.StartsWith(PendingBrainId + TEXT(": "), ESearchCase::CaseSensitive))
			{ ++NpcCount; NpcId=R.Id; RawNpcText=R.Content; }
		}
		for (const auto& Pair : PriorContent) if (!Seen.Contains(Pair.Key)) bPriorValid=false;
		bUnique = bPriorValid && PlayerCount==1 && NpcCount==1 && PlayerId!=NpcId && !RawNpcText.IsEmpty();
        FString ScreenedReply=Reply;
        // A literal quotation of an earlier player record is conversational evidence, not a game fact.
        // Screen the surrounding text normally; fabricated or partial quotes are not exempted.
        auto MaskExactPlayerQuote = [&ScreenedReply](FString Content)
        {
            int32 Colon=INDEX_NONE;
            if (!Content.FindChar(TEXT(':'),Colon)) return;
            const FString Utterance=Content.Mid(Colon+1).TrimStartAndEnd();
            if (Utterance.Len()<8) return;
            const FString Quoted=TEXT("\"")+Utterance+TEXT("\"");
            ScreenedReply=ScreenedReply.Replace(*Quoted,TEXT("[quoted prior conversation]"),ESearchCase::CaseSensitive);
        };
        MaskExactPlayerQuote(PendingPlayerText);
        if (BeforeTargetVendor.IsSet()) for (const auto& Earlier : BeforeTargetVendor->Records)
            if (Earlier.Tags.Contains(TEXT("role:player"))) MaskExactPlayerQuote(Earlier.Content);
        bRejected |= !bUnique || ScalebornResidentGrounding::ContainsGuidanceRisk(ScreenedReply);
	}
	// No timer or save can interleave this game-thread transition and restoration.
	bReplyPending = false;
	if (bRejected && Brain)
	{
		if (bUnique)
		{
			// Remove the exact new exchange and any newly consolidated copies that contain it.
			// Preserve prior records, other new target records, current flags and other NPC snapshots.
			auto* Target=Current.Npcs.Find(PendingBrainId);
			check(Target);
			Target->Records.RemoveAll([&](const FCometMemoryRecordData& R)
			{
				return !PriorContent.Contains(R.Id) && (R.Id==PlayerId || R.Id==NpcId
					|| R.Content.Contains(RawNpcText, ESearchCase::CaseSensitive));
			});
		}
		else
		{
			// Ambiguous IDs, pruning or changed prior content: fail closed for this target.
			// This exceptional fallback may discard concurrent target changes.
			Current.Npcs.Add(PendingBrainId, BeforeTargetVendor.IsSet() ? BeforeTargetVendor.GetValue() : FCometNpcMemoryData{});
		}
		// Public API rebuilds every vendor memory object and may reset maintenance counters.
		// A vendor scratch file may already have been flushed before this callback.
		Brain->RestoreMemorySnapshot(Current);
	}
	BeforeReply = {}; BeforeTargetVendor.Reset(); PendingBrainId.Reset(); PendingPlayerText.Reset();
	if (bSucceeded && !bRejected)
		if (auto* Controller = Cast<AScalebornPlayerController>(GetGameInstance()->GetFirstLocalPlayerController())) Controller->QueueProgressSave();
	if (auto* Panel = Dialogue.Get(); Panel && Panel->IsInViewport())
		Panel->ShowResidentReply(bSucceeded && bRejected ? FString(ScalebornResidentGrounding::UnverifiedFallback()) : Reply, bSucceeded);
}
