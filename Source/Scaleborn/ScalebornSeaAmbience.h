#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Subsystems/WorldSubsystem.h"
#include "ScalebornSeaAmbience.generated.h"

class USoundBase;
class USoundAttenuation;
class UAudioComponent;

/** One looping sea sound placed in the world. */
USTRUCT(BlueprintType)
struct FScalebornSeaEmitter
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea")
	TObjectPtr<USoundBase> Sound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea")
	TObjectPtr<USoundAttenuation> Attenuation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea")
	float Volume = 1.f;

	/** Multiplies the MetaSound's "Secs per Cycle" input (1 = the pack's tuning); 0 leaves it alone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea")
	float CycleScale = 0.f;
};

/**
 * The sea sounds for one map. The subsystem looks for /Game/Scaleborn/Audio/DA_SeaAmbience_<MapName> when a game
 * world begins play, so adding ambience to a map needs no edit to the map itself (setup_sea_sounds.py writes it).
 */
UCLASS(BlueprintType)
class SCALEBORN_API UScalebornSeaAmbience : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea")
	TArray<FScalebornSeaEmitter> Emitters;

	/** Default "Secs per Cycle" of the pack's wave sounds, used with CycleScale. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea")
	float BaseSecsPerCycle = 8.f;
};

/** Spawns a map's sea ambience (looping, attenuated, virtualised when out of earshot) at the start of play. */
UCLASS()
class SCALEBORN_API UScalebornSeaAmbienceSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** The sea ambience of the world the context object lives in (null outside game worlds). */
	UFUNCTION(BlueprintCallable, Category = "Sea", meta = (WorldContext = "WorldContext"))
	static UScalebornSeaAmbienceSubsystem* GetSeaAmbience(const UObject* WorldContext);

	UFUNCTION(BlueprintCallable, Category = "Sea")
	int32 GetNumSeaSounds() const { return Sounds.Num(); }

	/** How many of the spawned sea sounds are currently playing (not virtualised or culled). */
	UFUNCTION(BlueprintCallable, Category = "Sea")
	int32 GetNumPlaying() const;

	UFUNCTION(BlueprintCallable, Category = "Sea")
	TArray<UAudioComponent*> GetSeaSounds() const;

private:
	UPROPERTY()
	TArray<TObjectPtr<UAudioComponent>> Sounds;
};
