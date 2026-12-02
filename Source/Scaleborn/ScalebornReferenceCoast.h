#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ScalebornReferenceCoast.generated.h"

class AStaticMeshActor;
class ULevel;

UCLASS()
class UScalebornReferenceCoast : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	bool Install();
	virtual void Deinitialize() override;
	void DisableReplacedSurfaceCollision(ULevel& Level) const;
	void PrepareLevel(ULevel& Level, FName Region);
	bool IsInstalled() const { return !Terrain.IsEmpty(); }
	bool FindLand(FName Region, FVector At, double Footprint, FVector& Ground, double MaxDistance = 65000.0) const;
	static FVector GroundSite(UWorld& World, FName Region, FVector At, double Footprint = 170.0);

private:
	void LevelAdded(ULevel* Level, UWorld* World);
	bool Sample(FVector2D Point, uint8 Owner, double& Height) const;
	static uint8 RegionOwner(FName Region);
	TArray<int16> Heights;
	TArray<uint8> Owners;
	TSet<TWeakObjectPtr<ULevel>> Prepared;

	UPROPERTY()
	TArray<TObjectPtr<AStaticMeshActor>> Terrain;
};
