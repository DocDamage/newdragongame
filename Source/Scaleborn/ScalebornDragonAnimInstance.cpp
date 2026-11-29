#include "ScalebornDragonAnimInstance.h"

#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"

namespace
{
	TSoftObjectPtr<UAnimSequence> Seq(const TCHAR* Path) { return TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(Path)); }

	/** Wing bones (both sides) that the fold layer draws in. */
	const TArray<FName>& WingBones()
	{
		static const TArray<FName> Bones = []
		{
			TArray<FName> Out;
			for (const TCHAR* Side : { TEXT("L"), TEXT("R") })
			{
				for (const TCHAR* Part : { TEXT("wing_shoulder"), TEXT("wing_upper"), TEXT("wing_fore"), TEXT("wing_hand"),
				                           TEXT("wing_spur_01"), TEXT("wing_spur_02") })
				{
					Out.Add(FName(*FString::Printf(TEXT("DEF-%s_%s"), Part, Side)));
				}
				for (int32 F = 1; F <= 5; ++F)
				{
					for (int32 G = 1; G <= 4; ++G)
					{
						Out.Add(FName(*FString::Printf(TEXT("DEF-wing_f%d_%02d_%s"), F, G, Side)));
					}
				}
			}
			return Out;
		}();
		return Bones;
	}

	/** Neck to head, with how much of the aim each takes (most at the head, the rest spread down the neck). */
	struct FLookBone { FName Name; float Share; };
	const TArray<FLookBone>& LookChain()
	{
		static const TArray<FLookBone> Chain = {
			{ TEXT("DEF-neck_01"), 0.12f }, { TEXT("DEF-neck_02"), 0.18f }, { TEXT("DEF-neck_03"), 0.2f },
			{ TEXT("DEF-neck_04"), 0.22f }, { TEXT("DEF-head"), 0.28f } };
		return Chain;
	}

	FCompactPoseBoneIndex FindBone(const FCompactPose& Pose, FName Name)
	{
		const FBoneContainer& Bones = Pose.GetBoneContainer();
		const int32 MeshIndex = Bones.GetPoseBoneIndexForBoneName(Name);
		return MeshIndex == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
	}

	/** Component-space transform of a bone, built up its parent chain. */
	FTransform ComponentSpace(const FCompactPose& Pose, FCompactPoseBoneIndex Index)
	{
		FTransform T = FTransform::Identity;
		bool bFirst = true;
		for (FCompactPoseBoneIndex I = Index; I.IsValid(); I = Pose.GetParentBoneIndex(I))
		{
			T = bFirst ? Pose[I] : T * Pose[I];
			bFirst = false;
		}
		return T;
	}
}

UScalebornDragonAnimInstance::UScalebornDragonAnimInstance()
{
	// Built by Scripts/make_dragon_action_clips.py (the additives) and make_tucked_flight_clips.py (the fold).
	BreatheLayer = Seq(TEXT("/Game/Scaleborn/Dragon/Actions/AS_SB_Dragon_Add_Breathe.AS_SB_Dragon_Add_Breathe"));
	FlinchLayer = Seq(TEXT("/Game/Scaleborn/Dragon/Actions/AS_SB_Dragon_Add_Flinch.AS_SB_Dragon_Add_Flinch"));
	WingFoldPose = Seq(TEXT("/Game/Scaleborn/Dragon/AS_Dragon_Fly_WingsFolded.AS_Dragon_Fly_WingsFolded"));
}

void UScalebornDragonAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	BreatheSeq = BreatheLayer.LoadSynchronous();
	FlinchSeq = FlinchLayer.LoadSynchronous();
	FoldSeq = WingFoldPose.LoadSynchronous();
}

void UScalebornDragonAnimInstance::TriggerFlinch(float Strength)
{
	FlinchStrength = FMath::Clamp(Strength, 0.f, 1.5f);
	++FlinchSerial;
}

FAnimInstanceProxy* UScalebornDragonAnimInstance::CreateAnimInstanceProxy()
{
	return new FScalebornDragonAnimProxy(this);
}

void UScalebornDragonAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete static_cast<FScalebornDragonAnimProxy*>(InProxy);
}

// ------------------------------------------------------------------------------------------------ proxy

void FScalebornDragonAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	const UScalebornDragonAnimInstance* Anim = CastChecked<UScalebornDragonAnimInstance>(InAnimInstance);
	Breathe = Anim->BreatheSeq;
	Flinch = Anim->FlinchSeq;
	Fold = Anim->FoldSeq;
	BreatheAlpha = FMath::Clamp(Anim->BreatheAlpha, 0.f, 2.f);
	FoldAlpha = FMath::Clamp(Anim->WingFoldAlpha, 0.f, 1.f);
	LookYaw = FMath::Clamp(Anim->LookYaw, -100.f, 100.f);
	LookPitch = FMath::Clamp(Anim->LookPitch, -60.f, 60.f);
	LookAlpha = FMath::Clamp(Anim->LookAlpha, 0.f, 1.f);
	if (Anim->FlinchSerial != SeenFlinch)
	{
		SeenFlinch = Anim->FlinchSerial;
		FlinchTime = 0.f;
		FlinchWeight = Anim->FlinchStrength;
	}
}

void FScalebornDragonAnimProxy::Update(float DeltaSeconds)
{
	if (Breathe)
	{
		BreatheTime = FMath::Fmod(BreatheTime + DeltaSeconds, FMath::Max(Breathe->GetPlayLength(), 0.01f));
	}
	if (FlinchTime >= 0.f)
	{
		FlinchTime += DeltaSeconds;
		if (!Flinch || FlinchTime > Flinch->GetPlayLength())
		{
			FlinchTime = -1.f;
		}
	}
}

bool FScalebornDragonAnimProxy::Evaluate_WithRoot(FPoseContext& Output, FAnimNode_Base* InRootNode)
{
	// Only the main graph gets the layers (linked layers / sub-graphs evaluate as they are).
	EvaluateAnimationNode_WithRoot(Output, InRootNode);
	if (InRootNode != GetRootNode() || Output.ExpectsAdditivePose())
	{
		return true;
	}
	if (BreatheAlpha > 0.f)
	{
		ApplyAdditive(Output, Breathe, BreatheTime, BreatheAlpha);
	}
	if (FlinchTime >= 0.f)
	{
		ApplyAdditive(Output, Flinch, FlinchTime, FlinchWeight);
	}
	if (FoldAlpha > 0.001f)
	{
		ApplyWingFold(Output);
	}
	if (LookAlpha > 0.001f && (FMath::Abs(LookYaw) > 0.1f || FMath::Abs(LookPitch) > 0.1f))
	{
		ApplyLook(Output);
	}
	Output.Pose.NormalizeRotations();
	return true;
}

void FScalebornDragonAnimProxy::ApplyAdditive(FPoseContext& Output, const UAnimSequence* Seq, float Time, float Weight) const
{
	if (!Seq || Weight <= 0.f || !Seq->IsValidAdditive())
	{
		return;
	}
	FPoseContext Additive(Output, /*bInOverrideExpectsAdditivePose*/ true);
	Additive.ResetToAdditiveIdentity();
	FAnimationPoseData AdditiveData(Additive);
	Seq->GetAnimationPose(AdditiveData, FAnimExtractContext(double(Time), false));
	FAnimationPoseData OutData(Output);
	FAnimationRuntime::AccumulateAdditivePose(OutData, AdditiveData, Weight, AAT_LocalSpaceBase);
}

void FScalebornDragonAnimProxy::ApplyWingFold(FPoseContext& Output) const
{
	if (!Fold)
	{
		return;
	}
	FPoseContext Folded(Output);
	FAnimationPoseData FoldedData(Folded);
	Fold->GetAnimationPose(FoldedData, FAnimExtractContext(0.0, false));
	for (const FName& Bone : WingBones())
	{
		const FCompactPoseBoneIndex I = FindBone(Output.Pose, Bone);
		if (I.IsValid())
		{
			Output.Pose[I].BlendWith(Folded.Pose[I], FoldAlpha);
		}
	}
}

void FScalebornDragonAnimProxy::ApplyLook(FPoseContext& Output) const
{
	FCompactPose& Pose = Output.Pose;
	const FCompactPoseBoneIndex Pelvis = FindBone(Pose, TEXT("DEF-pelvis"));
	const FCompactPoseBoneIndex NeckTop = FindBone(Pose, TEXT("DEF-neck_04"));
	const FCompactPoseBoneIndex First = FindBone(Pose, LookChain()[0].Name);
	if (!Pelvis.IsValid() || !NeckTop.IsValid() || !First.IsValid())
	{
		return;
	}
	// The body's own frame in component space: forward from the hips to the neck, level; up is the component's up.
	const FVector Up = FVector::UpVector;
	FVector Fwd = ComponentSpace(Pose, NeckTop).GetLocation() - ComponentSpace(Pose, Pelvis).GetLocation();
	Fwd.Z = 0.f;
	if (!Fwd.Normalize())
	{
		return;
	}
	const FVector Right = FVector::CrossProduct(Up, Fwd);
	// Yaw + turns right about up; pitch + lifts the nose (a negative turn about right).
	const float Yaw = FMath::DegreesToRadians(LookYaw * LookAlpha);
	const float Pitch = FMath::DegreesToRadians(LookPitch * LookAlpha);

	FQuat ParentRot = ComponentSpace(Pose, Pose.GetParentBoneIndex(First)).GetRotation();
	for (const FLookBone& Link : LookChain())
	{
		const FCompactPoseBoneIndex I = FindBone(Pose, Link.Name);
		if (!I.IsValid())
		{
			break;
		}
		const FQuat Turn = FQuat(Up, Yaw * Link.Share) * FQuat(Right, -Pitch * Link.Share);
		const FQuat InParent = ParentRot.Inverse() * Turn * ParentRot;
		const FQuat Local = (InParent * Pose[I].GetRotation()).GetNormalized();
		Pose[I].SetRotation(Local);
		ParentRot = ParentRot * Local;
	}
}
