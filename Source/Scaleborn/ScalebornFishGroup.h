#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ScalebornFishGroup.generated.h"

class UBoxComponent;
class USkeletalMesh;
class USkeletalMeshComponent;
class UAnimSequence;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UScalebornFishAnimInstance;

/** How a species lives, from field observations of the real animal. */
UENUM(BlueprintType)
enum class EScalebornFishBehaviour : uint8
{
	School,         // tight, polarised school in mid-water (barbs)
	Shoal,          // loose group near the surface, darting (guppies)
	Solitary,       // each fish on its own patrol (sharks, arapaima)
	PondCruiser,    // slow loose group; comes to the bank to beg when someone stands there (koi)
	BottomForager,  // stays low, stops to root nose-down in the substrate (goldfish)
};

UENUM(BlueprintType)
enum class EScalebornFishState : uint8
{
	Swim, Turn, Gulp, Jump, Forage, Hooked, Landed
};

/**
 * A group of skeletal fish that all play the Arapaima's clips (shared skeleton, see Scripts/import_fab_fish.py).
 *
 * - Locomotion is root motion: the *_RM swim clips' root travel, scaled to each fish's body length, moves the fish
 *   along its heading; the steering picks Swim_Slow / Swim / Swim_Fast and a play rate for the wanted speed.
 *   Hard turns play Turn_L_RM / Turn_R_RM / Turn180_RM and take their yaw from the clip.
 * - Behaviour by species (EScalebornFishBehaviour), depth preference, surface/floor limits from a traced floor
 *   grid (as AScalebornFishSchool), flight from pawns in the water, splashes and predators (groups with
 *   bIsPredator). Predators themselves only shy from the dragon.
 * - Air breathers rise and play Air_Gulp at the surface; jumpers leap out along an arc with splashes.
 * - Fishing: HookFish / ReleaseFish / LandFish (Caught -> Caught_Loop while on the line, Landed_Flop on land).
 * - Cost: one skeletal mesh per fish with update-rate optimisation and pose ticks only when rendered.
 */
UCLASS()
class SCALEBORN_API AScalebornFishGroup : public AActor
{
	GENERATED_BODY()

public:
	AScalebornFishGroup();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	// --- species
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish") TObjectPtr<USkeletalMesh> FishMesh;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish") EScalebornFishBehaviour Behaviour = EScalebornFishBehaviour::School;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish", meta = (ClampMin = 1, ClampMax = 200)) int32 FishCount = 12;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish") FVector2D ScaleRange = FVector2D(0.9f, 1.1f);
	/** Folder + prefix of the shared clips (the Arapaima's). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish") FString ClipPrefix = TEXT("/Game/Fish/Fab/Arapaima/A_Arapaima_");
	/** Mesh forward axis relative to the actor's +X; the fish meshes face -Y, so +90. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish") float MeshYawOffset = 90.f;
	/** Body length the clips were made for (cm); root motion is scaled by FishLength / this. 0 = the clips already match the mesh (each species has its own fitted copy). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish") float ClipBodyLength = 0.f;

	// --- motion (body lengths per second, so one setting suits a guppy and a shark)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish|Motion") float CruiseBLps = 0.8f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish|Motion") float FleeBLps = 4.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish|Motion") float TurnRateDeg = 70.f;
	/** 0 = just under the surface, 1 = on the floor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish|Motion") float PreferredDepth = 0.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish|Motion") float DepthWeight = 1.f;

	// --- water
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish|Water") float WaterSurfaceZ = 178.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish|Water") float SurfaceMargin = 25.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish|Water") float FloorMargin = 10.f;

	// --- habits
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish|Habits") bool bIsPredator = false;
	/** Predators scare other fish within this many of their own body lengths. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish|Habits") float PredatorScareBodyLengths = 6.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish|Habits") float ScareRadius = 700.f;
	/** Rises to gulp air every this many seconds (0 = never; the arapaima is an obligate air breather). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish|Habits") FVector2D AirGulpInterval = FVector2D(0.f, 0.f);
	/** Leaps clear of the water every this many seconds (0 = never). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish|Habits") FVector2D JumpInterval = FVector2D(0.f, 0.f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish|Habits") float JumpHeightBL = 0.7f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish|Habits") float JumpLengthBL = 1.6f;
	/** Circles swimmers within this radius out of curiosity, never closer than CuriosityMinDistance (sharks). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish|Habits") float CuriosityRadius = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish|Habits") float CuriosityMinDistance = 500.f;
	/** Koi: come to someone standing at the water's edge within this radius. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish|Habits") float BegRadius = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fish|Splash") TObjectPtr<UMaterialInterface> SplashMaterial;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fish") TObjectPtr<UBoxComponent> HomeVolume;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fish") TObjectPtr<UInstancedStaticMeshComponent> Droplets;

	// --- fishing / gameplay API
	/** Fish nearest Location (-1 if none). */
	UFUNCTION(BlueprintCallable, Category = "Fish") int32 FindNearestFish(FVector Location) const;
	/** Put fish Index on a line whose end is LineEnd: it fights (Caught, then Caught_Loop) and follows the line. */
	UFUNCTION(BlueprintCallable, Category = "Fish") void HookFish(int32 Index, USceneComponent* LineEnd);
	/** Let go of a hooked fish: back to swimming if it is in the water, flopping if it is on land. */
	UFUNCTION(BlueprintCallable, Category = "Fish") void ReleaseFish(int32 Index);
	/** Drop fish Index on the ground at Location to flop (Landed_Flop). */
	UFUNCTION(BlueprintCallable, Category = "Fish") void LandFish(int32 Index, FVector Location);
	/** Make fish Index jump now (tests / events). */
	UFUNCTION(BlueprintCallable, Category = "Fish") void JumpNow(int32 Index);
	/** Make fish Index go up for air now (air breathers). */
	UFUNCTION(BlueprintCallable, Category = "Fish") void GulpNow(int32 Index);

	int32 FindCatchableFish(const FVector& Location, float& InOutDistanceSquared) const;
	bool CatchFishForDragon(int32 Index);

	UFUNCTION(BlueprintCallable, Category = "Fish") int32 GetFishCount() const { return Fish.Num(); }
	UFUNCTION(BlueprintCallable, Category = "Fish") FVector GetFishLocation(int32 Index) const;
	UFUNCTION(BlueprintCallable, Category = "Fish") FString GetFishStateName(int32 Index) const;
	UFUNCTION(BlueprintCallable, Category = "Fish") FString GetFishClipName(int32 Index) const;
	/** Where a begging koi is heading (zero when it is not begging). */
	UFUNCTION(BlueprintCallable, Category = "Fish") FVector GetFishBegTarget(int32 Index) const;
	UFUNCTION(BlueprintCallable, Category = "Fish") FVector GetGroupCenter() const;
	UFUNCTION(BlueprintCallable, Category = "Fish") float GetGroupRadius() const;
	UFUNCTION(BlueprintCallable, Category = "Fish") float GetAveragePanic() const;
	UFUNCTION(BlueprintCallable, Category = "Fish") float GetFishLength() const { return BodyLength; }
	/** x: highest fish top seen, y: lowest floor clearance seen, z: average tick ms. */
	UFUNCTION(BlueprintCallable, Category = "Fish") FVector GetStats() const { return FVector(MaxTopZSeen, MinFloorClearanceSeen, AvgTickMs); }

	/** Every predator fish position in the world within Radius of Location, with its scare radius (w). */
	static void GatherPredators(const UWorld* World, const FVector& Location, float Radius, TArray<FVector4>& Out);

private:
	struct FFish
	{
		double EatenUntil = 0.0;
		FVector Pos = FVector::ZeroVector;
		FQuat Rot = FQuat::Identity;           // heading (actor space +X forward)
		float Speed = 0.f;                     // cm/s actually travelled
		float WantSpeed = 0.f;
		float Scale = 1.f;
		float Panic = 0.f;
		FVector Flee = FVector::ZeroVector;
		FVector Wander = FVector::ZeroVector;
		FVector BegTarget = FVector::ZeroVector;
		float WanderTimer = 0.f;
		EScalebornFishState State = EScalebornFishState::Swim;
		float StateTime = 0.f;
		float NextGulp = 0.f, NextJump = 0.f, NextForage = 0.f;
		UAnimSequence* Clip = nullptr;
		float ClipTime = 0.f;
		float ClipRate = 1.f;
		bool bLoop = true;
		float TurnYawDone = 0.f;
		float TurnSign = 1.f;                  // which way the current turn clip turns the fish (towards its goal)
		float TurnTotal = 90.f;                // degrees this turn covers (the heading error when it started)
		// jump arc
		FVector JumpStart = FVector::ZeroVector, JumpDir = FVector::ForwardVector;
		float JumpDur = 1.f;
		bool bAboveWater = false;
		// fishing
		TWeakObjectPtr<USceneComponent> Line;
		float LandVz = 0.f;
	};

	struct FDrop { FVector P; FVector V; float Age; float Life; float Size; };

	void BuildFloorGrid();
	float FloorZAt(const FVector& P) const;
	float CeilingZ() const { return FMath::Min(HomeBox.Max.Z, WaterSurfaceZ - SurfaceMargin); }
	UAnimSequence* ClipNamed(const TCHAR* Name);
	void Play(FFish& F, int32 I, UAnimSequence* Clip, float Blend, bool bLoop, float Rate = 1.f);
	void Advance(FFish& F, int32 I, float Dt, FTransform& OutRootDelta);
	bool SteerSwim(FFish& F, int32 I, float Dt, const TArray<FVector4>& Threats);
	void Splash(const FVector& At, float Size, int32 Count);
	void TickDrops(float Dt);
	FVector RandomPoint();
	float NominalSpeed(UAnimSequence* Clip) const;

	TArray<FFish> Fish;
	UPROPERTY(Transient) TArray<TObjectPtr<USkeletalMeshComponent>> Meshes;
	UPROPERTY(Transient) TMap<FName, TObjectPtr<UAnimSequence>> Clips;
	TArray<FDrop> Drops;
	TArray<FTransform> DropXf;
	TArray<float> DropData;
	TArray<float> FloorGrid;
	TMap<TWeakObjectPtr<APawn>, float> PrevPawnZ;
	int32 FloorCells = 20;
	FBox HomeBox;
	float BodyLength = 30.f;   // cm, from the mesh
	float ClipScale = 0.1f;    // FishLength / ClipBodyLength
	float MaxTopZSeen = -1e9f, MinFloorClearanceSeen = 1e9f, AvgTickMs = 0.f;
	double TickMsAcc = 0.0; int32 TickMsN = 0; float TickMsWin = 0.f;
	FRandomStream Rng;
};
