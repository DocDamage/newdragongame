#include "ScalebornRiderActionComponent.h"

#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ScalebornRiderAnimationComponent.h"

bool UScalebornRiderActionComponent::PlayCatalogAnimation(FName Clip)
{
	if (!CanUseActions() || !Rider || FishingPhase != EScalebornFishingPhase::Idle
		|| (CombatAction != ECombatAction::None && CombatAction != ECombatAction::CatalogMotion))
	{
		return false;
	}

	const float Length = Animation->GetClipLength(Clip);
	if (Length <= 0.f)
	{
		return false;
	}
	StopCatalogAnimation();
	StopParagonLocomotion();

	UCharacterMovementComponent* Move = Rider->GetCharacterMovement();
	const FString Path = Clip.ToString();
	const float Rate = FMath::Min(1.f, Length / 0.35f);
	const bool bSpearProp = Path.StartsWith(TEXT("Weapons/SpearProp/"));
	const bool bStarted = bSpearProp
		? PlaySpearPropAnimation(Clip, Rate, ECombatAction::CatalogMotion)
		: BeginCombat(ECombatAction::CatalogMotion, Clip, false, Rate);
	if (!bStarted)
	{
		return false;
	}

	CatalogAnimation = Clip;
	bCatalogStartedSeated = Animation->IsSeated();
	if (Move->IsMovingOnGround() || Move->IsSwimming())
	{
		Move->StopMovementImmediately();
	}
	ShowCatalogEquipment(Clip);
	return true;
}

FName UScalebornRiderActionComponent::GetActiveCatalogAnimation() const
{
	return CombatAction == ECombatAction::CatalogMotion && Animation && Animation->GetActiveRiderAnimation() == ActionClip
		? CatalogAnimation : NAME_None;
}

bool UScalebornRiderActionComponent::StopCatalogAnimation()
{
	if (CombatAction != ECombatAction::CatalogMotion)
	{
		return false;
	}
	if (Animation->GetActiveRiderAnimation() == ActionClip)
	{
		Animation->StopRiderAnimation();
	}
	CombatAction = ECombatAction::None;
	CatalogAnimation = NAME_None;
	ClearMixamoProps();
	UpdateWeaponPackPreview();
	return true;
}

void UScalebornRiderActionComponent::TickCatalogAnimation()
{
	const UCharacterMovementComponent* Move = Rider->GetCharacterMovement();
	if (Elapsed >= PhaseLength || Animation->GetActiveRiderAnimation() != ActionClip
		|| Animation->IsSeated() != bCatalogStartedSeated
		|| Move->GetCurrentAcceleration().SizeSquared2D() > FMath::Square(10.0))
	{
		StopCatalogAnimation();
	}
}

void UScalebornRiderActionComponent::ShowCatalogEquipment(FName Clip)
{
	const FString Path = Clip.ToString();
	if (Path.StartsWith(TEXT("Mixamo/")))
	{
		ShowMixamoProps();
		return;
	}
	if (Path.StartsWith(TEXT("Weapons/SpearProp/")) || Path.StartsWith(TEXT("Combat/Unarmed/"))
		|| Path.StartsWith(TEXT("Mannequin/Unarmed/")))
	{
		HideWeaponsForAnimation();
		return;
	}

	const FName CatalogRightHand(TEXT("hand_r"));
	const FName CatalogLeftHand(TEXT("hand_l"));
	const auto AttachBlade = [&](bool bLeft, FName SocketName, FName Hand)
	{
		const USkeletalMeshSocket* Socket = BladeSocketSkeleton ? BladeSocketSkeleton->FindSocket(SocketName) : nullptr;
		const FTransform Grip = Socket
			? FTransform(Socket->RelativeRotation, Socket->RelativeLocation, Socket->RelativeScale) : FTransform::Identity;
		ShowAnimationProp(bLeft, BladeMesh, Socket ? Socket->BoneName : Hand, Grip);
	};

	if (Path.StartsWith(TEXT("Combat/DualSword/")) || Path.StartsWith(TEXT("Combat/Sword/")) || Path.StartsWith(TEXT("Combat/Saber/")))
	{
		AttachBlade(false, TEXT("RightKatanaHandSocket"), CatalogRightHand);
		if (Path.StartsWith(TEXT("Combat/DualSword/")))
		{
			AttachBlade(true, TEXT("LeftKatanaHandSocket"), CatalogLeftHand);
		}
	}
	else if (Path.StartsWith(TEXT("Fishing/")))
	{
		ShowAnimationProp(false, RodMesh, TEXT("ik_hand_gun"), FTransform::Identity);
		if (Path.Contains(TEXT("PullOut")))
		{
			ShowAnimationProp(true, CatchMesh, CatalogLeftHand, FTransform::Identity);
		}
	}
	else if (Path.StartsWith(TEXT("Fab/Archery/")) || Path.StartsWith(TEXT("Fab/MountedBow/"))
		|| Path.StartsWith(TEXT("Riding/Bow_Arrow/")) || (Path.StartsWith(TEXT("Fab/")) && Path.Contains(TEXT("Bow"))))
	{
		if (BowMeshes.IsValidIndex(BowModel) && BowMeshes[BowModel])
		{
			const FBox Box = BowMeshes[BowModel]->GetBoundingBox();
			const FVector Up(0.608, 0.340, -0.717);
			const FQuat Rotation = FQuat::FindBetweenNormals(FVector::UpVector, Up.GetSafeNormal());
			const double Scale = 146.0 / FMath::Max(Box.GetSize().Z, 1.0);
			const FVector Offset = FVector(6.56, 0.58, -0.13) - Rotation.RotateVector(Box.GetCenter() * Scale);
			ShowAnimationProp(true, BowMeshes[BowModel], CatalogLeftHand, FTransform(Rotation, Offset, FVector(Scale)));
		}
	}
	else
	{
		UStaticMesh* Mesh = nullptr;
		if (Path.StartsWith(TEXT("Weapons/Spear/")) || Path.StartsWith(TEXT("Weapons/New/Spear")))
		{
			Mesh = PolearmMeshes.IsEmpty() ? nullptr : PolearmMeshes[0].Get();
		}
		else if (Path.StartsWith(TEXT("Weapons/Hammer/")) || Path.StartsWith(TEXT("Weapons/New/Hammer")))
		{
			Mesh = HammerMesh;
		}
		else if (Path.StartsWith(TEXT("Weapons/New/Knife")))
		{
			Mesh = KnifeMesh;
		}
		else if (Path.StartsWith(TEXT("Fab/Warrax/")) || Path.StartsWith(TEXT("Combat/Warrax/")))
		{
			Mesh = AxeMeshes.IsValidIndex(AxeModel) ? AxeMeshes[AxeModel].Get() : nullptr;
		}

		if (Mesh)
		{
			const FVector Shaft(0.075, -0.057, 0.996);
			const FQuat Rotation = FRotationMatrix::MakeFromZX(Shaft, FVector(-0.689, 0.189, -0.7)).ToQuat();
			const FBox Box = Mesh->GetBoundingBox();
			const FVector Handle(0.0, 0.0, Box.Min.Z + Box.GetSize().Z * 0.3);
			const FVector Offset = FVector(-6.56, -0.58, 0.13) - Rotation.RotateVector(Handle);
			ShowAnimationProp(false, Mesh, CatalogRightHand, FTransform(Rotation, Offset));
		}
	}

	if ((MixamoLeftProp && MixamoLeftProp->IsVisible()) || (MixamoRightProp && MixamoRightProp->IsVisible()))
	{
		HideWeaponsForAnimation();
	}
}
