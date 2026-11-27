#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DataAsset.h"
#include "ScalebornRiderAnimationComponent.generated.h"

class ACharacter;
class AController;
class APawn;
class UAnimMontage;
class UAnimSequence;
class USkeletalMeshComponent;

DECLARE_DELEGATE_OneParam(FScalebornRideFinished, bool);

UCLASS(BlueprintType)
class SCALEBORN_API UScalebornRiderAnimationLibrary : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rider Animation")
	TMap<FName, TSoftObjectPtr<UAnimSequence>> Clips;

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
	TSoftObjectPtr<UScalebornRiderAnimationLibrary> WeaponLibrary;

	UPROPERTY(EditAnywhere, Category = "Rider Animation|Mount")
	FName SaddleBone = TEXT("DEF-chest");

	UFUNCTION(BlueprintPure, Category = "Rider Animation")
	TArray<FName> GetRiderAnimationIds() const;

	/** Play a named clip on the hidden driver mesh so the outfit and cape follow it. */
	UFUNCTION(BlueprintCallable, Category = "Rider Animation")
	bool PlayRiderAnimation(FName ClipId, bool bLoop = false, float PlayRate = 1.f);

	UFUNCTION(BlueprintCallable, Category = "Rider Animation")
	void StopRiderAnimation();

	bool TryBlendToLocomotion(float MinNormalizedTime);
	bool PlayCombatAnimation(FName ClipId, float PlayRate, bool bHoldUntilEnd = false);

	UFUNCTION(BlueprintPure, Category = "Rider Animation")
	FName GetActiveRiderAnimation() const { return ActiveClip; }

	UFUNCTION(BlueprintPure, Category = "Rider Animation")
	bool IsSeated() const { return bSeated; }

	UFUNCTION(BlueprintPure, Category = "Rider Animation")
	bool IsRideTransitionActive() const { return RidePhase != ERidePhase::None; }

	bool BeginMount(ACharacter& Dragon, FScalebornRideFinished OnFinished);
	bool BeginDismount(FScalebornRideFinished OnFinished);
	bool IsPlayingFallLoop() const;
	void PlaySoftLanding();
	float GetClipLength(FName ClipId) const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

private:
	enum class ERidePhase : uint8 { None, Approach, Mounting, Dismounting };

	bool SeatOnDragon(ACharacter& Dragon);
	void LeaveSaddle(bool bKeepAnimation = false);
	void TickRideTransition(float DeltaTime);
	void FinishRideTransition(bool bSuccess);
	FTransform GetSaddleWorldTransform(const ACharacter& Dragon) const;
	FVector GetRideClipRoot(const ACharacter& Dragon, const UAnimSequence& Clip, float Time) const;
	bool FindRideGround(const ACharacter& Dragon, FVector Root, FVector& CapsuleLocation) const;
	FName GetAutomaticClip(float DeltaTime);
	bool PlayClip(FName ClipId, bool bLoop, float PlayRate, bool bCombatBlend = false, bool bHoldUntilEnd = false);
	UAnimSequence* ResolveClip(FName ClipId) const;
	USkeletalMeshComponent* GetDriver() const;

	UPROPERTY(Transient)
	TObjectPtr<UScalebornRiderAnimationLibrary> LoadedLibrary;

	UPROPERTY(Transient)
	TMap<FName, TSoftObjectPtr<UAnimSequence>> CatalogClips;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> ActiveMontage;

	TWeakObjectPtr<ACharacter> Mount;
	FScalebornRideFinished OnRideFinished;
	ERidePhase RidePhase = ERidePhase::None;
	FName RideClip;
	FVector RideGroundSpot = FVector::ZeroVector;
	float RideElapsed = 0.f;
	float RideHeightCorrection = 0.f;
	bool bGroundDismount = false;
	bool bWaterMount = false;
	FName ActiveClip;
	float LastHeading = 0.f;
	float TurnRate = 0.f;
	bool bSeated = false;
	bool bWasCollisionEnabled = true;
	bool bManualClip = false;
};
