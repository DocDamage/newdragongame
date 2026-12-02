#include "ScalebornRiderActionComponent.h"
#include "ScalebornFabGameplay.h"
#include "ScalebornCampGear.h"
#include "Misc/PackageName.h"
#include "ScalebornInventory.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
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
	const FName BowQuick(TEXT("Fab/Paragon/BowQuick"));
	const FName BowVolley(TEXT("Fab/Paragon/BowVolley"));
	const FName PowerDraw(TEXT("Fab/Paragon/PowerDraw"));
	const FName PowerHold(TEXT("Fab/Paragon/PowerHold"));
	const FName PowerFire(TEXT("Fab/Paragon/PowerFire"));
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
	const FName SpearLocomotion[] = {
		TEXT("Weapons/New/SpearIdle"), TEXT("Weapons/New/SpearWalk"), TEXT("Weapons/New/SpearRun")
	};
	const FName HammerIdle(TEXT("Weapons/New/HammerIdle"));
	const FName HammerWalk[] = {
		TEXT("Weapons/New/HammerWalk"), TEXT("Weapons/Hammer/AS_2-Walk_back-LOOP"),
		TEXT("Weapons/Hammer/AS_2-Walk_to_the_left-LOOP"), TEXT("Weapons/Hammer/AS_2-Walk_to_the_right-LOOP")
	};
	const FName HammerRun[] = {
		TEXT("Weapons/New/HammerRun"), TEXT("Weapons/Hammer/AS_2-Run_back-LOOP"),
		TEXT("Weapons/Hammer/AS_2-Run_to_the_left-LOOP"), TEXT("Weapons/Hammer/AS_2-Run_to_the_right-LOOP")
	};
	const FName HammerDash[] = {
		TEXT("Weapons/Hammer/AS_2-Dash_straight_ahead"), TEXT("Weapons/Hammer/AS_2-Dash_back"),
		TEXT("Weapons/Hammer/AS_2-Dash_to_the_left"), TEXT("Weapons/Hammer/AS_2-Dash_to_the_right")
	};
	const FName HammerHolsterClip(TEXT("Weapons/Hammer/AS_1-Holster_his_weapon"));

	int32 HammerDirection(const FVector& Local)
	{
		if (FMath::Abs(Local.Y) > FMath::Abs(Local.X))
		{
			return Local.Y < 0.0 ? 2 : 3;
		}
		return Local.X < 0.0 ? 1 : 0;
	}
	const FName WeaponLeftHandBone(TEXT("hand_l"));
	const FName WeaponRightHandBone(TEXT("hand_r"));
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
			|| Clip == AxeIdle || Clip == AxeWalk || Clip == AxeRun
			|| TArrayView<const FName>(SpearLocomotion).Contains(Clip) || Clip == HammerIdle
			|| TArrayView<const FName>(HammerWalk).Contains(Clip) || TArrayView<const FName>(HammerRun).Contains(Clip);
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
	for (const TCHAR* Path : {
		TEXT("/Game/Scaleborn/Rider/Weapons/New/SharkhookSpear/SM_SharkhookSpear"),
		TEXT("/Game/Scaleborn/Rider/Weapons/New/OrnamentalSpear/SM_OrnamentalSpear"),
		TEXT("/Game/Scaleborn/Rider/Weapons/New/WoodenStaff/SM_WoodenStaff"),
		TEXT("/Game/Scaleborn/Rider/Weapons/New/NecromancerStaff/SM_NecromancerStaff") })
	{
		ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(Path);
		PolearmMeshes.Add(Mesh.Object);
	}
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Hammer(TEXT("/Game/Scaleborn/Rider/Weapons/New/MoltenFaceHammer/SM_MoltenFaceHammer"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Knife(TEXT("/Game/Scaleborn/Rider/Weapons/New/ButcherKnife/SM_ButcherKnife"));
	QuiverMesh = QuiverAsset.Object;
	ArrowMesh = ArrowAsset.Object;
	BowstringBaseMaterial = CordMaterial.Object;
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> SpearRig(TEXT("/Game/SpearAnimationsV2/Mesh/SK_Spear"));
	HammerMesh = Hammer.Object;
	KnifeMesh = Knife.Object;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SwordLoadout(TEXT("/Game/CastleTown/Static_Mesh/Props/SM_Sword_01"));
	SwordLoadoutMesh = SwordLoadout.Object;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Torch(TEXT("/Game/CastleTown/Static_Mesh/Props/SM_Torch_A"));
	TorchMesh = Torch.Object;
	SpearAnimationMesh = SpearRig.Object;
	LoadAdditionalLoadoutMeshes();
}

void UScalebornRiderActionComponent::ToggleWeapon(EScalebornRiderWeapon Weapon)
{
	if (Weapon == EScalebornRiderWeapon::ShatteredOath && !HasRestoredOath())
	{
		ShowMessage(TEXT("Collect all five Shattered Oath shards to equip the sword."));
		return;
	}
	if (CarriedCrate.IsValid() || IsPushingWheelbarrow()) return;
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
	const bool bDualWield = Weapon == EScalebornRiderWeapon::DualPistols || Weapon == EScalebornRiderWeapon::DualDaggers
		|| Weapon == EScalebornRiderWeapon::ChainKnives;
	if ((bDualWield || Weapon == EScalebornRiderWeapon::Pistol || Weapon == EScalebornRiderWeapon::Rifle) && !IsOnFoot()) return;
	if ((bDualWield || Weapon == EScalebornRiderWeapon::Shuriken) && CombatAction != ECombatAction::None) return;
	if (Weapon == EScalebornRiderWeapon::ChainKnives && !ChainLinkMesh) return;
	if (bDualWield && Weapon != EquippedWeapon)
	{
		const TCHAR* EquipClip = Weapon == EScalebornRiderWeapon::ChainKnives ? TEXT("DualWield/ChainKnives/Equip")
			: Weapon == EScalebornRiderWeapon::DualPistols ? TEXT("DualWield/Pistols/Equip") : TEXT("DualWield/Daggers/Equip");
		if (Animation->GetClipLength(EquipClip) <= 0.f)
		{
			ShowMessage(TEXT("Scarlett's dual-wield animations need to be baked."));
			return;
		}
	}
	if (Weapon == EScalebornRiderWeapon::Torch && CombatAction != ECombatAction::None)
	{
		if (EquippedWeapon != Weapon || (CombatAction != ECombatAction::EquipmentDraw && CombatAction != ECombatAction::React)) return;
		Animation->StopRiderAnimation();
		CombatAction = ECombatAction::None;
	}
	EComboWeapon Next = EComboWeapon::Unarmed;
	if (Weapon != EquippedWeapon)
	{
		switch (Weapon)
		{
		case EScalebornRiderWeapon::Axe: Next = EComboWeapon::Axe; break;
		case EScalebornRiderWeapon::Bow: Next = EComboWeapon::Bow; break;
		case EScalebornRiderWeapon::Polearm: Next = EComboWeapon::Polearm; break;
		case EScalebornRiderWeapon::Hammer: Next = EComboWeapon::Hammer; break;
		case EScalebornRiderWeapon::Knife: Next = EComboWeapon::Knife; break;
		case EScalebornRiderWeapon::GreatSword: Next = EComboWeapon::GreatSword; break;
		case EScalebornRiderWeapon::SwordShield: Next = EComboWeapon::SwordShield; break;
		case EScalebornRiderWeapon::ShatteredOath: Next = EComboWeapon::ShatteredOath; break;
		default: break;
		}
	}
	if ((Weapon == EScalebornRiderWeapon::Pistol || Weapon == EScalebornRiderWeapon::Rifle) && CombatAction != ECombatAction::None) return;
	if (!bDualWield && QueueWeaponCombo(Next))
	{
		return;
	}
	EndBowAction();
	if (CombatAction == ECombatAction::None)
	{
		const bool bStandingTwinGuns = Weapon == EScalebornRiderWeapon::DualPistols && !bSneakHeld
			&& Rider->GetVelocity().SizeSquared2D() < FMath::Square(60.0);
		if (bDualWield && Weapon == EquippedWeapon)
		{
			const FName Stow = GetDualWieldClip(TEXT("Stow"));
			const FName Clip = bStandingTwinGuns ? PreferRiderClip(GetDualWieldClip(TEXT("LowerGuns")), Stow) : Stow;
			if (BeginCombat(ECombatAction::EquipmentStow, Clip, false, 1.f, true)) return;
		}
		if (IsOnFoot() && Weapon == EScalebornRiderWeapon::Hammer && EquippedWeapon == Weapon
			&& BeginCombat(ECombatAction::Stow, HammerHolsterClip, false, 2.6f))
		{
			return;
		}
		if (Weapon == EScalebornRiderWeapon::Torch && Weapon != EquippedWeapon && !IsOnFoot()) return;
		if (Weapon == EScalebornRiderWeapon::Rifle && EquippedWeapon == Weapon
			&& BeginCombat(ECombatAction::EquipmentStow, ResolveGameplayAnimation(TEXT("Mixamo/Field_Combat/Rifle_Stow")), false, 2.6f, true))
		{
			return;
		}
		if (IsOnFoot() && Weapon == EquippedWeapon && UsesSwordLoadout()
			&& BeginCombat(ECombatAction::EquipmentStow, ResolveGameplayAnimation(Weapon == EScalebornRiderWeapon::SwordShield
				? TEXT("Mixamo/Sword_And_Shield/Sheath_Sword_1") : TEXT("Mixamo/Actions/Sheathing_Sword"))))
		{
			return;
		}
		SetEquippedWeapon(Weapon == EquippedWeapon ? EScalebornRiderWeapon::None : Weapon);
		if (bDualWield && EquippedWeapon == Weapon)
		{
			const FName Draw = GetDualWieldClip(TEXT("Equip"));
			const FName Clip = bStandingTwinGuns ? PreferRiderClip(GetDualWieldClip(TEXT("DrawBehindBack")), Draw) : Draw;
			BeginCombat(ECombatAction::EquipmentDraw, Clip, false, 1.f, true);
			return;
		}
		if (HasFirearm() && IsOnFoot())
		{
			const FName Default = GetFirearmClip(TEXT("Equip"));
			const FName Field = EquippedWeapon == EScalebornRiderWeapon::Rifle && !HasGameplayAnimationBinding(Default)
				? PreferRiderClip(TEXT("Mixamo/Field_Combat/Rifle_Draw")) : NAME_None;
			if (Field.IsNone() || !BeginCombat(ECombatAction::EquipmentDraw, Field, false, 2.45f, true))
				BeginCombat(ECombatAction::EquipmentDraw, Default, false, 1.25f, true);
			return;
		}
		if (EquippedWeapon == EScalebornRiderWeapon::Torch && IsOnFoot())
		{
			BeginCombat(ECombatAction::EquipmentDraw, ResolveGameplayAnimation(TEXT("Mixamo/Torch/Unarmed_Equip_Torch_01")), false, 1.2f, true);
			return;
		}
		if (EquippedWeapon == Weapon && UsesSwordLoadout() && IsOnFoot())
		{
			const FName Draw = EquippedWeapon == EScalebornRiderWeapon::GreatSword
				? FName(TEXT("Mixamo/Great_Sword/Draw_A_Great_Sword_1")) : FName(TEXT("Fab/MotifectCombat/SingleDraw"));
			BeginCombat(ECombatAction::EquipmentDraw, ResolveGameplayAnimation(Draw));
		}
	}
}

void UScalebornRiderActionComponent::CycleWeaponModel(bool bReverse)
{
	if (!CanUseActions() || CombatAction != ECombatAction::None || (!IsOnFoot() && !GetMountedBowController()))
	{
		return;
	}
	RecoveredWeaponMesh = nullptr;
	if (UsesSwordLoadout())
	{
		const bool bGreat = EquippedWeapon == EScalebornRiderWeapon::GreatSword;
		const bool bShield = !bGreat && bReverse;
		const TArray<TObjectPtr<UStaticMesh>>& Models = bGreat ? GreatswordMeshes : bShield ? ShieldMeshes : LongswordMeshes;
		int32& Index = bGreat ? GreatswordModel : bShield ? ShieldModel : LongswordModel;
		if (!Models.IsEmpty())
		{
			const int32 Step = bGreat && bReverse ? Models.Num() - 1 : 1;
			Index = (Index + Step) % Models.Num();
			SetEquippedWeapon(EquippedWeapon);
			if (Models[Index]) ShowMessage(Models[Index]->GetName().RightChop(3));
		}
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
	else if (EquippedWeapon == EScalebornRiderWeapon::Shuriken && !ShurikenMeshes.IsEmpty())
	{
		ShurikenModel = (ShurikenModel + (bReverse ? ShurikenMeshes.Num() - 1 : 1)) % ShurikenMeshes.Num();
		SetEquippedWeapon(EquippedWeapon);
	}
	else if ((EquippedWeapon == EScalebornRiderWeapon::Knife || EquippedWeapon == EScalebornRiderWeapon::DualDaggers
		|| (EquippedWeapon == EScalebornRiderWeapon::ChainKnives && !ChainKnifeMesh)) && !KnifeModels.IsEmpty())
	{
		KnifeModelIndex = (KnifeModelIndex + (bReverse ? KnifeModels.Num() - 1 : 1)) % KnifeModels.Num();
		SetEquippedWeapon(EquippedWeapon);
	}
	else if (EquippedWeapon == EScalebornRiderWeapon::Hammer)
	{
		if (bReverse && !HammerModels.IsEmpty())
		{
			HammerModelIndex = (HammerModelIndex + 1) % HammerModels.Num();
			SetEquippedWeapon(EquippedWeapon);
			ShowMessage(HammerModels[HammerModelIndex]->GetName().RightChop(3));
		}
		else
		{
			CycleHammerAnimation(false);
		}
	}
	else if (EquippedWeapon == EScalebornRiderWeapon::Polearm)
	{
		for (int32 Offset = 1; Offset < PolearmMeshes.Num(); ++Offset)
		{
			const int32 Candidate = (PolearmModel + (bReverse ? PolearmMeshes.Num() - Offset : Offset)) % PolearmMeshes.Num();
			if (PolearmMeshes[Candidate])
			{
				PolearmModel = Candidate;
				if (IsStaffEquipped()) LastStaffIndex = Candidate;
				SetEquippedWeapon(EquippedWeapon);
				ShowMessage(PolearmMeshes[Candidate]->GetName().RightChop(3));
				break;
			}
		}
	}
}

void UScalebornRiderActionComponent::SetEquippedWeapon(EScalebornRiderWeapon Weapon)
{
	if (Weapon == EScalebornRiderWeapon::ShatteredOath && !HasRestoredOath()) return;
	const bool bBow = Weapon == EScalebornRiderWeapon::Bow;
	UStaticMesh* Model = nullptr;
	switch (Weapon)
	{
	case EScalebornRiderWeapon::Axe: Model = AxeMeshes[AxeModel]; break;
	case EScalebornRiderWeapon::Bow: Model = BowMeshes[BowModel]; break;
	case EScalebornRiderWeapon::Polearm: Model = PolearmMeshes[PolearmModel]; break;
	case EScalebornRiderWeapon::Hammer: Model = HammerModels.IsValidIndex(HammerModelIndex) ? HammerModels[HammerModelIndex].Get() : HammerMesh.Get(); break;
	case EScalebornRiderWeapon::ChainKnives:
		if (ChainKnifeMesh)
		{
			Model = ChainKnifeMesh;
			break;
		}
		[[fallthrough]];
	case EScalebornRiderWeapon::DualDaggers:
	case EScalebornRiderWeapon::Knife: Model = KnifeModels.IsValidIndex(KnifeModelIndex) ? KnifeModels[KnifeModelIndex].Get() : KnifeMesh.Get(); break;
	case EScalebornRiderWeapon::ShatteredOath: Model = RestoredOathMesh; break;
	case EScalebornRiderWeapon::Torch: Model = TorchMesh; break;
	case EScalebornRiderWeapon::GreatSword: Model = GreatswordMeshes.IsValidIndex(GreatswordModel) ? GreatswordMeshes[GreatswordModel].Get() : SwordLoadoutMesh.Get(); break;
	case EScalebornRiderWeapon::SwordShield: Model = LongswordMeshes.IsValidIndex(LongswordModel) ? LongswordMeshes[LongswordModel].Get() : SwordLoadoutMesh.Get(); break;
	case EScalebornRiderWeapon::DualPistols:
	case EScalebornRiderWeapon::Pistol: Model = PistolMesh; break;
	case EScalebornRiderWeapon::Rifle: Model = RifleMesh; break;
	case EScalebornRiderWeapon::Shuriken: Model = ShurikenMeshes.IsValidIndex(ShurikenModel) ? ShurikenMeshes[ShurikenModel].Get() : nullptr; break;
	default: break;
	}
	if (RecoveredWeaponMesh && Weapon == RecoveredWeaponType) Model = RecoveredWeaponMesh;
	if (Weapon != EScalebornRiderWeapon::None && (!Model || (bBow && !ArrowMesh)))
	{
		return;
	}
	if (Weapon != EquippedWeapon)
	{
		EndBowAction();
		StopParagonLocomotion();
		if (IsWeaponLocomotion(Animation->GetActiveRiderAnimation()))
		{
			Animation->StopRiderAnimation();
		}
		bBowAimHeld = false;
		bFirearmAimHeld = false;
		PendingPistolHands = 0;
		QueuedPistolVolley.Reset();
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
			(bBow || Weapon == EScalebornRiderWeapon::Torch) ? WeaponLeftHandBone : WeaponRightHandBone);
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
				QuiverRestOffset = Quiver->GetRelativeLocation();
				QuiverOutward = Rider->GetMesh()->GetSocketTransform(QuiverBone).InverseTransformVectorNoScale(Back);
				RefreshWearableWeaponFit();
			}
		}
		else if (Weapon == EScalebornRiderWeapon::Torch)
		{
			HeldWeapon->SetCustomPrimitiveDataVector4(BowLimbFlexDataIndex, FVector4(0, 0, 0, 0));
			SetTorchProp(Model);
		}
		else if (HasFirearm())
		{
			HeldWeapon->SetCustomPrimitiveDataVector4(BowLimbFlexDataIndex, FVector4(0, 0, 0, 0));
			UpdateFirearmGrip();
		}
		else if (Weapon == EScalebornRiderWeapon::Shuriken)
		{
			HeldWeapon->SetCustomPrimitiveDataVector4(BowLimbFlexDataIndex, FVector4(0, 0, 0, 0));
			HeldWeapon->SetRelativeTransform(FTransform(FRotator(72.f, 15.f, 0.f), RightGrip + FVector(-4.f, 2.f, 0.f)));
		}
		else if (Weapon == EScalebornRiderWeapon::ShatteredOath)
		{
			HeldWeapon->SetCustomPrimitiveDataVector4(BowLimbFlexDataIndex, FVector4(0, 0, 0, 0));
			SetOathWeaponProp();
		}
		else if (UsesSwordLoadout())
		{
			HeldWeapon->SetCustomPrimitiveDataVector4(BowLimbFlexDataIndex, FVector4(0, 0, 0, 0));
			SetSwordLoadoutProps(Model);
		}
		else if (Weapon == EScalebornRiderWeapon::Polearm || Weapon == EScalebornRiderWeapon::Hammer)
		{
			HeldWeapon->SetCustomPrimitiveDataVector4(BowLimbFlexDataIndex, FVector4(0, 0, 0, 0));
			UpdateTwoHandedWeaponGrip();
		}
		else
		{
			HeldWeapon->SetCustomPrimitiveDataVector4(BowLimbFlexDataIndex, FVector4(0, 0, 0, 0));
			const FVector Shaft(0.075f, -0.057f, 0.996f);
			const FQuat Rotation = FRotationMatrix::MakeFromZX(Shaft, FVector(-0.689f, 0.189f, -0.700f)).ToQuat();
			const FBox Bounds = Model->GetBoundingBox();
			const double Bottom = Bounds.Min.Z;
			const bool bImportedChainKnife = Weapon == EScalebornRiderWeapon::ChainKnives && Model == ChainKnifeMesh;
			const double WeaponGripZ = bImportedChainKnife ? Bottom + Bounds.GetSize().Z * .219
				: (Weapon == EScalebornRiderWeapon::Knife || UsesDaggerMoveset()) ? Bottom + 8.0 : FMath::Max(25.0, Bottom + 35.0);
			const FVector Grip(0.f, 0.f, WeaponGripZ);
			HeldWeapon->SetRelativeTransform(FTransform(Rotation, RightGrip - Rotation.RotateVector(Grip)));
		}
	}
	if (Model && RecoveredWeaponMesh == Model && Weapon != EScalebornRiderWeapon::Polearm)
	{
		const double Length = Weapon == EScalebornRiderWeapon::GreatSword ? 138. : Weapon == EScalebornRiderWeapon::Knife ? 37. : 96.;
		HeldWeapon->SetRelativeTransform(ScalebornCampGear::Grip(*Model, Length, .17, RightGrip, FVector(.075,-.057,.996)));
	}
	if (HeldWeapon)
	{
		HeldWeapon->SetVisibility(Model != nullptr);
	}
	UpdateOffHandWeapon();
	SetTorchLit(Weapon == EScalebornRiderWeapon::Torch);
	if (EquippedShield)
	{
		EquippedShield->SetVisibility(Weapon == EScalebornRiderWeapon::SwordShield);
	}
	if (Quiver)
	{
		Quiver->SetVisibility(bBow);
	}
	TickBowstring(0.f);
	UpdateStowedOath();
	OnEquipmentChanged.Broadcast();
}

void UScalebornRiderActionComponent::UpdateTwoHandedWeaponGrip()
{
	const bool bHammer = EquippedWeapon == EScalebornRiderWeapon::Hammer;
	if (!HeldWeapon || (!bHammer && EquippedWeapon != EScalebornRiderWeapon::Polearm))
	{
		return;
	}
	const USkeletalMeshComponent* Mesh = Rider->GetMesh();
	const FTransform RightHandTransform = Mesh->GetSocketTransform(WeaponRightHandBone);
	const FVector Left = Mesh->GetSocketTransform(WeaponLeftHandBone).TransformPosition(LeftGrip);
	const FVector ToLeftHand = RightHandTransform.InverseTransformPosition(Left) - RightGrip;
	const FVector Shaft = bHammer || bPackOneHandedSpear || IsOneHandedSpearGrip() ? FVector(0.075, -0.057, 0.996).GetSafeNormal()
		: ToLeftHand.SizeSquared() >= FMath::Square(9.0) ? ToLeftHand.GetSafeNormal()
		: FVector(0.21, -0.58, 0.79).GetSafeNormal();
	if (RecoveredWeaponMesh && HeldWeapon->GetStaticMesh()==RecoveredWeaponMesh)
	{
		HeldWeapon->SetRelativeTransform(ScalebornCampGear::Grip(*RecoveredWeaponMesh,195.,.36,RightGrip,Shaft));
		return;
	}
	const FQuat Rotation = FQuat::FindBetweenNormals(FVector::UpVector, Shaft);
	const FBox Bounds = HeldWeapon->GetStaticMesh()->GetBoundingBox();
	const double GripAlongShaft = FMath::Lerp(Bounds.Min.Z, Bounds.Max.Z, bHammer ? 0.27 : 0.43);
	HeldWeapon->SetRelativeTransform(FTransform(Rotation, RightGrip - Rotation.RotateVector(FVector(0, 0, GripAlongShaft))));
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
	return Rider->GetMesh()->GetSocketTransform(WeaponRightHandBone).TransformPosition(RightGrip);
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

bool UScalebornRiderActionComponent::IsPlayingNonLocomotion() const
{
	const FName Active = Animation->GetActiveRiderAnimation();
	return !Active.IsNone() && !IsWeaponLocomotion(Active)
		&& Active != FName(TEXT("Combat/DualSword/Anim_Idle_01"));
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
	const double Speed = Rider->GetVelocity().Size2D();
	const int32 Gait = Speed < 25.0 ? 0 : Speed < 285.0 ? 1 : 2;
	FName Desired;
	switch (EquippedWeapon)
	{
	case EScalebornRiderWeapon::Bow:
		Desired = Gait == 0 ? BowReady : Gait == 1 ? BowWalk : BowRun;
		break;
	case EScalebornRiderWeapon::Axe:
		Desired = Gait == 0 ? AxeIdle : Gait == 1 ? AxeWalk : AxeRun;
		break;
	case EScalebornRiderWeapon::Polearm:
		Desired = SpearLocomotion[Gait];
		break;
	case EScalebornRiderWeapon::Hammer:
	{
		const FVector Local = Rider->GetActorTransform().InverseTransformVectorNoScale(Rider->GetVelocity());
		const int32 Direction = HammerDirection(Local);
		Desired = Gait == 0 ? HammerIdle : bSprintHeld && !bSneakHeld ? HammerRun[Direction] : HammerWalk[Direction];
		break;
	}
	default:
		return;
	}
	if (Desired != Active)
	{
		Animation->PlayRiderAnimation(Desired, true);
	}
}

bool UScalebornRiderActionComponent::BeginHammerDash(const FVector& Input)
{
	const FVector Local = Rider->GetActorTransform().InverseTransformVectorNoScale(Input);
	Rider->GetCharacterMovement()->StopMovementImmediately();
	return BeginCombat(ECombatAction::Evade, HammerDash[HammerDirection(Local)], false, 2.5f);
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

void UScalebornRiderActionComponent::SetChargedBow(bool bPressed)
{
	if (!bPressed)
	{
		if (bChargedBow && CombatAction != ECombatAction::BowFire)
		{
			bBowShotQueued = true;
		}
		return;
	}
	if (bChargedBow || !CanUseActions() || !IsOnFoot() || FishingPhase != EScalebornFishingPhase::Idle
		|| (CombatAction != ECombatAction::None && CombatAction != ECombatAction::BowAim && CombatAction != ECombatAction::BowDraw)
		|| bBowShotQueued || !BeginCombat(ECombatAction::BowDraw, PowerDraw, false, 2.f))
	{
		return;
	}
	bChargedBow = true;
	bBowShotQueued = false;
	bBowFollowUpQueued = false;
	Rider->GetCharacterMovement()->StopMovementImmediately();
	if (!MovementLockController.IsValid())
	{
		LockMovement();
	}
}

void UScalebornRiderActionComponent::SetBowAiming(bool bHeld)
{
	bBowAimHeld = bHeld;
	if (bHeld && CanUseActions() && (IsOnFoot() || IsAirborne() || GetMountedBowController())
		&& CombatAction == ECombatAction::None && FishingPhase == EScalebornFishingPhase::Idle)
	{
		BeginBowDraw(false);
	}
	else if (!bHeld && !bChargedBow && !bBowShotQueued && CombatAction != ECombatAction::BowFire)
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
	if (bChargedBow)
	{
		return;
	}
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

void UScalebornRiderActionComponent::BeginBowDraw(bool bFireWhenReady, bool bRapidFollowUp)
{
	const APlayerController* MountedController = GetMountedBowController();
	const bool bInAir = IsAirborne();
	if (MountedController)
	{
		MountedAimPose = SelectMountedBowPose(*Rider->GetMesh(), *MountedController, MountedAimPose);
	}
	const FName Draw = MountedController ? MountedBowPoses[MountedAimPose].Aim : bInAir ? AirBowDraw : BowDraw;
	bRapidBowShot = bRapidFollowUp && !MountedController && !bInAir;
	const float PlayRate = MountedController ? 1.f : bRapidBowShot ? 1.75f : bFireWhenReady || bInAir ? 1.25f : 0.75f;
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
	bChargedBow = false;
	bBowShotQueued = false;
	bBowFollowUpQueued = false;
	MountedAimPose = INDEX_NONE;
	bRapidBowShot = false;
	SetParagonMovement(0.f, false, 0.f, 0.f);
	if (NockedArrow)
	{
		NockedArrow->SetVisibility(false);
	}
	UnlockMovement();
}

void UScalebornRiderActionComponent::TickBow(float Progress, float DeltaTime)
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
		if (Progress >= (bChargedBow ? 0.16f : 0.10f) && !bImpactApplied)
		{
			bImpactApplied = true;
			FireBow();
		}
		if (bImpactApplied && Progress >= 0.62f && UsePendingQuickSwap()) return;
		if (!bChargedBow && bImpactApplied && Progress >= 0.62f)
		{
			if (UseBufferedCombatInput(true))
			{
				return;
			}
			if (bBowFollowUpQueued)
			{
				BeginBowDraw(true, true);
				return;
			}
		}
		if (Progress >= 1.f)
		{
			bChargedBow = false;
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
	if (bChargedBow && !IsOnFoot())
	{
		EndBowAction();
		return;
	}
	if (CombatAction == ECombatAction::BowAim || Progress >= (bChargedBow ? 0.93f : 0.86f))
	{
		if (bBowShotQueued)
		{
			bBowShotQueued = false;
			const FName DefaultFire = bChargedBow ? PowerFire : (IsAirborne() ? AirBowRelease : BowRelease);
			const FName Fire = DefaultFire != BowRelease ? DefaultFire : bRapidBowShot ? BowVolley : bBowAimHeld ? BowRelease : BowQuick;
			const float Rate = bChargedBow ? 1.8f : bRapidBowShot ? 1.5f : bBowAimHeld ? 1.f : 1.18f;
			if (!BeginCombat(ECombatAction::BowFire, Fire, false, Rate)
				&& (Fire == DefaultFire || !BeginCombat(ECombatAction::BowFire, DefaultFire, false, Rate)))
			{
				EndBowAction();
			}
		}
		else if (IsOnFoot() && !bChargedBow)
		{
			const FName Aim = GetGameplayBowAim();
			if (CombatAction != ECombatAction::BowAim || Aim != ActionClip)
			{
				if (!BeginCombat(ECombatAction::BowAim, Aim, true, 1.f, true))
				{
					EndBowAction();
					return;
				}
			}
			UnlockMovement();
			SetParagonMovement(155.f, true, AimYaw, DeltaTime);
		}
		else if (CombatAction == ECombatAction::BowDraw && !BeginCombat(ECombatAction::BowAim, bChargedBow ? PowerHold : AirBowHold, true))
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
	const FVector Rest = Mesh->GetSocketTransform(WeaponLeftHandBone).TransformPosition(LeftGrip) + Mesh->GetUpVector() * 5.f;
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
	const FVector Origin = FMath::Lerp(Rider->GetMesh()->GetSocketLocation(WeaponLeftHandBone), Tip, 0.2f);
	const float FlightTime = FVector::Distance(Origin, Aim) / AScalebornArrow::Speed;
	Aim.Z -= 0.5f * GetWorld()->GetGravityZ() * AScalebornArrow::GravityScale * FMath::Square(FlightTime);
	const FVector Direction = (Aim - Origin).GetSafeNormal();
	FActorSpawnParameters Spawn;
	Spawn.Instigator = Controller->GetPawn();
	Spawn.Owner = Rider;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AScalebornArrow* Arrow = GetWorld()->SpawnActor<AScalebornArrow>(Origin, Direction.Rotation(), Spawn))
	{
		const float Damage = UScalebornFabGameplay::ScaleRiderDamage(Controller, EScalebornRiderDamage::Ranged, bChargedBow ? 55.f : 32.f);
		Arrow->Launch(ArrowMesh, Direction, Mount, Damage);
	}
}

void UScalebornRiderActionComponent::ToggleStaff()
{
	if (!CanUseActions() || !IsOnFoot() || FishingPhase != EScalebornFishingPhase::Idle
		|| CombatAction != ECombatAction::None || CarriedCrate.IsValid() || IsPushingWheelbarrow()
		|| !PolearmMeshes.IsValidIndex(LastStaffIndex) || !PolearmMeshes[LastStaffIndex])
	{
		return;
	}
	if (EquippedWeapon == EScalebornRiderWeapon::Polearm && IsStaffEquipped())
	{
		ToggleWeapon(EScalebornRiderWeapon::Polearm);
	}
	else
	{
		PolearmModel = LastStaffIndex;
		SetEquippedWeapon(EScalebornRiderWeapon::Polearm);
	}
}

FScalebornEquipmentSave UScalebornRiderActionComponent::CaptureEquipment() const
{
	FScalebornEquipmentSave Save;
	Save.ItemId = ScalebornArmory::EquippedItem(EquippedWeapon, HasDrawnBlades(), IsStaffEquipped());
	Save.bSingleKatana = BladeStyle == EScalebornBladeStyle::Single;
	if (EquippedWeapon != EScalebornRiderWeapon::None && HeldWeapon && HeldWeapon->GetStaticMesh())
		{
		FString ModelName = HeldWeapon->GetStaticMesh()->GetName();
		if (ModelName.RemoveFromStart(TEXT("SM_Equipped_"))) ModelName = TEXT("SM_")+ModelName;
		Save.Model = FName(ModelName);
	}
	if (EquippedWeapon == EScalebornRiderWeapon::SwordShield && EquippedShield && EquippedShield->GetStaticMesh())
		Save.Shield = EquippedShield->GetStaticMesh()->GetFName();
	return Save;
}

void UScalebornRiderActionComponent::RestoreEquipment(const FScalebornEquipmentSave& Saved)
{
	using EWeapon = EScalebornRiderWeapon;
	RecoveredWeaponMesh = nullptr;
	ClearPlantedSword();
	SetBladeStyle(EScalebornBladeStyle::None);
	SetEquippedWeapon(EWeapon::None);

	const auto* Item = ScalebornArmory::Items().FindByPredicate([&Saved](const FScalebornArmoryItem& Candidate)
	{
		return Saved.ItemId == Candidate.Id;
	});
	if (!Item) return;
	if (Item->Weapon == EWeapon::None)
	{
		SetBladeStyle(Saved.bSingleKatana ? EScalebornBladeStyle::Single : EScalebornBladeStyle::Dual);
		return;
	}

	if (!Saved.Model.IsNone())
	{
		for (const auto& Gear : ScalebornCampGear::All())
		{
			if (Saved.ItemId == Gear.Loadout && FCString::Strstr(Gear.Package,TEXT("/World/CampArmory/"))
				&& Saved.Model == FName(FPaths::GetBaseFilename(Gear.Package)))
			{
				const FString Fitted = FPaths::GetPath(Gear.Package) / (FString(TEXT("SM_Equipped_")) + Gear.Id);
				RecoveredWeaponMesh = FPackageName::DoesPackageExist(Fitted) ? LoadObject<UStaticMesh>(nullptr,*Fitted)
					: LoadObject<UStaticMesh>(nullptr,Gear.Package);
				RecoveredWeaponType = Item->Weapon;
				break;
			}
		}
	}
	const auto RestoreModel = [](const TArray<TObjectPtr<UStaticMesh>>& Models, FName Name, int32& Index)
	{
		const int32 Match = Models.IndexOfByPredicate([Name](const TObjectPtr<UStaticMesh>& Model)
		{
			return Model && Model->GetFName() == Name;
		});
		if (Match != INDEX_NONE) Index = Match;
	};
	switch (Item->Weapon)
	{
	case EWeapon::Axe: RestoreModel(AxeMeshes, Saved.Model, AxeModel); break;
	case EWeapon::Bow: RestoreModel(BowMeshes, Saved.Model, BowModel); break;
	case EWeapon::Hammer: RestoreModel(HammerModels, Saved.Model, HammerModelIndex); break;
	case EWeapon::GreatSword: RestoreModel(GreatswordMeshes, Saved.Model, GreatswordModel); break;
	case EWeapon::Shuriken: RestoreModel(ShurikenMeshes, Saved.Model, ShurikenModel); break;
	case EWeapon::Knife:
	case EWeapon::DualDaggers:
	case EWeapon::ChainKnives: RestoreModel(KnifeModels, Saved.Model, KnifeModelIndex); break;
	case EWeapon::SwordShield:
		RestoreModel(LongswordMeshes, Saved.Model, LongswordModel);
		RestoreModel(ShieldMeshes, Saved.Shield, ShieldModel);
		break;
	case EWeapon::Polearm:
		PolearmModel = Item->bStaff ? LastStaffIndex : 0;
		RestoreModel(PolearmMeshes, Saved.Model, PolearmModel);
		if (Item->bStaff != (PolearmModel >= 2)) PolearmModel = Item->bStaff ? LastStaffIndex : 0;
		if (Item->bStaff) LastStaffIndex = PolearmModel;
		break;
	default: break;
	}
	SetEquippedWeapon(Item->Weapon);
}
