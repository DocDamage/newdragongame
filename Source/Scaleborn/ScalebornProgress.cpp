#include "ScalebornPlayerController.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "ItemInstance.h"
#include "Kismet/GameplayStatics.h"
#include "ScalebornFabWeaponWheel.h"
#include "ScalebornExpedition.h"
#include "ScalebornHyperSite.h"
#include "ScalebornInventory.h"
#include "ScalebornOathShard.h"
#include "ScalebornRiderActionComponent.h"
#include "TimerManager.h"

namespace
{
	const FString ProgressSlot(TEXT("ScalebornShatteredOath"));
	const FString EditorProgressSlot(TEXT("ScalebornInventoryPIE"));

	const FString& ExplicitSlot(const UWorld& World)
	{
		return World.WorldType == EWorldType::PIE ? EditorProgressSlot : ProgressSlot;
	}
}

bool AScalebornPlayerController::DiscoverExpeditionSite(FName Id, FVector Location)
{
	if (!OathProgress || Id.IsNone() || OathProgress->Discoveries.Contains(Id)) return false;
	OathProgress->Discoveries.Add(Id, Location);
	QueueProgressSave();
	return true;
}

TOptional<FVector> AScalebornPlayerController::GetExpeditionDiscovery(FName Id) const
{
	if (const auto* Location = OathProgress ? OathProgress->Discoveries.Find(Id) : nullptr) return *Location;
	return {};
}

int32 AScalebornPlayerController::GetExpeditionSteps(FName Id) const
{
	return OathProgress ? OathProgress->ExpeditionSteps.FindRef(Id) : 0;
}

void AScalebornPlayerController::SetExpeditionSteps(FName Id, int32 Steps)
{
	const int32 Previous = GetExpeditionSteps(Id);
	if (!OathProgress || Id.IsNone() || Steps == Previous) return;
	OathProgress->ExpeditionSteps.Add(Id, Steps);
	if ((Previous ^ Steps) & ScalebornExpedition::CompletionFlag) ScalebornExpedition::RefreshSettlementChanges(*this, Id);
	QueueProgressSave();
}

int32 AScalebornPlayerController::GetTradeCredits() const
{
	return OathProgress ? OathProgress->TradeCredits : 0;
}

FScalebornHomeSiteSave AScalebornPlayerController::GetHomeSiteState(FName Site) const
{
	return OathProgress ? OathProgress->Homestead.FindRef(Site) : FScalebornHomeSiteSave{};
}

void AScalebornPlayerController::SetHomeSiteState(FName Site, const FScalebornHomeSiteSave& State)
{
	if (!OathProgress || Site.IsNone()) return;
	OathProgress->Homestead.Add(Site, State);
	QueueProgressSave();
}

void AScalebornPlayerController::AwardTradeCredit()
{
	if (!OathProgress || OathProgress->TradeCredits >= 999) return;
	++OathProgress->TradeCredits;
	QueueProgressSave();
}

bool AScalebornPlayerController::IsOathRouteUnlocked(FName GateId) const
{
	if (GateId == TEXT("Oath.Keep"))
		return IsOathBossDefeated(GateId) || HasOathShard(2)
			|| (GetExpeditionSteps(TEXT("Frostbound")) & ScalebornExpedition::CompletionFlag) != 0;
	if (GateId == TEXT("Oath.Desert"))
		return IsOathBossDefeated(GateId) || HasOathShard(3)
			|| (GetExpeditionSteps(TEXT("SealedCistern")) & ScalebornExpedition::CompletionFlag) != 0;
	return true;
}

void AScalebornPlayerController::LoadOathProgress()
{
	if (IsLocalController() && GetWorld()->WorldType != EWorldType::PIE
		&& UGameplayStatics::DoesSaveGameExist(ProgressSlot, 0))
	{
		OathProgress = Cast<UScalebornOathProgress>(UGameplayStatics::LoadGameFromSlot(ProgressSlot, 0));
		bProgressSaveBlocked = !OathProgress;
		if (bProgressSaveBlocked) UE_LOG(LogTemp, Warning, TEXT("Could not read the existing Scaleborn save"));
	}
	if (!OathProgress) OathProgress = NewObject<UScalebornOathProgress>(this);
}

void AScalebornPlayerController::InitializeInventoryProgress()
{
	if (!IsLocalController() || !IsValid(Rider) || !OathProgress) return;
	if (TrackedInventory.IsValid() && TrackedInventory->GetOwner() == Rider.Get()) return;
	auto* Inventory = Rider->FindComponentByClass<UScalebornInventoryComponent>();
	if (!Inventory) return;
	auto* Equipment = GetRiderActions();
	if (!Equipment || !Equipment->HasBegunPlay()) return;

	if (auto* Previous = TrackedInventory.Get()) Previous->OnInventoryUpdated.RemoveAll(this);
	if (auto* Previous = TrackedEquipment.Get()) Previous->OnEquipmentChanged.RemoveAll(this);
	TrackedInventory = Inventory;
	TrackedEquipment = Equipment;
	if (!ApplyProgress(*OathProgress))
	{
		Inventory->SeedArmory();
		Inventory->SetOathRestored(GetOathShardCount() == ScalebornOath::ShardCount);
		bProgressSaveBlocked = true;
	}
	Inventory->OnInventoryUpdated.AddUniqueDynamic(this, &AScalebornPlayerController::OnScalebornInventoryUpdated);
	Equipment->OnEquipmentChanged.AddUObject(this, &AScalebornPlayerController::QueueProgressSave);
	const TGuardValue<bool> SuppressSave(bRestoringProgress, true);
	OnScalebornInventoryUpdated();
}

bool AScalebornPlayerController::ApplyProgress(UScalebornOathProgress& Loaded)
{
	auto* Inventory = TrackedInventory.Get();
	auto* Equipment = TrackedEquipment.Get();
	if (!Inventory || !Equipment) return false;

	const TGuardValue<bool> SuppressSave(bRestoringProgress, true);
	if (!Inventory->Restore(Loaded.Inventory)) return false;
	Equipment->StowCannabis(true);
	OathProgress = &Loaded;
	Inventory->SetOathRestored(GetOathShardCount() == ScalebornOath::ShardCount);
	const FScalebornEquipmentSave& Saved = Loaded.Inventory.Equipped;
	if (Saved.ItemId == TEXT("ShatteredOath") && GetOathShardCount() == ScalebornOath::ShardCount)
		Loaded.Inventory.bOathManuallyEquipped = true;
	Equipment->RestoreEquipment(Inventory->Owns(Saved.ItemId) ? Saved : FScalebornEquipmentSave{});
	if (auto* Wheel = Rider->FindComponentByClass<UScalebornFabWeaponWheel>())
	{
		Wheel->RefreshRestoredInventory(Equipment->CaptureEquipment().ItemId);
	}
	for (TActorIterator<AScalebornOathShard> Shard(GetWorld()); Shard; ++Shard) Shard->RefreshGate();
	ScalebornExpedition::RefreshSettlementChanges(*this);
	AScalebornHyperSite::RestoreHomestead(*this);
	return true;
}

FName AScalebornPlayerController::GetQuickSwapSlot(int32 Slot) const
{
	if (!OathProgress || Slot < 0 || Slot > 1) return NAME_None;
	return Slot == 0 ? OathProgress->Inventory.QuickSwapPrimary : OathProgress->Inventory.QuickSwapSecondary;
}

bool AScalebornPlayerController::SetQuickSwapSlot(int32 Slot, FName Loadout)
{
	const auto* Inventory = TrackedInventory.Get();
	if (!OathProgress || Slot < 0 || Slot > 1 || (!Loadout.IsNone() && (!Inventory || !ScalebornArmory::FindLoadout(Loadout)
		|| !Inventory->Owns(ScalebornArmory::InventoryItemForLoadout(Loadout))))) return false;
	FName& Target = Slot == 0 ? OathProgress->Inventory.QuickSwapPrimary : OathProgress->Inventory.QuickSwapSecondary;
	FName& Other = Slot == 0 ? OathProgress->Inventory.QuickSwapSecondary : OathProgress->Inventory.QuickSwapPrimary;
	if (!Loadout.IsNone() && Other == Loadout) Other = Target;
	Target = Loadout;
	QueueProgressSave();
	return true;
}

void AScalebornPlayerController::RecordManualOathEquip()
{
	if (!OathProgress || HasManuallyEquippedOath() || GetOathShardCount() != ScalebornOath::ShardCount) return;
	OathProgress->Inventory.bOathManuallyEquipped = true;
	QueueProgressSave();
}

bool AScalebornPlayerController::HasManuallyEquippedOath() const
{
	return OathProgress && OathProgress->Inventory.bOathManuallyEquipped;
}

void AScalebornPlayerController::OnScalebornInventoryUpdated()
{
	if (auto* Inventory = TrackedInventory.Get())
	{
		for (UItemInstance* Item : Inventory->GetAllItems())
			Item->OnItemChanged.AddUniqueDynamic(this, &AScalebornPlayerController::OnScalebornItemChanged);
	}
	QueueProgressSave();
}

void AScalebornPlayerController::OnScalebornItemChanged(UItemInstance*)
{
	QueueProgressSave();
}

void AScalebornPlayerController::QueueProgressSave()
{
	if (bRestoringProgress || bProgressSaveBlocked || GetWorld()->WorldType == EWorldType::PIE) return;
	bProgressDirty = true;
	if (!GetWorldTimerManager().TimerExists(ProgressSaveTimer))
	{
		ProgressSaveTimer = GetWorldTimerManager().SetTimerForNextTick(this, &AScalebornPlayerController::SaveOathProgress);
	}
}

bool AScalebornPlayerController::WriteProgress(const FString& Slot)
{
	if (!IsLocalController() || bProgressSaveBlocked || !OathProgress || bRestoringProgress) return false;
	if (auto* Inventory = TrackedInventory.Get())
	{
		FScalebornInventorySave Snapshot;
		if (!Inventory->Capture(Snapshot)) return false;
		if (auto* Equipment = TrackedEquipment.Get())
		{
			const FScalebornEquipmentSave Equipped = Equipment->CaptureEquipment();
			if (Inventory->Owns(Equipped.ItemId)) Snapshot.Equipped = Equipped;
		}
		Snapshot.QuickSwapPrimary = GetQuickSwapSlot(0);
		Snapshot.QuickSwapSecondary = GetQuickSwapSlot(1);
		Snapshot.bOathManuallyEquipped = HasManuallyEquippedOath();
		OathProgress->Inventory = MoveTemp(Snapshot);
	}
	GetWorldTimerManager().ClearTimer(ProgressSaveTimer);
	const bool bSaved = UGameplayStatics::SaveGameToSlot(OathProgress, Slot, 0);
	bProgressDirty = !bSaved && GetWorld()->WorldType != EWorldType::PIE;
	if (!bSaved) UE_LOG(LogTemp, Warning, TEXT("Could not write the Scaleborn save"));
	return bSaved;
}

void AScalebornPlayerController::SaveOathProgress()
{
	if (GetWorld()->WorldType != EWorldType::PIE) WriteProgress(ProgressSlot);
}

bool AScalebornPlayerController::ScalebornSave()
{
	const bool bSaved = TrackedInventory.IsValid() && WriteProgress(ExplicitSlot(*GetWorld()));
	ClientMessage(bSaved ? TEXT("Progress saved") : TEXT("Could not save progress"));
	return bSaved;
}

bool AScalebornPlayerController::HasProgressSave() const
{
	return UGameplayStatics::DoesSaveGameExist(ExplicitSlot(*GetWorld()), 0);
}

bool AScalebornPlayerController::CanLoadProgress() const
{
	const auto* Equipment = TrackedEquipment.Get();
	return IsLocalController() && GetPawn() == Rider.Get() && Equipment && Equipment->CanUseFabEquipment();
}

bool AScalebornPlayerController::ScalebornLoad()
{
	if (!CanLoadProgress())
	{
		ClientMessage(TEXT("Stand on foot with your hands free to load progress"));
		return false;
	}
	auto* Loaded = Cast<UScalebornOathProgress>(UGameplayStatics::LoadGameFromSlot(ExplicitSlot(*GetWorld()), 0));
	const bool bLoaded = Loaded && ApplyProgress(*Loaded);
	if (bLoaded)
	{
		if (auto* Traveller = Cast<ACharacter>(Rider.Get())) AScalebornExpeditionSite::ResetInteriors(*Traveller);
		bProgressSaveBlocked = bProgressDirty = false;
		GetWorldTimerManager().ClearTimer(ProgressSaveTimer);
	}
	ClientMessage(bLoaded ? TEXT("Progress loaded") : TEXT("Could not load progress"));
	return bLoaded;
}
