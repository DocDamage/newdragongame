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
	static void PlaceTemple(UWorld& World, ULevel& Region);
	static AScalebornFabLocationDoor* FindNearby(const ACharacter& Rider);
	FString GetUsePrompt() const;
	bool Use(ACharacter& Rider);

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	enum class ELocation : uint8 { Home, Temple };
	static bool Place(UWorld& World, ULevel* Level, ELocation Location, FVector Near, const FVector& Toward);
	bool CanUse(const ACharacter& Rider) const;
	bool GoInside(ACharacter& Rider) const;
	bool MoveRider(ACharacter& Rider, const FTransform& Destination) const;

	UFUNCTION()
	void OnInteriorShown();
	void OnInteriorTimeout();
	void UpdateTempleSeal();

	TWeakObjectPtr<ULevelStreamingDynamic> Interior;
	TWeakObjectPtr<ACharacter> WaitingRider;
	TWeakObjectPtr<AScalebornFabLocationDoor> ExteriorDoor;
	TWeakObjectPtr<AActor> InteriorArrival;
	TWeakObjectPtr<AActor> TempleSeal;
	TWeakObjectPtr<AScalebornHyperSite> TempleLock;
	TArray<TWeakObjectPtr<AScalebornBeachSentry>> TempleGuards;
	FTransform ExteriorArrival;
	FTimerHandle LoadTimeout;
	FTimerHandle TempleGuardWatch;
	ELocation Location = ELocation::Home;
	bool bExit = false;
};
