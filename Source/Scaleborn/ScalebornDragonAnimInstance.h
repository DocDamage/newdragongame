#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "ScalebornDragonAnimInstance.generated.h"

class UAnimSequence;

/**
 * Native parent of the pack's ABP_Dragon_Locomotion (reparented by Scripts/hook_dragon_abp.py). The pack's graph runs
 * unchanged (locomotion, flight, its DefaultSlot for the clips the flight and action components play); on top of the
 * graph's result this adds, every frame:
 *  - breathing: the additive AS_SB_Dragon_Add_Breathe, looping, at BreatheAlpha
 *  - flinch: the additive AS_SB_Dragon_Add_Flinch, one shot per TriggerFlinch()
 *  - wing fold: the wings blended toward their folded-on-the-back pose (AS_Dragon_Fly_WingsFolded) at WingFoldAlpha
 *  - head aim: neck and head turned (spread down the neck) toward LookYaw / LookPitch at LookAlpha
 * UScalebornDragonActionComponent drives all four.
 */
UCLASS(Transient, Blueprintable)
class SCALEBORN_API UScalebornDragonAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** Weight of the breathing layer (0 off). */
	UPROPERTY(Transient, BlueprintReadWrite, Category = "Scaleborn|Layers") float BreatheAlpha = 1.f;
	/** How far the wings are drawn in toward the folded pose (0 = whatever plays, 1 = folded on the back). */
	UPROPERTY(Transient, BlueprintReadWrite, Category = "Scaleborn|Layers") float WingFoldAlpha = 0.f;
	/** Head aim relative to the body (degrees, + right / + up) and its weight. */
	UPROPERTY(Transient, BlueprintReadWrite, Category = "Scaleborn|Layers") float LookYaw = 0.f;
	UPROPERTY(Transient, BlueprintReadWrite, Category = "Scaleborn|Layers") float LookPitch = 0.f;
	UPROPERTY(Transient, BlueprintReadWrite, Category = "Scaleborn|Layers") float LookAlpha = 0.f;

	/** A light hit: plays the flinch layer once (strength 0..1 scales it). */
	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Layers")
	void TriggerFlinch(float Strength = 1.f);

	UPROPERTY(EditAnywhere, Category = "Scaleborn|Layers") TSoftObjectPtr<UAnimSequence> BreatheLayer;
	UPROPERTY(EditAnywhere, Category = "Scaleborn|Layers") TSoftObjectPtr<UAnimSequence> FlinchLayer;
	UPROPERTY(EditAnywhere, Category = "Scaleborn|Layers") TSoftObjectPtr<UAnimSequence> WingFoldPose;

	UScalebornDragonAnimInstance();

protected:
	virtual void NativeInitializeAnimation() override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	friend struct FScalebornDragonAnimProxy;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> BreatheSeq;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> FlinchSeq;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> FoldSeq;
	int32 FlinchSerial = 0;
	float FlinchStrength = 1.f;
};

/** Runs the anim graph, then applies the layers above to its output pose (on the animation worker thread). */
USTRUCT()
struct SCALEBORN_API FScalebornDragonAnimProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FScalebornDragonAnimProxy() = default;
	explicit FScalebornDragonAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

protected:
	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual void Update(float DeltaSeconds) override;
	virtual bool Evaluate_WithRoot(FPoseContext& Output, FAnimNode_Base* InRootNode) override;

private:
	void ApplyAdditive(FPoseContext& Output, const UAnimSequence* Seq, float Time, float Weight) const;
	void ApplyWingFold(FPoseContext& Output) const;
	void ApplyLook(FPoseContext& Output) const;

	TObjectPtr<UAnimSequence> Breathe = nullptr;
	TObjectPtr<UAnimSequence> Flinch = nullptr;
	TObjectPtr<UAnimSequence> Fold = nullptr;
	float BreatheAlpha = 0.f;
	float FoldAlpha = 0.f;
	float LookYaw = 0.f;
	float LookPitch = 0.f;
	float LookAlpha = 0.f;
	float BreatheTime = 0.f;
	float FlinchTime = -1.f;
	float FlinchWeight = 0.f;
	int32 SeenFlinch = 0;
};
