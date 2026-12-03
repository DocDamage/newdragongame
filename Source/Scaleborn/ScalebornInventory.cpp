#include "ScalebornInventory.h"

#include "GameFramework/Actor.h"
#include "ItemData.h"
#include "ItemInstance.h"
#include "NativeGameplayTags.h"
#include "ScalebornHomestead.h"
#include "ScalebornRiderActionComponent.h"

namespace
{
	using EWeapon = EScalebornRiderWeapon;
	const FScalebornArmoryItem Armory[] = {
		{EWeapon::None, TEXT("Katana"), TEXT("Twin katanas"), TEXT("Sword")},
		{EWeapon::GreatSword, TEXT("GreatSword"), TEXT("Greatsword"), TEXT("Sword")},
		{EWeapon::SwordShield, TEXT("SwordShield"), TEXT("Sword and shield"), TEXT("Shield")},
		{EWeapon::Axe, TEXT("Axe"), TEXT("Axe"), TEXT("Axe")},
		{EWeapon::Polearm, TEXT("Polearm"), TEXT("Spear"), TEXT("Spear")},
		{EWeapon::Hammer, TEXT("Hammer"), TEXT("Hammer"), TEXT("Mace")},
		{EWeapon::ShatteredOath, TEXT("ShatteredOath"), TEXT("Shattered Oath"), TEXT("Sword")},
		{EWeapon::Bow, TEXT("Bow"), TEXT("Bow"), TEXT("Bow")},
		{EWeapon::Pistol, TEXT("Pistol"), TEXT("Pistol"), nullptr},
		{EWeapon::Rifle, TEXT("Rifle"), TEXT("Rifle"), nullptr},
		{EWeapon::DualPistols, TEXT("DualPistols"), TEXT("Twin pistols"), nullptr},
		{EWeapon::Shuriken, TEXT("Shuriken"), TEXT("Shuriken"), nullptr},
		{EWeapon::Knife, TEXT("Knife"), TEXT("Dagger"), TEXT("Dagger")},
		{EWeapon::DualDaggers, TEXT("DualDaggers"), TEXT("Twin daggers"), TEXT("Dagger")},
		{EWeapon::ChainKnives, TEXT("ChainKnives"), TEXT("Chain knives"), TEXT("Dagger")},
		{EWeapon::Torch, TEXT("Torch"), TEXT("Torch"), nullptr},
		{EWeapon::Polearm, TEXT("Staff"), TEXT("Staff"), TEXT("Spear"), true},
	};

	const FName ItemType(TEXT("ItemData"));
	const FName Milk(TEXT("Milk"));
	const FName OathHilt(TEXT("ShatteredOathHilt"));
	const FName OathSword(TEXT("ShatteredOath"));
	UE_DEFINE_GAMEPLAY_TAG_STATIC(StoryItemTag, "Item.Type.Story");
	constexpr int32 InventoryVersion = 1;
}

TConstArrayView<FScalebornArmoryItem> ScalebornArmory::Items()
{
	return MakeArrayView(Armory);
}

FName ScalebornArmory::EquippedItem(EWeapon Weapon, bool bDrawnKatana, bool bStaff)
{
	if (Weapon == EWeapon::None && !bDrawnKatana) return NAME_None;
	for (const FScalebornArmoryItem& Item : Armory)
	{
		if (Item.Weapon == Weapon && Item.bStaff == bStaff) return FName(Item.Id);
	}
	return NAME_None;
}

const FScalebornArmoryItem* ScalebornArmory::FindLoadout(FName Id)
{
	static const FScalebornArmoryItem SingleKatana{
		EWeapon::None, TEXT("SingleKatana"), TEXT("Katana"), TEXT("Sword"), false, true
	};
	if (Id == SingleKatana.Id) return &SingleKatana;
	return Items().FindByPredicate([Id](const FScalebornArmoryItem& Item) { return Id == Item.Id; });
}

FName ScalebornArmory::InventoryItemForLoadout(FName Id)
{
	return Id == TEXT("SingleKatana") ? FName(TEXT("Katana")) : Id;
}

UItemData* UScalebornInventoryComponent::GetNativeItem(const FPrimaryAssetId& Id)
{
	if (Id.PrimaryAssetType != FPrimaryAssetType(ItemType)) return nullptr;
	if (const auto* Existing = NativeItems.Find(Id)) return Existing->Get();
	const FName Name = Id.PrimaryAssetName;
	const auto* Weapon = ScalebornArmory::Items().FindByPredicate([Name](const FScalebornArmoryItem& Item) { return Name == Item.Id; });
	const auto* Supply = ScalebornHomestead::FindSupply(Name);
	if (!Weapon && !Supply && Name != Milk && Name != OathHilt) return nullptr;

	UItemData* Item = NewObject<UItemData>(this, Name);
	if (Weapon)
	{
		Item->ItemName = FText::FromString(Weapon->Name);
		Item->Weight = 1.f;
		if (Weapon->Icon)
		{
			const FString Icon = FString(TEXT("T_RW_Icon_")) + Weapon->Icon;
			Item->ItemIcon = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/RadialWeaponWheel/UI/Icons/") + Icon + TEXT(".") + Icon));
		}
	}
	else if (Supply)
	{
		Item->ItemName = FText::FromString(Supply->Name);
		Item->Weight = Supply->Weight;
		Item->MaxStackCount = 24;
	}
	else if (Name == Milk)
	{
		Item->ItemName = NSLOCTEXT("Scaleborn", "MilkItem", "Milk");
		Item->Weight = .5f;
		Item->MaxStackCount = 8;
	}
	else
	{
		Item->ItemName = NSLOCTEXT("Scaleborn", "ShatteredOathHiltItem", "Shattered Oath Hilt");
		Item->ItemTypeTag = StoryItemTag;
	}
	NativeItems.Add(Id, Item);
	return Item;
}

void UScalebornInventoryComponent::SeedArmory()
{
	for (const FScalebornArmoryItem& Weapon : Armory)
	{
		if (Weapon.Weapon == EWeapon::ShatteredOath) continue;
		int32 Remainder;
		AddItem(GetNativeItem(FPrimaryAssetId(ItemType, Weapon.Id)), 1, Remainder);
	}
}

bool UScalebornInventoryComponent::IsStoryItem(const UItemData& Item)
{
	return Item.ItemTypeTag.MatchesTagExact(StoryItemTag);
}

void UScalebornInventoryComponent::SetOathRestored(bool bRestored)
{
	if (!GetOwner() || !GetOwner()->HasAuthority()) return;
	const FPrimaryAssetId Desired(ItemType, bRestored ? OathSword : OathHilt);
	const FPrimaryAssetId Previous(ItemType, bRestored ? OathHilt : OathSword);
	bool bPresent = false;
	for (UItemInstance* Item : GetAllItems())
	{
		const UItemData* Data = Item->GetItemData();
		if (!Data) continue;
		const FPrimaryAssetId Id = Data->GetPrimaryAssetId();
		if (Id == Previous || (Id == Desired && bPresent)) RemoveItem(Item, Item->GetCount());
		else if (Id == Desired) bPresent = true;
	}
	if (bPresent) return;

	// The quest's inventory slot is outside the carrying grid, so a full bag cannot block the reward.
	FItemSaveData Slot;
	Slot.ItemID = Desired;
	Slot.Count = 1;
	ReconstructItemInstance(Slot, GetNativeItem(Desired));
	RecalculateTotalWeight();
	OnInventoryUpdated.Broadcast();
}

bool UScalebornInventoryComponent::Capture(FScalebornInventorySave& OutSave) const
{
	FScalebornInventorySave Snapshot;
	Snapshot.Version = InventoryVersion;
	Snapshot.Items = GetInventorySaveData();
	for (const UItemInstance* Instance : GetAllItems())
	{
		const UItemData* Item = Instance->GetItemData();
		if (!Item || Instance->GetCount() <= 0) continue;
		const FPrimaryAssetId Id = Item->GetPrimaryAssetId();
		const auto* Native = NativeItems.Find(Id);
		if (Native && Native->Get() == Item) continue;
		if (!Item->IsAsset())
		{
			UE_LOG(LogTemp, Warning, TEXT("Cannot save inventory item without a persistent definition: %s"), *GetNameSafe(Item));
			return false;
		}
		const FSoftObjectPath Path(Item);
		if (const auto* Existing = Snapshot.AssetPaths.Find(Id); Existing && *Existing != Path) return false;
		if (Native) return false;
		Snapshot.AssetPaths.Add(Id, Path);
	}
	OutSave = MoveTemp(Snapshot);
	return true;
}

bool UScalebornInventoryComponent::ResolveSavedStacks(const FScalebornInventorySave& Save,
	TArray<FResolvedSaveStack>* Resolved)
{
	if (Save.Version < 0 || Save.Version > InventoryVersion) return false;

	// Resolve and validate every definition before clearing the live inventory.
	for (const FItemSaveData& Stack : Save.Items)
	{
		if (Stack.Count <= 0) continue;
		const FSoftObjectPath* Path = Save.AssetPaths.Find(Stack.ItemID);
		UItemData* Item = Path ? Cast<UItemData>(Path->TryLoad()) : GetNativeItem(Stack.ItemID);
		if (!Item || Item->GetPrimaryAssetId() != Stack.ItemID || Stack.Count > Item->MaxStackCount
			|| !Stack.IsValidLayoutConfiguration() || ((Stack.GridX < 0) != (Stack.GridY < 0))
			|| !ValidateSavedGridBounds(Stack, Item))
		{
			UE_LOG(LogTemp, Warning, TEXT("Could not restore inventory stack %s"), *Stack.ItemID.ToString());
			return false;
		}
		if (Resolved) Resolved->Emplace(Stack, Item);
	}
	return true;
}

bool UScalebornInventoryComponent::CanRestore(const FScalebornInventorySave& Save)
{
	return ResolveSavedStacks(Save, nullptr);
}

bool UScalebornInventoryComponent::Restore(const FScalebornInventorySave& Save)
{
	TArray<FResolvedSaveStack> Resolved;
	if (!GetOwner() || !GetOwner()->HasAuthority() || !ResolveSavedStacks(Save, &Resolved)) return false;
	ClearCurrentInventoryState();
	if (Save.Version == 0)
	{
		SeedArmory();
	}
	else
	{
		for (auto& Entry : Resolved)
		{
			FItemSaveData& Stack = Entry.Key;
			// Native item instances have all their state represented in FItemSaveData.
			// The vendor's binary payload also contains count and position, so use the validated fields.
			Stack.BlueprintBytePayload.Reset();
			ReconstructItemInstance(Stack, Entry.Value);
			if (UItemInstance* Instance = InventoryItems.Items.Last().ItemInstance)
			{
				for (const FGameplayTag& Tag : Stack.SavedDynamicTags) Instance->AddDynamicTag(Tag);
			}
		}
		RecalculateTotalWeight();
	}
	OnInventoryUpdated.Broadcast();
	return true;
}

bool UScalebornInventoryComponent::Owns(FName ItemId) const
{
	for (const UItemInstance* Item : GetAllItems())
	{
		if (Item->GetCount() > 0 && Item->GetItemData() && Item->GetItemData()->GetFName() == ItemId) return true;
	}
	return false;
}

bool UScalebornInventoryComponent::CollectMilk()
{
	int32 Remainder;
	return AddItem(GetNativeItem(FPrimaryAssetId(ItemType, Milk)), 1, Remainder) && Remainder == 0;
}

int32 UScalebornInventoryComponent::CountMilk() const
{
	int32 Count = 0;
	for (const UItemInstance* Item : GetAllItems())
	{
		if (Item->GetItemData() && Item->GetItemData()->GetPrimaryAssetId() == FPrimaryAssetId(ItemType, Milk)) Count += Item->GetCount();
	}
	return Count;
}

int32 UScalebornInventoryComponent::AddHomeSupply(FName Id, int32 Count)
{
	if (Count <= 0 || !ScalebornHomestead::FindSupply(Id)) return 0;
	int32 Remainder = Count;
	AddItem(GetNativeItem(FPrimaryAssetId(ItemType, Id)), Count, Remainder);
	return Count - Remainder;
}

int32 UScalebornInventoryComponent::CountHomeSupply(FName Id) const
{
	const FPrimaryAssetId Key(ItemType, Id);
	int32 Count = 0;
	for (const UItemInstance* Item : GetAllItems())
		if (Item->GetItemData() && Item->GetItemData()->GetPrimaryAssetId() == Key) Count += Item->GetCount();
	return Count;
}

bool UScalebornInventoryComponent::SpendHomeSupply(FName Id, int32 Count)
{
	if (Count <= 0 || !GetOwner() || !GetOwner()->HasAuthority() || !ScalebornHomestead::FindSupply(Id) || CountHomeSupply(Id) < Count) return false;
	const FPrimaryAssetId Key(ItemType, Id);
	for (UItemInstance* Item : GetAllItems())
	{
		if (!Item->GetItemData() || Item->GetItemData()->GetPrimaryAssetId() != Key) continue;
		const int32 Removed = FMath::Min(Count, Item->GetCount());
		if (!RemoveItem(Item, Removed)) return false;
		Count -= Removed;
		if (Count == 0) return true;
	}
	return false;
}
