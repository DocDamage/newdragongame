#include "ScalebornRiderActionComponent.h"

#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/Paths.h"
#include "ScalebornRiderAnimationComponent.h"
#include "TwoBoneIK.h"

namespace
{
	constexpr TCHAR MixamoPrefix[] = TEXT("Mixamo/");
	const FName SwimGroup(TEXT("Mixamo/Swimming"));
	const FVector MixamoLeftGrip(6.56, 0.58, -0.13);
	const FVector MixamoRightGrip(-6.56, -0.58, 0.13);
	const FVector SwordBladeDirection(0.075, -0.057, 0.996);
	const FName GreatswordGroup(TEXT("Mixamo/Great_Sword"));
	const FName LeftHand(TEXT("hand_l"));
	const FName RightHand(TEXT("hand_r"));
	const FName GreatswordReady(TEXT("Mixamo/Great_Sword/Great_Sword_Idle"));
	const FName GreatswordGuard(TEXT("Mixamo/Great_Sword/Great_Sword_Blocking_2"));
	const FName GreatswordCombo[] = {
		TEXT("Mixamo/Great_Sword/Great_Sword_Attack"), TEXT("Mixamo/Great_Sword/Great_Sword_Slash_2"),
		TEXT("Mixamo/Great_Sword/Great_Sword_Slash_4")
	};

	struct FGreatswordPalm
	{
		FVector Center;
		FQuat HiltInHand;
		FQuat Fingers[15];
	};

	struct FGreatswordHilt
	{
		FVector RightCenter;
		double LeftZ;
		FGreatswordPalm Right;
		FGreatswordPalm Left;
	};

	const FGreatswordHilt* FindGreatswordHilt(const UStaticMesh& Mesh)
	{
		// Each frame was fitted to the skinned ready-pose hand and the actual
		// handle, including clearance from the crossguard and pommel.
		static const TMap<FName, FGreatswordHilt> Hilts = {
#include "ScalebornGreatswordGripData.inl"
		};
		return Hilts.Find(Mesh.GetFName());
	}

	FTransform FitProp(const UStaticMesh& Mesh, double Length, double GripFraction, const FVector& Grip, const FVector& Direction)
	{
		const FBox Bounds = Mesh.GetBoundingBox();
		const FVector Size = Bounds.GetSize();
		const int32 Axis = Size.Z >= Size.X && Size.Z >= Size.Y ? 2 : Size.X > Size.Y ? 0 : 1;
		FVector Shaft = FVector::ZeroVector;
		Shaft[Axis] = 1.0;
		const FQuat Rotation = FQuat::FindBetweenNormals(Shaft, Direction.GetSafeNormal());
		const double Scale = Length / FMath::Max(Size[Axis], 1.0);
		FVector Pivot = Bounds.GetCenter();
		Pivot[Axis] = FMath::Lerp(Bounds.Min[Axis], Bounds.Max[Axis], GripFraction);
		return FTransform(Rotation, Grip - Rotation.RotateVector(Pivot * Scale), FVector(Scale));
	}

	double GreatswordSupportWeight(const FVector& Support)
	{
		const double Distance = Support.Length();
		const double Alignment = FVector::DotProduct(SwordBladeDirection.GetSafeNormal(), -Support.GetSafeNormal());
		return FMath::SmoothStep(4.0, 8.0, Distance) * (1.0 - FMath::SmoothStep(20.0, 29.0, Distance))
			* FMath::SmoothStep(0.30, 0.64, Alignment);
	}

	FTransform FitGreatswordProp(const UStaticMesh& Mesh, const USkeletalMeshComponent& RiderMesh, double TargetLength = 138.0, bool bTwoHanded = true)
	{
		const FBox Bounds = Mesh.GetBoundingBox();
		const FGreatswordHilt* Hilt = FindGreatswordHilt(Mesh);
		const bool bUpright = Hilt ? (Hilt->RightCenter.Z < Bounds.GetCenter().Z) : false;
		const FVector Pivot = Hilt ? Hilt->RightCenter : FVector(0.0, 0.0, FMath::Lerp(Bounds.Min.Z, Bounds.Max.Z, 0.84));
		const double Scale = TargetLength > 0.0 ? TargetLength / FMath::Max(Bounds.GetSize().Z, 1.0) : 1.0;
		const FVector RestBlade = SwordBladeDirection.GetSafeNormal();
		FVector Blade = RestBlade;
		if (bTwoHanded)
		{
			const FTransform Right = RiderMesh.GetSocketTransform(RightHand);
			const FVector Left = RiderMesh.GetSocketTransform(LeftHand).TransformPosition(MixamoLeftGrip);
			const FVector Support = Right.InverseTransformPosition(Left) - MixamoRightGrip;
			const FVector TwoHandBlade = -Support.GetSafeNormal();
			const double TwoHandWeight = GreatswordSupportWeight(Support);
			Blade = FMath::Lerp(RestBlade, TwoHandBlade, TwoHandWeight).GetSafeNormal();
		}
		const FQuat Flip = bUpright ? FQuat::Identity : FQuat(FVector::ForwardVector, PI);
		const FQuat Rotation = FQuat::FindBetweenNormals(FVector::UpVector, Blade) * Flip;
		return FTransform(Rotation, MixamoRightGrip - Rotation.RotateVector(Pivot * Scale), FVector(Scale));
	}

	FString DisplayMixamo(FString Label)
	{
		Label.ReplaceInline(TEXT("_"), TEXT(" "));
		return Label;
	}
}

bool UScalebornRiderActionComponent::CanBrowseMixamo() const
{
	return CanUseActions() && Rider && Rider->GetController() && !Animation->IsSeated()
		&& (IsOnFoot() || Rider->GetCharacterMovement()->IsSwimming()) && FishingPhase == EScalebornFishingPhase::Idle;
}

void UScalebornRiderActionComponent::CycleMixamoAnimation(bool bGroup, bool bReverse)
{
	if (!CanBrowseMixamo() || CombatAction != ECombatAction::None)
	{
		return;
	}
	const bool bSwimming = Rider->GetCharacterMovement()->IsSwimming();
	const TArray<FName> Available = Animation->GetRiderAnimationIds();
	TArray<FName> Groups;
	for (const FName Clip : Available)
	{
		const FString Name = Clip.ToString();
		if (Name.StartsWith(MixamoPrefix))
		{
			const FName Group(*FPaths::GetPath(Name));
			if (!bSwimming || Group == SwimGroup)
			{
				Groups.AddUnique(Group);
			}
		}
	}
	if (Groups.IsEmpty())
	{
		return;
	}

	const int32 CurrentGroup = Groups.IndexOfByKey(MixamoGroup);
	const bool bChangeGroup = bGroup || CurrentGroup == INDEX_NONE;
	if (bChangeGroup)
	{
		const int32 Next = CurrentGroup == INDEX_NONE ? (bReverse ? Groups.Num() - 1 : 0)
			: (CurrentGroup + (bReverse ? Groups.Num() - 1 : 1)) % Groups.Num();
		MixamoGroup = Groups[Next];
	}
	const FString Prefix = MixamoGroup.ToString() + TEXT("/");
	const TArray<FName> Clips = Available.FilterByPredicate([&Prefix](FName Clip) { return Clip.ToString().StartsWith(Prefix); });
	if (!Clips.IsEmpty())
	{
		const int32 CurrentClip = Clips.IndexOfByKey(MixamoSelection);
		const int32 Next = bChangeGroup || CurrentClip == INDEX_NONE ? 0
			: (CurrentClip + (bReverse ? Clips.Num() - 1 : 1)) % Clips.Num();
		MixamoSelection = Clips[Next];
		bMixamoBrowserVisible = true;
	}
}

FString UScalebornRiderActionComponent::GetMixamoPrompt() const
{
	if (!bMixamoBrowserVisible || MixamoSelection.IsNone() || (!CanBrowseMixamo() && CombatAction != ECombatAction::MixamoMotion))
	{
		return FString();
	}
	return FString::Printf(TEXT("Mixamo / %s  |  %s"), *DisplayMixamo(FPaths::GetCleanFilename(MixamoGroup.ToString())),
		*DisplayMixamo(FPaths::GetCleanFilename(MixamoSelection.ToString())));
}

void UScalebornRiderActionComponent::PlayMixamoAnimation()
{
	if (CombatAction == ECombatAction::MixamoMotion)
	{
		Animation->StopRiderAnimation();
		CombatAction = ECombatAction::None;
		ClearMixamoProps();
		return;
	}
	if (!CanBrowseMixamo() || CombatAction != ECombatAction::None)
	{
		return;
	}
	if (MixamoSelection.IsNone() || (Rider->GetCharacterMovement()->IsSwimming() && MixamoGroup != SwimGroup))
	{
		CycleMixamoAnimation(false, false);
	}
	const float Length = Animation->GetClipLength(MixamoSelection);
	if (Length <= 0.f || !BeginCombat(ECombatAction::MixamoMotion, MixamoSelection, false, FMath::Min(1.f, Length / 0.35f)))
	{
		return;
	}
	bMixamoBrowserVisible = true;
	StopParagonLocomotion();
	Rider->GetCharacterMovement()->StopMovementImmediately();
	Rider->SetActorRotation(FRotator(0.f, Rider->GetController()->GetControlRotation().Yaw, 0.f));
	ShowMixamoProps();
}

void UScalebornRiderActionComponent::ShowMixamoProps()
{
	const FName Group(*FPaths::GetPath(ActionClip.ToString()));
	const auto Show = [this](bool bLeft, UStaticMesh* Mesh, FName Socket, double Length, double GripFraction,
		const FVector& Grip, const FVector& Direction)
	{
		if (Mesh)
		{
			ShowAnimationProp(bLeft, Mesh, Socket, FitProp(*Mesh, Length, GripFraction, Grip, Direction));
		}
	};
	const FString Clip = ActionClip.ToString();
	if (Group == FName(TEXT("Mixamo/Torch")))
	{
		Show(true, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/CastleTown/Static_Mesh/Props/SM_Torch_A.SM_Torch_A")),
			LeftHand, 55.0, 0.29, MixamoLeftGrip, FVector(0.10, 0.53, -0.84));
	}
	else if (Group == FName(TEXT("Mixamo/Pro_Longbow")) && !Clip.Contains(TEXT("Unarmed")) && BowMeshes.IsValidIndex(BowModel))
	{
		Show(true, BowMeshes[BowModel], LeftHand, 146.0, 0.50, MixamoLeftGrip, FVector(0.608, 0.340, -0.717));
	}
	else if (Group == GreatswordGroup)
	{
		UStaticMesh* Sword = GreatswordMeshes.IsValidIndex(GreatswordModel) ? GreatswordMeshes[GreatswordModel].Get() : SwordLoadoutMesh.Get();
		if (Sword) ShowAnimationProp(false, Sword, RightHand, FitGreatswordProp(*Sword, *Rider->GetMesh()));
	}
	else if (Group == FName(TEXT("Mixamo/Sword_And_Shield")) || Clip == TEXT("Mixamo/Actions/Sheathing_Sword"))
	{
		if (UStaticMesh* Sword = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/CastleTown/Static_Mesh/Props/SM_Sword_01.SM_Sword_01")))
		{
			ShowAnimationProp(false, Sword, RightHand, FitGreatswordProp(*Sword, *Rider->GetMesh(), 96.0, false));
		}
		if (Group == FName(TEXT("Mixamo/Sword_And_Shield")))
		{
			Show(true, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/CastleTown/Static_Mesh/Props/SM_Shield_01.SM_Shield_01")),
				TEXT("lowerarm_l"), 64.0, 0.50, FVector(13.0, -7.0, 0.0), FVector(0.0, 0.0, -1.0));
		}
	}
	if ((MixamoLeftProp && MixamoLeftProp->IsVisible()) || (MixamoRightProp && MixamoRightProp->IsVisible()))
	{
		HideWeaponsForAnimation();
	}
}

void UScalebornRiderActionComponent::ShowAnimationProp(bool bLeftSlot, UStaticMesh* Mesh, FName Socket, const FTransform& Grip)
{
	if (!Mesh)
	{
		return;
	}
	TObjectPtr<UStaticMeshComponent>& Prop = bLeftSlot ? MixamoLeftProp : MixamoRightProp;
	if (!Prop)
	{
		Prop = MakeProp(bLeftSlot ? TEXT("MixamoLeftProp") : TEXT("MixamoRightProp"), Mesh);
	}
	Prop->SetStaticMesh(Mesh);
	Prop->AttachToComponent(Rider->GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, Socket);
	Prop->SetRelativeTransform(Grip);
	Prop->SetVisibility(true);
}

void UScalebornRiderActionComponent::HideWeaponsForAnimation()
{
	for (UStaticMeshComponent* Weapon : { HeldWeapon.Get(), OffHandWeapon.Get(), RightBlade.Get(), LeftBlade.Get(),
		UpperBowstring.Get(), LowerBowstring.Get(), NockedArrow.Get() })
	{
		if (Weapon && Weapon->IsVisible())
		{
			HiddenMixamoWeapons.Add(Weapon);
			Weapon->SetVisibility(false, true);
		}
	}
}

void UScalebornRiderActionComponent::ClearMixamoProps()
{
	for (UStaticMeshComponent* Prop : {MixamoRightProp.Get(), MixamoLeftProp.Get()})
	{
		if (Prop && Prop->IsVisible())
		{
			Prop->SetVisibility(false);
		}
	}
	for (const TWeakObjectPtr<UStaticMeshComponent>& Weapon : HiddenMixamoWeapons)
	{
		if (Weapon.IsValid())
		{
			Weapon->SetVisibility(true, true);
		}
	}
	HiddenMixamoWeapons.Reset();
}

bool UScalebornRiderActionComponent::UsesSwordLoadout() const
{
	return EquippedWeapon == EScalebornRiderWeapon::GreatSword || EquippedWeapon == EScalebornRiderWeapon::SwordShield;
}

void UScalebornRiderActionComponent::SetSwordLoadoutProps(UStaticMesh* Sword)
{
	if (EquippedWeapon == EScalebornRiderWeapon::GreatSword)
	{
		HeldWeapon->SetRelativeTransform(FitGreatswordProp(*Sword, *Rider->GetMesh(), 138.0, true));
		return;
	}
	HeldWeapon->SetRelativeTransform(FitGreatswordProp(*Sword, *Rider->GetMesh(), 96.0, false));
	UStaticMesh* Shield = ShieldMeshes.IsValidIndex(ShieldModel) ? ShieldMeshes[ShieldModel].Get()
		: LoadObject<UStaticMesh>(nullptr, TEXT("/Game/CastleTown/Static_Mesh/Props/SM_Shield_01.SM_Shield_01"));
	if (!Shield) return;
	if (!EquippedShield)
	{
		EquippedShield = MakeProp(TEXT("EquippedShield"), Shield);
		EquippedShield->AttachToComponent(Rider->GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("lowerarm_l"));
	}
	EquippedShield->SetStaticMesh(Shield);
	EquippedShield->SetRelativeTransform(FitProp(*Shield, 64.0, 0.50, FVector(13.0, -7.0, 0.0), FVector(0.0, 0.0, -1.0)));
}

void UScalebornRiderActionComponent::UpdateGreatswordGrip()
{
	USkeletalMeshComponent& Mesh = *Rider->GetMesh();
	USkeletalMesh* PoseMesh = Mesh.GetSkeletalMeshAsset();
	if (!PoseMesh) return;

	const FReferenceSkeleton& Skeleton = PoseMesh->GetRefSkeleton();
	if (GreatswordPoseMesh.Get() != PoseMesh)
	{
		GreatswordPoseMesh = PoseMesh;
		GreatswordFingerIndices.Reset();
		static const TCHAR* const Fingers[] = {TEXT("thumb"), TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky")};
		for (const TCHAR* Side : {TEXT("r"), TEXT("l")})
		{
			for (int32 Digit = 0; Digit < UE_ARRAY_COUNT(Fingers); ++Digit)
			{
				for (int32 Joint = 0; Joint < 3; ++Joint)
				{
					const FName Bone(*FString::Printf(TEXT("%s_%02d_%s"), Fingers[Digit], Joint + 1, Side));
					const int32 Index = Skeleton.FindBoneIndex(Bone);
					if (Index != INDEX_NONE) GreatswordFingerIndices.Add(Index, static_cast<uint8>(Digit * 3 + Joint));
				}
			}
		}
	}

	auto& Final = const_cast<TArray<FTransform>&>(Mesh.GetComponentSpaceTransforms());
	const int32 Right = Mesh.GetBoneIndex(RightHand);
	const int32 Left = Mesh.GetBoneIndex(LeftHand);

	const auto ApplySingleHandGrip = [&](UStaticMeshComponent* Weapon, int32 HandIndex, const FGreatswordPalm& Palm,
		const FVector& HiltCenter, const FTransform& AnimatedGrip, const TArray<FTransform, TInlineAllocator<384>>& BasePose)
	{
		if (!Weapon || !Final.IsValidIndex(HandIndex)) return;
		const FQuat HandFrame = Palm.HiltInHand.GetNormalized();
		const FQuat Natural = BasePose[HandIndex].GetRotation() * HandFrame;
		const FVector Axis = (AnimatedGrip * BasePose[HandIndex]).GetUnitAxis(EAxis::Z);
		const FQuat SwordRotation = (FQuat::FindBetweenNormals(Natural.GetAxisZ(), Axis) * Natural).GetNormalized();
		Final[HandIndex].SetRotation((SwordRotation * HandFrame.Inverse()).GetNormalized());
		const FVector Scale = AnimatedGrip.GetScale3D();
		const FTransform SwordPose(SwordRotation,
			Final[HandIndex].TransformPosition(Palm.Center) - SwordRotation.RotateVector(HiltCenter * Scale), Scale);
		for (int32 Index = HandIndex + 1; Index < Final.Num(); ++Index)
		{
			if (!Skeleton.BoneIsChildOf(Index, HandIndex)) continue;
			const int32 Parent = Skeleton.GetParentIndex(Index);
			FTransform Local = BasePose[Index].GetRelativeTransform(BasePose[Parent]);
			if (const uint8* Finger = GreatswordFingerIndices.Find(Index))
			{
				Local.SetRotation(Palm.Fingers[*Finger].GetNormalized());
			}
			Final[Index] = Local * Final[Parent];
		}
		Weapon->SetRelativeTransform(SwordPose.GetRelativeTransform(Final[HandIndex]));
	};

	const auto SocketGrip = [this](FName SocketName) -> FTransform
	{
		if (const USkeletalMeshSocket* Socket = BladeSocketSkeleton ? BladeSocketSkeleton->FindSocket(SocketName) : nullptr)
		{
			return FTransform(Socket->RelativeRotation, Socket->RelativeLocation, Socket->RelativeScale);
		}
		return FTransform::Identity;
	};

	// 1. Katana blades (Single & Dual Katana, plus catalog preview)
	auto TryKatana = [&](UStaticMeshComponent* Blade, int32 HandIndex, FName SocketName, bool bLeftSide)
	{
		if (!Blade || !Blade->IsVisible() || Blade->GetAttachParent() != &Mesh || !Blade->GetStaticMesh()) return;
		const FGreatswordHilt* Hilt = FindGreatswordHilt(*Blade->GetStaticMesh());
		if (!Hilt) return;
		const TArray<FTransform, TInlineAllocator<384>> BasePose(Final);
		const FGreatswordPalm& Palm = bLeftSide ? Hilt->Left : Hilt->Right;
		const FVector Center = bLeftSide ? FVector(Hilt->RightCenter.X, Hilt->RightCenter.Y, Hilt->LeftZ) : Hilt->RightCenter;
		ApplySingleHandGrip(Blade, HandIndex, Palm, Center, SocketGrip(SocketName), BasePose);
	};
	TryKatana(RightBlade.Get(), Right, TEXT("RightKatanaHandSocket"), false);
	TryKatana(LeftBlade.Get(), Left, TEXT("LeftKatanaHandSocket"), true);
	if (MixamoRightProp && MixamoRightProp->IsVisible() && MixamoRightProp->GetStaticMesh() == BladeMesh)
	{
		TryKatana(MixamoRightProp.Get(), Right, TEXT("RightKatanaHandSocket"), false);
	}
	if (MixamoLeftProp && MixamoLeftProp->IsVisible() && MixamoLeftProp->GetStaticMesh() == BladeMesh)
	{
		TryKatana(MixamoLeftProp.Get(), Left, TEXT("LeftKatanaHandSocket"), true);
	}

	// 2. Loadout swords (GreatSword, SwordShield, ShatteredOath) & Mixamo sword props
	UStaticMeshComponent* Sword = nullptr;
	bool bTwoHanded = false;
	double TargetLength = 96.0;
	if (MixamoRightProp && MixamoRightProp->IsVisible() && MixamoRightProp->GetStaticMesh() != BladeMesh)
	{
		const FName Group(*FPaths::GetPath(ActionClip.ToString()));
		if (Group == GreatswordGroup)
		{
			Sword = MixamoRightProp.Get();
			bTwoHanded = true;
			TargetLength = 138.0;
		}
		else if (Group == FName(TEXT("Mixamo/Sword_And_Shield")) || ActionClip == TEXT("Mixamo/Actions/Sheathing_Sword"))
		{
			Sword = MixamoRightProp.Get();
		}
	}
	else if (HeldWeapon && HeldWeapon->IsVisible() && (UsesSwordLoadout() || EquippedWeapon == EScalebornRiderWeapon::ShatteredOath))
	{
		Sword = HeldWeapon.Get();
		bTwoHanded = EquippedWeapon == EScalebornRiderWeapon::GreatSword;
		TargetLength = bTwoHanded ? 138.0 : (EquippedWeapon == EScalebornRiderWeapon::ShatteredOath ? 0.0 : 96.0);
	}
	if (!Sword || !Sword->GetStaticMesh()) return;

	const UStaticMesh& SwordMesh = *Sword->GetStaticMesh();
	const FGreatswordHilt* Hilt = FindGreatswordHilt(SwordMesh);
	const FTransform AnimatedGrip = FitGreatswordProp(SwordMesh, Mesh, TargetLength, bTwoHanded);
	if (!Hilt)
	{
		Sword->SetRelativeTransform(AnimatedGrip);
		return;
	}

	const TArray<FTransform, TInlineAllocator<384>> Base(Final);
	if (!bTwoHanded)
	{
		ApplySingleHandGrip(Sword, Right, Hilt->Right, Hilt->RightCenter, AnimatedGrip, Base);
		return;
	}

	const int32 RightUpper = Mesh.GetBoneIndex(TEXT("upperarm_r"));
	const int32 RightElbow = Mesh.GetBoneIndex(TEXT("lowerarm_r"));
	const int32 LeftUpper = Mesh.GetBoneIndex(TEXT("upperarm_l"));
	const int32 LeftElbow = Mesh.GetBoneIndex(TEXT("lowerarm_l"));
	if (!(Final.IsValidIndex(Right) && Final.IsValidIndex(Left) && Final.IsValidIndex(RightUpper)
		&& Final.IsValidIndex(RightElbow) && Final.IsValidIndex(LeftUpper) && Final.IsValidIndex(LeftElbow))) return;

	const FVector Support = Base[Right].InverseTransformPosition(Base[Left].TransformPosition(MixamoLeftGrip)) - MixamoRightGrip;
	const FName Clip = Animation->GetActiveRiderAnimation();
	const bool bBraced = Clip == GreatswordReady || MakeArrayView(GreatswordCombo).Contains(Clip) || (bGuardHeld && (Clip == GreatswordGuard
		|| CombatAction == ECombatAction::GuardIntro || CombatAction == ECombatAction::Guard));
	const double SupportWeight = bBraced ? 1. : GreatswordSupportWeight(Support);
	const FQuat RightFrame = Hilt->Right.HiltInHand.GetNormalized();
	const FQuat Natural = Base[Right].GetRotation() * RightFrame;
	const FVector Axis = (AnimatedGrip * Base[Right]).GetUnitAxis(EAxis::Z);
	const FQuat SwordRotation = (FQuat::FindBetweenNormals(Natural.GetAxisZ(), Axis) * Natural).GetNormalized();
	Final[Right].SetRotation((SwordRotation * RightFrame.Inverse()).GetNormalized());
	const FVector Scale = AnimatedGrip.GetScale3D();
	FTransform SwordPose(SwordRotation,
		Final[Right].TransformPosition(Hilt->Right.Center) - SwordRotation.RotateVector(Hilt->RightCenter * Scale), Scale);

	bool bShiftedRightArm = false;
	if (SupportWeight > UE_SMALL_NUMBER)
	{
		const FQuat LeftRotation = (SwordRotation * Hilt->Left.HiltInHand.GetNormalized().Inverse()).GetNormalized();
		const FVector SupportCenter(Hilt->RightCenter.X, Hilt->RightCenter.Y, Hilt->LeftZ);
		FVector LeftTarget = SwordPose.TransformPosition(SupportCenter)
			- LeftRotation.RotateVector(Hilt->Left.Center * Base[Left].GetScale3D());
		const double ReachWeight = FMath::SmoothStep(.55, .95, SupportWeight);
		if (ReachWeight > UE_SMALL_NUMBER)
		{
			// Keep the handle within the left arm's reach during a two-handed pose.
			// Shift both hands together instead of stretching the support arm.
			const FVector Shoulder = Base[LeftUpper].GetLocation();
			const FVector Elbow = Base[LeftElbow].GetLocation();
			const double Reach = FVector::Distance(Shoulder, Elbow) + FVector::Distance(Elbow, Base[Left].GetLocation()) - 0.15;
			const FVector Shift = (Shoulder + (LeftTarget - Shoulder).GetClampedToMaxSize(Reach) - LeftTarget).GetClampedToMaxSize(8.0) * ReachWeight;
			bShiftedRightArm = !Shift.IsNearlyZero(.01);
			if (bShiftedRightArm)
			{
				const FQuat RightRotation = Final[Right].GetRotation();
				AnimationCore::SolveTwoBoneIK(Final[RightUpper], Final[RightElbow], Final[Right], Base[RightElbow].GetLocation(),
					Base[Right].GetLocation() + Shift, false, 1., 1.);
				Final[Right].SetRotation(RightRotation);
				const FVector AppliedShift = Final[Right].GetLocation() - Base[Right].GetLocation();
				SwordPose.AddToTranslation(AppliedShift);
				LeftTarget += AppliedShift;
			}
		}
		AnimationCore::SolveTwoBoneIK(Final[LeftUpper], Final[LeftElbow], Final[Left], Base[LeftElbow].GetLocation(),
			FMath::Lerp(Base[Left].GetLocation(), LeftTarget, SupportWeight), false, 1., 1.);
		Final[Left].SetRotation(FQuat::Slerp(Base[Left].GetRotation(), LeftRotation, SupportWeight).GetNormalized());
	}

	for (int32 Index = FMath::Min(LeftUpper, bShiftedRightArm ? RightUpper : Right) + 1; Index < Final.Num(); ++Index)
	{
		if (Index == RightUpper || Index == LeftUpper || Index == RightElbow || Index == LeftElbow || Index == Right || Index == Left) continue;
		const bool bRight = Skeleton.BoneIsChildOf(Index, Right);
		const bool bRightArm = bShiftedRightArm && Skeleton.BoneIsChildOf(Index, RightUpper);
		const bool bLeftArm = SupportWeight > UE_SMALL_NUMBER && Skeleton.BoneIsChildOf(Index, LeftUpper);
		if (!bRight && !bRightArm && !bLeftArm) continue;
		const int32 Parent = Skeleton.GetParentIndex(Index);
		FTransform Local = Base[Index].GetRelativeTransform(Base[Parent]);
		if (const uint8* Finger = GreatswordFingerIndices.Find(Index))
		{
			const FGreatswordPalm& Palm = bRight ? Hilt->Right : Hilt->Left;
			Local.SetRotation(FQuat::Slerp(Local.GetRotation(), Palm.Fingers[*Finger].GetNormalized(), bRight ? 1. : SupportWeight).GetNormalized());
		}
		Final[Index] = Local * Final[Parent];
	}
	Sword->SetRelativeTransform(SwordPose.GetRelativeTransform(Final[Right]));
}

void UScalebornRiderActionComponent::SetTorchProp(UStaticMesh* Torch)
{
	const FTransform Grip = FitProp(*Torch, 55.0, 0.29, MixamoLeftGrip, FVector(0.10, 0.53, -0.84));
	HeldWeapon->SetRelativeTransform(Grip);
	if (!TorchLight)
	{
		TorchLight = NewObject<UPointLightComponent>(Rider, TEXT("ScarlettTorchLight"));
		TorchLight->SetupAttachment(HeldWeapon);
		TorchLight->SetAttenuationRadius(575.f);
		TorchLight->SetIntensity(1500.f);
		TorchLight->SetLightColor(FLinearColor(1.f, 0.43f, 0.16f));
		Rider->AddInstanceComponent(TorchLight);
		TorchLight->RegisterComponent();
	}
	const FBox Bounds = Torch->GetBoundingBox();
	const FVector Size = Bounds.GetSize();
	const int32 Axis = Size.Z >= Size.X && Size.Z >= Size.Y ? 2 : Size.X > Size.Y ? 0 : 1;
	FVector Wick = Bounds.GetCenter();
	Wick[Axis] = Bounds.Max[Axis];
	TorchLight->SetRelativeLocation(Wick);
}

void UScalebornRiderActionComponent::SetTorchLit(bool bLit)
{
	if (TorchLight) TorchLight->SetVisibility(bLit);
}

void UScalebornRiderActionComponent::InspectWithTorch()
{
	if (!CanUseActions() || !IsOnFoot() || CombatAction != ECombatAction::None) return;
	const FRotator Look = Rider->GetController()->GetControlRotation();
	const double Pitch = FRotator::NormalizeAxis(Look.Pitch);
	const FName DefaultClip(Pitch > 24.0 ? TEXT("Mixamo/Torch/Standing_Torch_Inspect_Upward")
		: Pitch < -24.0 ? TEXT("Mixamo/Torch/Standing_Torch_Inspect_Downward") : TEXT("Mixamo/Torch/Standing_Torch_Inspect_Forward"));
	if (BeginCombat(ECombatAction::React, ResolveGameplayAnimation(DefaultClip), false, 1.f, true))
	{
		Rider->GetCharacterMovement()->StopMovementImmediately();
		Rider->SetActorRotation(FRotator(0.0, Look.Yaw, 0.0));
	}
}
