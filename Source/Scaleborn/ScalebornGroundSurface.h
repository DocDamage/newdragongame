#pragma once

#include "CoreMinimal.h"
#include "Engine/HitResult.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ScalebornGroundSurface.generated.h"

class ACharacter;
class UPhysicalMaterial;

UENUM(BlueprintType)
enum class EScalebornGroundSurface : uint8
{
	Unknown, DrySand, WetSand, Ash, Snow, Stone, Grass, Gravel, Road, Wood, Water, VolcanicSand, BurntSoil
};

UCLASS()
class SCALEBORN_API UScalebornGroundSurfaceLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "Scaleborn|Ground", meta = (WorldContext = "WorldContext"))
	static EScalebornGroundSurface ClassifyGroundHit(const UObject* WorldContext, const FHitResult& Hit);

	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Ground")
	static bool TraceCharacterGround(const ACharacter* Character, FHitResult& OutHit);
};

namespace ScalebornGroundSurface
{
	bool Trace(const UWorld& World, const FVector& Start, const FVector& End, const AActor* Ignored, FHitResult& OutHit);
	EScalebornGroundSurface Classify(const UObject* Context, const UPhysicalMaterial* Material,
		const AActor* Ground, const FVector& Point);
}
