#pragma once

#include "CoreMinimal.h"

class AScalebornExpeditionSite;
class ULevel;
class UWorld;

namespace ScalebornArchiveArchitecture
{
	// Seats a settlement building on actual terrain and leaves its service approach open.
	bool FindLot(UWorld& World, FName Region, FVector Anchor, FQuat Rotation, FVector Size,
		FVector KeepClear, double Clearance, double SearchRadius, FVector& Feet, double& Rise);
	FVector SeatOnGrade(AScalebornExpeditionSite& Site, FVector Feet, FQuat Facing, FVector Size, double Rise);
	void PlaceRegion(UWorld& World, ULevel& Level, FName Region, const FTransform& Placement = FTransform::Identity);
}
