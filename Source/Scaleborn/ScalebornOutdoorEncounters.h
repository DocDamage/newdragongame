#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ScalebornOutdoorEncounters.generated.h"

class AScalebornPlayerController;
enum class EScalebornBoss : uint8;

UCLASS()
class UScalebornOutdoorEncounters : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void Register(ULevel& Level, EScalebornBoss Kind, const TArray<FVector>& Sites, const FVector& Approach,
		double TraceHeight, int32 ShardIndex, double MinimumElevation);
	void Reconcile(const AScalebornPlayerController& Player);

private:
	struct FPlacement
	{
		TWeakObjectPtr<ULevel> Level;
		EScalebornBoss Kind;
		TArray<FVector> Sites;
		FVector Approach;
		double TraceHeight;
		int32 ShardIndex;
		double MinimumElevation;
	};
	void TryPlace(FName Id, const FPlacement& Site, const AScalebornPlayerController* Player);
	TMap<FName, FPlacement> Placements;
};
