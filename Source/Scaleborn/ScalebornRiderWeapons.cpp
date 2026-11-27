#include "ScalebornRiderActionComponent.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ScalebornArrow.h"
#include "ScalebornRiderAnimationComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const FName BowDraw(TEXT("Fab/Archery/Draw"));
	const FName BowReady(TEXT("Fab/Archery/Ready"));
	const FName BowRelease(TEXT("Fab/Archery/Release"));
	const FName AirBowDraw(TEXT("Fab/AgileCombat/AirBowDraw"));
	const FName AirBowHold(TEXT("Fab/AgileCombat/AirBowHold"));
	const FName AirBowRelease(TEXT("Fab/AgileCombat/AirBowRelease"));
	const FName BowWalk(TEXT("Fab/Archery/Walk"));
	const FName BowRun(TEXT("Fab/Archery/Run"));
	const FName MountedBowEquip(TEXT("Riding/Bow_Arrow/Enquip__UnEquip/AS_Equip"));
	const FName MountedBowStow(TEXT("Riding/Bow_Arrow/Enquip__UnEquip/AS_UnEquip"));
	const FName MountedBowHeld(TEXT("Fab/MountedBow/Held"));
	const FName AxeIdle(TEXT("Fab/Warrax/Idle"));
	const FName AxeWalk(TEXT("Fab/Warrax/Walk"));
	const FName AxeRun(TEXT("Fab/Warrax/Run"));
	const FName LeftHand(TEXT("hand_l"));
	const FName RightHand(TEXT("hand_r"));
	const FName QuiverBone(TEXT("spine_03"));
	const FVector LeftGrip(6.56f, 0.58f, -0.13f);
	const FVector RightGrip(-6.56f, -0.58f, 0.13f);
	constexpr float MountedBowRaiseTime = 0.24f;
	constexpr float GroundNockTime = 0.13f;
	constexpr float BowstringSettleTime = 0.20f;
	constexpr float MountedRenockStart = 0.72f;
	constexpr float MountedRenockEnd = 0.86f;
	constexpr int32 BowLimbFlexDataIndex = 8;

	struct FBowShape
	{
		FVector Grip;
		FVector UpperTip;
		FVector LowerTip;
		float ForwardSign;
		float TipBend;
		float TipTuck;
		float CordRadius;
		FLinearColor CordColor;
	};

	// Grip and string anchors are in each imported mesh's local space, in centimeters.
	const FBowShape BowShapes[] = {
		{ FVector(-55, 0, 0), FVector(29.75, 0.11, 204.86), FVector(29.75, 0.11, -204.66), -1.f,
			34.f, 12.f, 0.37f, FLinearColor(0.36f, 0.23f, 0.12f) },
		{ FVector(0, -2.77, 0), FVector(-63.47, -2.77, 189.62), FVector(-63.47, -2.77, -189.42), 1.f,
			25.f, 8.f, 0.33f, FLinearColor(0.11f, 0.073f, 0.049f) },
		{ FVector(-13, 0, 0), FVector(16.02, 0, 77.38), FVector(15.89, 0, -77.45), -1.f,
			18.f, 6.f, 0.25f, FLinearColor(0.40f, 0.58f, 0.69f) },
	};

	struct FMountedBowPose
	{
		FName Aim;
		FName Release;
		FVector Direction;
	};

	// Directions follow the mounted clips' arrow axis in the rider mesh's space.
	const FMountedBowPose MountedBowPoses[] = {
		{ TEXT("Riding/Bow_Arrow/Offset/AS_Aim_Forward"), TEXT("Fab/MountedBow/ReleaseForward"), FVector(0.17, 0.98, 0.04) },
		{ TEXT("Riding/Bow_Arrow/Offset/AS_Aim_Left"), TEXT("Fab/MountedBow/ReleaseLeft"), FVector(1.00, 0.07, -0.05) },
		{ TEXT("Riding/Bow_Arrow/Offset/AS_Aim_Right"), TEXT("Fab/MountedBow/ReleaseRight"), FVector(-0.89, 0.45, -0.04) },
		{ TEXT("Riding/Bow_Arrow/Offset/AS_Aim_Down_Left"), TEXT("Fab/MountedBow/ReleaseDownLeft"), FVector(0.81, 0.28, -0.51) },
		{ TEXT("Riding/Bow_Arrow/Offset/AS_Aim_Down_Right"), TEXT("Fab/MountedBow/ReleaseDownRight"), FVector(-0.10, 0.91, -0.40) },
		{ TEXT("Riding/Bow_Arrow/Offset/AS_Aim_Down_Full_Left"), TEXT("Fab/MountedBow/ReleaseDownFullLeft"), FVector(0.44, 0.54, -0.72) },
		{ TEXT("Riding/Bow_Arrow/Offset/AS_Aim_Down_Full_Right"), TEXT("Fab/MountedBow/ReleaseDownFullRight"), FVector(-0.55, 0.27, -0.79) },
	};

	int32 SelectMountedBowPose(const USkeletalMeshComponent& Mesh, const APlayerController& Controller, int32 Previous)
	{
		FVector ViewLocation;
		FRotator ViewRotation;
		Controller.GetPlayerViewPoint(ViewLocation, ViewRotation);
		const FVector Direction = Mesh.GetComponentQuat().UnrotateVector(ViewRotation.Vector());
		int32 Best = 0;
		double BestScore = -2.0;
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(MountedBowPoses); ++Index)
		{
			const double Score = FVector::DotProduct(Direction, MountedBowPoses[Index].Direction)
				+ (Index == Previous ? 0.04 : 0.0);
			if (Score > BestScore)
			{
				Best = Index;
				BestScore = Score;
			}
		}
		return Best;
	}

	bool IsWeaponLocomotion(FName Clip)
	{
		return Clip == BowReady || Clip == BowWalk || Clip == BowRun || Clip == MountedBowHeld
			|| Clip == AxeIdle || Clip == AxeWalk || Clip == AxeRun;
	}
}

void UScalebornRiderActionComponent::LoadWeaponMeshes()
{
	for (const TCHAR* Path : {
		TEXT("/Game/Atris_axes/Meshes/SM_axe3"), TEXT("/Game/Atris_axes/Meshes/SM_axe2"),
		TEXT("/Game/Atris_axes/Meshes/SM_axe4"), TEXT("/Game/Atris_axes/Meshes/SM_axe5"),
		TEXT("/Game/Atris_axes/Meshes/SM_axe6"), TEXT("/Game/Atris_axes/Meshes/SM_axe7a"),
		TEXT("/Game/Atris_axes/Meshes/SM_axe8") })
	{
		ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(Path);
		AxeMeshes.Add(Mesh.Object);
	}
	for (const TCHAR* Path : {
		TEXT("/Game/Scaleborn/Rider/Weapons/BowFlex/SM_AnimalSkinBow"),
		TEXT("/Game/Scaleborn/Rider/Weapons/BowFlex/SM_DarkBow"),
		TEXT("/Game/Scaleborn/Rider/Weapons/BowFlex/SM_EtherealBow") })
	{
		ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(Path);
		BowMeshes.Add(Mesh.Object);
	}
	static ConstructorHelpers::FObjectFinder<UStaticMesh> QuiverAsset(TEXT("/Game/Scaleborn/Rider/Weapons/LeatherQuiver/historic_medieval_weapon_quiver_leather_full_01_xiwkfdk_high/StaticMeshes/SM_LeatherQuiver"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ArrowAsset(TEXT("/Game/Scaleborn/Rider/Weapons/WoodArrow/historic_medieval_weapon_arrow_wood_03_xjsjfcp_high/StaticMeshes/SM_WoodArrow"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> CordMaterial(TEXT("/Game/Scaleborn/Rider/Weapons/Bowstrings/M_Bowstring"));
	QuiverMesh = QuiverAsset.Object;
	ArrowMesh = ArrowAsset.Object;
	BowstringBaseMaterial = CordMaterial.Object;
}

void UScalebornRiderActionComponent::ToggleWeapon(EScalebornRiderWeapon Weapon)
{
	if (!CanUseActions() || FishingPhase != EScalebornFishingPhase::Idle)
	{
		return;
	}
	if (Weapon == EScalebornRiderWeapon::Bow && GetMountedBowController())
	{
		ToggleMountedBow();
		return;
	}
	if (!IsOnFoot() && !IsAirborne())
	{
		return;
	}
	const EComboWeapon Next = Weapon == EquippedWeapon ? EComboWeapon::Unarmed
		: Weapon == EScalebornRiderWeapon::Axe ? EComboWeapon::Axe : EComboWeapon::Bow;
	if (QueueWeaponCombo(Next))
	{
		return;
	}
	EndBowAction();
	if (CombatAction == ECombatAction::None)
	{
		SetEquippedWeapon(Weapon == EquippedWeapon ? EScalebornRiderWeapon::None : Weapon);
	}
}

void UScalebornRiderActionComponent::CycleWeaponModel()
{
	if (!CanUseActions() || CombatAction != ECombatAction::None || (!IsOnFoot() && !GetMountedBowController()))
	{
		return;
	}
	if (EquippedWeapon == EScalebornRiderWeapon::Axe)
	{
		AxeModel = (AxeModel + 1) % AxeMeshes.Num();
		SetEquippedWeapon(EquippedWeapon);
	}
	else if (EquippedWeapon == EScalebornRiderWeapon::Bow)
	{
		BowModel = (BowModel + 1) % BowMeshes.Num();
		SetEquippedWeapon(EquippedWeapon);
	}
}

void UScalebornRiderActionComponent::SetEquippedWeapon(EScalebornRiderWeapon Weapon)
{
	const bool bBow = Weapon == EScalebornRiderWeapon::Bow;
	const bool bAxe = Weapon == EScalebornRiderWeapon::Axe;
	UStaticMesh* Model = bBow ? BowMeshes[BowModel].Get() : bAxe ? AxeMeshes[AxeModel].Get() : nullptr;
	if ((bBow || bAxe) && (!Model || (bBow && !ArrowMesh)))
	{
		return;
	}
	if (Weapon != EquippedWeapon)
	{
		EndBowAction();
		if (IsWeaponLocomotion(Animation->GetActiveRiderAnimation()))
		{
			Animation->StopRiderAnimation();
		}
		bBowAimHeld = false;
	}
	EquippedWeapon = Weapon;
	if (Model)
	{
		SetBladeStyle(EScalebornBladeStyle::None);
		bGuardHeld = false;
		if (!HeldWeapon)
		{
			HeldWeapon = MakeProp(TEXT("HeldWeapon"), Model);
		}
		HeldWeapon->SetStaticMesh(Model);
		HeldWeapon->SetBoundsScale(bBow ? 1.2f : 1.f);
		HeldWeapon->AttachToComponent(Rider->GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale,
			bBow ? LeftHand : RightHand);
		if (bBow)
		{
			const FBowShape& Shape = BowShapes[BowModel];
			const float Scale = 73.f / Model->GetBounds().BoxExtent.Z;
			const bool bMounted = Animation->IsSeated();
			const FVector Forward = bMounted ? FVector(0.895, -0.020, 0.449) : FVector(0.705, -0.645, 0.293);
			const FVector Up = bMounted ? FVector(0.320, 0.714, -0.635) : FVector(0.608, 0.340, -0.717);
			const FQuat Rotation = FRotationMatrix::MakeFromXZ(Forward * Shape.ForwardSign, Up).ToQuat();
			const FVector Offset = LeftGrip - Rotation.RotateVector(Shape.Grip * Scale);
			HeldWeapon->SetRelativeTransform(FTransform(Rotation, Offset, FVector(Scale)));
			SetUpBowstring();
			if (!Quiver && QuiverMesh)
			{
				Quiver = MakeProp(TEXT("BowQuiver"), QuiverMesh);
				Quiver->AttachToComponent(Rider->GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, QuiverBone);
				const FVector Diagonal = (FVector::UpVector + Rider->GetActorRightVector() * 0.45f).GetSafeNormal();
				const FVector Back = -Rider->GetActorForwardVector();
				const FVector Origin = Rider->GetMesh()->GetSocketLocation(QuiverBone) + Back * 23.f - Diagonal * 34.f;
				Quiver->SetWorldTransform(FTransform(FRotationMatrix::MakeFromXZ(Back, Diagonal).ToQuat(), Origin, FVector(0.85f)));
			}
		}
		else
		{
			HeldWeapon->SetCustomPrimitiveDataVector4(BowLimbFlexDataIndex, FVector4(0, 0, 0, 0));
			const FVector Shaft(0.075f, -0.057f, 0.996f);
			const FQuat Rotation = FRotationMatrix::MakeFromZX(Shaft, FVector(-0.689f, 0.189f, -0.700f)).ToQuat();
			const FVector Grip(0.f, 0.f, FMath::Max(25.0, Model->GetBoundingBox().Min.Z + 35.0));
			HeldWeapon->SetRelativeTransform(FTransform(Rotation, RightGrip - Rotation.RotateVector(Grip)));
		}
	}
	if (HeldWeapon)
	{
		HeldWeapon->SetVisibility(Model != nullptr);
	}
	if (Quiver)
	{
		Quiver->SetVisibility(bBow);
	}
	TickBowstring(0.f);
}

void UScalebornRiderActionComponent::SetUpBowstring()
{
	if (!UpperBowstring && FishingLineMesh)
	{
		UpperBowstring = MakeProp(TEXT("UpperBowstring"), FishingLineMesh);
		LowerBowstring = MakeProp(TEXT("LowerBowstring"), FishingLineMesh);
		if (BowstringBaseMaterial)
		{
			BowstringMaterial = UMaterialInstanceDynamic::Create(BowstringBaseMaterial, this);
		}
		for (UStaticMeshComponent* Segment : {UpperBowstring.Get(), LowerBowstring.Get()})
		{
			Segment->AttachToComponent(HeldWeapon, FAttachmentTransformRules::SnapToTargetIncludingScale);
			Segment->SetCastShadow(false);
			if (BowstringMaterial)
			{
				Segment->SetMaterial(0, BowstringMaterial);
			}
		}
	}
	if (BowstringMaterial)
	{
		BowstringMaterial->SetVectorParameterValue(TEXT("CordColor"), BowShapes[BowModel].CordColor);
	}
	BowstringOffset = FVector::ZeroVector;
	BowstringReleaseRemaining = 0.f;
}

FVector UScalebornRiderActionComponent::GetBowNockPosition() const
{
	return Rider->GetMesh()->GetSocketTransform(RightHand).TransformPosition(RightGrip);
}

void UScalebornRiderActionComponent::TickBowstring(float DeltaTime)
{
	if (!UpperBowstring)
	{
		return;
	}
	const bool bVisible = EquippedWeapon == EScalebornRiderWeapon::Bow && HeldWeapon->IsVisible();
	UpperBowstring->SetVisibility(bVisible);
	LowerBowstring->SetVisibility(bVisible);
	if (!bVisible)
	{
		return;
	}

	const FBowShape& Shape = BowShapes[BowModel];
	const FTransform& BowTransform = HeldWeapon->GetComponentTransform();
	const FVector Rest = (Shape.UpperTip + Shape.LowerTip) * 0.5;
	float Draw = 0.f;
	if (CombatAction == ECombatAction::BowDraw)
	{
		Draw = Animation->IsSeated() ? FMath::SmoothStep(0.08f, MountedBowRaiseTime, Elapsed)
			: FMath::SmoothStep(0.f, GroundNockTime, Elapsed);
	}
	else if (CombatAction == ECombatAction::BowAim || (CombatAction == ECombatAction::BowFire && !bImpactApplied))
	{
		Draw = 1.f;
	}
	else if (CombatAction == ECombatAction::BowFire && Animation->IsSeated() && bBowAimHeld)
	{
		Draw = FMath::SmoothStep(MountedRenockStart, MountedRenockEnd, Elapsed / FMath::Max(PhaseLength, 0.01f));
	}
	if (Draw > 0.f)
	{
		BowstringOffset = (BowTransform.InverseTransformPosition(GetBowNockPosition()) - Rest) * Draw;
		BowstringReleaseRemaining = 0.f;
	}
	else if (BowstringReleaseRemaining > 0.f)
	{
		BowstringReleaseRemaining = FMath::Max(0.f, BowstringReleaseRemaining - DeltaTime);
		const float Age = BowstringSettleTime - BowstringReleaseRemaining;
		const float Rebound = BowstringReleaseRemaining > 0.f ? FMath::Exp(-28.f * Age) * FMath::Cos(46.f * Age) : 0.f;
		BowstringOffset = BowstringReleaseOffset * Rebound;
	}
	else
	{
		BowstringOffset = FMath::VInterpTo(BowstringOffset, FVector::ZeroVector, DeltaTime, 22.f);
	}
	const FVector Nock = Rest + BowstringOffset;
	const double BowScale = BowTransform.GetScale3D().GetAbsMax();
	const double Pull = -BowstringOffset.X * Shape.ForwardSign * BowScale;
	const double Flex = FMath::Clamp(Pull / 50.0, -0.24, 1.15);
	const double Bend = -Shape.ForwardSign * Shape.TipBend * Flex;
	const double Tuck = Shape.TipTuck * Flex;
	// MF_BowLimbOffset applies these same displacements at the string anchors.
	HeldWeapon->SetCustomPrimitiveDataVector4(BowLimbFlexDataIndex, FVector4(Bend, Tuck, Shape.UpperTip.Z, -Shape.LowerTip.Z));
	// The shared cylinder is centered and measures 100 cm in both diameter and length.
	const double RadiusScale = Shape.CordRadius / (50.0 * BowScale);
	const auto FitSegment = [&](UStaticMeshComponent& Segment, const FVector& Tip)
	{
		const FVector Line = Tip - Nock;
		Segment.SetRelativeTransform(FTransform(FRotationMatrix::MakeFromZ(Line).ToQuat(), (Tip + Nock) * 0.5,
			FVector(RadiusScale, RadiusScale, Line.Size() / 100.0)));
	};
	FitSegment(*UpperBowstring, Shape.UpperTip + FVector(Bend, 0, -Tuck));
	FitSegment(*LowerBowstring, Shape.LowerTip + FVector(Bend, 0, Tuck));
}

void UScalebornRiderActionComponent::TickWeaponLocomotion()
{
	const FName Active = Animation->GetActiveRiderAnimation();
	if (Animation->IsSeated())
	{
		if (!GetMountedBowController())
		{
			SetEquippedWeapon(EScalebornRiderWeapon::None);
		}
		else if (EquippedWeapon == EScalebornRiderWeapon::Bow && Active != MountedBowHeld)
		{
			Animation->PlayRiderAnimation(MountedBowHeld, true);
		}
		return;
	}
	if (!IsOnFoot())
	{
		if (IsWeaponLocomotion(Active))
		{
			Animation->StopRiderAnimation();
		}
		return;
	}
	if (!Active.IsNone() && !IsWeaponLocomotion(Active))
	{
		return;
	}
	const bool bBow = EquippedWeapon == EScalebornRiderWeapon::Bow;
	const double Speed = Rider->GetVelocity().Size2D();
	const FName Desired = Speed < 25.0 ? (bBow ? BowReady : AxeIdle)
		: Speed < 285.0 ? (bBow ? BowWalk : AxeWalk) : (bBow ? BowRun : AxeRun);
	if (Desired != Active)
	{
		Animation->PlayRiderAnimation(Desired, true);
	}
}

APlayerController* UScalebornRiderActionComponent::GetMountedBowController() const
{
	const ACharacter* Dragon = Animation && Animation->IsSeated() ? Cast<ACharacter>(Rider->GetAttachParentActor()) : nullptr;
	const UCharacterMovementComponent* Movement = Dragon ? Dragon->GetCharacterMovement() : nullptr;
	return Movement && (Movement->IsFlying() || Movement->IsMovingOnGround())
		? Cast<APlayerController>(Dragon->GetController()) : nullptr;
}

void UScalebornRiderActionComponent::ToggleMountedBow()
{
	EndBowAction();
	if (CombatAction != ECombatAction::None)
	{
		return;
	}
	if (EquippedWeapon == EScalebornRiderWeapon::Bow)
	{
		BeginCombat(ECombatAction::MountedBowStow, MountedBowStow);
	}
	else if (BowMeshes[BowModel] && ArrowMesh && BeginCombat(ECombatAction::MountedBowEquip, MountedBowEquip))
	{
		SetEquippedWeapon(EScalebornRiderWeapon::Bow);
		HeldWeapon->SetVisibility(false, true);
	}
}

void UScalebornRiderActionComponent::TickMountedBowEquipment(float Progress)
{
	if (!GetMountedBowController())
	{
		SetEquippedWeapon(EScalebornRiderWeapon::None);
		Animation->StopRiderAnimation();
		CombatAction = ECombatAction::None;
		bBowShotQueued = false;
		return;
	}
	const bool bEquipping = CombatAction == ECombatAction::MountedBowEquip;
	if (Progress >= 0.52f)
	{
		if (bEquipping)
		{
			HeldWeapon->SetVisibility(true, true);
		}
		else if (EquippedWeapon == EScalebornRiderWeapon::Bow)
		{
			SetEquippedWeapon(EScalebornRiderWeapon::None);
		}
	}
	if (Progress >= 1.f)
	{
		CombatAction = ECombatAction::None;
		if (bEquipping && (bBowAimHeld || bBowShotQueued))
		{
			BeginBowDraw(bBowShotQueued);
		}
	}
}

bool UScalebornRiderActionComponent::IsAimingBow() const
{
	return CombatAction == ECombatAction::BowDraw || CombatAction == ECombatAction::BowAim || CombatAction == ECombatAction::BowFire;
}

void UScalebornRiderActionComponent::SetBowAiming(bool bHeld)
{
	bBowAimHeld = bHeld;
	if (bHeld && CanUseActions() && (IsOnFoot() || IsAirborne() || GetMountedBowController())
		&& CombatAction == ECombatAction::None && FishingPhase == EScalebornFishingPhase::Idle)
	{
		BeginBowDraw(false);
	}
	else if (!bHeld && !bBowShotQueued && CombatAction != ECombatAction::BowFire)
	{
		if (IsAimingBow())
		{
			EndBowAction();
			ClearCombo();
		}
	}
}

void UScalebornRiderActionComponent::RequestBowShot()
{
	if (CombatAction == ECombatAction::None)
	{
		BeginBowDraw(true);
	}
	else if (CombatAction == ECombatAction::MountedBowEquip || CombatAction == ECombatAction::BowDraw || CombatAction == ECombatAction::BowAim)
	{
		bBowShotQueued = true;
	}
	else if (CombatAction == ECombatAction::BowFire)
	{
		bBowFollowUpQueued = true;
	}
}

void UScalebornRiderActionComponent::BeginBowDraw(bool bFireWhenReady)
{
	const APlayerController* MountedController = GetMountedBowController();
	const bool bInAir = IsAirborne();
	if (MountedController)
	{
		MountedAimPose = SelectMountedBowPose(*Rider->GetMesh(), *MountedController, MountedAimPose);
	}
	const FName Draw = MountedController ? MountedBowPoses[MountedAimPose].Aim : bInAir ? AirBowDraw : BowDraw;
	const float PlayRate = MountedController ? 1.f : bFireWhenReady || bInAir ? 1.25f : 0.75f;
	if (!BeginCombat(ECombatAction::BowDraw, Draw, false, PlayRate))
	{
		EndBowAction();
		return;
	}
	bBowShotQueued = bFireWhenReady;
	bBowFollowUpQueued = false;
	if (!MountedController && !bInAir && (!bFireWhenReady || bBowAimHeld))
	{
		if (!MovementLockController.IsValid())
		{
			Rider->GetCharacterMovement()->StopMovementImmediately();
			LockMovement();
		}
	}
	else
	{
		UnlockMovement();
	}
}

void UScalebornRiderActionComponent::EndBowAction(bool bStopAnimation)
{
	if (!IsAimingBow())
	{
		return;
	}
	if (bStopAnimation)
	{
		Animation->StopRiderAnimation();
	}
	CombatAction = ECombatAction::None;
	bBowShotQueued = false;
	bBowFollowUpQueued = false;
	MountedAimPose = INDEX_NONE;
	if (NockedArrow)
	{
		NockedArrow->SetVisibility(false);
	}
	UnlockMovement();
}

void UScalebornRiderActionComponent::TickBow(float Progress)
{
	if (const APlayerController* MountedController = GetMountedBowController())
	{
		TickMountedBow(Progress, *MountedController);
		return;
	}
	if (!Rider->GetController() || (MovementLockController.IsValid() && Rider->GetController() != MovementLockController.Get()))
	{
		EndBowAction();
		return;
	}
	const float AimYaw = Rider->GetController()->GetControlRotation().Yaw;
	Rider->SetActorRotation(FRotator(0.f, AimYaw, 0.f));
	if (CombatAction == ECombatAction::BowFire)
	{
		if (Progress >= 0.10f && !bImpactApplied)
		{
			bImpactApplied = true;
			FireBow();
		}
		if (bImpactApplied && Progress >= 0.62f)
		{
			if (UseBufferedCombatInput(true))
			{
				return;
			}
			if (bBowFollowUpQueued)
			{
				BeginBowDraw(true);
				return;
			}
		}
		if (Progress >= 1.f)
		{
			if (bBowAimHeld)
			{
				BeginBowDraw(false);
			}
			else
			{
				EndBowAction(false);
				ClearCombo();
			}
		}
		return;
	}
	UpdateNockedArrow();
	if (CombatAction == ECombatAction::BowAim || Progress >= 0.86f)
	{
		if (bBowShotQueued)
		{
			bBowShotQueued = false;
			if (!BeginCombat(ECombatAction::BowFire, IsAirborne() ? AirBowRelease : BowRelease, false, bBowAimHeld ? 1.f : 1.18f))
			{
				EndBowAction();
			}
		}
		else if (CombatAction == ECombatAction::BowDraw
			&& !BeginCombat(ECombatAction::BowAim, IsAirborne() ? AirBowHold : BowReady, true))
		{
			EndBowAction();
		}
	}
}

void UScalebornRiderActionComponent::TickMountedBow(float Progress, const APlayerController& Controller)
{
	if (CombatAction == ECombatAction::BowFire)
	{
		if (Progress >= 0.065f && !bImpactApplied)
		{
			bImpactApplied = true;
			FireBow();
		}
		if (bBowAimHeld && Progress >= MountedRenockEnd)
		{
			UpdateNockedArrow();
		}
		if (Progress >= 1.f)
		{
			MountedAimPose = SelectMountedBowPose(*Rider->GetMesh(), Controller, MountedAimPose);
			if (!bBowAimHeld && bBowFollowUpQueued)
			{
				BeginBowDraw(true);
			}
			else if (bBowAimHeld && BeginCombat(ECombatAction::BowAim, MountedBowPoses[MountedAimPose].Aim, true))
			{
				// The held-aim release has already re-nocked the next arrow.
				bBowShotQueued = bBowFollowUpQueued;
				bBowFollowUpQueued = false;
			}
			else
			{
				EndBowAction(false);
			}
		}
		return;
	}
	if (CombatAction == ECombatAction::BowDraw && Elapsed < MountedBowRaiseTime)
	{
		return;
	}
	UpdateNockedArrow();
	const int32 Pose = SelectMountedBowPose(*Rider->GetMesh(), Controller, MountedAimPose);
	if (bBowShotQueued)
	{
		bBowShotQueued = false;
		if (!BeginCombat(ECombatAction::BowFire, MountedBowPoses[Pose].Release))
		{
			EndBowAction();
		}
	}
	else if (CombatAction == ECombatAction::BowDraw || Pose != MountedAimPose)
	{
		if (BeginCombat(ECombatAction::BowAim, MountedBowPoses[Pose].Aim, true))
		{
			MountedAimPose = Pose;
		}
		else
		{
			EndBowAction();
		}
	}
}

void UScalebornRiderActionComponent::UpdateNockedArrow()
{
	if (!NockedArrow)
	{
		NockedArrow = MakeProp(TEXT("NockedArrow"), ArrowMesh);
	}
	const USkeletalMeshComponent* Mesh = Rider->GetMesh();
	const FVector Nock = GetBowNockPosition();
	const FVector Rest = Mesh->GetSocketTransform(LeftHand).TransformPosition(LeftGrip) + Mesh->GetUpVector() * 5.f;
	const FRotator Rotation = (Rest - Nock).Rotation();
	NockedArrow->SetWorldLocationAndRotation(Nock + Rotation.RotateVector(FVector(AScalebornArrow::HalfLength, 0.f, -AScalebornArrow::MeshHeight)), Rotation);
	NockedArrow->SetVisibility(CombatAction != ECombatAction::BowDraw || Elapsed >= GroundNockTime);
}

void UScalebornRiderActionComponent::FireBow()
{
	APlayerController* MountedController = GetMountedBowController();
	APlayerController* Controller = MountedController ? MountedController : Cast<APlayerController>(Rider->GetController());
	if (!Controller || !NockedArrow)
	{
		return;
	}
	const FVector Tip = NockedArrow->GetComponentLocation() + NockedArrow->GetComponentRotation().RotateVector(
		FVector(AScalebornArrow::HalfLength, 0.f, AScalebornArrow::MeshHeight));
	BowstringReleaseOffset = BowstringOffset;
	BowstringReleaseRemaining = BowstringSettleTime;
	NockedArrow->SetVisibility(false);
	FVector CameraLocation;
	FRotator CameraRotation;
	Controller->GetPlayerViewPoint(CameraLocation, CameraRotation);
	FVector Aim = CameraLocation + CameraRotation.Vector() * 6500.f;
	FHitResult Target;
	AActor* Mount = MountedController ? MountedController->GetPawn() : nullptr;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ScarlettBowAim), false, Rider);
	Query.AddIgnoredActor(Mount);
	const FCollisionObjectQueryParams TargetTypes(ECC_TO_BITFIELD(ECC_WorldStatic) | ECC_TO_BITFIELD(ECC_WorldDynamic)
		| ECC_TO_BITFIELD(ECC_Pawn) | ECC_TO_BITFIELD(ECC_PhysicsBody));
	if (GetWorld()->LineTraceSingleByObjectType(Target, CameraLocation, Aim, TargetTypes, Query))
	{
		Aim = Target.ImpactPoint;
	}
	// Start behind the bow grip so a wall between the hand and tip can still stop the arrow.
	const FVector Origin = FMath::Lerp(Rider->GetMesh()->GetSocketLocation(LeftHand), Tip, 0.2f);
	const float FlightTime = FVector::Distance(Origin, Aim) / AScalebornArrow::Speed;
	Aim.Z -= 0.5f * GetWorld()->GetGravityZ() * AScalebornArrow::GravityScale * FMath::Square(FlightTime);
	const FVector Direction = (Aim - Origin).GetSafeNormal();
	FActorSpawnParameters Spawn;
	Spawn.Instigator = Controller->GetPawn();
	Spawn.Owner = Rider;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AScalebornArrow* Arrow = GetWorld()->SpawnActor<AScalebornArrow>(Origin, Direction.Rotation(), Spawn))
	{
		Arrow->Launch(ArrowMesh, Direction, Mount);
	}
}
