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
	bool CanConverse() const;

	void RestoreCheckpoint(const FCometforgeMemorySnapshot& Snapshot, int32 Campaign);
	FCometforgeMemorySnapshot CaptureCheckpoint() const;
	bool RequestReply(UScalebornResidentDialogue& Dialogue, const FString& PlayerLine);

private:
	FString GetOrAddBrainId(const FString& ResidentId);
	FCometforgeMemorySnapshot CaptureCompletedTurns() const;

	UFUNCTION()
	void ReceiveReply(const FString& Reply);

	UPROPERTY(Transient)
	TObjectPtr<UCometforgeSubsystem> Brain;

	FString BrainPrefix;
	TMap<FString, FString> BrainIds;
	FCometforgeMemorySnapshot BeforeReply;
	TWeakObjectPtr<UScalebornResidentDialogue> ReplyDialogue;
	int32 ActiveCampaign = 0;
	bool bReplyPending = false;
};
