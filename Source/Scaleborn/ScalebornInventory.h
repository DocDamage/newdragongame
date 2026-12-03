#pragma once

#include "CoreMinimal.h"
#include "InventoryComponent.h"
#include "ScalebornInventory.generated.h"

class UItemData;
enum class EScalebornRiderWeapon : uint8;

struct FScalebornArmoryItem
{
	EScalebornRiderWeapon Weapon;
	const TCHAR* Id;
	const TCHAR* Name;
	const TCHAR* Icon;
	bool bStaff = false;
	bool bSingleKatana = false;
};

namespace ScalebornArmory
{
	TConstArrayView<FScalebornArmoryItem> Items();
	FName EquippedItem(EScalebornRiderWeapon Weapon, bool bDrawnKatana, bool bStaff);
	const FScalebornArmoryItem* FindLoadout(FName Id);
	FName InventoryItemForLoadout(FName Id);
}

USTRUCT()
struct FScalebornEquipmentSave
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	FName ItemId;

	UPROPERTY(SaveGame)
	FName Model;

	UPROPERTY(SaveGame)
	FName Shield;

	UPROPERTY(SaveGame)
	bool bSingleKatana = false;
};

USTRUCT()
struct FScalebornInventorySave
{
	GENERATED_BODY()

	// Zero identifies a save made before inventory was persisted. A versioned empty inventory is valid.
	UPROPERTY(SaveGame)
	int32 Version = 0;

	UPROPERTY(SaveGame)
	TArray<FItemSaveData> Items;

	UPROPERTY(SaveGame)
	TMap<FPrimaryAssetId, FSoftObjectPath> AssetPaths;

	UPROPERTY(SaveGame)
	FScalebornEquipmentSave Equipped;

	UPROPERTY(SaveGame)
	FName QuickSwapPrimary = TEXT("SingleKatana");

	UPROPERTY(SaveGame)
	FName QuickSwapSecondary = TEXT("Katana");

	UPROPERTY(SaveGame)
	bool bOathManuallyEquipped = false;
};

UCLASS()
class UScalebornInventoryComponent : public UInventoryComponent
{
	GENERATED_BODY()

public:
	void SeedArmory();
	void SetOathRestored(bool bRestored);
	static bool IsStoryItem(const UItemData& Item);
	bool Capture(FScalebornInventorySave& OutSave) const;
	bool CanRestore(const FScalebornInventorySave& Save);
	bool Restore(const FScalebornInventorySave& Save);
	bool Owns(FName ItemId) const;
	bool CollectMilk();
	int32 CountMilk() const;
	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Inventory")
	int32 AddHomeSupply(FName Id, int32 Count);
	UFUNCTION(BlueprintPure, Category = "Scaleborn|Inventory")
	int32 CountHomeSupply(FName Id) const;
	bool SpendHomeSupply(FName Id, int32 Count);

private:
	using FResolvedSaveStack = TPair<FItemSaveData, UItemData*>;
	bool ResolveSavedStacks(const FScalebornInventorySave& Save, TArray<FResolvedSaveStack>* Resolved);
	UItemData* GetNativeItem(const FPrimaryAssetId& Id);

	UPROPERTY(Transient)
	TMap<FPrimaryAssetId, TObjectPtr<UItemData>> NativeItems;
};
