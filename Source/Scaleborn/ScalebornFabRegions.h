#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ScalebornFabRegions.generated.h"

class ULevelStreamingDynamic;
class ULevel;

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

#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
	const TArray<TWeakObjectPtr<ULevelStreamingDynamic>>* FindTrackedRegionStreams(FName Name) const;
#endif

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Regions")
	static FVector GetRegionCenter(FName Name);

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Regions")
	static FVector MoveLegacyRegionPosition(FName Name, FVector Position);

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Regions")
	static void GetLayoutMapBounds(FVector2D& WorldMin, FVector2D& WorldMax);

protected:
	virtual void BeginPlay() override;

private:
	struct FRegion
	{
		FName Name;
		FTransform Placement;
		TArray<TSoftObjectPtr<UWorld>> Maps;
		double LoadRadius = 0.0;
		TArray<TWeakObjectPtr<ULevelStreamingDynamic>> Streams;
		bool bRequested = false;
		bool bSitesPlaced = false;
		TWeakObjectPtr<AActor> Environment;
		TWeakObjectPtr<class AScalebornWarCamp> RoadCamp;
	};

	void UpdateStreaming();
	void AddBeachEffects();
	AActor* AddLandscapeEnvironment(FName Name);
	void PlaceVolcanoTerrain(ULevel& Level, FVector ShelfOffset);

	UFUNCTION()
	void ApplyRegionLighting();

	UFUNCTION()
	void PrepareRegionLevels();

	TArray<FRegion> Regions;
	TSet<TWeakObjectPtr<ULevel>> PreparedLevels;
	TSet<TWeakObjectPtr<ULevel>> PlacedVolcanoLevels;
	TWeakObjectPtr<class ADirectionalLight> CoastSun;
	float SunriseYaw = 0.f;
	FTimerHandle StreamingTimer;
};
