#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ScalebornSmoking.h"
#include "ScalebornNpcSmokingComponent.generated.h"

class USkeletalMesh;
class USkeletalMeshComponent;
enum class EVisibilityBasedAnimTickOption : uint8;

UCLASS(ClassGroup = (Scaleborn))
class UScalebornNpcSmokingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	void Update(float DeltaSeconds, bool bIdle);
	void Stop();
	bool IsSmoking() const { return Stage != ScalebornSmoking::EStage::None; }

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Population")
	FName GetAmbientSmokingAnimation() const;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	using EStage = ScalebornSmoking::EStage;
	void Start();
	void Next(EStage NextStage);
	bool PrepareRig(const USkeletalMesh& Mesh);
	void ApplyPose();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> Clips;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Joint;

	TWeakObjectPtr<USkeletalMeshComponent> ActiveMesh;
	TWeakObjectPtr<const USkeletalMesh> CheckedMesh;
	TArray<FTransform> SourceRest, TargetRest;
	TArray<int32> SourceForTarget, SourceBones;
	FQuat RigAlignment = FQuat::Identity;
	int32 Hips = INDEX_NONE;
	int32 Head = INDEX_NONE;
	int32 UpperArm = INDEX_NONE;
	int32 Forearm = INDEX_NONE;
	int32 Hand = INDEX_NONE;
	int32 IndexFinger = INDEX_NONE;
	int32 MiddleFinger = INDEX_NONE;
	int32 DonorHips = INDEX_NONE;
	FDelegateHandle PoseHandle;
	EVisibilityBasedAnimTickOption IdleTickOption{};
	double NextSmokeAt = -1.;
	float Elapsed = 0.f;
	float PreviousTime = 0.f;
	float HoldTime = 0.f;
	FVector MouthWorld = FVector::ZeroVector;
	EStage Stage = EStage::None;
	EStage PreviousStage = EStage::None;
	bool bMannequin = false;
	bool bHasRig = false;
	bool bCuePlayed = false;
};
