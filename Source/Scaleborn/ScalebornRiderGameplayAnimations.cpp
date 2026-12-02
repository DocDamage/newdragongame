#include "ScalebornRiderActionComponent.h"

#include "Components/StaticMeshComponent.h"
#include "GameFramework/Character.h"
#include "InputCoreTypes.h"
#include "Misc/Paths.h"
#include "ScalebornPlayerController.h"
#include "ScalebornRiderAnimationComponent.h"

namespace ScalebornGameplayAnimation
{
	using ESlot = EScalebornGameplayAnimation;

	ESlot GetSlot(FName Clip)
	{
		const FString Id = Clip.ToString();
		const FString Name = FPaths::GetCleanFilename(Id);
		if (Id.StartsWith(TEXT("Fishing/")))
		{
			if (Name.StartsWith(TEXT("A_TakingOutRod"))) return ESlot::FishEquip;
			if (Name.StartsWith(TEXT("A_Cast"))) return ESlot::FishCast;
			if (Name == TEXT("A_Idle2") || Name == TEXT("A_IdleVar1") || Name == TEXT("A_IdleVar2")) return ESlot::FishWait;
			if (Name.StartsWith(TEXT("A_FishBite"))) return ESlot::FishBite;
			if (Name.StartsWith(TEXT("A_Battling"))) return ESlot::FishReel;
			if (Name.StartsWith(TEXT("A_PullOut"))) return ESlot::FishLand;
			if (Name == TEXT("A_LosingTheFish")) return ESlot::FishLost;
			if (Name.StartsWith(TEXT("A_TakingOffRod"))) return ESlot::FishStow;
			return ESlot::None;
		}
		if (Id == TEXT("Swimming/anim_SwimIdle") || Id == TEXT("Mixamo/Swimming/Floating")) return ESlot::SwimIdle;
		if (Id == TEXT("Swimming/anim_Swim_Surface_Fwd") || Id == TEXT("Mixamo/Swimming/Paddling")
			|| Id == TEXT("Mixamo/Swimming/Swimming")) return ESlot::SwimForward;
		if (Id == TEXT("Swimming/anim_Swim_Surface_Left")) return ESlot::SwimLeft;
		if (Id == TEXT("Swimming/anim_Swim_Surface_Right")) return ESlot::SwimRight;

		if (Id == TEXT("Fab/Archery/Draw") || Id == TEXT("Mixamo/Pro_Longbow/Standing_Draw_Arrow")) return ESlot::BowDraw;
		if (Id == TEXT("Fab/Archery/Ready") || Id == TEXT("Mixamo/Pro_Longbow/Standing_Aim_Overdraw")) return ESlot::BowAim;
		if (Id == TEXT("Fab/Archery/Release") || Id == TEXT("Fab/Paragon/BowQuick")
			|| Id == TEXT("Fab/Paragon/BowVolley") || Id == TEXT("Mixamo/Pro_Longbow/Standing_Aim_Recoil")) return ESlot::BowFire;
		if (Id.StartsWith(TEXT("Combat/Unarmed/Dodge_Roll/")))
		{
			if (Name.EndsWith(TEXT("_F"))) return ESlot::DodgeForward;
			if (Name.EndsWith(TEXT("_B"))) return ESlot::DodgeBack;
			if (Name.EndsWith(TEXT("_L"))) return ESlot::DodgeLeft;
			if (Name.EndsWith(TEXT("_R"))) return ESlot::DodgeRight;
		}
		if (Id == TEXT("Mixamo/Field_Movement/Dodging_Back")) return ESlot::DodgeBack;
		if (Id == TEXT("Mixamo/Field_Movement/Dodging_Left_Right_Dodge_Mirrored")) return ESlot::DodgeLeft;
		if (Id == TEXT("Mixamo/Field_Movement/Dodging_Right")) return ESlot::DodgeRight;
		if (Id == TEXT("Mixamo/Field_Combat/Cross_Punch") || Id == TEXT("Mixamo/Field_Combat/Hook_Punch")) return ESlot::Punch;
		if (Id == TEXT("Mixamo/Field_Combat/Kicking") || Id == TEXT("Mixamo/Field_Combat/Leg_Sweep")) return ESlot::Kick;
		if (Id == TEXT("Mixamo/Field_Combat/Stable_Sword_Inward_Slash")) return ESlot::SingleBlade;

		// A role owns the impact or interaction. Require an authored attack family, and keep airborne,
		// prop-only, grappling, aim offsets, and transition clips out of ground strike slots.
		if (Name.Contains(TEXT("Jump")) || Name.Contains(TEXT("Fly")) || Name.StartsWith(TEXT("Air")))
		{
			return ESlot::None;
		}
		if (Id.StartsWith(TEXT("Combat/DualSword/")) && Name.StartsWith(TEXT("Anim_Attack_"))) return ESlot::DualBlades;
		if (Id.StartsWith(TEXT("Combat/Sword/Attacks/")) || Id.StartsWith(TEXT("Combat/Saber/Attacks/"))) return ESlot::SingleBlade;
		if (Id.StartsWith(TEXT("Combat/Warrax/")) && Name.Contains(TEXT("Attack"))) return ESlot::Axe;
		if (Id == TEXT("Fab/Warrax/Chop") || Id == TEXT("Fab/Warrax/Heavy") || Id == TEXT("Fab/Warrax/Finisher")
			|| Id == TEXT("Fab/AgileCombat/AxeChase")) return ESlot::Axe;

		if (Id.StartsWith(TEXT("Weapons/Spear/")) && (Name.Contains(TEXT("_Jab_")) || Name.Contains(TEXT("_Swing_"))
			|| Name.Contains(TEXT("_Thrust_")) || Name.Contains(TEXT("_Attack_")))) return ESlot::Spear;
		if (Id == TEXT("Weapons/New/SpearThrust") || Id == TEXT("Weapons/New/SpearSweep")
			|| Id == TEXT("Weapons/New/SpearRising") || Id == TEXT("Weapons/New/SpearOverhead")
			|| Id == TEXT("Fab/MotifectMartialArts/spear_thrust_sequence")) return ESlot::Spear;
		if (Id.StartsWith(TEXT("Weapons/Hammer/AS_3-Move")) || Id.StartsWith(TEXT("Weapons/New/HammerStrike"))
			|| Id == TEXT("Weapons/New/HammerHeavy")) return ESlot::Hammer;
		if (Id.StartsWith(TEXT("Fab/MotifectMartialArts/staff_"))
			&& !Name.Contains(TEXT("block")) && !Name.Contains(TEXT("guard"))) return ESlot::Staff;
		if (Id.StartsWith(TEXT("Fab/MotifectMartialArts/sword_")) && (Name.Contains(TEXT("strike"))
			|| Name.Contains(TEXT("slash")) || Name.Contains(TEXT("thrust")))) return ESlot::SingleBlade;

		if (Id.StartsWith(TEXT("Combat/Unarmed/Attacks/")) || Id.StartsWith(TEXT("Fab/MotifectCombat/"))
			|| Id.StartsWith(TEXT("Fab/CloseCombat/Punch")) || Id.StartsWith(TEXT("Fab/MotifectMartialArts/tkd_"))
			|| Id.StartsWith(TEXT("Fab/MotifectMartialArts/muay_thai_")))
		{
			if (Name.Contains(TEXT("Kick")) || Name.Contains(TEXT("Roundhouse")) || Name.EndsWith(TEXT("teep"))
				|| Name.Contains(TEXT("Knee"))) return ESlot::Kick;
			if (Name.Contains(TEXT("Punch")) || Name == TEXT("Jab") || Name == TEXT("Hook") || Name == TEXT("Cross")
				|| Name.Contains(TEXT("Elbow"))) return ESlot::Punch;
		}
		if (Id == TEXT("Fab/AgileCombat/Knee") || Id == TEXT("Fab/AgileCombat/Sweep")) return ESlot::Kick;
		if (Id == TEXT("Fab/AgileCombat/Elbow")) return ESlot::Punch;
		if (Id == TEXT("Fab/MotifectCombat/SingleOverhead") || Id == TEXT("Fab/MotifectCombat/SingleSlash")
			|| Id == TEXT("Fab/MotifectCombat/SingleThrust") || Id.StartsWith(TEXT("Fab/CloseCombat/Sabre"))
			|| Id.StartsWith(TEXT("Fab/CloseCombat/Sword"))) return ESlot::SingleBlade;
		if (Id == TEXT("Fab/CloseCombat/DualLunge") || Id == TEXT("Fab/AgileCombat/SwordReverse")
			|| Id == TEXT("Fab/Paragon/CountessQuick") || Id == TEXT("Fab/Paragon/CountessBackhand")) return ESlot::DualBlades;
		if (Id.StartsWith(TEXT("Mannequin/Unarmed/Attack/MM_Attack_"))) return ESlot::Punch;
		if (Id == TEXT("Fab/Paragon/CrunchCross") || Id == TEXT("Fab/Paragon/CrunchUppercut")) return ESlot::Punch;
		return ESlot::None;
	}

	const TCHAR* Hint(ESlot Slot)
	{
		switch (Slot)
		{
		case ESlot::Punch: return TEXT("Unarmed attack  |  Left mouse");
		case ESlot::Kick: return TEXT("Unarmed kick  |  V");
		case ESlot::SingleBlade: return TEXT("Single-blade attack  |  Draw a single blade and use left mouse");
		case ESlot::DualBlades: return TEXT("Dual-blade attack  |  Draw both blades and use left mouse");
		case ESlot::Axe: return TEXT("Axe attack  |  Equip the axe and use left mouse");
		case ESlot::Spear: return TEXT("Spear attack  |  Equip a spear and use left mouse");
		case ESlot::Staff: return TEXT("Staff attack  |  Equip a staff and use left mouse");
		case ESlot::Hammer: return TEXT("Hammer attack  |  Equip the hammer and use left mouse");
		case ESlot::DodgeForward: return TEXT("Unarmed forward dodge  |  Q");
		case ESlot::DodgeBack: return TEXT("Unarmed backward dodge  |  S + Q");
		case ESlot::DodgeLeft: return TEXT("Unarmed left dodge  |  A + Q");
		case ESlot::DodgeRight: return TEXT("Unarmed right dodge  |  D + Q");
		case ESlot::BowDraw: return TEXT("Ground bow draw  |  Equip the bow and aim");
		case ESlot::BowAim: return TEXT("Ground bow aim  |  Hold right mouse with the bow equipped");
		case ESlot::BowFire: return TEXT("Ground bow release  |  Fire the equipped bow with left mouse");
		case ESlot::FishEquip: return TEXT("Fishing  |  Take out the rod with F at the water's edge");
		case ESlot::FishCast: return TEXT("Fishing  |  Cast after taking out the rod with F");
		case ESlot::FishWait: return TEXT("Fishing  |  Wait for a bite");
		case ESlot::FishBite: return TEXT("Fishing  |  React to a bite");
		case ESlot::FishReel: return TEXT("Fishing  |  Press F when the fish bites");
		case ESlot::FishLand: return TEXT("Fishing  |  Lift the catch out of the water");
		case ESlot::FishLost: return TEXT("Fishing  |  React when the fish gets away");
		case ESlot::FishStow: return TEXT("Fishing  |  Put away the rod");
		case ESlot::SwimIdle: return TEXT("Swimming  |  Float while still");
		case ESlot::SwimForward: return TEXT("Swimming  |  Stroke forward");
		case ESlot::SwimLeft: return TEXT("Swimming  |  Stroke left");
		case ESlot::SwimRight: return TEXT("Swimming  |  Stroke right");
		default: return TEXT("");
		}
	}
}

FString UScalebornRiderActionComponent::GetGameplayAnimationHint(FName Clip) const
{
	const FString Hint = ScalebornGameplayAnimation::Hint(ScalebornGameplayAnimation::GetSlot(Clip));
	if (!Hint.IsEmpty())
	{
		return Hint;
	}

	const FName GameplayRole = GetContextualGameplayRole(Clip);
	if (!GameplayRole.IsNone()) return GetContextualGameplayHint(Clip, GameplayRole);

	const FString Id = Clip.ToString();
	if (Id == TEXT("Combat/Sword/Air/AerialCombo")) return TEXT("Single katana  |  Attack while airborne");
	if (Id.StartsWith(TEXT("Combat/Sword/Air/GroundPound")))
	{
		const auto* Controller = Rider ? Cast<AScalebornPlayerController>(Rider->GetController()) : nullptr;
		const FString HeavyButton = Controller ? Controller->GamepadButtonLabel(EKeys::Gamepad_RightShoulder) : TEXT("RB");
		return FString::Printf(TEXT("Single katana  |  Left Alt, C or %s while airborne"), *HeavyButton);
	}
	if (Id == TEXT("Combat/Sword/Parries/InwardParry")) return TEXT("Single katana  |  Time a guard against an incoming hit");
	if (Id == TEXT("Combat/Sword/Parries/LowParry")) return TEXT("Single katana  |  Hold Left Ctrl or back while timing a guard");
	if (Id == TEXT("Combat/Sword/Poses/SeatedSwordRest")) return TEXT("Single katana  |  F6 to sit or stand");
	if (Id.StartsWith(TEXT("Riding/Flying_Animations/"))) return TEXT("Mounted flight  |  Plays during flight and turns");
	if (Id.StartsWith(TEXT("Riding/Bow_Arrow/Offset/"))) return TEXT("Mounted bow aim  |  Aim with right mouse and move the camera");
	if (Id.StartsWith(TEXT("Fab/MountedBow/Release"))) return TEXT("Mounted bow release  |  Fire in the selected aim direction");
	if (Id.StartsWith(TEXT("Traversal/Rope"))) return TEXT("Rope swing  |  Grab with Z beside a rope");
	if (Id.StartsWith(TEXT("Traversal/Ledge")) || Id.StartsWith(TEXT("Traversal/Shimmy")))
		return TEXT("Ledge traversal  |  Grab with Z and move along the ledge");
	if (Id.StartsWith(TEXT("anim_Prone_")) || Id == TEXT("anim_Stand_To_Prone")) return TEXT("Prone traversal  |  X and movement");
	if (Id.StartsWith(TEXT("Fab/Paragon/GroundCast"))) return TEXT("Ground spell  |  G");
	if (Id == TEXT("Fab/Paragon/HoverStart") || Id == TEXT("Fab/Paragon/HoverLoop") || Id == TEXT("Fab/Paragon/HoverLand"))
		return TEXT("Hover spell  |  H");
	if (Id == TEXT("Fab/Paragon/SwordAim") || Id == TEXT("Fab/Paragon/SwordThrow") || Id == TEXT("Fab/Paragon/SwordCatch"))
		return TEXT("Sword throw and recall  |  T");
	if (Id == TEXT("Fab/Paragon/GrappleStart") || Id == TEXT("Fab/Paragon/GrappleCast") || Id == TEXT("Fab/Paragon/GrapplePull"))
		return TEXT("Grapple  |  X while aiming near a grapple point");
	if (Id == TEXT("Fab/Paragon/RecallStart") || Id == TEXT("Fab/Paragon/RecallLoop") || Id == TEXT("Fab/Paragon/RecallEnd"))
		return TEXT("Recall to the roost  |  B");
	if (Id == TEXT("Riding/Rider_Idle_Animations/AS_Relaxed_Sitting") || Id == TEXT("Riding/Rider_Idle_Animations/AS_Looking_Around")
		|| Id == TEXT("Riding/Rider_Idle_Animations/AS_Leaning_Forward_Ready_Pose")
		|| Id == TEXT("Riding/Rider_Idle_Animations/AS_Hands-free_balance_Loop"))
		return TEXT("Mounted posture  |  Plays automatically while riding");
	if (Id == TEXT("Riding/Mount_Dismount_Animations/AS_Mount_Dragon_from_Left") || Id == TEXT("Riding/Mount_Dismount_Animations/AS_Mount_Dragon_from_Right")
		|| Id == TEXT("Riding/Mount_Dismount_Animations/AS_Running_Mount_Left") || Id == TEXT("Riding/Mount_Dismount_Animations/AS_Running_Mount_Right")
		|| Id == TEXT("Riding/Mount_Dismount_Animations/AS_Dismount_Left") || Id == TEXT("Riding/Mount_Dismount_Animations/AS_Dismount_Right")
		|| Id == TEXT("Riding/Mount_Dismount_Animations/AS_Jump_Off_Dragon_Mid-Air"))
		return TEXT("Mount or dismount  |  E");
	return FString();
}

bool UScalebornRiderActionComponent::CanAssignGameplayAnimation(FName Clip) const
{
	return ScalebornGameplayAnimation::GetSlot(Clip) != EScalebornGameplayAnimation::None
		|| !GetContextualGameplayRole(Clip).IsNone();
}

bool UScalebornRiderActionComponent::HasGameplayAnimationBinding(FName Clip) const
{
	const EScalebornGameplayAnimation Slot = ScalebornGameplayAnimation::GetSlot(Clip);
	const FName* Assigned = Slot != EScalebornGameplayAnimation::None ? GameplayAnimations.Find(Slot)
		: ContextualGameplayAnimations.Find(GetContextualGameplayRole(Clip));
	return Assigned && *Assigned == Clip;
}

bool UScalebornRiderActionComponent::SetGameplayAnimationBinding(FName Clip)
{
	const EScalebornGameplayAnimation Slot = ScalebornGameplayAnimation::GetSlot(Clip);
	if (!Animation || Animation->GetClipLength(Clip) <= 0.f) return false;
	if (Slot != EScalebornGameplayAnimation::None)
	{
		GameplayAnimations.Add(Slot, Clip);
		return true;
	}
	const FName GameplayRole = GetContextualGameplayRole(Clip);
	if (GameplayRole.IsNone()) return false;
	ContextualGameplayAnimations.Add(GameplayRole, Clip);
	return true;
}

bool UScalebornRiderActionComponent::ClearGameplayAnimationBinding(FName Clip)
{
	if (!HasGameplayAnimationBinding(Clip)) return false;
	const EScalebornGameplayAnimation Slot = ScalebornGameplayAnimation::GetSlot(Clip);
	return Slot != EScalebornGameplayAnimation::None ? GameplayAnimations.Remove(Slot) > 0
		: ContextualGameplayAnimations.Remove(GetContextualGameplayRole(Clip)) > 0;
}

FName UScalebornRiderActionComponent::ResolveGameplayAnimation(FName DefaultClip) const
{
	const FName* Assigned = GameplayAnimations.Find(ScalebornGameplayAnimation::GetSlot(DefaultClip));
	return Assigned ? *Assigned : GetAssignedGameplayAnimation(GetContextualGameplayRole(DefaultClip), DefaultClip);
}

FName UScalebornRiderActionComponent::PreferRiderClip(FName Preferred, FName Fallback) const
{
	return Animation->GetClipLength(Preferred) > 0.f ? Preferred : Fallback;
}

bool UScalebornRiderActionComponent::BeginAssignedStrike(bool bKick, const FVector& Facing)
{
	using ESlot = EScalebornGameplayAnimation;
	ESlot Slot = ESlot::None;
	float Reach = 130.f;
	float Damage = 12.f;
	switch (EquippedWeapon)
	{
	case EScalebornRiderWeapon::None:
		if (HasDrawnBlades())
		{
			if (bKick) return false;
			Slot = BladeStyle == EScalebornBladeStyle::Dual ? ESlot::DualBlades : ESlot::SingleBlade;
			Reach = 220.f;
			Damage = 25.f;
		}
		else
		{
			Slot = bKick ? ESlot::Kick : ESlot::Punch;
			Reach = bKick ? 160.f : 130.f;
			Damage = bKick ? 17.f : 12.f;
		}
		break;
	case EScalebornRiderWeapon::Axe: Slot = ESlot::Axe; Reach = 225.f; Damage = 28.f; break;
	case EScalebornRiderWeapon::Polearm: Slot = IsStaffEquipped() ? ESlot::Staff : ESlot::Spear; Reach = 285.f; Damage = 29.f; break;
	case EScalebornRiderWeapon::Hammer: Slot = ESlot::Hammer; Reach = 250.f; Damage = 34.f; break;
	default: return false;
	}
	if (bKick && EquippedWeapon != EScalebornRiderWeapon::None)
	{
		return false;
	}
	const FName* Clip = GameplayAnimations.Find(Slot);
	if (!Clip)
	{
		return false;
	}
	const float Length = Animation->GetClipLength(*Clip);
	if (Length <= 0.f)
	{
		return false;
	}

	const float Rate = FMath::Clamp(Length / 0.85f, 0.35f, 1.8f);
	WeaponPackStrike = {*Clip, Rate, 0.43f, 0.78f, Reach, Damage};
	if (!BeginStrike(WeaponPackStrike, 0, Facing))
	{
		return false;
	}
	bComboHasKick = bKick;
	const FString Id = Clip->ToString();
	const bool bLeftHandedSabre = Id.StartsWith(TEXT("Fab/CloseCombat/Sabre"));
	if (Slot == ESlot::SingleBlade && !bLeftHandedSabre)
	{
		UseRightHandKatana();
	}
	bPackOneHandedSpear = Slot == ESlot::Spear && Id.StartsWith(TEXT("Weapons/Spear/1Hand/"));
	if (Slot == ESlot::Spear) PlaySpearCompanion(*Clip, Rate);
	return true;
}

FString AScalebornPlayerController::GetRiderGameplayAnimationHint(FName Clip) const
{
	const UScalebornRiderActionComponent* Actions = GetRiderActions();
	return Actions ? Actions->GetGameplayAnimationHint(Clip) : FString();
}

bool AScalebornPlayerController::CanAssignRiderGameplayAnimation(FName Clip) const
{
	const UScalebornRiderActionComponent* Actions = GetRiderActions();
	return Actions && Actions->CanAssignGameplayAnimation(Clip);
}

bool AScalebornPlayerController::HasRiderGameplayAnimationBinding(FName Clip) const
{
	const UScalebornRiderActionComponent* Actions = GetRiderActions();
	return Actions && Actions->HasGameplayAnimationBinding(Clip);
}

bool AScalebornPlayerController::SetRiderGameplayAnimationBinding(FName Clip)
{
	UScalebornRiderActionComponent* Actions = GetRiderActions();
	return Actions && Actions->SetGameplayAnimationBinding(Clip);
}

bool AScalebornPlayerController::ClearRiderGameplayAnimationBinding(FName Clip)
{
	UScalebornRiderActionComponent* Actions = GetRiderActions();
	return Actions && Actions->ClearGameplayAnimationBinding(Clip);
}
