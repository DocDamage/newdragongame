#pragma once

#include "CoreMinimal.h"
#include "ScalebornGroundFootLock.h"
#include "Components/ActorComponent.h"
#include "Engine/DataAsset.h"
#include "ScalebornCapeFlourish.h"
#include "ScalebornRiderAnimationComponent.generated.h"

class ACharacter;
class AController;
class APawn;
class UAnimMontage;
class UAnimSequence;
class USkeletalMeshComponent;
class UStaticMesh;

DECLARE_DELEGATE_OneParam(FScalebornRideFinished, bool);

struct FScalebornDismountMomentum
{
	FVector ReleaseVelocity;
	FVector FallVelocity;
};

USTRUCT(BlueprintType)
struct FScalebornPairedScene
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Paired Scene")
	FName AttackerClip;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Paired Scene")
	FName VictimClip;

	/** Victim position in the attacker's initial actor space (centimeters). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Paired Scene")
	FVector VictimOffset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Paired Scene")
	float VictimYaw = 0.f;

	/** Horizontal capsule travel, sampled at 30 Hz in the initial attacker frame. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Paired Scene")
	TArray<FVector> AttackerTravel;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Paired Scene")
	TArray<FVector> VictimTravel;
};

UCLASS(BlueprintType)
class SCALEBORN_API UScalebornRiderAnimationLibrary : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rider Animation")
	TMap<FName, TSoftObjectPtr<UAnimSequence>> Clips;

	UPROPERTY(EditAnywhere, Category = "Rider Animation")
	TMap<FName, FScalebornPairedScene> PairedScenes;

	/** Rider capsule transform relative to the dragon's animated saddle bone. */
	UPROPERTY(EditAnywhere, Category = "Rider Animation|Mount")
	FTransform SaddleTransform;
};

/** Adds rider-specific poses and actions to the template's locomotion graph. */
UCLASS(ClassGroup = (Scaleborn), meta = (BlueprintSpawnableComponent))
class SCALEBORN_API UScalebornRiderAnimationComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UScalebornRiderAnimationComponent();

	UPROPERTY(EditAnywhere, Category = "Rider Animation")
	TSoftObjectPtr<UScalebornRiderAnimationLibrary> Library;

	UPROPERTY(EditAnywhere, Category = "Rider Animation")
	TSoftObjectPtr<UScalebornRiderAnimationLibrary> FabLibrary;

	UPROPERTY(EditAnywhere, Category = "Rider Animation")
	TSoftObjectPtr<UScalebornRiderAnimationLibrary> ParagonLibrary;

	UPROPERTY(EditAnywhere, Category = "Rider Animation")
	TSoftObjectPtr<UScalebornRiderAnimationLibrary> WeaponLibrary;
	UPROPERTY(EditDefaultsOnly, Category = "Scarlett|Animation")
	TSoftObjectPtr<UScalebornRiderAnimationLibrary> DualWieldLibrary;

	UPROPERTY(EditAnywhere, Category = "Scarlett|Animation")
	TSoftObjectPtr<UScalebornRiderAnimationLibrary> AcrobaticsLibrary;

	UPROPERTY(EditAnywhere, Category = "Scarlett|Animation")
	TSoftObjectPtr<UScalebornRiderAnimationLibrary> MixamoLibrary;

	UPROPERTY(EditAnywhere, Category = "Scarlett|Animation")
	TSoftObjectPtr<UScalebornRiderAnimationLibrary> TraversalLibrary;

	UPROPERTY(EditAnywhere, Category = "Rider Animation|Mount")
	FName SaddleBone = TEXT("DEF-chest");

	/** Pommel hand targets in the fitted rider's seated capsule space, in centimeters. */
	UPROPERTY(EditAnywhere, Category = "Rider Animation|Mount")
	FVector SaddleGripCenter = FVector(94.0, 0.0, 59.0);

	UPROPERTY(EditAnywhere, Category = "Rider Animation|Mount")
	TSoftObjectPtr<UStaticMesh> SaddleMesh;

	UFUNCTION(BlueprintPure, Category = "Rider Animation")
	TArray<FName> GetRiderAnimationIds() const;

	/** Play a named clip on the hidden driver mesh so the outfit and cape follow it. */
	UFUNCTION(BlueprintCallable, Category = "Rider Animation")
	UAnimSequence* GetSpearPropClip(FName ClipId) const;
	bool PlayRiderAnimation(FName ClipId, bool bLoop = false, float PlayRate = 1.f, bool bKeepCycle = false, bool bDisableRootMotion = false, float BlendIn = -1.f);
	void RegisterExecutionAnimation(FName Id, TSoftObjectPtr<UAnimSequence> Clip);

	UFUNCTION(BlueprintCallable, Category = "Rider Animation")
	void StopRiderAnimation();

	bool TryBlendToLocomotion(float MinNormalizedTime);
	bool PlayCombatAnimation(FName ClipId, float PlayRate, bool bHoldUntilEnd = false, bool bDisableRootMotion = false);

	UFUNCTION(BlueprintPure, Category = "Rider Animation")
	FName GetActiveRiderAnimation() const { return ActiveClip; }

	UFUNCTION(BlueprintPure, Category = "Rider Animation")
	bool IsSeated() const { return bSeated; }

	UFUNCTION(BlueprintPure, Category = "Rider Animation")
	bool IsRideTransitionActive() const { return RidePhase != ERidePhase::None || CatchBlendRemaining > 0.f; }

	void PlayTakeoffBrace(float Duration);
	bool BeginMount(ACharacter& Dragon, FScalebornRideFinished OnFinished);
	bool BeginDismount(FScalebornRideFinished OnFinished, bool bNeckSlide = false);
	void InterruptRideForDefeat();
	void ResetAfterDefeat();
	bool ReleaseFromSaddle();
	bool TryGetSaddleTransform(const ACharacter& Dragon, FTransform& Transform) const;
	bool CatchSaddle(ACharacter& Dragon);
	bool BeginAerialTrick(const FVector& Axis, float Duration);
	bool BeginAerialFlourish();
	bool PlayLandingBrace();
	void EndAerialTrick();
	void PlayAerialLanding(bool bHard);
	TOptional<FScalebornDismountMomentum> ConsumeDismountMomentum();
	/** The mount / dismount under way is on the dragon's left side (false: right, or the mid-air jump). */
	bool IsRideClipOnLeft() const;
	/** The dismount under way is the jump off in mid-air. */
	bool IsAirDismount() const;
	bool IsPlayingFallLoop() const;
	bool IsPlayingGroundLanding() const { return !GroundLandingClip.IsNone() && ActiveClip == GroundLandingClip; }
	void PlaySoftLanding(FName Override = NAME_None);
	float GetClipLength(FName ClipId) const;
	UAnimSequence* GetPairedAnimation(FName ClipId) const;
	const FScalebornPairedScene* FindPairedScene(FName Id) const;
	float GetActiveMontageLength() const;
	void UpdateGroundLoopRate(FName OwnerClip, float DeltaSeconds);
	bool PlayGroundStop(FName Clip, float BrakingDistance);
	void UpdateGroundStopRate(FName Clip, float RemainingDistance, float GroundSpeed, float DeltaSeconds);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

private:
	enum class ERidePhase : uint8 { None, Approach, Mounting, Dismounting };

	bool SeatOnDragon(ACharacter& Dragon);
	void AttachFittedSaddle(ACharacter& Dragon) const;
	void LeaveSaddle(bool bKeepAnimation = false);
	void TickRideTransition(float DeltaTime);
	void FinishRideTransition(bool bSuccess);
	void TickAerialTrick(float DeltaTime);
	bool StartAerialTrick(const FVector& Axis, float Duration, FName PoseClip, bool bReplacePose = false);
	void SampleDismountPose(float DeltaTime);
	bool ContinueDismountBackflip(float Duration, const FQuat& ReleaseBasis, FName RecoveryClip);
	void TickSaddleCatch(float DeltaTime);
	void ApplyAerialPose();
	FTransform GetSaddleWorldTransform(const ACharacter& Dragon) const;
	FVector GetRideClipRoot(const ACharacter& Dragon, const UAnimSequence& Clip, float Time) const;
	bool FindRideGround(const ACharacter& Dragon, FVector Root, FVector& CapsuleLocation, double MaxDrop = 235.0) const;
	FName GetAutomaticClip(float DeltaTime);
	FName GetMountedPose(FName Loop, FName Start, float DeltaTime);
	bool PlayClip(FName ClipId, bool bLoop, float PlayRate, bool bCombatBlend = false, bool bHoldUntilEnd = false, float BlendInOverride = -1.f,
		bool bKeepCycle = false, bool bDisableRootMotion = false, float InitialPosition = 0.f, UAnimSequence* PoseOverride = nullptr);
	UAnimSequence* ResolveClip(FName ClipId) const;
	USkeletalMeshComponent* GetDriver() const;

	UPROPERTY(Transient)
	TObjectPtr<UScalebornRiderAnimationLibrary> LoadedLibrary;

	UPROPERTY(Transient)
	TObjectPtr<UScalebornRiderAnimationLibrary> PairedLibrary;

	UPROPERTY(Transient)
	TMap<FName, TSoftObjectPtr<UAnimSequence>> CatalogClips;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> ActiveMontage;
	TWeakObjectPtr<UAnimMontage> GroundPoseOwner;
	TWeakObjectPtr<UAnimMontage> GroundStopOwner;
	FScalebornGroundFootLock GroundFootLock;
	float RequestedGroundRate = 1.f;
	float AppliedGroundRate = 1.f;
	bool bCanCorrectGroundRate = false;

	TWeakObjectPtr<ACharacter> Mount;
	FScalebornRideFinished OnRideFinished;
	ERidePhase RidePhase = ERidePhase::None;
	FName RideClip;
	FVector RideGroundSpot = FVector::ZeroVector;
	float RideElapsed = 0.f;
	float RideHeightCorrection = 0.f;
	bool bGroundDismount = false;
	bool bWaterMount = false;
	bool bHardAerialLanding = false;
	/** Jumped off the dragon in the air: somersault, then the poised arms-spread descent and a hero landing. */
	bool bStylishDescent = false;
	/** World time until which a landing still counts as the end of that descent (landing recovery runs a tick late). */
	double StylishLandingUntil = -1.0;
	/** The cape's part of the air dismount: whip in the flip, swirl on the way down, flare on the hero landing. */
	FScalebornCapeFlourish CapeFlourish;
	float CatchBlendRemaining = 0.f;
	float CatchPosePhase = 0.f;
	double CatchSide = 1.0;
	FTransform CatchStart;
	FDelegateHandle AerialPoseHandle;
	TOptional<FTransform> TrickMeshTransform;
	FVector TrickAxis = FVector::ZeroVector;
	FVector TrickPivot = FVector::ZeroVector;
	float TrickElapsed = 0.f;
	float TrickDuration = 0.f;
	FName TrickClip;
	struct FDismountPoseSample
	{
		FVector Pelvis = FVector::ZeroVector;
		FVector PelvisVelocity = FVector::ZeroVector;
		double Pitch = 0.0;
		double PitchRate = 0.0;
	};
	TOptional<FDismountPoseSample> DismountSample;
	TOptional<FScalebornDismountMomentum> DismountMomentum;
	TArray<FTransform> DismountEntryPose;
	FQuat DismountReleaseBasis = FQuat::Identity;
	double DismountPitch = 0.0;
	FName ActiveClip;
	float LastHeading = 0.f;
	float TurnRate = 0.f;
	float MountedIdleTime = 0.f;
	float MountedPoseTime = 0.f;
	FName MountedPoseLoop;
	FName AutomaticEntryClip;
	FName GroundLandingClip;
	FName GroundJumpClip;
	bool bWasOnGround = false;
	float PendingGroundJumpTime = 0.f;
	bool bSeated = false;
	bool bWasCollisionEnabled = true;
	bool bManualClip = false;
};
