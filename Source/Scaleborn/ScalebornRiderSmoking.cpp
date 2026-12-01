#include "ScalebornRiderActionComponent.h"

#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "ScalebornPlayerController.h"
#include "ScalebornSmoking.h"
#include "TimerManager.h"
#include "TwoBoneIK.h"

namespace
{
	const TCHAR* const SmokingStageNames[] = {
		TEXT(""), TEXT("Equip"), TEXT("Light"), TEXT("HoldIdle"), TEXT("Inhale"), TEXT("Exhale"), TEXT("Stow")
	};
	const FName SmokeHand(TEXT("hand_r"));
	const FName SmokeHead(TEXT("head"));

	bool IsSmokingTrack(FName Bone)
	{
		const FString Name = Bone.ToString();
		for (const TCHAR* Prefix : {TEXT("spine_"), TEXT("neck_"), TEXT("clavicle_"), TEXT("upperarm_"),
			TEXT("lowerarm_"), TEXT("hand_"), TEXT("thumb_"), TEXT("index_"), TEXT("middle_"),
			TEXT("ring_"), TEXT("pinky_")})
		{
			if (Name.StartsWith(Prefix)) return true;
		}
		return Bone == SmokeHead;
	}

	FVector MouthInMesh(const ACharacter& Rider, const USkeletalMeshComponent& Mesh, const FVector& Head)
	{
		const FVector Offset = Rider.GetActorForwardVector() * 8.5 + FVector::UpVector * 1.5;
		return Head + Mesh.GetComponentTransform().InverseTransformVectorNoScale(Offset);
	}
}

using namespace ScalebornSmoking;

bool ScalebornSmoking::LoadClips(bool bMannequin, TArray<TObjectPtr<UAnimSequence>>& Clips)
{
	Clips.SetNum(static_cast<int32>(EStage::Count));
	static_assert(UE_ARRAY_COUNT(SmokingStageNames) == static_cast<int32>(EStage::Count));
	const TCHAR* Variant = bMannequin ? TEXT("Mannequin") : TEXT("Mixamo");
	for (int32 Index = 1; Index < Clips.Num(); ++Index)
	{
		const FString Name = FString::Printf(TEXT("AS_Smoke_%s_%s"), Variant, SmokingStageNames[Index]);
		Clips[Index] = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/Scaleborn/Rider/Homestead/%s.%s"), *Name, *Name));
		if (!Clips[Index] || Clips[Index]->GetPlayLength() <= 0.f) return false;
	}
	return true;
}

UStaticMesh* ScalebornSmoking::LoadJoint()
{
	return LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Scaleborn/Rider/Homestead/SM_CannabisJoint.SM_CannabisJoint"));
}

void ScalebornSmoking::Light(ACharacter& Character, const UStaticMeshComponent& Joint)
{
	auto* Ember = NewObject<UPointLightComponent>(&Character);
	Ember->SetLightColor(FLinearColor(1.f, .22f, .025f));
	Ember->SetIntensity(130.f);
	Ember->SetAttenuationRadius(24.f);
	Ember->SetCastShadows(false);
	Ember->SetWorldLocation(Joint.GetComponentTransform().TransformPosition(FVector(9.5, 0, 0)));
	Ember->RegisterComponent();
	FTimerHandle LightEnd;
	Character.GetWorldTimerManager().SetTimer(LightEnd, FTimerDelegate::CreateWeakLambda(Ember, [Ember] { Ember->DestroyComponent(); }), .26f, false);
}

void ScalebornSmoking::Exhale(ACharacter& Character, FVector Mouth)
{
	auto* System = LoadObject<UNiagaraSystem>(nullptr, TEXT(
		"/Game/SmokePack/Niagara/EnvironmentSmokes/NS_EnvironmentSmokes_01.NS_EnvironmentSmokes_01"));
	if (!System) return;
	const FRotator Direction(12, Character.GetActorRotation().Yaw, 0);
	if (auto* Puff = UNiagaraFunctionLibrary::SpawnSystemAtLocation(&Character, System, Mouth, Direction, FVector(.075)))
	{
		Puff->ComponentTags.Add(TEXT("ScalebornCannabisSmoke"));
		FTimerHandle SmokeEnd;
		Character.GetWorldTimerManager().SetTimer(SmokeEnd, FTimerDelegate::CreateWeakLambda(Puff, [Puff] { Puff->DestroyComponent(); }), 3.f, false);
	}
}

bool UScalebornRiderActionComponent::IsSmokingCannabis() const
{
	return SmokingStage != ESmokingStage::None;
}

FName UScalebornRiderActionComponent::GetSmokingAnimation() const
{
	if (!IsSmokingCannabis()) return NAME_None;
	const auto* Clip = SmokingClips[static_cast<int32>(SmokingStage)].Get();
	return Clip ? Clip->GetFName() : NAME_None;
}

bool UScalebornRiderActionComponent::StartSmokingCannabis(bool bMannequin, bool bLight)
{
	if (!CanUseFabEquipment() || IsSmokingCannabis() || HasDrawnBlades()
		|| EquippedWeapon != EScalebornRiderWeapon::None || bSprintHeld) return false;
	auto* Mesh = Rider->GetMesh();
	auto* Rig = Mesh->GetSkeletalMeshAsset();
	if (!Rig || Mesh->GetBoneIndex(SmokeHand) == INDEX_NONE || Mesh->GetBoneIndex(SmokeHead) == INDEX_NONE) return false;

	TArray<TObjectPtr<UAnimSequence>> Clips;
	if (!LoadClips(bMannequin, Clips)) return false;
	for (int32 Index = 1; Index < Clips.Num(); ++Index)
	{
		if (Clips[Index]->GetSkeleton() != Rig->GetSkeleton()) return false;
	}
	const auto& PoseSkeleton = Rig->GetSkeleton()->GetReferenceSkeleton();
	const auto& MeshSkeleton = Rig->GetRefSkeleton();
	const int32 UpperSpine = MeshSkeleton.FindBoneIndex(TEXT("spine_02"));
	if (UpperSpine == INDEX_NONE) return false;

	SmokingJoint = MakeProp(TEXT("ScarlettCannabisJoint"), LoadJoint());
	if (!SmokingJoint) return false;
	if (!SmokingJoint->AttachToComponent(Mesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, SmokeHand))
	{
		SmokingJoint->DestroyComponent();
		SmokingJoint = nullptr;
		return false;
	}
	SmokingJoint->ComponentTags.Add(TEXT("ScalebornCannabisJoint"));
	SmokingJoint->SetVisibility(false);

	SmokingBones.Reset();
	for (int32 Index = UpperSpine; Index < MeshSkeleton.GetNum(); ++Index)
	{
		if (Index != UpperSpine && !MeshSkeleton.BoneIsChildOf(Index, UpperSpine)) continue;
		const FName Bone = MeshSkeleton.GetBoneName(Index);
		SmokingBones.Add({Index, IsSmokingTrack(Bone) ? PoseSkeleton.FindBoneIndex(Bone) : INDEX_NONE});
	}
	SmokingClips = MoveTemp(Clips);
	bSmokingNeedsLight = bLight;
	SetSmokingStage(ESmokingStage::Equip);
	SmokingPoseHandle = Mesh->RegisterOnBoneTransformsFinalizedDelegate(
		FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &UScalebornRiderActionComponent::ApplySmokingPose));
	return true;
}

bool UScalebornRiderActionComponent::StowCannabis(bool bImmediate)
{
	if (!IsSmokingCannabis()) return false;
	if (!bImmediate)
	{
		if (SmokingStage != ESmokingStage::Stow) SetSmokingStage(ESmokingStage::Stow);
		return true;
	}
	Rider->GetMesh()->UnregisterOnBoneTransformsFinalizedDelegate(SmokingPoseHandle);
	SmokingPoseHandle.Reset();
	SmokingStage = PriorSmokingStage = ESmokingStage::None;
	if (SmokingJoint) SmokingJoint->DestroyComponent();
	SmokingJoint = nullptr;
	SmokingClips.Reset();
	SmokingBones.Reset();
	return true;
}

void UScalebornRiderActionComponent::SetSmokingStage(ESmokingStage Stage)
{
	PriorSmokingStage = SmokingStage;
	if (IsSmokingCannabis())
	{
		const float Duration = SmokingClips[static_cast<int32>(SmokingStage)]->GetPlayLength();
		PriorSmokingTime = SmokingStage == ESmokingStage::HoldIdle ? FMath::Fmod(SmokingElapsed, Duration)
			: FMath::Min(SmokingElapsed, Duration);
	}
	SmokingStage = Stage;
	SmokingElapsed = 0.f;
	bSmokingCuePlayed = false;
}

void UScalebornRiderActionComponent::TickSmoking(float DeltaTime)
{
	if (!IsSmokingCannabis()) return;
	if (!CanUseFabEquipment() || HasDrawnBlades() || EquippedWeapon != EScalebornRiderWeapon::None || bSprintHeld)
	{
		StowCannabis(true);
		return;
	}
	SmokingElapsed += DeltaTime;
	const float Duration = SmokingClips[static_cast<int32>(SmokingStage)]->GetPlayLength();
	auto* Player = Cast<AScalebornPlayerController>(Rider->GetController());
	if (SmokingStage == ESmokingStage::Light && !bSmokingCuePlayed && SmokingElapsed >= Duration * .65f)
	{
		bSmokingCuePlayed = true;
		ScalebornSmoking::Light(*Rider, *SmokingJoint);
	}
	else if (SmokingStage == ESmokingStage::Exhale && !bSmokingCuePlayed && SmokingElapsed >= Duration * .15f)
	{
		bSmokingCuePlayed = true;
		SpawnCannabisSmoke();
	}

	if (SmokingElapsed < Duration || SmokingStage == ESmokingStage::HoldIdle) return;
	switch (SmokingStage)
	{
	case ESmokingStage::Equip:
		SetSmokingStage(bSmokingNeedsLight ? ESmokingStage::Light : ESmokingStage::HoldIdle);
		break;
	case ESmokingStage::Light:
		if (Player) Player->MarkCannabisJointLit();
		SetSmokingStage(ESmokingStage::HoldIdle);
		break;
	case ESmokingStage::Inhale:
		if (Player && Player->ConsumeCannabisPuff()) SetSmokingStage(ESmokingStage::Exhale);
		else SetSmokingStage(ESmokingStage::Stow);
		break;
	case ESmokingStage::Exhale:
		SetSmokingStage(Player && Player->GetCannabisPuffsRemaining() > 0 ? ESmokingStage::HoldIdle : ESmokingStage::Stow);
		break;
	case ESmokingStage::Stow:
		StowCannabis(true);
		break;
	default: break;
	}
}

FString UScalebornRiderActionComponent::GetSmokingPrompt() const
{
	if (SmokingStage == ESmokingStage::HoldIdle)
	{
		const auto* Player = Cast<AScalebornPlayerController>(Rider->GetController());
		return FString::Printf(TEXT("E / Y Take a puff (%d left)   Q / B Put away"), Player ? Player->GetCannabisPuffsRemaining() : 0);
	}
	return SmokingStage == ESmokingStage::Stow ? TEXT("Putting the joint away") : TEXT("Q / B Put away");
}

void UScalebornRiderActionComponent::SpawnCannabisSmoke()
{
	const auto& Mesh = *Rider->GetMesh();
	const FVector Mouth = Mesh.GetComponentTransform().TransformPosition(
		MouthInMesh(*Rider, Mesh, Mesh.GetSocketTransform(SmokeHead, RTS_Component).GetLocation()));
	ScalebornSmoking::Exhale(*Rider, Mouth);
}

void UScalebornRiderActionComponent::ApplySmokingPose()
{
	if (!IsSmokingCannabis() || !SmokingJoint) return;
	auto* Mesh = Rider->GetMesh();
	const auto& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	auto& Final = const_cast<TArray<FTransform>&>(Mesh->GetComponentSpaceTransforms());
	const int32 Hand = Mesh->GetBoneIndex(SmokeHand);
	const int32 Head = Mesh->GetBoneIndex(SmokeHead);
	const int32 IndexFinger = Mesh->GetBoneIndex(TEXT("index_02_r"));
	const int32 MiddleFinger = Mesh->GetBoneIndex(TEXT("middle_02_r"));
	if (!Final.IsValidIndex(Hand) || !Final.IsValidIndex(Head) || !Final.IsValidIndex(IndexFinger) || !Final.IsValidIndex(MiddleFinger)) return;

	const auto& Clip = *SmokingClips[static_cast<int32>(SmokingStage)];
	const float Duration = Clip.GetPlayLength();
	const FAnimExtractContext Context(SmokingStage == ESmokingStage::HoldIdle ? FMath::Fmod(SmokingElapsed, Duration)
		: FMath::Min(SmokingElapsed, Duration));
	const UAnimSequence* Prior = PriorSmokingStage == ESmokingStage::None ? nullptr
		: SmokingClips[static_cast<int32>(PriorSmokingStage)].Get();
	const FAnimExtractContext PriorContext(PriorSmokingTime);
	const float FadeIn = FMath::SmoothStep(0.f, StageBlend, SmokingElapsed);
	const float Weight = SmokingStage == ESmokingStage::Equip ? FadeIn : SmokingStage == ESmokingStage::Stow
		? FMath::SmoothStep(0.f, .25f, Duration - SmokingElapsed) : 1.f;
	const TArray<FTransform, TInlineAllocator<384>> Base(Final);
	for (const FSmokingBone& Bone : SmokingBones)
	{
		if (!Final.IsValidIndex(Bone.MeshIndex)) break;
		const int32 Parent = Skeleton.GetParentIndex(Bone.MeshIndex);
		FTransform Local = Base[Bone.MeshIndex].GetRelativeTransform(Base[Parent]);
		if (Bone.SkeletonIndex != INDEX_NONE)
		{
			const FSkeletonPoseBoneIndex Track(Bone.SkeletonIndex);
			FTransform Aim;
			Clip.GetBoneTransform(Aim, Track, Context, false);
			if (Prior && FadeIn < 1.f)
			{
				FTransform Earlier;
				Prior->GetBoneTransform(Earlier, Track, PriorContext, false);
				Aim.SetRotation(FQuat::Slerp(Earlier.GetRotation(), Aim.GetRotation(), FadeIn));
			}
			Local.SetRotation(FQuat::Slerp(Local.GetRotation(), Aim.GetRotation(), Weight));
		}
		Final[Bone.MeshIndex] = Local * Final[Parent];
	}

	const auto PinchPoint = [&]() { return FMath::Lerp(Final[IndexFinger].GetLocation(), Final[MiddleFinger].GetLocation(), .45); };
	const FVector Mouth = MouthInMesh(*Rider, *Mesh, Final[Head].GetLocation());
	const float Contact = SmokingStage == ESmokingStage::Inhale ? FMath::SmoothStep(.48f, .86f, SmokingElapsed / Duration)
		: SmokingStage == ESmokingStage::Exhale ? 1.f - FadeIn : 0.f;
	const int32 Upper = Mesh->GetBoneIndex(TEXT("upperarm_r"));
	const int32 Elbow = Mesh->GetBoneIndex(TEXT("lowerarm_r"));
	if (Contact > UE_SMALL_NUMBER && Final.IsValidIndex(Upper) && Final.IsValidIndex(Elbow))
	{
		const FVector Pinch = PinchPoint();
		const FVector Offset = Mouth + (Pinch - Mouth).GetSafeNormal() * FilterBehindGrip - Pinch;
		const TArray<FTransform, TInlineAllocator<384>> BeforeReach(Final);
		FTransform ShoulderPose = Final[Upper];
		FTransform ElbowPose = Final[Elbow];
		FTransform HandPose = Final[Hand];
		AnimationCore::SolveTwoBoneIK(ShoulderPose, ElbowPose, HandPose, ElbowPose.GetLocation(),
			HandPose.GetLocation() + Offset * Contact, false, 1., 1.);
		Final[Upper] = ShoulderPose;
		for (int32 Bone = Upper + 1; Bone < Final.Num(); ++Bone)
		{
			if (Bone == Elbow) Final[Bone] = ElbowPose;
			else if (Bone == Hand) Final[Bone] = HandPose;
			else if (Skeleton.BoneIsChildOf(Bone, Upper))
			{
				const int32 Parent = Skeleton.GetParentIndex(Bone);
				Final[Bone] = BeforeReach[Bone].GetRelativeTransform(BeforeReach[Parent]) * Final[Parent];
			}
		}
	}

	const FVector Pinch = PinchPoint();
	const FVector HoldDirection = Final[Hand].GetRotation().RotateVector(FVector(0, .49, -.87));
	const FVector Direction = FMath::Lerp(HoldDirection, (Pinch - Mouth).GetSafeNormal(), Contact).GetSafeNormal();
	const FTransform Grip(FRotationMatrix::MakeFromX(Direction).ToQuat(), Pinch - Direction * FilterBehindGrip);
	SmokingJoint->SetRelativeTransform(Grip.GetRelativeTransform(Final[Hand]));
	const bool bVisible = (SmokingStage != ESmokingStage::Equip || SmokingElapsed >= Duration * .31f)
		&& (SmokingStage != ESmokingStage::Stow || SmokingElapsed <= Duration * .73f);
	SmokingJoint->SetVisibility(bVisible);
}
