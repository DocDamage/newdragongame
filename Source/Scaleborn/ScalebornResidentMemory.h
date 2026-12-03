#pragma once

#include "CometforgeMemorySaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ScalebornResidentMemory.generated.h"

class UCometforgeSubsystem;
class UScalebornResidentDialogue;

/** Owns the resident turn until Cometforge has finished writing its memory on the game thread. */
UCLASS()
class UScalebornResidentMemory : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	static UScalebornResidentMemory* Find(const UWorld* World);
	static bool IsSupportedCheckpoint(const FCometforgeMemorySnapshot& Snapshot);

	bool HasCampaign(int32 Campaign) const { return ActiveCampaign == Campaign; }
	bool IsReplyPending() const { return bReplyPending; }
#if UE_BUILD_DEVELOPMENT && !WITH_EDITOR
    uint64 GetRecallProbeDispatchCount() const { return RecallProbeDispatchCount; }
    uint64 GetRecallProbeGeneratedCallbackCount() const { return RecallProbeGeneratedCallbackCount; }
    uint64 GetRecallProbeAttributedCount() const { return RecallProbeAttributedCount; }
    void ObserveAttributedResponse() { ++RecallProbeAttributedCount; }
#endif
	bool CanConverse() const;

	void RestoreCheckpoint(const FCometforgeMemorySnapshot& Snapshot, int32 Campaign);
	FCometforgeMemorySnapshot CaptureCheckpoint() const;
	bool RequestReply(UScalebornResidentDialogue& Dialogue, const FString& PlayerLine);
	bool TryAttributedRecall(const FString& ResidentId, const FString& Speaker, const FString& RecallQuery, FString& Answer) const;

private:
	FString GetOrAddBrainId(const FString& ResidentId);
	FCometforgeMemorySnapshot CaptureCompletedTurns() const;
	FCometforgeMemorySnapshot NormalizeScoped(const FCometforgeMemorySnapshot& Raw) const;

	UFUNCTION()
	void ReceiveReply(const FString& Reply);
	void CompleteReply(const FString& Reply);

	UPROPERTY(Transient)
	TObjectPtr<UCometforgeSubsystem> Brain;

	FString BrainPrefix;
	TMap<FString, FString> BrainIds;
	FCometforgeMemorySnapshot BeforeReply;
	TOptional<FCometNpcMemoryData> BeforeTargetVendor;
	FString PendingBrainId;
	FString PendingPlayerText;
	TWeakObjectPtr<UScalebornResidentDialogue> ReplyDialogue;
#if UE_BUILD_DEVELOPMENT && !WITH_EDITOR
    uint64 RecallProbeDispatchCount = 0;
    uint64 RecallProbeGeneratedCallbackCount = 0;
    uint64 RecallProbeAttributedCount = 0;
#endif
	int32 ActiveCampaign = 0;
	bool bReplyPending = false;
};
