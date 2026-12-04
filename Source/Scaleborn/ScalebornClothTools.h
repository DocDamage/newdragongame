#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ScalebornClothTools.generated.h"

class USkeletalMesh;
class USkeletalMeshComponent;
class UPhysicsAsset;

/** Editor helpers for reading and repainting a skeletal mesh's cloth weight maps from Python. */
UCLASS()
class SCALEBORN_API UScalebornClothTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * JSON summary of the first clothing asset's LOD 0: every simulation weight map and painted mask (target, min, max,
	 * mean), and per height band from the collar (highest vertices) to the hem, the mean of each map.
	 */
	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Cloth")
	static FString DescribeCloth(USkeletalMesh* Mesh, int32 Bands = 8);

	/**
	 * Repaint one weight map target (Chaos EChaosWeightMapTarget value) on LOD 0 by height: vertices in the top
	 * PinnedFraction of the cape's height keep their current value; below that the value eases from the band edge to
	 * HemValue at the lowest vertex (Exponent shapes the ramp). Only raises values when bOnlyRaise. Updates the painted
	 * mask of that target too, applies masks to the simulation data and marks the mesh dirty. Returns a JSON summary.
	 */
	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Cloth")
	static FString RepaintByHeight(USkeletalMesh* Mesh, int32 Target, float PinnedFraction, float HemValue, float Exponent = 1.f,
		bool bOnlyRaise = true);

	/** Build a transient rear hip and spine proxy for the isolated Scarlett cape render fixture. */
	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Cloth")
	static UPhysicsAsset* CreateCapeFitPreview(USkeletalMeshComponent* Driver, USkeletalMeshComponent* Cape);
};
