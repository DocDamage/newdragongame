#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ScalebornFishSchool.generated.h"

class UBoxComponent;
class UInstancedStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;

/**
 * A school of fish that swims as a group in a box of water (boids: cohesion, alignment, separation).
 *
 * - All fish are instances of one UInstancedStaticMeshComponent: one draw call per school, no skeletal meshes.
 *   (Plain ISM rather than HISM: every instance moves every frame, and HISM rebuilds its cluster tree on updates.)
 *   The tail beat comes from the material (M_SB_FishSwim, World Position Offset). Per-instance custom data:
 *   [0] = swim phase in radians (integrated here, so the tail beats faster when a fish speeds up),
 *   [1] = tail amplitude scale (bigger when turning hard or fleeing).
 * - Fish stay inside HomeVolume, below WaterSurfaceZ - SurfaceMargin and above the sea floor + FloorMargin.
 *   The floor is sampled once at BeginPlay by line traces into a small height grid over the box.
 * - Pawns that swim near (the player's pawn, the dragon tagged ScalebornDragon, any Character in the water) scatter
 *   the fish: each fish gets a panic level and flees; panic fades over PanicFadeTime and cohesion regroups them.
 *   Splashes (fast vertical motion through the surface) scare over a wider radius.
 * - Cheap: O(N^2) neighbour pass for N <= ~100, a batched instance update, and schools nobody has seen for a
 *   while (and with no pawn near) simulate at a low rate.
 */
UCLASS()
class SCALEBORN_API AScalebornFishSchool : public AActor
{
	GENERATED_BODY()

public:
	AScalebornFishSchool();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	/** Scare fish within Radius of Location (e.g. a splash or an explosion). Strength 0..1. */
	UFUNCTION(BlueprintCallable, Category = "Fish School")
	void StartleAt(FVector Location, float Radius, float Strength = 1.f);

	/** StartleAt on every school in the world. */
	UFUNCTION(BlueprintCallable, Category = "Fish School", meta = (WorldContext = "WorldContext"))
	static void StartleAllSchools(const UObject* WorldContext, FVector Location, float Radius, float Strength = 1.f);

	/** Centre of the school (average fish position), for cameras and tests. */
	UFUNCTION(BlueprintCallable, Category = "Fish School")
	FVector GetSchoolCenter() const;

	/** Average panic 0..1 across the fish. */
	UFUNCTION(BlueprintCallable, Category = "Fish School")
	float GetAveragePanic() const;

	/** Radius that holds most of the school (90th percentile distance from the centre). */
	UFUNCTION(BlueprintCallable, Category = "Fish School")
	float GetSchoolRadius() const;

	/** Highest fish top and lowest clearance above the sea floor seen so far (cm), for tests. */
	UFUNCTION(BlueprintCallable, Category = "Fish School")
	FVector GetDepthStats() const { return FVector(MaxTopZSeen, MinFloorClearanceSeen, (float)SimSteps); }

	/** Average heading of the fish (unit vector). */
	UFUNCTION(BlueprintCallable, Category = "Fish School")
	FVector GetAverageHeading() const;

	int32 FindCatchableFish(const FVector& Location, float& InOutDistanceSquared) const;
	bool CatchFishForDragon(int32 Index);

	UFUNCTION(BlueprintCallable, Category = "Fish School")
	int32 GetFishCount() const { return Fish.Num(); }

	UFUNCTION(BlueprintCallable, Category = "Fish School")
	FVector GetFishLocation(int32 Index) const { return Fish.IsValidIndex(Index) ? Fish[Index].Pos : FVector::ZeroVector; }

	/** Seconds spent in this school's Tick, averaged over the last second (for the perf check). */
	UFUNCTION(BlueprintCallable, Category = "Fish School")
	float GetAverageTickMs() const { return AvgTickMs; }

	// --- look
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Look")
	TObjectPtr<UStaticMesh> FishMesh;

	/** Overrides the mesh's material (should be a M_SB_FishSwim instance, which reads the custom data). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Look")
	TObjectPtr<UMaterialInterface> FishMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Look", meta = (ClampMin = 1, ClampMax = 400))
	int32 FishCount = 50;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Look")
	FVector2D ScaleRange = FVector2D(0.8f, 1.15f);

	/** Yaw from the mesh's forward axis to +X. The pack's fish face +Y, so -90. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Look")
	float MeshYawOffset = -90.f;

	/** Tail beats per second at CruiseSpeed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Look")
	float TailBeatHz = 2.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Look")
	float CullDistance = 16000.f;

	/** Fish cast shadows on the sea floor (what makes a school read from above the water) while a player's
	 *  camera is within this distance of the school; further out the shadows are switched off. 0 = never. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Look")
	float ShadowDistance = 5000.f;

	// --- water
	/** Water surface height; fish tops stay SurfaceMargin under it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Water")
	float WaterSurfaceZ = 178.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Water")
	float SurfaceMargin = 70.f;

	/** Minimum clearance between a fish's belly and the sea floor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Water")
	float FloorMargin = 50.f;

	/** Cells per side of the sea-floor height grid traced at BeginPlay. */
	/** Water shallower than this between floor margin and ceiling is avoided; fish turn back from it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Water")
	float MinWaterRoom = 80.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Water", meta = (ClampMin = 2, ClampMax = 64))
	int32 FloorGridCells = 24;

	// --- motion
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Motion")
	float CruiseSpeed = 170.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Motion")
	float MaxSpeed = 260.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Motion")
	float MinSpeed = 70.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Motion")
	float PanicSpeed = 750.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Motion")
	float MaxAccel = 420.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Motion")
	float PanicAccel = 2600.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Boids")
	float NeighbourRadius = 260.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Boids")
	float SeparationRadius = 85.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Boids")
	float CohesionWeight = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Boids")
	float AlignmentWeight = 1.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Boids")
	float SeparationWeight = 2.2f;

	/** Pull towards the school's roaming goal, which wanders around the home volume and turns the school. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Boids")
	float GoalWeight = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Boids")
	float GoalChangeTime = 7.f;

	/** Pull back to the school for fish more than 1.5 neighbour radii from its centre (regrouping after a scatter). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Boids")
	float RegroupWeight = 1.1f;

	// --- scatter
	/** Pawns within this distance of a fish (and low enough to be in or on the water) scare it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Scatter")
	float ScareRadius = 900.f;

	/** The dragon is big: its scare radius is multiplied by this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Scatter")
	float DragonScareScale = 1.8f;

	/** A pawn counts as in the water while its location is below WaterSurfaceZ + this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Scatter")
	float ThreatHeightAboveSurface = 260.f;

	/** Vertical speed (cm/s) through the surface band that counts as a splash. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Scatter")
	float SplashSpeed = 450.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Scatter")
	float SplashRadius = 1800.f;

	/** How far each fish's flee direction is bent towards its own random direction (0 = all flee straight away). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Scatter")
	float FleeSpread = 0.7f;

	/** Seconds for full panic to fade; the school regroups as it does. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Scatter")
	float PanicFadeTime = 2.6f;

	// --- cost
	/** Not rendered for this long and no pawn within WakeDistance: simulate at LowRateHz. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Cost")
	float SleepAfterUnseen = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Cost")
	float WakeDistance = 6000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish School|Cost")
	float LowRateHz = 4.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fish School")
	TObjectPtr<UBoxComponent> HomeVolume;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fish School")
	TObjectPtr<UInstancedStaticMeshComponent> FishInstances;

private:
	struct FFish
	{
		double EatenUntil = 0.0;
		FVector Pos = FVector::ZeroVector;
		FVector Vel = FVector::ZeroVector;
		FVector Flee = FVector::ZeroVector;  // current flee direction (unit) while panicking
		FVector FleeBias = FVector::ZeroVector;  // personal sideways break-off direction when fleeing
		float Panic = 0.f;
		float Phase = 0.f;
		float Scale = 1.f;
		float SpeedBias = 1.f;               // personal cruise-speed multiplier
		float Roll = 0.f;
		float TailAmp = 1.f;
		FQuat Rot = FQuat::Identity;
	};

	struct FThreat
	{
		FVector Pos;
		FVector Vel;
		float Radius;
	};

	void SpawnFish();
	void BuildFloorGrid();
	float FloorZAt(const FVector& P) const;
	void GatherThreats(float DeltaTime);
	void Simulate(float Dt);
	void PushInstances();
	FVector RandomPointInHome(FRandomStream& R) const;
	void PickGoal();

	TArray<FFish> Fish;
	TArray<FTransform> InstanceXf;
	TArray<float> InstanceData;
	TArray<FThreat> Threats;
	TArray<TWeakObjectPtr<APawn>> ThreatCandidates;
	TMap<TWeakObjectPtr<APawn>, float> PrevThreatZ;
	TArray<float> FloorGrid;
	FBox HomeBox;
	FVector Goal = FVector::ZeroVector;
	float GoalTimer = 0.f;
	float CandidateTimer = 0.f;
	float LowRateAccum = 0.f;
	float MaxTopZSeen = -1e9f;
	float MinFloorClearanceSeen = 1e9f;
	int32 SimSteps = 0;
	float AvgTickMs = 0.f;
	bool bShadowsOn = false;
	double TickMsAccum = 0.0;
	int32 TickMsCount = 0;
	float TickMsWindow = 0.f;
	FRandomStream Rng;
};
