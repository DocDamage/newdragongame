#pragma once

#include "CoreMinimal.h"

class ULevel;
class UWorld;

namespace ScalebornSiegeSites
{
	void PlaceBeach(UWorld& World);
	void PlaceRegion(UWorld& World, ULevel& Level, FName Region, const FTransform& RegionPlacement);
}
