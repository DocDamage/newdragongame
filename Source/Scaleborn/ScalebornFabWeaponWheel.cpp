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

	TArray<const FScalebornArmoryItem*> WheelLoadouts()
	{
		TArray<const FScalebornArmoryItem*> Loadouts;
		Loadouts.Add(ScalebornArmory::FindLoadout(TEXT("SingleKatana")));
		for (const auto& Item : ScalebornArmory::Items()) Loadouts.Add(&Item);
		return Loadouts;
	}
}

UScalebornFabWeaponWheel::UScalebornFabWeaponWheel()
{
	bUseModularInventory = false;
	bKeepLastPointed = false;
}

void UScalebornFabWeaponWheel::OpenMode(EMode InMode)
{
	if (IsWheelOpen()) return;
	Mode = InMode;
	OnWheelClosed.AddUniqueDynamic(this, &UScalebornFabWeaponWheel::ResetMode);
	OpenWheel();
	if (!IsWheelOpen()) ResetMode();
}

void UScalebornFabWeaponWheel::ResetMode()
{
	Mode = EMode::Weapons;
}

void UScalebornFabWeaponWheel::RefreshRestoredInventory(FName Equipped)
{
	CloseWheel(false);
	const auto Items = WheelLoadouts();
	const int32 EquippedIndex = Items.IndexOfByPredicate([Equipped](const FScalebornArmoryItem* Item)
	{
		return Equipped == Item->Id;
	});
	Page = EquippedIndex == INDEX_NONE ? 0 : EquippedIndex / PageSize;
	RefreshEntries();
}

void UScalebornFabWeaponWheel::GatherEntries_Implementation(TArray<FRWWheelEntry>& OutEntries, int32& OutActiveIndex)
{
	const auto* Pawn = Cast<APawn>(GetOwner());
	const auto* PC = Pawn ? Cast<AScalebornPlayerController>(Pawn->GetController()) : nullptr;
	if (Mode != EMode::Weapons)
	{
		const auto Add = [&OutEntries](const TCHAR* Id, const TCHAR* Label)
		{
			auto& Entry = OutEntries.AddDefaulted_GetRef();
			Entry.Id = Id;
			Entry.DisplayName = FText::FromString(Label);
		};
		OutActiveIndex = INDEX_NONE;
		switch (Mode)
		{
		case EMode::Techniques:
			Add(TEXT("Grapple"), TEXT("Grapple")); Add(TEXT("Rope"), TEXT("Rope"));
			Add(TEXT("GroundCast"), TEXT("Ground cast")); Add(TEXT("HoverCast"), TEXT("Air brake"));
			Add(TEXT("SwordThrow"), TEXT("Sword throw")); Add(TEXT("Portal"), TEXT("Channel"));
			Add(TEXT("Shadowstrike"), TEXT("Shadowstrike")); Add(TEXT("Ward"), TEXT("Ward"));
			break;
		case EMode::Commands:
			Add(TEXT("Recall"), TEXT("Recall")); Add(TEXT("QuietSignal"), TEXT("Quiet signal"));
			Add(TEXT("Wait"), TEXT("Wait")); Add(TEXT("Meditate"), TEXT("Meditate"));
			Add(TEXT("Salute"), TEXT("Salute")); Add(TEXT("Celebrate"), TEXT("Celebrate"));
			Add(TEXT("CrewGesture"), TEXT("Crew gesture")); Add(TEXT("Camp"), TEXT("Camp"));
			break;
		case EMode::Aerobatics:
			Add(TEXT("Loop"), TEXT("Loop")); Add(TEXT("AileronRoll"), TEXT("Aileron roll"));
			Add(TEXT("BarrelRoll"), TEXT("Barrel roll")); Add(TEXT("Immelmann"), TEXT("Immelmann"));
			Add(TEXT("SplitS"), TEXT("Split-S")); Add(TEXT("Hammerhead"), TEXT("Hammerhead"));
			break;
		case EMode::DragonActions:
			Add(TEXT("Roar"), TEXT("Roar")); Add(TEXT("Fireball"), TEXT("Fireball"));
			Add(TEXT("Stomp"), TEXT("Stomp")); Add(TEXT("Tail"), TEXT("Tail whip"));
			Add(TEXT("Wing"), TEXT("Wing buffet")); Add(TEXT("Pounce"), TEXT("Pounce"));
			Add(TEXT("Nuzzle"), TEXT("Nuzzle")); Add(TEXT("Sleep"), TEXT("Lie down"));
			break;
		default:
			break;
		}
		return;
	}
	const AActor* Owner = PC && PC->IsSaddleCombatActive() ? PC->Rider.Get() : Pawn;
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
	const FName Equipped = Actions->GetCurrentLoadout();
	const auto Armory = WheelLoadouts();
	const int32 NumPages = FMath::DivideAndRoundUp(Armory.Num(), PageSize);
	FRWWheelEntry& Stow = OutEntries.AddDefaulted_GetRef();
	Stow.Id = Unarmed;
	Stow.DisplayName = NSLOCTEXT("Scaleborn", "WheelUnarmed", "Unarmed");
	if (Equipped.IsNone()) OutActiveIndex = 0;
	for (int32 Index = Page * PageSize; Index < FMath::Min((Page + 1) * PageSize, Armory.Num()); ++Index)
	{
		const auto& Item = *Armory[Index];
		const UItemData* const* Data = Owned.Find(ScalebornArmory::InventoryItemForLoadout(Item.Id));
		if (!Data) continue;
		FRWWheelEntry& Entry = OutEntries.AddDefaulted_GetRef();
		Entry.Id = Item.Id;
		Entry.DisplayName = Item.bSingleKatana ? FText::FromString(Item.Name) : (*Data)->ItemName;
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
	if (!Super::CanOpenWheel_Implementation() || !PC || !PC->IsGamepadGameplayAvailable()) return false;
	if (Mode != EMode::Weapons) return true;
	const auto* Actions = PC->GetRiderActions();
	return Actions && (Actions->CanUseFabEquipment() || Actions->CanUseSaddleEquipment());
}

bool UScalebornFabWeaponWheel::ActivateEntry_Implementation(int32, const FRWWheelEntry& Entry, FText& OutReason)
{
	auto* Pawn = Cast<APawn>(GetOwner());
	auto* PC = Pawn ? Cast<AScalebornPlayerController>(Pawn->GetController()) : nullptr;
	if (Mode != EMode::Weapons) return PC && PC->UseWheelAction(static_cast<uint8>(Mode), Entry.Id);
	if (Entry.Id == NextPage)
	{
		Page = (Page + 1) % FMath::DivideAndRoundUp(WheelLoadouts().Num(), PageSize);
		return true;
	}
	if (auto* Actions = PC ? PC->GetRiderActions() : nullptr)
	{
		if (Entry.Id == Unarmed) return Actions->SelectFabEquipment(EWeapon::None, false, false);
		if (Actions->CanUseSaddleEquipment() || Entry.Id == TEXT("SingleKatana") || Entry.Id == TEXT("ShatteredOath")
			|| Entry.Id == TEXT("Katana"))
		{
			return (Actions->CanUseFabEquipment() || Actions->CanUseSaddleEquipment()) && Actions->EquipLoadout(Entry.Id, true);
		}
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
