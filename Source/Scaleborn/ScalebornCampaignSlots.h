#pragma once

#include "Engine/EngineBaseTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ScalebornCampaignSlots.generated.h"

/** Carries a campaign selection across the travel to the Pirate Beach start. */
UCLASS()
class UScalebornCampaignSlots : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static constexpr int32 Count = 3;

	static UScalebornCampaignSlots* Find(const UWorld* World);
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	bool HasPendingCampaign() const { return PendingCampaign.IsSet(); }
	void StageCampaign(int32 Campaign) { PendingCampaign = Campaign; }
	int32 ClaimCampaign(bool& bChanged);

private:
	void OnTravelFailed(UWorld* World, ETravelFailure::Type Failure, const FString& Reason);

	int32 ActiveCampaign = 1;
	TOptional<int32> PendingCampaign;
};
