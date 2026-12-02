#pragma once

#include "CoreMinimal.h"

class AScalebornExpeditionSite;
class ULevel;
class UWorld;

namespace ScalebornArchiveArchitecture
{
	struct FEntranceApproach
	{
		FVector LocalOutward;
		double LateralOffset;
	};

	// Seats a settlement building on actual terrain and leaves its service approach open.
	bool FindLot(UWorld& World, FName Region, FVector Anchor, FQuat Rotation, FVector Size,
		FVector KeepClear, double Clearance, double SearchRadius, FVector& Feet, double& Rise,
		TOptional<FEntranceApproach> Entrance = {});
	FVector SeatOnGrade(AScalebornExpeditionSite& Site, FName Region, FVector Feet, FQuat Facing, FVector Size, double Rise,
		TOptional<FVector> Approach = {}, double EntranceOffset = 0.0, bool bRequireApproach = false);
	void PlaceRegion(UWorld& World, ULevel& Level, FName Region, const FTransform& Placement = FTransform::Identity);
}
