#pragma once

#include "Engine/DataAsset.h"
#include "Subsystems/WorldSubsystem.h"
#include "ScalebornGroundMotion.generated.h"

class ACharacter;
class UAnimInstance;
class UAnimSequence;
class UBlendSpace;

USTRUCT(BlueprintType)
struct FScalebornFootContactTrack
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	FName Bone;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	FName Curve;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	FName PlantMarker;

	// Uniformly sampled contacts, including the closing sample at the loop seam.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	TArray<float> Samples;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	TArray<float> PlantTimes;
};

USTRUCT(BlueprintType)
struct FScalebornGroundClip
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	TSoftObjectPtr<UAnimSequence> Sequence;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	FSoftObjectPath Skeleton;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	FString Fingerprint;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	FName Profile;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	FVector Direction = FVector::ForwardVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	float Duration = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	float AuthoredSpeed = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	float Stride = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	float Confidence = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	bool bSourceRootMotion = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	TArray<FScalebornFootContactTrack> Contacts;
};

USTRUCT(BlueprintType)
struct FScalebornGroundStopCurve
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	TSoftObjectPtr<UAnimSequence> Sequence;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	TSoftObjectPtr<UAnimSequence> InPlaceSequence;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	float SampleSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	TArray<float> DistanceSamples;

	float TimeAtDistance(float Distance) const;
};

UCLASS(BlueprintType)
class UScalebornGroundMotionLibrary : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	int32 SchemaVersion = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	TArray<FScalebornGroundClip> Clips;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	TArray<FScalebornGroundStopCurve> GroundStops;
};

UCLASS()
class UScalebornGroundMotion : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	const FScalebornGroundClip* FindClip(const UAnimSequence& Sequence);
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
	bool RegisterBladePreviewAliases(TConstArrayView<UAnimSequence*> Originals, TConstArrayView<UAnimSequence*> Previews,
		const FString& PreviewRoot);
	bool ClearBladePreviewAliases();
#endif
	const FScalebornGroundStopCurve* FindGroundStop(const UAnimSequence& Sequence);
	void SelectTemplateBlendSpace(UAnimInstance& Animation, bool bDragon, bool bGrounded);
	static bool IsRiderCorrectionEnabled();
	static bool IsDragonCorrectionEnabled();
	static bool IsDragonSpeedCalibrationEnabled();
	static bool IsRifleStopCalibrationEnabled();
	static float GroundSpeed(const ACharacter& Character);
	static float CorrectRate(float Legacy, float Previous, float Speed, float AuthoredSpeed, float DeltaTime);
	static float TransferPhase(const FScalebornGroundClip& From, const FScalebornGroundClip& To, float Position,
		float Fallback, bool* bMatchedMarkers = nullptr);

private:
	void LoadLibrary();
	UPROPERTY(Transient)
	TObjectPtr<UScalebornGroundMotionLibrary> Library;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBlendSpace>> OriginalBlendSpaces;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBlendSpace>> CalibratedBlendSpaces;
	bool bSearchedBlendSpace[2] = {};
	bool bReportedBlendSpace[2] = {};
	TMap<FSoftObjectPath, int32> ClipIndices;
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
	TMap<FSoftObjectPath, FScalebornGroundClip> BladePreviewAliases;
#endif
	TSet<FSoftObjectPath> MissingClips;
	bool bSearched = false;
};
