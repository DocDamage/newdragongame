#include "ScalebornFabWeaponWheel.h"

#include "GameFramework/Pawn.h"
#include "InventoryComponent.h"
#include "ItemData.h"
#include "ItemInstance.h"
#include "ScalebornPlayerController.h"
#include "ScalebornRiderActionComponent.h"
#include "ScalebornInventory.h"

namespace
{
	using EWeapon = EScalebornRiderWeapon;


	const FName NextPage(TEXT("NextPage"));
	const FName Unarmed(TEXT("Unarmed"));
	constexpr int32 PageSize = 6;
}

UScalebornFabWeaponWheel::UScalebornFabWeaponWheel()
{
	bUseModularInventory = false;
	bKeepLastPointed = false;
}

void UScalebornFabWeaponWheel::RefreshRestoredInventory(FName Equipped)
{
	CloseWheel(false);
	const TConstArrayView<FScalebornArmoryItem> Items = ScalebornArmory::Items();
	const int32 EquippedIndex = Items.IndexOfByPredicate([Equipped](const FScalebornArmoryItem& Item)
	{
		return Equipped == Item.Id;
	});
	Page = EquippedIndex == INDEX_NONE ? 0 : EquippedIndex / PageSize;
	RefreshEntries();
}

void UScalebornFabWeaponWheel::GatherEntries_Implementation(TArray<FRWWheelEntry>& OutEntries, int32& OutActiveIndex)
{
	const AActor* Owner = GetOwner();
	const auto* Actions = Owner ? Owner->FindComponentByClass<UScalebornRiderActionComponent>() : nullptr;
	const auto* Inventory = Owner ? Owner->FindComponentByClass<UInventoryComponent>() : nullptr;
	OutActiveIndex = INDEX_NONE;
	if (!Actions || !Inventory) return;

	TMap<FName, const UItemData*> Owned;
	for (const UItemInstance* Instance : Inventory->GetAllItems())
	{
		if (Instance && Instance->GetCount() > 0 && Instance->GetItemData())
			Owned.Add(Instance->GetItemData()->GetFName(), Instance->GetItemData());
	}
	const FName Equipped = ScalebornArmory::EquippedItem(Actions->GetEquippedWeapon(),
		Actions->GetBladeStyle() != EScalebornBladeStyle::None, Actions->IsStaffEquipped());
	const TConstArrayView<FScalebornArmoryItem> Armory = ScalebornArmory::Items();
	const int32 NumPages = FMath::DivideAndRoundUp(Armory.Num(), PageSize);
	FRWWheelEntry& Stow = OutEntries.AddDefaulted_GetRef();
	Stow.Id = Unarmed;
	Stow.DisplayName = NSLOCTEXT("Scaleborn", "WheelUnarmed", "Unarmed");
	if (Equipped.IsNone()) OutActiveIndex = 0;
	for (int32 Index = Page * PageSize; Index < FMath::Min((Page + 1) * PageSize, Armory.Num()); ++Index)
	{
		const auto& Item = Armory[Index];
		const UItemData* const* Data = Owned.Find(Item.Id);
		if (!Data) continue;
		FRWWheelEntry& Entry = OutEntries.AddDefaulted_GetRef();
		Entry.Id = Item.Id;
		Entry.DisplayName = (*Data)->ItemName;
		Entry.Icon = (*Data)->ItemIcon;
		Entry.bEquipped = Equipped == Item.Id;
		if (Entry.bEquipped) OutActiveIndex = OutEntries.Num() - 1;
	}
	FRWWheelEntry& Next = OutEntries.AddDefaulted_GetRef();
	Next.Id = NextPage;
	Next.DisplayName = FText::Format(NSLOCTEXT("Scaleborn", "WheelNextPage", "Next set ({0}/{1})"), Page + 1, NumPages);
	Next.Description = NSLOCTEXT("Scaleborn", "WheelNextSet", "Open the wheel again to view the next weapon set.");
}

bool UScalebornFabWeaponWheel::CanOpenWheel_Implementation() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const auto* PC = Pawn ? Cast<AScalebornPlayerController>(Pawn->GetController()) : nullptr;
	const auto* Actions = Pawn ? Pawn->FindComponentByClass<UScalebornRiderActionComponent>() : nullptr;
	return Super::CanOpenWheel_Implementation() && PC && !PC->IsPaused() && !PC->IsRiderAnimationBrowserOpen()
		&& Actions && Actions->CanUseFabEquipment();
}

bool UScalebornFabWeaponWheel::ActivateEntry_Implementation(int32, const FRWWheelEntry& Entry, FText& OutReason)
{
	if (Entry.Id == NextPage)
	{
		Page = (Page + 1) % FMath::DivideAndRoundUp(ScalebornArmory::Items().Num(), PageSize);
		return true;
	}
	if (auto* Actions = GetOwner()->FindComponentByClass<UScalebornRiderActionComponent>())
	{
		if (Entry.Id == Unarmed) return Actions->SelectFabEquipment(EWeapon::None, false, false);
		for (const FScalebornArmoryItem& Item : ScalebornArmory::Items())
		{
			if (Entry.Id == Item.Id && Actions->SelectFabEquipment(Item.Weapon, Item.Weapon == EWeapon::None, Item.bStaff)) return true;
		}
	}
	OutReason = NSLOCTEXT("Scaleborn", "WheelEquipFailed", "Scarlett cannot change equipment right now.");
	return false;
}

bool UScalebornRiderActionComponent::CanUseFabEquipment() const
{
	return CanUseActions() && IsOnFoot() && CombatAction == ECombatAction::None
		&& FishingPhase == EScalebornFishingPhase::Idle && !CarriedCrate.IsValid() && !IsPushingWheelbarrow();
}

bool UScalebornRiderActionComponent::SelectFabEquipment(EScalebornRiderWeapon Weapon, bool bDrawKatana, bool bStaff)
{
	if (!CanUseFabEquipment()) return false;
	if (bDrawKatana)
	{
		if (!HasDrawnBlades()) ToggleBlades();
		return HasDrawnBlades() || CombatAction == ECombatAction::Draw;
	}
	if (Weapon == EWeapon::None)
	{
		if (HasDrawnBlades()) ToggleBlades();
		else if (EquippedWeapon != EWeapon::None) ToggleWeapon(EquippedWeapon);
		return true;
	}
	if (Weapon == EWeapon::Polearm)
	{
		if (bStaff)
		{
			if (!IsStaffEquipped()) ToggleStaff();
			return IsStaffEquipped();
		}
		if (PolearmModel >= 2)
		{
			PolearmModel = 0;
			SetEquippedWeapon(Weapon);
			return EquippedWeapon == Weapon;
		}
	}
	if (EquippedWeapon != Weapon) ToggleWeapon(Weapon);
	return EquippedWeapon == Weapon;
}
