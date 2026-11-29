#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "ScalebornFishAnimInstance.generated.h"

class UAnimSequence;

/**
 * Plays one clip at a time with a cross-fade from the previous one, with no Anim Blueprint. The owner
 * (AScalebornFishGroup) owns the clock: it sets each clip's time every frame (and extracts root motion from the
 * same range itself), so this instance only samples and blends. On root-motion clips the root bone is held at its
 * reference pose (the owner moves the fish).
 */
UCLASS(Transient, NotBlueprintable)
class SCALEBORN_API UScalebornFishAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** Switch to Clip (cross-fading over BlendTime seconds) or just update its time if it is already current. */
	void SetClip(UAnimSequence* Clip, float Time, float BlendTime, bool bLockRoot);
	void SetTime(float Time) { CurTime = Time; }
	/** Advance the fade-out clip and the blend; called by the owner each frame. */
	void TickBlend(float DeltaTime);
	UAnimSequence* GetClip() const { return Cur; }

	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Cur;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Prev;
	float CurTime = 0.f;
	float PrevTime = 0.f;
	float Alpha = 1.f;          // weight of Cur
	float BlendSpeed = 5.f;
	bool bLockRootCur = false;
	bool bLockRootPrev = false;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
};

struct FScalebornFishAnimProxy : public FAnimInstanceProxy
{
	FScalebornFishAnimProxy() = default;
	explicit FScalebornFishAnimProxy(UAnimInstance* Inst) : FAnimInstanceProxy(Inst) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	UAnimSequence* Cur = nullptr;
	UAnimSequence* Prev = nullptr;
	float CurTime = 0.f;
	float PrevTime = 0.f;
	float Alpha = 1.f;
	bool bLockRootCur = false;
	bool bLockRootPrev = false;
};
