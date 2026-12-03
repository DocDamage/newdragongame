#include "ScalebornPlayerController.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "ItemInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "ScalebornCampaignSlots.h"
#include "ScalebornFabGameplay.h"
#include "ScalebornFabWeaponWheel.h"
#include "ScalebornExpedition.h"
#include "ScalebornHyperSite.h"
#include "ScalebornInventory.h"
#include "ScalebornOathShard.h"
#include "ScalebornOutdoorEncounters.h"
#include "ScalebornResidentMemory.h"
#include "ScalebornRiderActionComponent.h"
#include "TimerManager.h"

namespace
{
	const FString ProgressSlot(TEXT("ScalebornShatteredOath"));
	const FString EditorProgressSlot(TEXT("ScalebornInventoryPIE"));

	const FString& ExplicitSlot(const UWorld& World)
	{
		if (World.WorldType != EWorldType::PIE) return ProgressSlot;
#if WITH_EDITOR
		static const FString FixtureSlot = []
		{
			FString Suffix;
			if (FParse::Value(FCommandLine::Get(), TEXT("ScalebornFixtureSlot="), Suffix)
				&& !Suffix.IsEmpty() && Suffix.Len() <= 40)
			{
				for (const TCHAR Ch : Suffix)
					if (!FChar::IsAlnum(Ch) && Ch != TEXT('_')) return EditorProgressSlot;
				return EditorProgressSlot + TEXT("_") + Suffix;
			}
			return EditorProgressSlot;
		}();
		return FixtureSlot;
#else
		return EditorProgressSlot;
#endif
	}

	bool IsKnownProgressVersion(const UScalebornOathProgress& Save)
	{
		return Save.ProgressVersion >= 0 && Save.ProgressVersion <= UScalebornOathProgress::CurrentVersion
			&& (Save.ProgressVersion < 2 || Save.ResidentMemory.DataVersion <= 1);
	}

	bool IsSupportedProgress(const UScalebornOathProgress& Save)
	{
		return IsKnownProgressVersion(Save) && (Save.ProgressVersion == 0 || Save.PlayerState.IsValid())
			&& (Save.ProgressVersion < 2 || UScalebornResidentMemory::IsSupportedCheckpoint(Save.ResidentMemory));
	}

	bool CanRestoreProgress(const UScalebornOathProgress& Save, UScalebornInventoryComponent& Inventory)
	{
		return IsSupportedProgress(Save) && Inventory.CanRestore(Save.Inventory);
	}

	UScalebornOathProgress* ReadProgress(const FString& Slot, UScalebornInventoryComponent& Inventory, bool& bRecovered)
	{
		bRecovered = false;
		if (auto* Save = Cast<UScalebornOathProgress>(UGameplayStatics::LoadGameFromSlot(Slot, 0)))
		{
			if (!IsKnownProgressVersion(*Save)) return nullptr;
			if (CanRestoreProgress(*Save, Inventory)) return Save;
		}
		auto* Backup = Cast<UScalebornOathProgress>(UGameplayStatics::LoadGameFromSlot(Slot + TEXT("_Previous"), 0));
		bRecovered = Backup && CanRestoreProgress(*Backup, Inventory);
		return bRecovered ? Backup : nullptr;
	}

	bool PersistProgress(UScalebornOathProgress& Save, const FString& Slot, UScalebornInventoryComponent& Inventory)
	{
		TArray<uint8> Payload;
		if (!UGameplayStatics::SaveGameToMemory(&Save, Payload)) return false;

		TArray<uint8> Previous;
		if (UGameplayStatics::LoadDataFromSlot(Previous, Slot, 0))
		{
			if (auto* Existing = Cast<UScalebornOathProgress>(UGameplayStatics::LoadGameFromMemory(Previous)))
			{
				if (!IsKnownProgressVersion(*Existing)) return false;
				if (CanRestoreProgress(*Existing, Inventory))
				{
					const FString Backup = Slot + TEXT("_Previous");
					const FString Legacy = Slot + TEXT("_Legacy");
					if (!UGameplayStatics::SaveDataToSlot(Previous, Backup, 0)
						|| (Existing->ProgressVersion == 0 && !UGameplayStatics::DoesSaveGameExist(Legacy, 0)
							&& !UGameplayStatics::SaveDataToSlot(Previous, Legacy, 0)))
						return false;
				}
			}
		}
		return UGameplayStatics::SaveDataToSlot(Payload, Slot, 0);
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
	const bool bLocal = IsLocalController();
	bool bSwitchedCampaign = false;
	if (auto* Slots = UScalebornCampaignSlots::Find(GetWorld()); bLocal && Slots)
		ActiveCampaign = Slots->ClaimCampaign(bSwitchedCampaign);
	if (bLocal && (GetWorld()->WorldType != EWorldType::PIE || bSwitchedCampaign) && HasProgressSave())
	{
		bool bRecovered = false;
		if (auto* Inventory = IsValid(Rider) ? Rider->FindComponentByClass<UScalebornInventoryComponent>() : nullptr)
			OathProgress = ReadProgress(CampaignSaveSlot(ActiveCampaign), *Inventory, bRecovered);
		bProgressSaveBlocked = !OathProgress;
		if (bProgressSaveBlocked)
		{
			UE_LOG(LogTemp, Warning, TEXT("Could not read the existing Scaleborn save. Writes are disabled."));
			ClientMessage(TEXT("Progress could not load. The existing save was kept."));
		}
		else if (bRecovered)
		{
			UE_LOG(LogTemp, Display, TEXT("Loaded the previous Scaleborn progress backup for campaign %d"), ActiveCampaign);
			ClientMessage(TEXT("Loaded the previous progress backup"));
		}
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
	const bool bApplied = ApplyProgress(*OathProgress);
	if (!bApplied)
	{
		Inventory->SeedArmory();
		Inventory->SetOathRestored(GetOathShardCount() == ScalebornOath::ShardCount);
		bProgressSaveBlocked = true;
	}
	if (auto* Memory = UScalebornResidentMemory::Find(GetWorld()); Memory && !Memory->HasCampaign(ActiveCampaign))
		Memory->RestoreCheckpoint(bApplied && OathProgress->ProgressVersion >= 2 ? OathProgress->ResidentMemory : FCometforgeMemorySnapshot{}, ActiveCampaign);
	Inventory->OnInventoryUpdated.AddUniqueDynamic(this, &AScalebornPlayerController::OnScalebornInventoryUpdated);
	Equipment->OnEquipmentChanged.AddUObject(this, &AScalebornPlayerController::QueueProgressSave);
	const TGuardValue<bool> SuppressSave(bRestoringProgress, true);
	OnScalebornInventoryUpdated();
}

bool AScalebornPlayerController::ApplyProgress(UScalebornOathProgress& Loaded)
{
	auto* Inventory = TrackedInventory.Get();
	auto* Equipment = TrackedEquipment.Get();
	if (!Inventory || !Equipment || !FabGameplay || !IsSupportedProgress(Loaded)) return false;

	const TGuardValue<bool> SuppressSave(bRestoringProgress, true);
	if (!Inventory->Restore(Loaded.Inventory)) return false;
	const FScalebornPlayerSnapshot* Snapshot = Loaded.ProgressVersion > 0 ? &Loaded.PlayerState : nullptr;
	Equipment->StowCannabis(true);
	Equipment->ResetActions();
	FabGameplay->RestorePlayerStats(Snapshot);
	OathProgress = &Loaded;
	Inventory->SetOathRestored(GetOathShardCount() == ScalebornOath::ShardCount);
	const FScalebornEquipmentSave& Saved = Loaded.Inventory.Equipped;
	if (Saved.ItemId == TEXT("ShatteredOath") && GetOathShardCount() == ScalebornOath::ShardCount)
		Loaded.Inventory.bOathManuallyEquipped = true;
	Equipment->RestoreEquipment(Inventory->Owns(Saved.ItemId) ? Saved : FScalebornEquipmentSave{});
	Equipment->RestoreFirearms(Snapshot ? Snapshot->Firearms : FScalebornFirearmSnapshot{});
	if (auto* Wheel = Rider->FindComponentByClass<UScalebornFabWeaponWheel>())
	{
		Wheel->RefreshRestoredInventory(Equipment->CaptureEquipment().ItemId);
	}
	for (TActorIterator<AScalebornOathShard> Shard(GetWorld()); Shard; ++Shard) Shard->RefreshGate();
	ScalebornExpedition::RefreshSettlementChanges(*this);
	AScalebornHyperSite::RestoreHomestead(*this);
	if (auto* Encounters = GetWorld()->GetSubsystem<UScalebornOutdoorEncounters>()) Encounters->Reconcile(*this);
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

void AScalebornPlayerController::MarkPlayerResourcesChanged()
{
	if (!bRestoringProgress && !bProgressSaveBlocked && GetWorld()->WorldType != EWorldType::PIE)
		bProgressDirty = true;
}

bool AScalebornPlayerController::WriteProgress(const FString& Slot)
{
	auto* Inventory = TrackedInventory.Get();
	const auto* Equipment = TrackedEquipment.Get();
	if (!IsLocalController() || bProgressSaveBlocked || !OathProgress || bRestoringProgress
		|| !Inventory || !Equipment || !FabGameplay) return false;
	GetWorldTimerManager().ClearTimer(ProgressSaveTimer);
	// Stage the durable state. A disk failure leaves the live game and the last loaded snapshot intact.
	auto* Save = DuplicateObject<UScalebornOathProgress>(OathProgress, this);
	FScalebornInventorySave Snapshot;
	bool bSaved = Inventory->Capture(Snapshot);
	if (bSaved)
	{
		const FScalebornEquipmentSave Equipped = Equipment->CaptureEquipment();
		if (Inventory->Owns(Equipped.ItemId)) Snapshot.Equipped = Equipped;
		Snapshot.QuickSwapPrimary = GetQuickSwapSlot(0);
		Snapshot.QuickSwapSecondary = GetQuickSwapSlot(1);
		Snapshot.bOathManuallyEquipped = HasManuallyEquippedOath();
		Save->Inventory = MoveTemp(Snapshot);
		Save->ProgressVersion = UScalebornOathProgress::CurrentVersion;
		FabGameplay->CapturePlayerStats(Save->PlayerState);
		Equipment->CaptureFirearms(Save->PlayerState.Firearms);
		if (const auto* Memory = UScalebornResidentMemory::Find(GetWorld()); Memory && Memory->HasCampaign(ActiveCampaign))
			Save->ResidentMemory = Memory->CaptureCheckpoint();
		bSaved = CanRestoreProgress(*Save, *Inventory) && PersistProgress(*Save, Slot, *Inventory);
		if (bSaved)
		{
			OathProgress->Inventory = MoveTemp(Save->Inventory);
			OathProgress->PlayerState = MoveTemp(Save->PlayerState);
			OathProgress->ResidentMemory = MoveTemp(Save->ResidentMemory);
			OathProgress->ProgressVersion = Save->ProgressVersion;
		}
	}
	bProgressDirty = !bSaved && GetWorld()->WorldType != EWorldType::PIE;
	if (!bSaved)
	{
		UE_LOG(LogTemp, Warning, TEXT("Could not write the Scaleborn save"));
		if (GetWorld()->WorldType != EWorldType::PIE) ClientMessage(TEXT("Progress could not be saved"));
	}
	return bSaved;
}

void AScalebornPlayerController::SaveOathProgress()
{
	if (GetWorld()->WorldType != EWorldType::PIE) WriteProgress(CampaignSaveSlot(ActiveCampaign));
}

bool AScalebornPlayerController::ScalebornSave()
{
	const bool bSaved = TrackedInventory.IsValid() && WriteProgress(CampaignSaveSlot(ActiveCampaign));
	ClientMessage(bSaved ? TEXT("Progress saved") : TEXT("Could not save progress"));
	return bSaved;
}

bool AScalebornPlayerController::HasProgressSave() const
{
	return HasCampaignSave(ActiveCampaign);
}

FString AScalebornPlayerController::CampaignSaveSlot(int32 Campaign) const
{
	const FString& Base = ExplicitSlot(*GetWorld());
	if (Campaign == 1) return Base;
	return Base + FString::Printf(TEXT("_Campaign%d"), Campaign);
}

bool AScalebornPlayerController::HasCampaignSave(int32 Campaign) const
{
	const FString Slot = CampaignSaveSlot(Campaign);
	return UGameplayStatics::DoesSaveGameExist(Slot, 0) || UGameplayStatics::DoesSaveGameExist(Slot + TEXT("_Previous"), 0);
}

bool AScalebornPlayerController::OpenCampaign(int32 Campaign)
{
	auto* Slots = UScalebornCampaignSlots::Find(GetWorld());
	auto* Inventory = TrackedInventory.Get();
	if (!Slots || !Inventory || GetNetMode() != NM_Standalone || !CanLoadProgress()
		|| Campaign < 1 || Campaign > UScalebornCampaignSlots::Count || Campaign == ActiveCampaign) return false;

	const FName Map(TEXT("/Game/Maps/PirateBeach/LV_PirateBeach"));
	if (!FPackageName::DoesPackageExist(Map.ToString())) return false;
	if (HasCampaignSave(Campaign))
	{
		bool bRecovered = false;
		if (!ReadProgress(CampaignSaveSlot(Campaign), *Inventory, bRecovered)) return false;
	}
	if (bProgressDirty && !WriteProgress(CampaignSaveSlot(ActiveCampaign))) return false;

	Slots->StageCampaign(Campaign);
	ClosePauseMenu();
	UGameplayStatics::OpenLevel(this, Map);
	return true;
}

bool AScalebornPlayerController::CanLoadProgress() const
{
	const auto* Equipment = TrackedEquipment.Get();
	const auto* Memory = UScalebornResidentMemory::Find(GetWorld());
	const auto* Slots = UScalebornCampaignSlots::Find(GetWorld());
	return IsLocalController() && !bRestoringProgress && GetPawn() == Rider.Get() && Equipment && Equipment->CanUseFabEquipment()
		&& (!Memory || !Memory->IsReplyPending()) && (!Slots || !Slots->HasPendingCampaign());
}

bool AScalebornPlayerController::ScalebornLoad()
{
	auto* Inventory = TrackedInventory.Get();
	if (!Inventory || !CanLoadProgress())
	{
		const auto* Memory = UScalebornResidentMemory::Find(GetWorld());
		ClientMessage(Memory && Memory->IsReplyPending() ? TEXT("Wait for the resident to finish answering before loading progress")
			: TEXT("Stand on foot with your hands free to load progress"));
		return false;
	}
	GetWorldTimerManager().ClearTimer(ProgressSaveTimer);
	bool bRecovered = false;
	auto* Loaded = ReadProgress(CampaignSaveSlot(ActiveCampaign), *Inventory, bRecovered);
	const bool bLoaded = Loaded && ApplyProgress(*Loaded);
	if (bLoaded)
	{
		if (auto* Memory = UScalebornResidentMemory::Find(GetWorld()))
			Memory->RestoreCheckpoint(Loaded->ProgressVersion >= 2 ? Loaded->ResidentMemory : FCometforgeMemorySnapshot{}, ActiveCampaign);
		const TGuardValue<bool> SuppressSave(bRestoringProgress, true);
		if (auto* Traveller = Cast<ACharacter>(Rider.Get())) AScalebornExpeditionSite::ResetInteriors(*Traveller);
		bProgressSaveBlocked = bProgressDirty = false;
		if (bRecovered)
			UE_LOG(LogTemp, Display, TEXT("Loaded the previous Scaleborn progress backup for campaign %d"), ActiveCampaign);
	}
	else if (HasProgressSave() && GetWorld()->WorldType != EWorldType::PIE) bProgressSaveBlocked = true;
	ClientMessage(bLoaded ? (bRecovered ? TEXT("Loaded the previous progress backup") : TEXT("Progress loaded"))
		: TEXT("Could not load progress"));
	return bLoaded;
}
