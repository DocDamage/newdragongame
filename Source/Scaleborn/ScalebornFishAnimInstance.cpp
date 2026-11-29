#include "ScalebornFishAnimInstance.h"

#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "Animation/AnimNodeBase.h"

void UScalebornFishAnimInstance::SetClip(UAnimSequence* Clip, float Time, float BlendTime, bool bLockRoot)
{
	if (Clip == Cur)
	{
		CurTime = Time;
		bLockRootCur = bLockRoot;
		return;
	}
	Prev = Cur;
	PrevTime = CurTime;
	bLockRootPrev = bLockRootCur;
	Cur = Clip;
	CurTime = Time;
	bLockRootCur = bLockRoot;
	Alpha = (Prev && BlendTime > 0.f) ? 0.f : 1.f;
	BlendSpeed = BlendTime > 0.f ? 1.f / BlendTime : 1000.f;
}

void UScalebornFishAnimInstance::TickBlend(float DeltaTime)
{
	if (Alpha < 1.f)
	{
		Alpha = FMath::Min(1.f, Alpha + DeltaTime * BlendSpeed);
		if (Prev)
		{
			PrevTime = FMath::Min(PrevTime + DeltaTime, Prev->GetPlayLength());
		}
	}
	if (Alpha >= 1.f)
	{
		Prev = nullptr;
	}
}

FAnimInstanceProxy* UScalebornFishAnimInstance::CreateAnimInstanceProxy()
{
	return new FScalebornFishAnimProxy(this);
}

void FScalebornFishAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	const UScalebornFishAnimInstance* I = CastChecked<UScalebornFishAnimInstance>(InAnimInstance);
	Cur = I->Cur;
	Prev = I->Prev;
	CurTime = I->CurTime;
	PrevTime = I->PrevTime;
	Alpha = I->Alpha;
	bLockRootCur = I->bLockRootCur;
	bLockRootPrev = I->bLockRootPrev;
}

static void SampleClip(UAnimSequence* Seq, float Time, bool bLockRoot, FPoseContext& Out)
{
	FAnimationPoseData Data(Out);
	Seq->GetAnimationPose(Data, FAnimExtractContext(double(Time), false));
	if (bLockRoot && Out.Pose.GetNumBones() > 0)
	{
		// Root motion is applied to the fish by its owner; keep the root bone itself at its reference pose.
		const FCompactPoseBoneIndex RootIndex(0);
		Out.Pose[RootIndex] = Out.Pose.GetRefPose(RootIndex);
	}
}

bool FScalebornFishAnimProxy::Evaluate(FPoseContext& Output)
{
	if (!Cur)
	{
		Output.ResetToRefPose();
		return true;
	}
	SampleClip(Cur, CurTime, bLockRootCur, Output);
	if (Prev && Alpha < 1.f)
	{
		FPoseContext Old(Output);
		SampleClip(Prev, PrevTime, bLockRootPrev, Old);
		FAnimationPoseData OutData(Output);
		const FAnimationPoseData OldData(Old);
		// Output holds Cur: keep Alpha of it and fold in (1 - Alpha) of the old clip
		FAnimationRuntime::BlendTwoPosesTogetherInPlace(OutData, OldData, Alpha);
	}
	return true;
}
