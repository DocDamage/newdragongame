#include "ScalebornRiderAnimationComponent.h"
#include "ScalebornGroundMotion.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TwoBoneIK.h"

namespace
{
	const FName Pelvis(TEXT("pelvis"));
	const FName Spine(TEXT("spine_02"));
	const FName Chest(TEXT("spine_04"));
	const FName Neck(TEXT("neck_01"));
	const FName Thighs[] = {TEXT("thigh_l"), TEXT("thigh_r")};
	const FName Calves[] = {TEXT("calf_l"), TEXT("calf_r")};
	const FName CatchFootBones[] = {TEXT("foot_l"), TEXT("foot_r")};
	const FName UpperArms[] = {TEXT("upperarm_l"), TEXT("upperarm_r")};
	const FName Forearms[] = {TEXT("lowerarm_l"), TEXT("lowerarm_r")};
	const FName CatchHandBones[] = {TEXT("hand_l"), TEXT("hand_r")};
	const FName AerialFingerBones[2][4][3] = {
		{{TEXT("index_01_l"), TEXT("index_02_l"), TEXT("index_03_l")},
		 {TEXT("middle_01_l"), TEXT("middle_02_l"), TEXT("middle_03_l")},
		 {TEXT("ring_01_l"), TEXT("ring_02_l"), TEXT("ring_03_l")},
		 {TEXT("pinky_01_l"), TEXT("pinky_02_l"), TEXT("pinky_03_l")}},
		{{TEXT("index_01_r"), TEXT("index_02_r"), TEXT("index_03_r")},
		 {TEXT("middle_01_r"), TEXT("middle_02_r"), TEXT("middle_03_r")},
		 {TEXT("ring_01_r"), TEXT("ring_02_r"), TEXT("ring_03_r")},
		 {TEXT("pinky_01_r"), TEXT("pinky_02_r"), TEXT("pinky_03_r")}},
	};

	// Keep the sampled local offsets for every descendant, including twist and costume bones.
	struct FRiderPose
	{
		FRiderPose(const FReferenceSkeleton& InSkeleton, TArray<FTransform>& InBones)
			: Skeleton(InSkeleton), Bones(InBones)
		{
			Local.SetNumUninitialized(Bones.Num());
			for (int32 Index = 0; Index < Bones.Num(); ++Index)
			{
				const int32 Parent = Skeleton.GetParentIndex(Index);
				Local[Index] = Parent != INDEX_NONE ? Bones[Index].GetRelativeTransform(Bones[Parent]) : Bones[Index];
			}
		}

		int32 Find(FName Bone) const
		{
			const int32 Index = Skeleton.FindBoneIndex(Bone);
			return Bones.IsValidIndex(Index) ? Index : INDEX_NONE;
		}

		FVector Position(int32 Index) const { return Bones[Index].GetTranslation(); }

		void BlendFrom(const TArray<FTransform>& OutgoingPose, float Alpha)
		{
			for (int32 Index = 0; Index < Local.Num(); ++Index)
			{
				FTransform Blended;
				Blended.Blend(OutgoingPose[Index], Local[Index], Alpha);
				Local[Index] = Blended;
				const int32 Parent = Skeleton.GetParentIndex(Index);
				Bones[Index] = Parent != INDEX_NONE ? Blended * Bones[Parent] : Blended;
			}
		}

		void SetTransform(int32 Index, const FTransform& Transform)
		{
			Bones[Index] = Transform;
			const int32 Parent = Skeleton.GetParentIndex(Index);
			Local[Index] = Parent != INDEX_NONE ? Transform.GetRelativeTransform(Bones[Parent]) : Transform;
			for (int32 Child = Index + 1; Child < Bones.Num(); ++Child)
			{
				if (Skeleton.BoneIsChildOf(Child, Index))
				{
					Bones[Child] = Local[Child] * Bones[Skeleton.GetParentIndex(Child)];
				}
			}
		}

		void Rotate(int32 Bone, const FQuat& Rotation)
		{
			if (Bone != INDEX_NONE)
			{
				FTransform Transform = Bones[Bone];
				Transform.SetRotation((Rotation * Transform.GetRotation()).GetNormalized());
				SetTransform(Bone, Transform);
			}
		}

		void Reach(int32 Start, int32 Joint, int32 End, const FVector& Goal, const FVector& Pole, double Weight)
		{
			if (Weight <= UE_SMALL_NUMBER)
			{
				return;
			}
			FTransform Upper = Bones[Start];
			FTransform Lower = Bones[Joint];
			FTransform Tip = Bones[End];
			AnimationCore::SolveTwoBoneIK(Upper, Lower, Tip, FMath::Lerp(Position(Joint), Pole, Weight),
				FMath::Lerp(Position(End), Goal, Weight), false, 1.0, 1.0);
			SetTransform(Start, Upper);
			SetTransform(Joint, Lower);
			SetTransform(End, Tip);
		}

		const FReferenceSkeleton& Skeleton;
		TArray<FTransform>& Bones;
		TArray<FTransform, TInlineAllocator<320>> Local;
	};
}

void UScalebornRiderAnimationComponent::SampleDismountPose(float DeltaTime)
{
	const USkeletalMeshComponent* Mesh = GetDriver();
	const TArray<FTransform>& Pose = Mesh->GetComponentSpaceTransforms();
	const int32 Hip = Mesh->GetBoneIndex(Pelvis);
	const int32 Torso = Mesh->GetBoneIndex(Chest);
	if (!Pose.IsValidIndex(Hip) || !Pose.IsValidIndex(Torso) || DeltaTime <= UE_SMALL_NUMBER)
	{
		return;
	}
	FDismountPoseSample Next;
	Next.Pelvis = Pose[Hip].GetTranslation();
	const FVector Axis = Mesh->GetRelativeRotation().RotateVector(Pose[Torso].GetTranslation() - Next.Pelvis);
	Next.Pitch = FMath::RadiansToDegrees(FMath::Atan2(-Axis.X, Axis.Z));
	if (DismountSample)
	{
		Next.PitchRate = FMath::FindDeltaAngleDegrees(DismountSample->Pitch, Next.Pitch) / DeltaTime;
		Next.PelvisVelocity = (Next.Pelvis - DismountSample->Pelvis) / DeltaTime;
	}
	DismountSample = Next;
}

bool UScalebornRiderAnimationComponent::ContinueDismountBackflip(float Duration, const FQuat& ReleaseBasis, FName RecoveryClip)
{
	USkeletalMeshComponent* Mesh = GetDriver();
	if (!DismountSample || !Mesh->GetSkeletalMeshAsset()
		|| !StartAerialTrick(-FVector::RightVector, Duration, RecoveryClip, true))
	{
		return false;
	}
	const TArray<FTransform>& Outgoing = Mesh->GetComponentSpaceTransforms();
	const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	DismountEntryPose.SetNumUninitialized(Outgoing.Num());
	for (int32 Index = 0; Index < Outgoing.Num(); ++Index)
	{
		const int32 Parent = Skeleton.GetParentIndex(Index);
		DismountEntryPose[Index] = Parent != INDEX_NONE ? Outgoing[Index].GetRelativeTransform(Outgoing[Parent]) : Outgoing[Index];
	}

	// Separate the take's existing pitch from the limb pose. Reapplying that same pitch during the
	// handoff reproduces the outgoing pose exactly while giving the tuck a single rotation curve.
	DismountPitch = DismountSample->Pitch;
	DismountReleaseBasis = ReleaseBasis;
	const FTransform& Base = TrickMeshTransform.GetValue();
	const FQuat Spin(TrickAxis, FMath::DegreesToRadians(DismountPitch));
	const FQuat Unspin(Base.GetRotation().UnrotateVector(TrickAxis), -FMath::DegreesToRadians(DismountPitch));
	FTransform& Root = DismountEntryPose[0];
	const FVector Pivot = DismountSample->Pelvis;
	Root.SetTranslation(Pivot + Unspin.RotateVector(Root.GetTranslation() - Pivot));
	Root.SetRotation((Unspin * Root.GetRotation()).GetNormalized());
	TrickPivot = Base.TransformPosition(Pivot);
	Mesh->SetRelativeLocationAndRotation(ReleaseBasis.RotateVector(TrickPivot + Spin.RotateVector(Base.GetLocation() - TrickPivot)),
		ReleaseBasis * Spin * Base.GetRotation());
	return true;
}

void UScalebornRiderAnimationComponent::ApplyAerialPose()
{
	const bool bCatching = CatchBlendRemaining > 0.f && Mount.IsValid();
	if (auto* Driver = GetDriver())
	{
		auto* Animation = Driver->GetAnimInstance();
		const auto* Rider = Cast<ACharacter>(GetOwner());
		if (Animation && Rider)
			if (auto* Ground = GetWorld()->GetSubsystem<UScalebornGroundMotion>())
				Ground->SelectTemplateBlendSpace(*Animation, false, Rider->GetCharacterMovement()->IsMovingOnGround()
					&& !bCatching && !bSeated && !IsRideTransitionActive() && !Animation->IsAnyMontagePlaying());
	}
	if (!bCatching && !TrickMeshTransform.IsSet())
	{
		if (FScalebornGroundFootLock::IsEnabled(false) && GroundPoseOwner.IsValid()
			&& GroundPoseOwner.Get() == ActiveMontage && !bSeated && !IsRideTransitionActive())
		{
			auto* Driver = GetDriver();
			auto* Anim = Driver ? Driver->GetAnimInstance() : nullptr;
			auto* Instance = Anim ? Anim->GetActiveInstanceForMontage(ActiveMontage) : nullptr;
			auto* Character = CastChecked<ACharacter>(GetOwner());
			auto* Ground = GetWorld()->GetSubsystem<UScalebornGroundMotion>();
			const auto* Sequence = Instance && Character->GetCharacterMovement()->IsMovingOnGround() ? ResolveClip(ActiveClip) : nullptr;
			if (Sequence && Instance->GetWeight() < .75f)
			{
				if (GroundFootLock.IsRetainedFor(FSoftObjectPath(Sequence), GetWorld()->GetTimeSeconds())) return;
				Sequence = nullptr;
			}
			if (const auto* Clip = Sequence && Ground ? Ground->FindClip(*Sequence) : nullptr)
			{
				static const FScalebornGroundLeg Legs[] = {
					{TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l")}, {TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r")}
				};
				GroundFootLock.Apply(*Character, *Driver, *Clip, *ActiveMontage, *Sequence, Instance->GetPosition(),
					Instance->GetPlayRate(), Legs, false);
				return;
			}
		}
		GroundFootLock.Reset();
		return;
	}
	GroundFootLock.Reset();
	USkeletalMeshComponent* Mesh = GetDriver();
	if (!Mesh || !Mesh->GetSkeletalMeshAsset() || Mesh->GetNumComponentSpaceTransforms() == 0)
	{
		return;
	}
	// The finalization callback runs on the game thread after evaluation swaps buffers,
	// before the visible leader-pose followers consume this hidden driver's pose.
	check(IsInGameThread());
	TArray<FTransform>& FinalPose = const_cast<TArray<FTransform>&>(Mesh->GetComponentSpaceTransforms());
	FRiderPose Pose(Mesh->GetSkeletalMeshAsset()->GetRefSkeleton(), FinalPose);
	if (Pose.Find(Pelvis) == INDEX_NONE)
	{
		return;
	}
	const FQuat Base = TrickMeshTransform.IsSet() ? TrickMeshTransform->GetRotation() : Mesh->GetRelativeRotation().Quaternion();
	if (DismountSample && TrickMeshTransform.IsSet() && DismountEntryPose.Num() == FinalPose.Num())
	{
		const int32 Hip = Pose.Find(Pelvis);
		const FTransform Destination = FinalPose[Hip];
		Pose.BlendFrom(DismountEntryPose, FMath::SmoothStep(0.f, 0.34f, TrickElapsed));
		const FVector StartHip = DismountSample->Pelvis;
		const FVector ContinuedHip = StartHip + DismountSample->PelvisVelocity * TrickElapsed;
		const FVector DesiredHip = FMath::Lerp(ContinuedHip, Destination.GetTranslation(),
			FMath::SmoothStep(0.f, 0.51f, TrickElapsed));
		const FQuat Unspin(Base.UnrotateVector(TrickAxis), -FMath::DegreesToRadians(DismountPitch));
		FTransform HipTransform = FinalPose[Hip];
		HipTransform.SetTranslation(StartHip + Unspin.RotateVector(DesiredHip - StartHip));
		Pose.SetTransform(Hip, HipTransform);
	}
	const FVector Forward = Base.UnrotateVector(FVector::ForwardVector);
	const FVector Right = Base.UnrotateVector(FVector::RightVector);
	const FVector Up = Base.UnrotateVector(FVector::UpVector);
	const float Phase = bCatching ? CatchPosePhase : TrickElapsed / TrickDuration;
	const double Tuck = bCatching ? 0.0 : FMath::SmoothStep(0.04f, 0.31f, Phase) * (1.f - FMath::SmoothStep(0.57f, 0.91f, Phase));
	const double Recover = bCatching ? 0.0 : FMath::SmoothStep(0.68f, 0.80f, Phase) * (1.f - FMath::SmoothStep(0.85f, 1.f, Phase));
	if (!bCatching && Tuck <= UE_SMALL_NUMBER && Recover <= UE_SMALL_NUMBER)
	{
		return;
	}
	const double Pull = bCatching ? FMath::SmoothStep(0.30f, 0.62f, Phase) * (1.f - FMath::SmoothStep(0.73f, 0.96f, Phase)) : 0.0;
	Pose.Rotate(Pose.Find(Spine), FQuat(Right, FMath::DegreesToRadians(29.0 * Tuck + 28.0 * Pull)));
	Pose.Rotate(Pose.Find(Neck), FQuat(Right, FMath::DegreesToRadians(17.0 * Tuck)));
	const FTransform MeshWorld = Mesh->GetComponentTransform();
	const FTransform Saddle = bCatching ? GetSaddleWorldTransform(*Mount.Get()) : FTransform::Identity;
	const FVector DownAtSaddle = MeshWorld.InverseTransformVectorNoScale(Saddle.TransformVectorNoScale(-FVector::UpVector));

	for (int32 SideIndex = 0; SideIndex < 2; ++SideIndex)
	{
		const double Sign = SideIndex == 0 ? -1.0 : 1.0;
		const int32 Thigh = Pose.Find(Thighs[SideIndex]);
		const int32 Calf = Pose.Find(Calves[SideIndex]);
		const int32 Foot = Pose.Find(CatchFootBones[SideIndex]);
		const int32 Shoulder = Pose.Find(UpperArms[SideIndex]);
		const int32 ElbowBoneIndex = Pose.Find(Forearms[SideIndex]);
		const int32 Hand = Pose.Find(CatchHandBones[SideIndex]);
		if (Thigh == INDEX_NONE || Calf == INDEX_NONE || Foot == INDEX_NONE || Shoulder == INDEX_NONE || ElbowBoneIndex == INDEX_NONE || Hand == INDEX_NONE)
		{
			continue;
		}
		const FVector Hip = Pose.Position(Thigh);
		const FVector ShoulderPosition = Pose.Position(Shoulder);
		const FVector Out = Right * Sign;
		if (!bCatching)
		{
			const double Femur = FVector::Dist(Hip, Pose.Position(Calf));
			const FVector Heel = Hip + Forward * (0.37 * Femur) - Up * (0.25 * Femur) + Out * 4.0;
			Pose.Reach(Thigh, Calf, Foot, Heel, Hip + Forward * 56.0 + Up * 32.0 + Out * 8.0, Tuck);
			const FVector Shin = FMath::Lerp(Pose.Position(Calf), Pose.Position(Foot), 0.22);
			Pose.Reach(Shoulder, ElbowBoneIndex, Hand, Shin + Out * 9.0 + Forward * 5.0,
				ShoulderPosition + Out * 44.0 - Up * 22.0, Tuck);
			Pose.Reach(Shoulder, ElbowBoneIndex, Hand, Pose.Position(Hand) + Out * 22.0 + Up * 10.0,
				ShoulderPosition + Out * 44.0 - Up * 16.0, Recover);
			continue;
		}

		// Hang with both feet below the saddle, then hike the outside knee before coming astride.
		const double LegWeight = FMath::SmoothStep(0.13f, 0.28f, Phase) * (1.f - FMath::SmoothStep(0.70f, 0.96f, Phase));
		const double KneeLift = Pull * (Sign == CatchSide ? 1.0 : 0.53);
		const FVector FootGoal = Hip + Forward * (-10.0 + 34.0 * KneeLift) - Up * (68.0 - 43.0 * KneeLift) + Out * 8.0;
		Pose.Reach(Thigh, Calf, Foot, FootGoal, Hip + Forward * 58.0 + Out * (10.0 + 10.0 * KneeLift), LegWeight);

		const double Delay = Sign == CatchSide ? 0.02 : 0.0;
		const double Reach = FMath::SmoothStep(0.04 + Delay, 0.29 + Delay, static_cast<double>(Phase))
			* (1.f - FMath::SmoothStep(0.77f, 0.97f, Phase));
		const FVector Grip = SaddleGripCenter + FVector(0.0, CatchSide * 8.0 + Sign * 14.0, 0.0);
		const FVector Goal = MeshWorld.InverseTransformPosition(Saddle.TransformPosition(Grip));
		Pose.Reach(Shoulder, ElbowBoneIndex, Hand, Goal, ShoulderPosition + Out * 40.0 - Up * 32.0, Reach);

		const double GripWeight = FMath::SmoothStep(0.23f, 0.34f, Phase) * Reach;
		const int32 Palm = Pose.Find(AerialFingerBones[SideIndex][1][0]);
		if (Palm != INDEX_NONE)
		{
			const FVector FingerDirection = (Pose.Position(Palm) - Pose.Position(Hand)).GetSafeNormal();
			const FVector PommelForward = MeshWorld.InverseTransformVectorNoScale(Saddle.GetRotation().GetForwardVector());
			Pose.Rotate(Hand, FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(FingerDirection, PommelForward), GripWeight * 0.80));
		}
		for (const auto& Finger : AerialFingerBones[SideIndex])
		{
			const int32 Knuckle = Pose.Find(Finger[0]);
			const int32 Middle = Pose.Find(Finger[1]);
			const int32 Tip = Pose.Find(Finger[2]);
			if (Knuckle == INDEX_NONE || Middle == INDEX_NONE || Tip == INDEX_NONE)
			{
				continue;
			}
			const FVector CurlAxis = FVector::CrossProduct((Pose.Position(Middle) - Pose.Position(Knuckle)).GetSafeNormal(), DownAtSaddle).GetSafeNormal();
			if (!CurlAxis.IsNearlyZero())
			{
				Pose.Rotate(Knuckle, FQuat(CurlAxis, GripWeight * 0.45));
				Pose.Rotate(Middle, FQuat(CurlAxis, GripWeight * 0.77));
				Pose.Rotate(Tip, FQuat(CurlAxis, GripWeight * 0.51));
			}
		}
	}
}
