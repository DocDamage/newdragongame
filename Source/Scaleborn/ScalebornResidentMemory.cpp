#include "ScalebornResidentMemory.h"

#include "CometforgeSettings.h"
#include "CometforgeSubsystem.h"
#include "Containers/StringConv.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "ScalebornPlayerController.h"
#include "ScalebornResidentDialogue.h"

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

FCometforgeMemorySnapshot UScalebornResidentMemory::CaptureCompletedTurns() const
{
	FCometforgeMemorySnapshot Captured;
	if (!Brain) return Captured;

	FCometforgeMemorySnapshot Scoped = Brain->GetMemorySnapshot();
	for (const auto& Entry : BrainIds)
	{
		FCometNpcMemoryData* Data = Scoped.Npcs.Find(Entry.Value);
		if (!Data || (Data->Records.IsEmpty() && Data->StoryFlags.IsEmpty())) continue;
		for (FCometMemoryRecordData& Record : Data->Records)
		{
			const FString BrainSpeaker = Entry.Value + TEXT(": ");
			if (Record.Content.RemoveFromStart(BrainSpeaker, ESearchCase::CaseSensitive))
				Record.Content = Entry.Key + TEXT(": ") + Record.Content;
		}
		Captured.Npcs.Add(Entry.Key, MoveTemp(*Data));
	}
	return Captured;
}

FCometforgeMemorySnapshot UScalebornResidentMemory::CaptureCheckpoint() const
{
	return bReplyPending ? BeforeReply : CaptureCompletedTurns();
}

bool UScalebornResidentMemory::RequestReply(UScalebornResidentDialogue& Dialogue, const FString& PlayerLine)
{
	check(IsInGameThread());
	if (ActiveCampaign == 0 || bReplyPending || !CanConverse() || Dialogue.NpcId.IsEmpty()) return false;

	const FString Key = GetOrAddBrainId(Dialogue.NpcId);
	BeforeReply = CaptureCompletedTurns();
	ReplyDialogue = &Dialogue;
	bReplyPending = true;
	Brain->RegisterDialogue(Key, Dialogue.DialogueScript, Dialogue.Tightness, Dialogue.Persona);
	FCometforgeReplyDelegate ReplyCallback;
	ReplyCallback.BindDynamic(this, &UScalebornResidentMemory::ReceiveReply);
	Brain->ConverseAsync(Key, Dialogue.Speaker, PlayerLine, ReplyCallback);
	return true;
}

void UScalebornResidentMemory::ReceiveReply(const FString& Reply)
{
	check(IsInGameThread());
	if (!bReplyPending) return;
	bReplyPending = false;
	const TWeakObjectPtr<UScalebornResidentDialogue> Dialogue = ReplyDialogue;
	ReplyDialogue.Reset();

	const bool bSucceeded = !Reply.IsEmpty() && !Reply.StartsWith(TEXT("[Cometforge]"));
	if (!bSucceeded)
	{
		// The vendor records failed generations before it calls us. Rewind that attempt.
		RestoreCheckpoint(BeforeReply, ActiveCampaign);
	}
	BeforeReply = {};
	if (bSucceeded)
		if (auto* Controller = Cast<AScalebornPlayerController>(GetGameInstance()->GetFirstLocalPlayerController()))
			Controller->QueueProgressSave();

	if (auto* Panel = Dialogue.Get(); Panel && Panel->IsInViewport()) Panel->ShowResidentReply(Reply, bSucceeded);
}
