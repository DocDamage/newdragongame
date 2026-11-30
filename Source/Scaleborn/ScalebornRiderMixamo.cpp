#include "ScalebornRiderActionComponent.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/Paths.h"
#include "ScalebornRiderAnimationComponent.h"

namespace
{
	constexpr TCHAR MixamoPrefix[] = TEXT("Mixamo/");
	const FName SwimGroup(TEXT("Mixamo/Swimming"));
	const FVector MixamoLeftGrip(6.56, 0.58, -0.13);
	const FVector MixamoRightGrip(-6.56, -0.58, 0.13);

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
	static const FName LeftHand(TEXT("hand_l"));
	static const FName RightHand(TEXT("hand_r"));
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
	else if (Group == FName(TEXT("Mixamo/Great_Sword")) || Group == FName(TEXT("Mixamo/Sword_And_Shield"))
		|| Clip == TEXT("Mixamo/Actions/Sheathing_Sword"))
	{
		const bool bGreatSword = Group == FName(TEXT("Mixamo/Great_Sword"));
		Show(false, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/CastleTown/Static_Mesh/Props/SM_Sword_01.SM_Sword_01")),
			RightHand, bGreatSword ? 138.0 : 96.0, 0.13, MixamoRightGrip, FVector(0.075, -0.057, 0.996));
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
	HeldWeapon->SetRelativeTransform(FitProp(*Sword, EquippedWeapon == EScalebornRiderWeapon::GreatSword ? 138.0 : 96.0,
		0.13, MixamoRightGrip, FVector(0.075, -0.057, 0.996)));
	if (EquippedWeapon != EScalebornRiderWeapon::SwordShield) return;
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
