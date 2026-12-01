#include "ScalebornRiderActionComponent.h"

#include "GameFramework/Character.h"
#include "ScalebornInventory.h"
#include "ScalebornPlayerController.h"
#include "ScalebornRiderAnimationComponent.h"

namespace
{
	enum class EFollowUp : uint8 { Primary, Technique, Heavy, Thrust, Side };

	struct FWeaponTransition
	{
		FName From;
		FName To;
		EFollowUp FollowUp = EFollowUp::Primary;
	};

	const FWeaponTransition Transitions[] = {
		{TEXT("SingleKatana"), TEXT("Katana"), EFollowUp::Technique},
		{TEXT("Katana"), TEXT("GreatSword"), EFollowUp::Heavy},
		{TEXT("GreatSword"), TEXT("Polearm"), EFollowUp::Thrust},
		{TEXT("Polearm"), TEXT("DualDaggers"), EFollowUp::Side},
		{TEXT("SwordShield"), TEXT("Axe"), EFollowUp::Technique},
		{TEXT("Axe"), TEXT("Hammer"), EFollowUp::Technique},
		{TEXT("Hammer"), TEXT("SingleKatana"), EFollowUp::Heavy},
		{TEXT("DualDaggers"), TEXT("ChainKnives"), EFollowUp::Heavy},
		{TEXT("ChainKnives"), TEXT("Bow")},
		{TEXT("Bow"), TEXT("Pistol")},
		{TEXT("Pistol"), TEXT("Rifle")},
		{TEXT("Shuriken"), TEXT("Knife"), EFollowUp::Technique},
		{TEXT("Staff"), TEXT("SwordShield"), EFollowUp::Heavy},
		{TEXT("Knife"), TEXT("Staff"), EFollowUp::Technique},
		{TEXT("GreatSword"), TEXT("ShatteredOath"), EFollowUp::Heavy},
		{TEXT("ShatteredOath"), TEXT("Katana"), EFollowUp::Technique},
	};

	const FWeaponTransition* FindTransition(FName From, FName To)
	{
		return MakeArrayView(Transitions).FindByPredicate([From, To](const FWeaponTransition& Entry)
		{
			return Entry.From == From && Entry.To == To;
		});
	}
}

FName UScalebornRiderActionComponent::GetCurrentLoadout() const
{
	if (IsSingleKatanaEquipped()) return TEXT("SingleKatana");
	return ScalebornArmory::EquippedItem(EquippedWeapon, HasDrawnBlades(), IsStaffEquipped());
}

bool UScalebornRiderActionComponent::CanUseSaddleEquipment() const
{
	const auto* Controller = Cast<AScalebornPlayerController>(GetMountedBowController());
	return Controller && Controller->IsSaddleCombatActive() && CanUseActions();
}

APlayerController* UScalebornRiderActionComponent::GetRiderCombatController() const
{
	if (auto* Controller = Rider ? Cast<APlayerController>(Rider->GetController()) : nullptr) return Controller;
	return CanUseSaddleEquipment() ? GetMountedBowController() : nullptr;
}

bool UScalebornRiderActionComponent::EquipLoadout(FName Loadout, bool bManualEquip)
{
	const auto* Item = ScalebornArmory::FindLoadout(Loadout);
	const auto* Inventory = Rider ? Rider->FindComponentByClass<UScalebornInventoryComponent>() : nullptr;
	if (!Item || !Inventory || !Inventory->Owns(ScalebornArmory::InventoryItemForLoadout(Loadout))) return false;
	auto* Player = Cast<AScalebornPlayerController>(GetRiderCombatController());
	if (Item->Weapon == EScalebornRiderWeapon::ShatteredOath && !bManualEquip && (!Player || !Player->HasManuallyEquippedOath()))
		return false;
	if (Item->Weapon == EScalebornRiderWeapon::Polearm && Item->bStaff != IsStaffEquipped())
	{
		PolearmModel = Item->bStaff ? LastStaffIndex : 0;
	}
	SetEquippedWeapon(Item->Weapon);
	if (Item->Weapon == EScalebornRiderWeapon::None)
	{
		SetBladeStyle(Item->bSingleKatana ? EScalebornBladeStyle::Single : EScalebornBladeStyle::Dual);
	}
	const bool bEquipped = GetCurrentLoadout() == Loadout;
	if (bEquipped && Player && bManualEquip && Item->Weapon == EScalebornRiderWeapon::ShatteredOath)
		Player->RecordManualOathEquip();
	return bEquipped;
}

void UScalebornRiderActionComponent::QuickSwapLoadout(FName Primary, FName Secondary)
{
	if (!CanUseActions() || (!IsOnFoot() && !CanUseSaddleEquipment()) || FishingPhase != EScalebornFishingPhase::Idle
		|| CarriedCrate.IsValid() || IsPushingWheelbarrow() || IsPlayingExecution()) return;
	const FName Current = GetCurrentLoadout();
	const FName Next = Current == Primary && !Secondary.IsNone() ? Secondary : Primary.IsNone() ? Secondary : Primary;
	if (Next.IsNone() || Next == Current) return;

	PendingQuickSwap = Next;
	bQuickSwapFollowUp = CanComboToQuickSwap(Next);
	if (CombatAction == ECombatAction::Guard || CombatAction == ECombatAction::BowAim
		|| CombatAction == ECombatAction::BowDraw)
	{
		SetGuarding(false);
		EndBowAction(false);
		if (CombatAction == ECombatAction::Guard || CombatAction == ECombatAction::GuardIntro)
		{
			Animation->StopRiderAnimation();
			CombatAction = ECombatAction::None;
		}
	}
	if (CombatAction == ECombatAction::None) UsePendingQuickSwap();
}

bool UScalebornRiderActionComponent::CanComboToQuickSwap(FName Next) const
{
	if (!IsOnFoot() || !CanUseActions() || !FindTransition(GetCurrentLoadout(), Next)) return false;
	const float Progress = Elapsed / FMath::Max(PhaseLength, .01f);
	const bool bMelee = CombatAction == ECombatAction::Attack && ActiveMove
		&& Progress >= FMath::Max(0.f, ActiveMove->Impact - .18f);
	const bool bProjectile = (CombatAction == ECombatAction::BowFire || CombatAction == ECombatAction::GunFire
		|| CombatAction == ECombatAction::ShurikenThrow) && Progress >= .12f;
	if ((!bMelee && !bProjectile) || Progress >= .95f) return false;
	const auto* Player = Cast<AScalebornPlayerController>(GetRiderCombatController());
	return Next != TEXT("ShatteredOath") || (Player && Player->HasManuallyEquippedOath() && HasRestoredOath());
}

bool UScalebornRiderActionComponent::UsePendingQuickSwap()
{
	if (PendingQuickSwap.IsNone()) return false;
	const FName Loadout = PendingQuickSwap;
	PendingQuickSwap = NAME_None;
	const FWeaponTransition* Transition = bQuickSwapFollowUp ? FindTransition(GetCurrentLoadout(), Loadout) : nullptr;
	if ((!IsOnFoot() && !CanUseSaddleEquipment()) || !CanUseActions()) return false;
	if (CombatAction != ECombatAction::None && !Transition)
	{
		PendingQuickSwap = Loadout;
		return false;
	}
	if (!EquipLoadout(Loadout)) return false;
	if (!Transition) return true;

	CombatAction = ECombatAction::None;
	ClearCombo();
	if (HasFirearm() || EquippedWeapon == EScalebornRiderWeapon::Bow)
	{
		Attack(false, FVector2D::ZeroVector);
	}
	else
	{
		FAttackRequest FollowUp;
		FollowUp.bHeavy = Transition->FollowUp == EFollowUp::Heavy;
		FollowUp.bKick = Transition->FollowUp == EFollowUp::Technique;
		FollowUp.Direction = Transition->FollowUp == EFollowUp::Thrust ? EAttackDirection::Forward
			: Transition->FollowUp == EFollowUp::Side ? EAttackDirection::Side : EAttackDirection::Neutral;
		FollowUp.Facing = FRotator(0, Rider->GetControlRotation().Yaw, 0).Vector();
		if (!BeginAttack(FollowUp, false)) BeginAttack(FAttackRequest{}, false);
	}
	return true;
}
