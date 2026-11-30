#include "ScalebornPlayerController.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "ItemInstance.h"
#include "Kismet/GameplayStatics.h"
#include "ScalebornFabWeaponWheel.h"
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
	OathProgress = &Loaded;
	Inventory->SetOathRestored(GetOathShardCount() == ScalebornOath::ShardCount);
	const FScalebornEquipmentSave& Saved = Loaded.Inventory.Equipped;
	Equipment->RestoreEquipment(Inventory->Owns(Saved.ItemId) ? Saved : FScalebornEquipmentSave{});
	if (auto* Wheel = Rider->FindComponentByClass<UScalebornFabWeaponWheel>())
	{
		Wheel->RefreshRestoredInventory(Equipment->CaptureEquipment().ItemId);
	}
	for (TActorIterator<AScalebornOathShard> Shard(GetWorld()); Shard; ++Shard) Shard->RefreshGate();
	return true;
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
		bProgressSaveBlocked = bProgressDirty = false;
		GetWorldTimerManager().ClearTimer(ProgressSaveTimer);
	}
	ClientMessage(bLoaded ? TEXT("Progress loaded") : TEXT("Could not load progress"));
	return bLoaded;
}
