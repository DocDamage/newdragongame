#pragma once
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "ItemInstance.h"
#include "ItemData.h"
#include "ScalebornFabGameplay.h"
#include "ScalebornInventory.h"
#include "ScalebornOathShard.h"
#include "ScalebornPlayerController.h"
#include "ScalebornResidentMemory.h"
#include "ScalebornRiderActionComponent.h"
#include "UObject/UnrealType.h"

// Development-only friend of the controller. Reads live owners; never saves or changes state.
struct FScalebornResidentStateObserver
{
  static TSharedRef<FJsonObject> Domain(const TSharedRef<FJsonObject> &Value, const TCHAR *Scope)
  {
    auto D = MakeShared<FJsonObject>();
    D->SetBoolField(TEXT("complete"), true);
    D->SetStringField(TEXT("scope"), Scope);
    D->SetObjectField(TEXT("value"), Value);
    return D;
  }
  static TArray<TSharedPtr<FJsonValue>> SortedNames(const TSet<FName> &Set)
  {
    TArray<FString> Names;
    for (const FName &N : Set)
      Names.Add(N.ToString());
    Names.Sort();
    TArray<TSharedPtr<FJsonValue>> Out;
    for (const FString &S : Names)
      Out.Add(MakeShared<FJsonValueString>(S));
    return Out;
  }
  static TSharedRef<FJsonObject> NameIntMap(const TMap<FName, int32> &Map)
  {
    auto J = MakeShared<FJsonObject>();
    for (const auto &Pair : Map)
      J->SetNumberField(Pair.Key.ToString(), Pair.Value);
    return J;
  }
  static bool ReadUpgradeCurrency(const UScalebornFabGameplay &G, double &Out)
  {
    const UObject *Leveling = G.Leveling.Get();
    if (!Leveling)
      return false;
    for (TFieldIterator<FProperty> It(Leveling->GetClass()); It; ++It)
    {
      FString Key = It->GetName().ToLower();
      Key.ReplaceInline(TEXT(" "), TEXT(""));
      Key.ReplaceInline(TEXT("_"), TEXT(""));
      if (Key != TEXT("upgradecurrency"))
        continue;
      const FNumericProperty *Number = CastField<FNumericProperty>(*It);
      if (const auto *Enum = CastField<FEnumProperty>(*It))
        Number = Enum->GetUnderlyingProperty();
      if (!Number)
        return false;
      const void *Address = It->ContainerPtrToValuePtr<void>(Leveling);
      Out = Number->IsFloatingPoint() ? Number->GetFloatingPointPropertyValue(Address)
                                      : double(Number->GetSignedIntPropertyValue(Address));
      return FMath::IsFinite(Out) && Out >= 0.;
    }
    return false;
  }
  static TSharedPtr<FJsonObject> Capture(const AScalebornPlayerController &P,
                                         const UScalebornResidentMemory &Memory)
  {
    check(IsInGameThread());
    const auto *O = P.OathProgress.Get();
    const auto *Inventory = P.TrackedInventory.Get();
    const auto *Equipment = P.TrackedEquipment.Get();
    if (!O || !Inventory || !Equipment || !P.FabGameplay || P.bRestoringProgress ||
        !Memory.HasCampaign(P.ActiveCampaign))
      return nullptr;
    FScalebornInventorySave SavedInventory;
    if (!Inventory->Capture(SavedInventory))
      return nullptr;
    FScalebornPlayerSnapshot Stats;
    P.FabGameplay->CapturePlayerStats(Stats);
    Equipment->CaptureFirearms(Stats.Firearms);
    if (!Stats.IsValid())
      return nullptr;
    auto Result = MakeShared<FJsonObject>();
    auto Campaign = MakeShared<FJsonObject>();
    Campaign->SetNumberField(TEXT("active_id"), P.ActiveCampaign);
    Campaign->SetBoolField(TEXT("memory_campaign_matches"), true);
    Result->SetObjectField(TEXT("campaign"),
                           Domain(Campaign, TEXT("active campaign identity and resident-memory binding")));
    auto Items = MakeShared<FJsonObject>();
    TMap<FString, int64> Counts;
    TArray<FString> Stacks;
    const auto LiveItems = Inventory->GetAllItems();
    if (LiveItems.Num() != SavedInventory.Items.Num())
      return nullptr;
    for (const UItemInstance *Item : LiveItems)
      if (!Item || !Item->GetItemData() || Item->GetCount() <= 0 ||
          !Item->GetItemData()->GetPrimaryAssetId().IsValid())
        return nullptr;
    for (const FItemSaveData &Item : SavedInventory.Items)
    {
      if (!Item.ItemID.IsValid() || Item.Count <= 0 || !FMath::IsFinite(Item.Durability))
        return nullptr;
      Counts.FindOrAdd(Item.ItemID.ToString()) += Item.Count;
      Stacks.Add(
          FString::Printf(TEXT("%s|%d|%.9g|%s|%s|%d|%d|%d|%d"), *Item.ItemID.ToString(), Item.Count,
                          double(Item.Durability), *Item.SavedDynamicTags.ToStringSimple(),
                          *BytesToHex(Item.BlueprintBytePayload.GetData(), Item.BlueprintBytePayload.Num()),
                          Item.SlotIndex, Item.GridX, Item.GridY, Item.bIsRotated ? 1 : 0));
    }
    for (const auto &C : Counts)
    {
      if (C.Value > 9007199254740991LL)
        return nullptr;
      Items->SetNumberField(C.Key, double(C.Value));
    }
    Stacks.Sort();
    TArray<TSharedPtr<FJsonValue>> StackRows;
    for (const FString &S : Stacks)
      StackRows.Add(MakeShared<FJsonValueString>(S));
    auto Inv = MakeShared<FJsonObject>();
    Inv->SetObjectField(TEXT("counts"), Items);
    Inv->SetArrayField(TEXT("stacks"), StackRows);
    auto Paths = MakeShared<FJsonObject>();
    for (const auto &Pair : SavedInventory.AssetPaths)
      Paths->SetStringField(Pair.Key.ToString(), Pair.Value.ToString());
    Inv->SetObjectField(TEXT("asset_paths"), Paths);
    const auto E = Equipment->CaptureEquipment();
    Inv->SetStringField(TEXT("equipped_item"), E.ItemId.ToString());
    Inv->SetStringField(TEXT("equipped_model"), E.Model.ToString());
    Inv->SetStringField(TEXT("equipped_shield"), E.Shield.ToString());
    Inv->SetBoolField(TEXT("single_katana"), E.bSingleKatana);
    Inv->SetStringField(TEXT("quick_swap_primary"), P.GetQuickSwapSlot(0).ToString());
    Inv->SetStringField(TEXT("quick_swap_secondary"), P.GetQuickSwapSlot(1).ToString());
    Inv->SetBoolField(TEXT("oath_manually_equipped"), P.HasManuallyEquippedOath());
    Inv->SetNumberField(TEXT("trade_credits"), O->TradeCredits);
    double UpgradeCurrency = 0.;
    const bool bUpgradeObserved = ReadUpgradeCurrency(*P.FabGameplay, UpgradeCurrency);
    Inv->SetBoolField(TEXT("upgrade_currency_observed"), bUpgradeObserved);
    if (bUpgradeObserved)
      Inv->SetNumberField(TEXT("upgrade_currency"), UpgradeCurrency);
    auto Attributes = MakeShared<FJsonObject>();
    for (const auto &Pair : Stats.BaseAttributes)
      Attributes->SetNumberField(Pair.Key.ToString(), Pair.Value);
    Inv->SetObjectField(TEXT("base_attributes"), Attributes);
    auto Firearms = MakeShared<FJsonObject>();
    Firearms->SetNumberField(TEXT("right_hand"), Stats.Firearms.RightHand);
    Firearms->SetNumberField(TEXT("left_hand"), Stats.Firearms.LeftHand);
    Firearms->SetNumberField(TEXT("rifle"), Stats.Firearms.Rifle);
    Firearms->SetNumberField(TEXT("pistol_reserve"), Stats.Firearms.PistolReserve);
    Firearms->SetNumberField(TEXT("rifle_reserve"), Stats.Firearms.RifleReserve);
    Firearms->SetBoolField(TEXT("next_shot_left"), Stats.Firearms.bNextShotLeft);
    Inv->SetObjectField(TEXT("firearms"), Firearms);
    auto InventoryDomain =
        Domain(Inv, TEXT("live stacks, equipment, trade currency and reflected upgrade currency"));
    InventoryDomain->SetBoolField(TEXT("complete"), bUpgradeObserved);
    Result->SetObjectField(TEXT("inventory"), InventoryDomain);
    auto Quests = MakeShared<FJsonObject>();
    Quests->SetObjectField(TEXT("expedition_steps"), NameIntMap(O->ExpeditionSteps));
    Quests->SetNumberField(TEXT("collected_mask"), O->CollectedMask);
    Quests->SetArrayField(TEXT("defeated_gates"), SortedNames(O->DefeatedGates));
    Quests->SetArrayField(TEXT("defeated_optional_bosses"), SortedNames(O->DefeatedOptionalBosses));
    Result->SetObjectField(
        TEXT("quests"),
        Domain(Quests, TEXT("live OathProgress expedition, shard and defeated encounter state")));
    auto World = MakeShared<FJsonObject>();
    auto Discoveries = MakeShared<FJsonObject>();
    for (const auto &Pair : O->Discoveries)
    {
      auto V = MakeShared<FJsonObject>();
      V->SetNumberField(TEXT("x"), Pair.Value.X);
      V->SetNumberField(TEXT("y"), Pair.Value.Y);
      V->SetNumberField(TEXT("z"), Pair.Value.Z);
      Discoveries->SetObjectField(Pair.Key.ToString(), V);
    }
    World->SetObjectField(TEXT("discoveries"), Discoveries);
    auto Homes = MakeShared<FJsonObject>();
    for (const auto &Pair : O->Homestead)
    {
      const auto &H = Pair.Value;
      auto V = MakeShared<FJsonObject>();
      V->SetStringField(TEXT("piece"), H.Piece.ToString());
      V->SetNumberField(TEXT("turns"), H.QuarterTurns);
      V->SetStringField(TEXT("crop"), H.Crop.ToString());
      V->SetStringField(TEXT("crop_ready_at"), LexToString(H.CropReadyAt));
      V->SetNumberField(TEXT("harvest_remaining"), H.HarvestRemaining);
      V->SetStringField(TEXT("batch"), H.Batch.ToString());
      V->SetStringField(TEXT("batch_ready_at"), LexToString(H.BatchReadyAt));
      V->SetObjectField(TEXT("stored"), NameIntMap(H.Stored));
      Homes->SetObjectField(Pair.Key.ToString(), V);
    }
    World->SetObjectField(TEXT("homestead"), Homes);
    World->SetNumberField(TEXT("cannabis_puffs"), O->CannabisPuffsRemaining);
    World->SetBoolField(TEXT("joint_lit"), O->bCannabisJointLit);
    World->SetBoolField(TEXT("mannequin_next_joint"), O->bUseMannequinForNextJoint);
    Result->SetObjectField(TEXT("world"),
                           Domain(World, TEXT("live OathProgress discoveries, homestead and consumable world "
                                              "flags; excludes transient actors")));
    return Result;
  }
};
#endif
