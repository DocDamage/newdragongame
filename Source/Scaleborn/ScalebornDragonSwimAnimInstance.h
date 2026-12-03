#pragma once

#include "CoreMinimal.h"
#include "ScalebornDragonAnimInstance.h"
#include "ScalebornDragonSwimAnimInstance.generated.h"

class UScalebornFlightAnimComponent;

/**
 * Swimming on top of UScalebornDragonAnimInstance's layers (ABP_Dragon_Locomotion is reparented to this class by
 * Scripts/hook_dragon_swim_abp.py; everything the parent does still runs). While SwimAlpha > 0 it adds, procedurally:
 *  - a travelling S-wave from the chest down to the tail tip, growing with speed (a crocodile's tail stroke), plus a
 *    C-bend into turns; the neck counter-turns so the head keeps looking where it is going
 *  - legs: at low speed and in turns all four paddle in a diagonal rhythm; at speed they tuck back along the body
 *  - wings folded tight on the back
 * UScalebornDragonSwimComponent feeds the inputs every frame.
 */
UCLASS(Transient, Blueprintable)
class SCALEBORN_API UScalebornDragonSwimAnimInstance : public UScalebornDragonAnimInstance
{
	GENERATED_BODY()

public:
	/** 0 = not swimming (layer off) .. 1 = swimming. */
	UPROPERTY(Transient, BlueprintReadWrite, Category = "Scaleborn|Swim") float SwimAlpha = 0.f;
	/** Speed as a fraction of the current top swim speed (surface or underwater). */
	UPROPERTY(Transient, BlueprintReadWrite, Category = "Scaleborn|Swim") float SwimSpeed01 = 0.f;
	/** Turn rate, degrees per second (+ = turning right). */
	UPROPERTY(Transient, BlueprintReadWrite, Category = "Scaleborn|Swim") float SwimTurnRate = 0.f;
	/** Extra nose pitch (degrees, + up) so the body follows its swim path when gliding down or up. */
	UPROPERTY(Transient, BlueprintReadWrite, Category = "Scaleborn|Swim") float SwimPitch = 0.f;
	/** 1 while underwater (a fuller stroke: the whole body is in the water). */
	UPROPERTY(Transient, BlueprintReadWrite, Category = "Scaleborn|Swim") float SwimUnderwater = 0.f;

	// --- tuning
	/** Body wave: strokes per second from idle to top speed. */
	UPROPERTY(EditAnywhere, Category = "Scaleborn|Swim") FVector2D WaveFrequency = FVector2D(0.35f, 1.15f);
	/** Body wave: bend per tail bone at the tail tip at top speed (degrees); the front of the body moves much less. */
	UPROPERTY(EditAnywhere, Category = "Scaleborn|Swim") float TailBendDeg = 9.f;
	/** How much of the wave is left when floating still (0..1). */
	UPROPERTY(EditAnywhere, Category = "Scaleborn|Swim") float IdleWave = 0.18f;
	/** Bend into turns: degrees per bone per 90 deg/s of turn. */
	UPROPERTY(EditAnywhere, Category = "Scaleborn|Swim") float TurnBendDeg = 3.5f;
	/** Leg strokes per second (slow .. fast paddle). */
	UPROPERTY(EditAnywhere, Category = "Scaleborn|Swim") FVector2D PaddleFrequency = FVector2D(0.55f, 1.0f);
	/** Speed fraction where the legs go from paddling to tucked. */
	UPROPERTY(EditAnywhere, Category = "Scaleborn|Swim") FVector2D TuckSpeed = FVector2D(0.35f, 0.7f);
	/** Leg swing / tuck angles (degrees). */
	UPROPERTY(EditAnywhere, Category = "Scaleborn|Swim") float PaddleSwingDeg = 32.f;
	UPROPERTY(EditAnywhere, Category = "Scaleborn|Swim") float HindTuckDeg = 62.f;
	UPROPERTY(EditAnywhere, Category = "Scaleborn|Swim") float FrontTuckDeg = 55.f;
	/** Direction fixes (±1) for the rig's axes; set from the review. */
	UPROPERTY(EditAnywhere, Category = "Scaleborn|Swim") float TurnBendSign = -1.f;   // bends into the turn (head and tail toward its inside)
	UPROPERTY(EditAnywhere, Category = "Scaleborn|Swim") float LegSwingSign = 1.f;
	UPROPERTY(EditAnywhere, Category = "Scaleborn|Swim") float KneeSign = -1.f;    // this rig: folding a knee or elbow swings the lower limb toward the tail
	UPROPERTY(EditAnywhere, Category = "Scaleborn|Swim") float ElbowSign = -1.f;

protected:
	virtual void NativeInitializeAnimation() override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	friend struct FScalebornDragonSwimAnimProxy;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> SwimFoldSeq;
};

USTRUCT()
struct SCALEBORN_API FScalebornDragonSwimAnimProxy : public FScalebornDragonAnimProxy
{
	GENERATED_BODY()

	FScalebornDragonSwimAnimProxy() = default;
	explicit FScalebornDragonSwimAnimProxy(UAnimInstance* Instance) : FScalebornDragonAnimProxy(Instance) {}

protected:
	virtual void Initialize(UAnimInstance* InAnimInstance) override;
	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual void Update(float DeltaSeconds) override;
	virtual bool Evaluate_WithRoot(FPoseContext& Output, FAnimNode_Base* InRootNode) override;

private:
	struct FSwimLegInputs
	{
		float Alpha = 0.f;
		float Speed01 = 0.f;
		float TurnRate = 0.f;
	};

	void ApplySwimBody(FPoseContext& Output) const;
	void ApplySwimLegs(FPoseContext& Output, const FSwimLegInputs& Inputs) const;
	void UpdateShoreLegInputs(const UScalebornDragonSwimAnimInstance& Anim, const UScalebornFlightAnimComponent* Flight,
		bool bAuthoredTransition);

	FSwimLegInputs LegInputs;
	FSwimLegInputs ShoreEntryLegInputs;
	uint64 LastSurfaceSwimFrame = 0;
	uint32 ShoreLegGeneration = 0;

	TObjectPtr<UAnimSequence> FoldPose = nullptr;
	float Alpha = 0.f;
	float TransitionAlpha = 0.f;
	float Speed01 = 0.f;
	float TurnRate = 0.f;
	float Underwater = 0.f;
	float Pitch = 0.f;
	float WavePhase = 0.f;
	float LegPhase = 0.f;
	// tuning copies
	FVector2D WaveFreq = FVector2D(0.35f, 1.15f);
	FVector2D PaddleFreq = FVector2D(0.55f, 1.f);
	FVector2D Tuck = FVector2D(0.35f, 0.7f);
	float TailBend = 9.f, Idle = 0.18f, TurnBend = 3.5f, Swing = 32.f, HindTuck = 62.f, FrontTuck = 55.f;
	float TurnSign = -1.f, SwingSign = 1.f, KneeSgn = -1.f, ElbowSgn = -1.f;
};
