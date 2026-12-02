#pragma once

#include "CoreMinimal.h"

class ULevel;
class UWorld;

class AScalebornPopulationCharacter;

namespace ScalebornPopulation
{
	AScalebornPopulationCharacter* SpawnCampMember(UWorld& World, ULevel& Level, FName Region, FName Model,
		FName MemberId, const FString& Name, FVector Feet, FRotator Facing);
	void PlaceRegion(UWorld& World, ULevel& Level, FName Region, const FTransform& Placement = FTransform::Identity);
}
