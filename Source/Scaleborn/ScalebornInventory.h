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
};

namespace ScalebornArmory
{
	TConstArrayView<FScalebornArmoryItem> Items();
	FName EquippedItem(EScalebornRiderWeapon Weapon, bool bDrawnKatana, bool bStaff);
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
	bool Restore(const FScalebornInventorySave& Save);
	bool Owns(FName ItemId) const;
	bool CollectMilk();
	int32 CountMilk() const;

private:
	UItemData* GetNativeItem(const FPrimaryAssetId& Id);

	UPROPERTY(Transient)
	TMap<FPrimaryAssetId, TObjectPtr<UItemData>> NativeItems;
};
