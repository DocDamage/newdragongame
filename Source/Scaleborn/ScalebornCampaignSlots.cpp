#include "ScalebornCampaignSlots.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

UScalebornCampaignSlots* UScalebornCampaignSlots::Find(const UWorld* World)
{
	const UGameInstance* Instance = World ? World->GetGameInstance() : nullptr;
	return Instance ? Instance->GetSubsystem<UScalebornCampaignSlots>() : nullptr;
}

void UScalebornCampaignSlots::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (GEngine) GEngine->OnTravelFailure().AddUObject(this, &UScalebornCampaignSlots::OnTravelFailed);
}

void UScalebornCampaignSlots::Deinitialize()
{
	if (GEngine) GEngine->OnTravelFailure().RemoveAll(this);
	Super::Deinitialize();
}

int32 UScalebornCampaignSlots::ClaimCampaign(bool& bChanged)
{
	bChanged = PendingCampaign.IsSet();
	if (bChanged)
	{
		ActiveCampaign = PendingCampaign.GetValue();
		PendingCampaign.Reset();
	}
	return ActiveCampaign;
}

void UScalebornCampaignSlots::OnTravelFailed(UWorld* World, ETravelFailure::Type, const FString&)
{
	if (World && World->GetGameInstance() == GetGameInstance()) PendingCampaign.Reset();
}
