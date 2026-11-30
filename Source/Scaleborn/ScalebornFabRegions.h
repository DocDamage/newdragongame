#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ScalebornFabRegions.generated.h"

class ULevelStreamingDynamic;

/** Streams the published environment maps around Pirate Beach without changing maps or pawns. */
UCLASS()
class SCALEBORN_API AScalebornFabRegions : public AActor
{
	GENERATED_BODY()

public:
	AScalebornFabRegions();

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Regions")
	bool IsRegionVisible(FName Name) const;

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Regions")
	FString GetStreamingStatus(FName Name) const;

protected:
	virtual void BeginPlay() override;

private:
	struct FRegion
	{
		FName Name;
		FVector Axis;
		FTransform Placement;
		TArray<TSoftObjectPtr<UWorld>> Maps;
		double LoadRadius = 0.0;
		TArray<TWeakObjectPtr<ULevelStreamingDynamic>> Streams;
		bool bRequested = false;
		bool bSitesPlaced = false;
		TWeakObjectPtr<AActor> Environment;
	};

	void UpdateStreaming();
	void AddBeachEffects();
	AActor* AddLandscapeEnvironment(FName Name);

	UFUNCTION()
	void ApplyRegionLighting();

	UFUNCTION()
	void PrepareRegionScatter();

	TArray<FRegion> Regions;
	FTimerHandle StreamingTimer;
};
