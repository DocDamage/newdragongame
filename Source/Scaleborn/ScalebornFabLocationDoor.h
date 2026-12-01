#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ScalebornFabLocationDoor.generated.h"

class ACharacter;
class AScalebornBeachSentry;
class AScalebornHyperSite;
class ULevel;
class ULevelStreamingDynamic;

UCLASS()
class AScalebornFabLocationDoor : public AActor
{
	GENERATED_BODY()

public:
	AScalebornFabLocationDoor();
	static void PlaceHome(UWorld& World, const ACharacter& Rider);
	static void PlaceRegional(UWorld& World, ULevel& Region, FName RegionName, const FTransform& Placement);
	static AScalebornFabLocationDoor* FindNearby(const ACharacter& Rider);
	FString GetUsePrompt() const;
	bool Use(ACharacter& Rider);

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	enum class ELocation : uint8 { Home, Temple, Citadel, Watchtower, HiddenTomb, CryptForge };
	struct FSite;
	static const FSite& GetSite(ELocation Location);
	static void PlaceTemple(UWorld& World, ULevel& Region, const FTransform& Placement);
	static bool Place(UWorld& World, ULevel* Level, ELocation Location, FVector Near, const FVector& Toward);
	bool CanUse(const ACharacter& Rider) const;
	bool GoInside(ACharacter& Rider) const;
	bool MoveRider(ACharacter& Rider, const FTransform& Destination) const;

	UFUNCTION()
	void OnInteriorShown();
	void OnInteriorTimeout();
	void UpdateEncounterGate();

	TWeakObjectPtr<ULevelStreamingDynamic> Interior;
	TWeakObjectPtr<ACharacter> WaitingRider;
	TWeakObjectPtr<AScalebornFabLocationDoor> ExteriorDoor;
	TWeakObjectPtr<AActor> InteriorArrival;
	TWeakObjectPtr<AActor> EncounterGate;
	TWeakObjectPtr<AScalebornHyperSite> TempleLock;
	TArray<TWeakObjectPtr<AScalebornBeachSentry>> EncounterGuards;
	FTransform ExteriorArrival;
	FTimerHandle LoadTimeout;
	FTimerHandle EncounterWatch;
	ELocation Location = ELocation::Home;
	bool bExit = false;
};
