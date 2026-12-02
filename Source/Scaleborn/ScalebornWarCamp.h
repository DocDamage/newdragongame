#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ScalebornWarCamp.generated.h"

class AScalebornWarCamp;
class AScalebornPopulationCharacter;
class AScalebornPlayerController;
struct FCampDefinition;
struct FScalebornMapMarker;

namespace ScalebornCamps
{
	FName ApproachForRegion(FName Region);
	AScalebornWarCamp* Place(UWorld& World, ULevel& Level, FName Region, FVector Approach, FVector RoadDirection);
	void AppendJournal(const AScalebornPlayerController& Player, FString& Journal);
	void AppendMarkers(const AScalebornPlayerController& Player, TArray<FScalebornMapMarker>& Markers);
	double DayHour(const UWorld& World);
}

UCLASS()
class AScalebornWarCamp : public AActor
{
	GENERATED_BODY()

public:
	AScalebornWarCamp();
	void Initialize(const FCampDefinition& Site, FVector Road);
	virtual void Tick(float DeltaSeconds) override;
	virtual void Destroyed() override;
	void MemberLost(AScalebornPopulationCharacter& Member);
	bool IsDispersing() const;
	bool IsCarryingCargo(const AScalebornPopulationCharacter& Member) const;
	bool Orders(const AScalebornPopulationCharacter& Member, FVector& Destination, bool& bRetreat, bool& bRush) const;
	bool Loot(ACharacter& Rider, int32 Rack);
	FString LootPrompt(int32 Rack) const;
private:
	void SpawnMember(int32 Slot);
	void BuildCamp();
	void Scout(AScalebornPlayerController& Player);
	const FCampDefinition* Definition = nullptr;
	FVector RoadPoint;
	FVector FallenAt;
	double RetryAt[3]{};
	bool bDisplayed[3]{};
	bool bHidden[3]{};
	FVector Posts[3];
	TWeakObjectPtr<AScalebornPopulationCharacter> Members[3];
	TWeakObjectPtr<class AScalebornExpeditionSite> Racks[3];
	int32 AppliedLosses = -1;
	int32 RoutineStop = 0;
	double NextStop = 0;
	bool bNight = false;
};
