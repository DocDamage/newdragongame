#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Subsystems/WorldSubsystem.h"
#include "ScalebornSnow.generated.h"

class UDecalComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UMaterialParameterCollection;
class UNiagaraComponent;
class UNiagaraSystem;
class UPhysicalMaterial;
class UStaticMesh;

/**
 * Where the snow lies. The south/south-east of the Southeast Coast is snowed over; the edge is a noisy band so grass
 * shows through it. The parameters live in MPC_SB_Snow so the materials and gameplay (tracks, sliding) agree.
 */
UCLASS()
class SCALEBORN_API UScalebornSnowLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** 0 = no snow, 1 = full snow cover at this world location. */
	UFUNCTION(BlueprintPure, Category = "Scaleborn|Snow", meta = (WorldContext = "WorldContext"))
	static float GetSnowAmount(const UObject* WorldContext, FVector Location);
	static void ApplyWorldLayout(UWorld& World);

	/** The physical material the snowed terrain reports (the slide only accepts it where GetSnowAmount is high). */
	static UPhysicalMaterial* GetSnowPhysMaterial();
};

/** Footprints (and slide grooves) in snow for an on-foot character. */
UCLASS(ClassGroup = (Scaleborn), meta = (BlueprintSpawnableComponent))
class SCALEBORN_API UScalebornSnowTracksComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UScalebornSnowTracksComponent();

	UFUNCTION(BlueprintPure, Category = "Snow")
	int32 GetTrackCount() const { return Tracks.Num(); }

	/** Stamps a print by hand (Kind 0 = left boot, 1 = right boot, 2 = slide groove); for tests and reviews. */
	UFUNCTION(BlueprintCallable, Category = "Snow")
	void StampAt(FVector At, FVector Forward, int32 Kind) { Stamp(At, Forward.GetSafeNormal2D(), Kind); }

	UPROPERTY(EditAnywhere, Category = "Snow")
	int32 MaxTracks = 400;

	/** Seconds a print stays before fading out over FadeTime. */
	UPROPERTY(EditAnywhere, Category = "Snow")
	float TrackLife = 90.f;

	UPROPERTY(EditAnywhere, Category = "Snow")
	float FadeTime = 25.f;

	/** Print half size: X = depth, Y = width, Z = length (cm). */
	UPROPERTY(EditAnywhere, Category = "Snow")
	FVector FootprintSize = FVector(18.f, 7.5f, 15.f);

	UPROPERTY(EditAnywhere, Category = "Snow")
	FVector GrooveSize = FVector(30.f, 26.f, 34.f);

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	struct FFoot
	{
		FName Bone;
		FVector Last = FVector::ZeroVector;
		bool bLifted = true;
		bool bValid = false;
	};

	void TickFoot(FFoot& Foot, int32 Side, float DeltaTime, const FVector& Forward);
	void Stamp(const FVector& At, const FVector& Forward, int32 Kind);

	FFoot Feet[2];
	FVector LastGroove = FVector::ZeroVector;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials; // left, right, groove

	UPROPERTY(Transient)
	TArray<TObjectPtr<UDecalComponent>> Tracks;
};

/** Snows over the Southeast Coast at runtime (no level edits) and gives the player snow tracks and snowfall. */
UCLASS()
class SCALEBORN_API UScalebornSnowSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** Number of meshes that got a snow layer / cap (for tests). */
	UFUNCTION(BlueprintPure, Category = "Scaleborn|Snow")
	int32 GetSnowedMeshCount() const { return SnowedMeshes; }

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Snow")
	bool IsTerrainSnowed() const { return bTerrainSnowed; }

private:
	void SnowLevelActors();
	void UpdateSnowfall(APawn* Pawn);

	double NextScan = 0.0;
	int32 SnowedMeshes = 0;
	bool bTerrainSnowed = false;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> Snowfall;
};
