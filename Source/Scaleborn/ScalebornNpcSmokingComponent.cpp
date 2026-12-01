#include "ScalebornNpcSmokingComponent.h"

#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "TwoBoneIK.h"

using namespace ScalebornSmoking;

namespace
{
	FString BoneKey(FName Bone)
	{
		FString Key;
		for (TCHAR Letter : Bone.ToString())
			if (FChar::IsAlnum(Letter)) Key.AppendChar(FChar::ToLower(Letter));
		if (Key.RemoveFromStart(TEXT("bip")))
		{
			int32 Numbers = 0;
			while (Numbers < Key.Len() && FChar::IsDigit(Key[Numbers])) ++Numbers;
			Key.RightChopInline(Numbers);
		}
		Key.RemoveFromStart(TEXT("mixamorig"));
		Key.RemoveFromStart(TEXT("smartrig"));
		return Key;
	}

	void ComponentReference(const FReferenceSkeleton& Skeleton, TArray<FTransform>& Output)
	{
		Output = Skeleton.GetRefBonePose();
		for (int32 Bone = 1; Bone < Output.Num(); ++Bone)
			Output[Bone] = Output[Bone] * Output[Skeleton.GetParentIndex(Bone)];
	}
}

FName UScalebornNpcSmokingComponent::GetAmbientSmokingAnimation() const
{
	return IsSmoking() ? Clips[static_cast<int32>(Stage)]->GetFName() : NAME_None;
}

void UScalebornNpcSmokingComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Stop();
	Super::EndPlay(EndPlayReason);
}

bool UScalebornNpcSmokingComponent::PrepareRig(const USkeletalMesh& Mesh)
{
	const auto& Source = Clips[static_cast<int32>(EStage::Equip)]->GetSkeleton()->GetReferenceSkeleton();
	const auto& Target = Mesh.GetRefSkeleton();
	TArray<FString> Bones;
	for (int32 Index = 0; Index < Target.GetNum(); ++Index) Bones.Add(BoneKey(Target.GetBoneName(Index)));
	if (Bones.Contains(TEXT("riderhips"))) return false;
	const auto Find = [&](std::initializer_list<const TCHAR*> Aliases) -> int32
	{
		for (const TCHAR* Key : Aliases)
		{
			const int32 Bone = Bones.IndexOfByKey(FString(Key));
			if (Bone != INDEX_NONE) return Bone;
			// Some imported biped meshes append the FBX node index to otherwise canonical names.
			const FString Prefix(Key);
			for (int32 Index = 0; Index < Bones.Num(); ++Index)
				if (Bones[Index].StartsWith(Prefix) && Bones[Index].Mid(Prefix.Len()).IsNumeric()) return Index;
		}
		return INDEX_NONE;
	};
	Hips = Find({TEXT("pelvis"), TEXT("hips"), TEXT("riderhips")});
	Head = Find({TEXT("head"), TEXT("riderhead")});
	UpperArm = Find({TEXT("upperarmr"), TEXT("rightarm"), TEXT("rightupperarm"), TEXT("rupperarm")});
	Forearm = Find({TEXT("lowerarmr"), TEXT("rightforearm"), TEXT("rightlowerarm"), TEXT("rforearm")});
	Hand = Find({TEXT("handr"), TEXT("righthand"), TEXT("rhand")});
	const int32 LeftArm = Find({TEXT("upperarml"), TEXT("leftarm"), TEXT("leftupperarm"), TEXT("lupperarm")});
	const int32 LeftForearm = Find({TEXT("lowerarml"), TEXT("leftforearm"), TEXT("leftlowerarm"), TEXT("lforearm")});
	const int32 LeftHand = Find({TEXT("handl"), TEXT("lefthand"), TEXT("lhand")});
	if (Hips < 0 || Head < 0 || UpperArm < 0 || Forearm < 0 || Hand < 0 || LeftArm < 0 || LeftForearm < 0 || LeftHand < 0) return false;
	if (!Target.BoneIsChildOf(Head, Hips) || !Target.BoneIsChildOf(Hand, Forearm)
		|| !Target.BoneIsChildOf(Forearm, UpperArm) || !Target.BoneIsChildOf(LeftHand, LeftArm)) return false;

	ComponentReference(Source, SourceRest);
	ComponentReference(Target, TargetRest);
	DonorHips = Source.FindBoneIndex(TEXT("pelvis"));
	const auto Basis = [](const FVector& L, const FVector& R, const FVector& Foot, const FVector& Top)
	{
		return FRotationMatrix::MakeFromYZ(R - L, Top - Foot).ToQuat();
	};
	const FQuat SourceBasis = Basis(SourceRest[Source.FindBoneIndex(TEXT("upperarm_l"))].GetLocation(),
		SourceRest[Source.FindBoneIndex(TEXT("upperarm_r"))].GetLocation(), SourceRest[DonorHips].GetLocation(),
		SourceRest[Source.FindBoneIndex(TEXT("head"))].GetLocation());
	RigAlignment = Basis(TargetRest[LeftArm].GetLocation(), TargetRest[UpperArm].GetLocation(),
		TargetRest[Hips].GetLocation(), TargetRest[Head].GetLocation()) * SourceBasis.Inverse();

	SourceForTarget.Init(INDEX_NONE, Target.GetNum());
	TBitArray<> Needed(false, Source.GetNum());
	const auto Map = [&](int32 To, FName From)
	{
		const int32 Donor = Source.FindBoneIndex(From);
		if (To == INDEX_NONE || Donor == INDEX_NONE) return;
		SourceForTarget[To] = Donor;
		for (int32 Bone = Donor; Bone != INDEX_NONE && !Needed[Bone]; Bone = Source.GetParentIndex(Bone))
			Needed[Bone] = true;
	};
	Map(Head, TEXT("head"));
	Map(UpperArm, TEXT("upperarm_r"));
	Map(Forearm, TEXT("lowerarm_r"));
	Map(Hand, TEXT("hand_r"));
	Map(LeftArm, TEXT("upperarm_l"));
	Map(LeftForearm, TEXT("lowerarm_l"));
	Map(LeftHand, TEXT("hand_l"));
	Map(Find({TEXT("lclavicle"), TEXT("claviclel"), TEXT("leftshoulder")}), TEXT("clavicle_l"));
	Map(Find({TEXT("rclavicle"), TEXT("clavicler"), TEXT("rightshoulder")}), TEXT("clavicle_r"));
	Map(Find({TEXT("neck"), TEXT("neck01")}), TEXT("neck_01"));
	Map(Find({TEXT("neck02")}), TEXT("neck_02"));

	TArray<int32> Spine;
	for (int32 Bone = Target.GetParentIndex(Head); Bone > Hips; Bone = Target.GetParentIndex(Bone))
		if (Bones[Bone].StartsWith(TEXT("spine"))) Spine.Insert(Bone, 0);
	for (int32 Index = 0; Index < Spine.Num(); ++Index)
	{
		const int32 DonorSpine = FMath::RoundToInt(1. + 4. * (Index + 1) / Spine.Num());
		Map(Spine[Index], *FString::Printf(TEXT("spine_%02d"), DonorSpine));
	}

	for (const TCHAR* Digit : {TEXT("thumb"), TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky")})
	{
		for (int32 Segment = 1; Segment <= 3; ++Segment)
		{
			for (const TCHAR* Side : {TEXT("r"), TEXT("l")})
			{
				const FString Manny = FString::Printf(TEXT("%s0%d%s"), Digit, Segment, Side);
				const FString Mixamo = FString::Printf(TEXT("%shand%s%d"), *Side == TEXT('r') ? TEXT("right") : TEXT("left"), Digit, Segment);
				const FString Donor = FString::Printf(TEXT("%s_%02d_%s"), Digit, Segment, Side);
				Map(Find({*Manny, *Mixamo}), *Donor);
			}
		}
	}
	IndexFinger = Find({TEXT("index02r"), TEXT("righthandindex2")});
	MiddleFinger = Find({TEXT("middle02r"), TEXT("righthandmiddle2")});
	SourceBones.Reset();
	for (TConstSetBitIterator<> Bone(Needed); Bone; ++Bone) SourceBones.Add(Bone.GetIndex());
	return true;
}

void UScalebornNpcSmokingComponent::Update(float DeltaSeconds, bool bIdle)
{
	auto* Character = Cast<ACharacter>(GetOwner());
	const auto* Viewer = GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = Viewer ? Viewer->GetPawn() : nullptr;
	if (!bIdle || !Character || Character->IsHidden() || !Pawn
		|| Character->GetVelocity().SizeSquared2D() > FMath::Square(24.)
		|| FVector::DistSquared(Character->GetActorLocation(), Pawn->GetActorLocation()) > FMath::Square(4350.))
	{
		Stop();
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (NextSmokeAt < 0.)
	{
		NextSmokeAt = Now + FMath::FRandRange(14.f, 50.f);
		bMannequin = FMath::RandBool();
	}
	if (!IsSmoking())
	{
		if (Now >= NextSmokeAt)
		{
			NextSmokeAt = Now + FMath::FRandRange(65.f, 150.f);
			Start();
		}
		return;
	}

	const float Duration = Clips[static_cast<int32>(Stage)]->GetPlayLength();
	Elapsed += DeltaSeconds;
	if (!bCuePlayed && Stage == EStage::Light && Elapsed >= Duration * .65f)
	{
		bCuePlayed = true;
		ScalebornSmoking::Light(*Character, *Joint);
	}
	if (!bCuePlayed && Stage == EStage::Exhale && Elapsed >= Duration * .15f)
	{
		bCuePlayed = true;
		ScalebornSmoking::Exhale(*Character, MouthWorld);
	}

	if (Elapsed < (Stage == EStage::HoldIdle ? HoldTime : Duration)) return;
	switch (Stage)
	{
	case EStage::Equip: Next(EStage::Light); break;
	case EStage::Light: Next(EStage::HoldIdle); break;
	case EStage::HoldIdle: Next(EStage::Inhale); break;
	case EStage::Inhale: Next(EStage::Exhale); break;
	case EStage::Exhale: Next(EStage::Stow); break;
	case EStage::Stow: Stop(); break;
	default: break;
	}
}

void UScalebornNpcSmokingComponent::Start()
{
	auto* Character = CastChecked<ACharacter>(GetOwner());
	auto* Mesh = Character->GetMesh();
	auto* Asset = Mesh->GetSkeletalMeshAsset();
	if (!Asset || (CheckedMesh.Get() == Asset && !bHasRig) || !LoadClips(bMannequin, Clips)) return;
	if (CheckedMesh.Get() != Asset)
	{
		CheckedMesh = Asset;
		bHasRig = PrepareRig(*Asset);
	}
	auto* Prop = bHasRig ? LoadJoint() : nullptr;
	if (!Prop) { Clips.Reset(); return; }

	Joint = NewObject<UStaticMeshComponent>(Character);
	Joint->SetStaticMesh(Prop);
	Joint->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Joint->SetCanEverAffectNavigation(false);
	Joint->SetVisibility(false);
	Joint->SetupAttachment(Mesh, Asset->GetRefSkeleton().GetBoneName(Hand));
	Joint->ComponentTags.Add(TEXT("ScalebornNpcCannabisJoint"));
	Character->AddInstanceComponent(Joint);
	Joint->RegisterComponent();

	ActiveMesh = Mesh;
	IdleTickOption = Mesh->VisibilityBasedAnimTickOption;
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	bMannequin = !bMannequin;
	HoldTime = FMath::FRandRange(1.5f, 3.5f);
	Next(EStage::Equip);
	PoseHandle = Mesh->RegisterOnBoneTransformsFinalizedDelegate(
		FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &UScalebornNpcSmokingComponent::ApplyPose));
}

void UScalebornNpcSmokingComponent::Stop()
{
	if (!IsSmoking()) return;
	if (auto* Mesh = ActiveMesh.Get())
	{
		Mesh->UnregisterOnBoneTransformsFinalizedDelegate(PoseHandle);
		Mesh->VisibilityBasedAnimTickOption = IdleTickOption;
	}
	PoseHandle.Reset();
	ActiveMesh.Reset();
	if (Joint) Joint->DestroyComponent();
	Joint = nullptr;
	Stage = PreviousStage = EStage::None;
	Clips.Reset();
}

void UScalebornNpcSmokingComponent::Next(EStage NextStage)
{
	PreviousStage = Stage;
	if (IsSmoking())
	{
		const float Length = Clips[static_cast<int32>(Stage)]->GetPlayLength();
		PreviousTime = Stage == EStage::HoldIdle ? FMath::Fmod(Elapsed, Length) : FMath::Min(Elapsed, Length);
	}
	Stage = NextStage;
	Elapsed = 0.f;
	bCuePlayed = false;
}

void UScalebornNpcSmokingComponent::ApplyPose()
{
	auto* Mesh = ActiveMesh.Get();
	if (!Mesh || !Joint || Mesh->GetSkeletalMeshAsset() != CheckedMesh.Get()) return;
	const auto& TargetSkeleton = CheckedMesh->GetRefSkeleton();
	auto& Final = const_cast<TArray<FTransform>&>(Mesh->GetComponentSpaceTransforms());
	if (!Final.IsValidIndex(Hand) || !Final.IsValidIndex(Head) || !Final.IsValidIndex(Hips)) return;

	// Some imported glTF idle tracks apply their unit conversion again at the hips.
	// Preserve the animated rotations and bring the affected subtree back to mesh space.
	const double BindScale = TargetRest[Hips].GetScale3D().GetAbsMax();
	const double PoseScale = Final[Hips].GetScale3D().GetAbsMax();
	const double BindTorso = FVector::Dist(TargetRest[Hips].GetLocation(), TargetRest[Head].GetLocation());
	const double PoseTorso = FVector::Dist(Final[Hips].GetLocation(), Final[Head].GetLocation());
	if (BindScale > UE_SMALL_NUMBER && PoseScale > 4. * BindScale && PoseTorso > 4. * BindTorso)
	{
		const int32 Parent = TargetSkeleton.GetParentIndex(Hips);
		const FVector Origin = Parent == INDEX_NONE ? FVector::ZeroVector : Final[Parent].GetLocation();
		const double Correction = BindScale / PoseScale;
		for (int32 Bone = Hips; Bone < Final.Num(); ++Bone)
		{
			if (Bone != Hips && !TargetSkeleton.BoneIsChildOf(Bone, Hips)) continue;
			Final[Bone].SetLocation(Origin + (Final[Bone].GetLocation() - Origin) * Correction);
			Final[Bone].MultiplyScale3D(FVector(Correction));
		}
	}

	const auto& Clip = *Clips[static_cast<int32>(Stage)];
	const auto* Prior = PreviousStage == EStage::None ? nullptr : Clips[static_cast<int32>(PreviousStage)].Get();
	const float Duration = Clip.GetPlayLength();
	const FAnimExtractContext Extract(Stage == EStage::HoldIdle ? FMath::Fmod(Elapsed, Duration) : FMath::Min(Elapsed, Duration));
	const FAnimExtractContext Previous(PreviousTime);
	const float Blend = FMath::SmoothStep(0.f, StageBlend, Elapsed);
	const float Weight = Stage == EStage::Equip ? Blend : Stage == EStage::Stow
		? FMath::SmoothStep(0.f, .28f, Duration - Elapsed) : 1.f;

	const auto& Donor = Clip.GetSkeleton()->GetReferenceSkeleton();
	TArray<FQuat, TInlineAllocator<192>> Motion;
	Motion.SetNumUninitialized(Donor.GetNum());
	for (const int32 Bone : SourceBones)
	{
		FTransform Local = Donor.GetRefBonePose()[Bone];
		if (Bone > DonorHips)
		{
			const FSkeletonPoseBoneIndex Track(Bone);
			Clip.GetBoneTransform(Local, Track, Extract, false);
			if (Prior && Blend < 1.f)
			{
				FTransform Earlier;
				Prior->GetBoneTransform(Earlier, Track, Previous, false);
				Local.SetRotation(FQuat::Slerp(Earlier.GetRotation(), Local.GetRotation(), Blend));
			}
		}
		const int32 Parent = Donor.GetParentIndex(Bone);
		Motion[Bone] = Parent == INDEX_NONE ? Local.GetRotation() : Motion[Parent] * Local.GetRotation();
	}

	const TArray<FTransform, TInlineAllocator<256>> Base(Final);
	const FQuat Body = Final[Hips].GetRotation() * TargetRest[Hips].GetRotation().Inverse();
	const FQuat UndoRig = RigAlignment.Inverse();
	for (int32 Bone = Hips + 1; Bone < Final.Num(); ++Bone)
	{
		const int32 Parent = TargetSkeleton.GetParentIndex(Bone);
		FTransform Local = Base[Bone].GetRelativeTransform(Base[Parent]);
		const int32 From = SourceForTarget[Bone];
		if (From != INDEX_NONE)
		{
			const FQuat Delta = RigAlignment * Motion[From] * SourceRest[From].GetRotation().Inverse() * UndoRig;
			const FQuat Aim = Final[Parent].GetRotation().Inverse() * Body * Delta * TargetRest[Bone].GetRotation();
			Local.SetRotation(FQuat::Slerp(Local.GetRotation(), Aim, Weight));
		}
		Final[Bone] = Local * Final[Parent];
	}

	const auto* Character = CastChecked<ACharacter>(GetOwner());
	const FTransform MeshWorld = Mesh->GetComponentTransform();
	const FVector Forward = MeshWorld.InverseTransformVectorNoScale(Character->GetActorForwardVector());
	const FVector Up = MeshWorld.InverseTransformVectorNoScale(FVector::UpVector);
	const double BodyScale = FMath::Clamp(Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() / 86., .65, 1.8);
	const double UnitScale = BodyScale / FMath::Max(.001, MeshWorld.GetScale3D().GetAbsMax());
	const FVector Mouth = Final[Head].GetLocation() + (Forward * 8.5 + Up * 1.5) * UnitScale;
	MouthWorld = MeshWorld.TransformPosition(Mouth);
	const auto Palm = [&]() -> FVector
	{
		if (Final.IsValidIndex(IndexFinger) && Final.IsValidIndex(MiddleFinger))
			return FMath::Lerp(Final[IndexFinger].GetLocation(), Final[MiddleFinger].GetLocation(), .45);
		const FVector Arm = Final[Hand].GetLocation() - Final[Forearm].GetLocation();
		return Final[Hand].GetLocation() + Arm.GetSafeNormal() * (6. * UnitScale);
	};
	const float Contact = Stage == EStage::Inhale ? FMath::SmoothStep(.46f, .85f, Elapsed / Duration)
		: Stage == EStage::Exhale ? 1.f - Blend : 0.f;
	if (Contact > UE_SMALL_NUMBER && Final.IsValidIndex(UpperArm) && Final.IsValidIndex(Forearm))
	{
		const FVector Grip = Palm();
		const FVector Offset = Mouth + (Grip - Mouth).GetSafeNormal() * FilterBehindGrip * UnitScale - Grip;
		const TArray<FTransform, TInlineAllocator<256>> BeforeReach(Final);
		FTransform UpperPose = Final[UpperArm];
		FTransform ElbowPose = Final[Forearm];
		FTransform HandPose = Final[Hand];
		AnimationCore::SolveTwoBoneIK(UpperPose, ElbowPose, HandPose, ElbowPose.GetLocation(),
			HandPose.GetLocation() + Offset * Contact, false, 1., 1.);
		Final[UpperArm] = UpperPose;
		for (int32 Bone = UpperArm + 1; Bone < Final.Num(); ++Bone)
		{
			if (Bone == Forearm) Final[Bone] = ElbowPose;
			else if (Bone == Hand) Final[Bone] = HandPose;
			else if (TargetSkeleton.BoneIsChildOf(Bone, UpperArm))
			{
				const int32 Parent = TargetSkeleton.GetParentIndex(Bone);
				Final[Bone] = BeforeReach[Bone].GetRelativeTransform(BeforeReach[Parent]) * Final[Parent];
			}
		}
	}
	const FVector Grip = Palm();
	const FVector Out = (Forward + .32 * (Final[Hand].GetLocation() - Final[Forearm].GetLocation()).GetSafeNormal()).GetSafeNormal();
	const FVector Axis = FMath::Lerp(Out, (Grip - Mouth).GetSafeNormal(), Contact).GetSafeNormal();
	const FTransform Props(FRotationMatrix::MakeFromX(Axis).ToQuat(), Grip - Axis * FilterBehindGrip * UnitScale, FVector(UnitScale));
	Joint->SetRelativeTransform(Props.GetRelativeTransform(Final[Hand]));
	Joint->SetVisibility((Stage != EStage::Equip || Elapsed >= Duration * .31f)
		&& (Stage != EStage::Stow || Elapsed <= Duration * .73f));
}
