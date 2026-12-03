#include "CoreMinimal.h"

#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS && !WITH_EDITOR

#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProperties.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ScalebornFabGameplay.h"
#include "ScalebornInventory.h"
#include "ScalebornOathShard.h"
#include "ScalebornPlayerController.h"
#include "ScalebornResidentMemory.h"
#include "Windows/WindowsHWrapper.h"

namespace ScalebornPackagedCheckpointRecovery
{
	const FString PrimarySlot(TEXT("ScalebornShatteredOath"));
	const FString BackupSlot = PrimarySlot + TEXT("_Previous");
	const FName Expedition(TEXT("QA.PackagedCheckpointRecovery"));
	const FName Ration(TEXT("TrailRation"));
	const FName UnknownItem(TEXT("QA_PackagedRecoveryUnknownItem"));
	const FString ResidentId(TEXT("QA/PackagedCheckpointRecovery"));
	const FString ResidentRecordId(TEXT("packaged-checkpoint-recovery"));
	const FString BackupSpeech(TEXT("Previous checkpoint resident"));
	const FString InvalidSpeech(TEXT("Invalid primary resident"));

	bool IsOrdinaryDirectory(FString Path, bool bMayBeMissing)
	{
		FPaths::MakePlatformFilename(Path);
		const DWORD Attributes = ::GetFileAttributesW(*Path);
		if (Attributes == INVALID_FILE_ATTRIBUTES)
		{
			const DWORD Error = ::GetLastError();
			return bMayBeMissing && (Error == ERROR_FILE_NOT_FOUND || Error == ERROR_PATH_NOT_FOUND);
		}
		return (Attributes & FILE_ATTRIBUTE_DIRECTORY) && !(Attributes & FILE_ATTRIBUTE_REPARSE_POINT);
	}

	bool IsIsolatedProfile()
	{
		FString Root, UserDir;
		const TCHAR* Command = FCommandLine::Get();
		if (!FParse::Value(Command, TEXT("ScalebornFixtureRoot="), Root)
			|| !FParse::Value(Command, TEXT("UserDir="), UserDir) || FPaths::IsRelative(Root)
			|| FPaths::IsRelative(UserDir))
			return false;
		FPaths::NormalizeDirectoryName(Root);
		FPaths::NormalizeDirectoryName(UserDir);
		if (!FPaths::CollapseRelativeDirectories(Root) || !FPaths::CollapseRelativeDirectories(UserDir))
			return false;
		const FString Prefix(TEXT("ScalebornPackagedCheckpointRecovery-"));
		const FString Name = FPaths::GetCleanFilename(Root);
		if (!Name.StartsWith(Prefix, ESearchCase::CaseSensitive) || Name.Len() != Prefix.Len() + 8) return false;
		for (TCHAR Digit : Name.Right(8))
			if (!FChar::IsDigit(Digit) && (Digit < TEXT('a') || Digit > TEXT('f'))) return false;
		const FString Saved = Root / TEXT("Saved");
		FString ActualSaved = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
		FPaths::NormalizeDirectoryName(ActualSaved);
		return FPaths::IsSamePath(FPaths::GetPath(Root), TEXT("F:/ScalebornWork/Temp"))
			&& FPaths::IsSamePath(Root, UserDir) && FPaths::IsSamePath(ActualSaved, Saved)
			&& IsOrdinaryDirectory(TEXT("F:/ScalebornWork"), false)
			&& IsOrdinaryDirectory(FPaths::GetPath(Root), false) && IsOrdinaryDirectory(Root, false)
			&& IsOrdinaryDirectory(Saved, true) && IsOrdinaryDirectory(Saved / TEXT("SaveGames"), true)
			&& FPlatformProperties::RequiresCookedData();
	}

	bool Finish(const FString& Phase, bool bPassed, const TCHAR* Detail)
	{
		UE_LOG(LogTemp, Display, TEXT("SCALEBORN_PACKAGED_CHECKPOINT %s %s %s"),
			*Phase, bPassed ? TEXT("PASS") : TEXT("FAIL"), Detail);
		FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
		return false;
	}

	UScalebornOathProgress* LoadSlot(const FString& Slot)
	{
		return Cast<UScalebornOathProgress>(UGameplayStatics::LoadGameFromSlot(Slot, 0));
	}

	bool HasResidentRecord(const FCometforgeMemorySnapshot& Memory, const FString& Content)
	{
		const auto* Resident = Memory.Npcs.Find(ResidentId);
		return Resident && Resident->Records.Num() == 1 && Resident->Records[0].Id == ResidentRecordId
			&& Resident->Records[0].Content == Content && Resident->Records[0].Tags.Contains(TEXT("role:player"));
	}

	bool HasSavedWitness(const UScalebornOathProgress& Save, int32 Steps, const FName& Item, int32 Count,
		float Health, const FString& Speech)
	{
		const auto* Stack = Save.Inventory.Items.FindByPredicate([Item](const FItemSaveData& Candidate)
		{
			return Candidate.ItemID.PrimaryAssetName == Item;
		});
		return Save.ProgressVersion == UScalebornOathProgress::CurrentVersion
			&& Save.PlayerState.IsValid() && Save.ExpeditionSteps.FindRef(Expedition) == Steps
			&& FMath::IsNearlyEqual(Save.PlayerState.Health, Health, .1f)
			&& Stack && Stack->Count == Count && HasResidentRecord(Save.ResidentMemory, Speech);
	}

	bool HasLiveWitness(AScalebornPlayerController& Player, const UScalebornInventoryComponent& Inventory,
		int32 Steps, int32 Rations)
	{
		const auto* Memory = UScalebornResidentMemory::Find(Player.GetWorld());
		return Memory && Player.GetExpeditionSteps(Expedition) == Steps && Inventory.CountHomeSupply(Ration) == Rations
			&& FMath::IsNearlyEqual(Player.GetFabGameplay()->GetHealth(), 145.f, .1f)
			&& HasResidentRecord(Memory->CaptureCheckpoint(), BackupSpeech);
	}

	bool Stage(AScalebornPlayerController& Player, UScalebornInventoryComponent& Inventory)
	{
		for (const FString& Slot : {PrimarySlot, BackupSlot, PrimarySlot + TEXT("_Legacy"),
			PrimarySlot + TEXT("_Campaign2"), PrimarySlot + TEXT("_Campaign3")})
		{
			if (UGameplayStatics::DoesSaveGameExist(Slot, 0))
				return Finish(TEXT("Stage"), false, TEXT("Stage requires unused checkpoint slots"));
		}
		if (Inventory.CountHomeSupply(Ration) != 0)
			return Finish(TEXT("Stage"), false, TEXT("Stage requires an unused campaign"));

		Player.SetExpeditionSteps(Expedition, 2);
		if (Inventory.AddHomeSupply(Ration, 2) != 2 || !Player.ScalebornSave())
			return Finish(TEXT("Stage"), false, TEXT("Could not write the ordinary seed checkpoint"));
		auto* Previous = LoadSlot(PrimarySlot);
		if (!Previous)
			return Finish(TEXT("Stage"), false, TEXT("Seed checkpoint was unreadable"));
		Previous->PlayerState.Health = 145.f;
		auto& Record = Previous->ResidentMemory.Npcs.FindOrAdd(ResidentId).Records.AddDefaulted_GetRef();
		Record.Id = ResidentRecordId;
		Record.Content = BackupSpeech;
		Record.Tags.Add(TEXT("role:player"));
		if (!HasSavedWitness(*Previous, 2, Ration, 2, 145.f, BackupSpeech)
			|| !Inventory.CanRestore(Previous->Inventory) || !UGameplayStatics::SaveGameToSlot(Previous, BackupSlot, 0))
			return Finish(TEXT("Stage"), false, TEXT("Could not stage the valid previous checkpoint"));

		auto* Invalid = DuplicateObject<UScalebornOathProgress>(Previous, GetTransientPackage());
		Invalid->ExpeditionSteps.Add(Expedition, 3);
		Invalid->PlayerState.Health = 125.f;
		Invalid->ResidentMemory.Npcs.FindChecked(ResidentId).Records[0].Content = InvalidSpeech;
		auto* Stack = Invalid->Inventory.Items.FindByPredicate([](const FItemSaveData& Candidate)
		{
			return Candidate.ItemID.PrimaryAssetName == Ration;
		});
		if (!Stack)
			return Finish(TEXT("Stage"), false, TEXT("Missing the staged ration stack"));
		Stack->Count = 3;
		if (!Inventory.CanRestore(Invalid->Inventory))
			return Finish(TEXT("Stage"), false, TEXT("Primary inventory was already invalid before corruption"));
		Stack->ItemID.PrimaryAssetName = UnknownItem;
		if (!HasSavedWitness(*Invalid, 3, UnknownItem, 3, 125.f, InvalidSpeech)
			|| Inventory.CanRestore(Invalid->Inventory) || !UGameplayStatics::SaveGameToSlot(Invalid, PrimarySlot, 0))
			return Finish(TEXT("Stage"), false, TEXT("Could not stage a readable checkpoint with invalid inventory"));
		return Finish(TEXT("Stage"), true, TEXT("staged_valid_previous_and_readable_invalid_primary"));
	}

	bool Recover(AScalebornPlayerController& Player, UScalebornInventoryComponent& Inventory)
	{
		const auto* Invalid = LoadSlot(PrimarySlot);
		const auto* Previous = LoadSlot(BackupSlot);
		TArray<uint8> BeforePrimary, BeforePrevious, AfterPrimary, AfterPrevious;
		if (!Invalid || !Previous || !HasSavedWitness(*Invalid, 3, UnknownItem, 3, 125.f, InvalidSpeech)
			|| !HasSavedWitness(*Previous, 2, Ration, 2, 145.f, BackupSpeech)
			|| Inventory.CanRestore(Invalid->Inventory) || !Inventory.CanRestore(Previous->Inventory)
			|| !UGameplayStatics::LoadDataFromSlot(BeforePrimary, PrimarySlot, 0)
			|| !UGameplayStatics::LoadDataFromSlot(BeforePrevious, BackupSlot, 0)
			|| !HasLiveWitness(Player, Inventory, 2, 2))
			return Finish(TEXT("Recover"), false, TEXT("Cold startup did not restore the complete previous checkpoint"));

		// A distinct live marker proves that the final restart really took the repaired primary.
		Player.SetExpeditionSteps(Expedition, 4);
		if (Inventory.AddHomeSupply(Ration, 2) != 2 || !Player.ScalebornSave()
			|| !UGameplayStatics::LoadDataFromSlot(AfterPrimary, PrimarySlot, 0)
			|| !UGameplayStatics::LoadDataFromSlot(AfterPrevious, BackupSlot, 0)
			|| BeforePrimary == AfterPrimary || BeforePrevious != AfterPrevious)
			return Finish(TEXT("Recover"), false, TEXT("An explicit save did not replace only the invalid primary"));
		const auto* Repaired = LoadSlot(PrimarySlot);
		if (!Repaired || !Inventory.CanRestore(Repaired->Inventory)
			|| !HasSavedWitness(*Repaired, 4, Ration, 4, 145.f, BackupSpeech))
			return Finish(TEXT("Recover"), false, TEXT("The repaired primary lacks the complete expected state"));
		return Finish(TEXT("Recover"), true, TEXT("cold_restored_previous_and_saved_replacement_without_rotating_previous"));
	}

	bool Read(AScalebornPlayerController& Player, UScalebornInventoryComponent& Inventory)
	{
		const auto* Primary = LoadSlot(PrimarySlot);
		const auto* Previous = LoadSlot(BackupSlot);
		const bool bExpected = Primary && Previous && Inventory.CanRestore(Primary->Inventory)
			&& Inventory.CanRestore(Previous->Inventory)
			&& HasSavedWitness(*Primary, 4, Ration, 4, 145.f, BackupSpeech)
			&& HasSavedWitness(*Previous, 2, Ration, 2, 145.f, BackupSpeech)
			&& HasLiveWitness(Player, Inventory, 4, 4);
		return Finish(TEXT("Read"), bExpected, bExpected ? TEXT("cold_restored_repaired_primary")
			: TEXT("Final cold startup did not choose the repaired primary"));
	}

	bool ReadSlotBytes(const FString& Slot, TArray<uint8>& Bytes)
	{
		return UGameplayStatics::LoadDataFromSlot(Bytes, Slot, 0) && !Bytes.IsEmpty();
	}

	DWORD ProbeWriteExisting(const FString& Filename)
	{
		const HANDLE Probe = ::CreateFileW(*Filename, GENERIC_WRITE, FILE_SHARE_READ, nullptr,
			OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (Probe == INVALID_HANDLE_VALUE)
			return ::GetLastError();
		return ::CloseHandle(Probe) ? ERROR_SUCCESS : ::GetLastError();
	}

	bool CheckFailedWrite(AScalebornPlayerController& Player, UScalebornInventoryComponent& Inventory,
		bool bLockPrimary, int32 PreviousSteps, int32 CandidateSteps)
	{
		const FString& Slot = bLockPrimary ? PrimarySlot : BackupSlot;
		FString Filename = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SaveGames") / (Slot + TEXT(".sav")));
		FPaths::MakePlatformFilename(Filename);
		// OPEN_EXISTING neither creates nor truncates anything. The test must own a fresh isolated profile.
		if (ProbeWriteExisting(Filename) != ERROR_SUCCESS)
			return false;

		TArray<uint8> BeforePrimary, BeforeBackup, AfterPrimary, AfterBackup;
		if (!ReadSlotBytes(PrimarySlot, BeforePrimary) || !ReadSlotBytes(BackupSlot, BeforeBackup)
			|| BeforePrimary == BeforeBackup)
			return false;
		const HANDLE Guard = ::CreateFileW(*Filename, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
			FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
		if (Guard == INVALID_HANDLE_VALUE)
			return false;
		BY_HANDLE_FILE_INFORMATION Information{};
		const bool bSafeHandle = ::GetFileInformationByHandle(Guard, &Information) && Information.nNumberOfLinks == 1
			&& !(Information.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY));
		const DWORD SharingResult = bSafeHandle ? ProbeWriteExisting(Filename) : ERROR_INVALID_HANDLE;
		const auto* Current = SharingResult == ERROR_SHARING_VIOLATION ? LoadSlot(PrimarySlot) : nullptr;
		const bool bReadable = Current && Current->ExpeditionSteps.FindRef(Expedition) == PreviousSteps;
		const bool bRefused = bReadable && !Player.ScalebornSave();
		const bool bStable = bRefused && ReadSlotBytes(PrimarySlot, AfterPrimary) && ReadSlotBytes(BackupSlot, AfterBackup)
			&& AfterPrimary == BeforePrimary && AfterBackup == (bLockPrimary ? BeforePrimary : BeforeBackup)
			&& Player.GetExpeditionSteps(Expedition) == CandidateSteps && Inventory.CountHomeSupply(Ration) == CandidateSteps;
		const bool bReleased = ::CloseHandle(Guard) != 0;
		if (!bStable || !bReleased || ProbeWriteExisting(Filename) != ERROR_SUCCESS || !Player.ScalebornSave()
			|| !ReadSlotBytes(PrimarySlot, AfterPrimary) || !ReadSlotBytes(BackupSlot, AfterBackup)
			|| AfterPrimary == BeforePrimary || AfterBackup != BeforePrimary)
			return false;

		const auto* Saved = LoadSlot(PrimarySlot);
		const auto* Previous = LoadSlot(BackupSlot);
		if (!Saved || !Previous || !Inventory.CanRestore(Saved->Inventory) || !Inventory.CanRestore(Previous->Inventory)
			|| Saved->ExpeditionSteps.FindRef(Expedition) != CandidateSteps
			|| Previous->ExpeditionSteps.FindRef(Expedition) != PreviousSteps)
			return false;
		UE_LOG(LogTemp, Display, TEXT("SCALEBORN_PACKAGED_CHECKPOINT sharing_failure target=%s windows_error=%lu blocked_save=0 retry_save=1"),
			bLockPrimary ? TEXT("primary") : TEXT("backup"), SharingResult);
		return true;
	}

	bool FailWrites(AScalebornPlayerController& Player, UScalebornInventoryComponent& Inventory)
	{
		if (UGameplayStatics::DoesSaveGameExist(PrimarySlot, 0) || UGameplayStatics::DoesSaveGameExist(BackupSlot, 0)
			|| Inventory.CountHomeSupply(Ration) != 0)
			return Finish(TEXT("FailWrites"), false, TEXT("Forced writes require unused checkpoint slots"));
		const auto Advance = [&](int32 Generation)
		{
			Player.SetExpeditionSteps(Expedition, Generation);
			return Inventory.AddHomeSupply(Ration, 1) == 1 && Inventory.CountHomeSupply(Ration) == Generation;
		};
		if (!Advance(1) || !Player.ScalebornSave() || !Advance(2) || !Player.ScalebornSave())
			return Finish(TEXT("FailWrites"), false, TEXT("Could not establish two known good generations"));
		if (!Advance(3) || !CheckFailedWrite(Player, Inventory, false, 2, 3))
			return Finish(TEXT("FailWrites"), false, TEXT("Backup write refusal or retry did not have the expected outcome"));
		if (!Advance(4) || !CheckFailedWrite(Player, Inventory, true, 3, 4))
			return Finish(TEXT("FailWrites"), false, TEXT("Primary write refusal or retry did not have the expected outcome"));
		if (!Advance(5) || !Player.ScalebornLoad() || Player.GetExpeditionSteps(Expedition) != 4
			|| Inventory.CountHomeSupply(Ration) != 4)
			return Finish(TEXT("FailWrites"), false, TEXT("Real load did not restore the last successful retry"));
		return Finish(TEXT("FailWrites"), true, TEXT("backup_and_primary_sharing_failures_retried"));
	}

	void Run(const TArray<FString>& Args, UWorld* World)
	{
		if (Args.Num() != 1 || !(Args[0] == TEXT("Stage") || Args[0] == TEXT("Recover") || Args[0] == TEXT("Read") || Args[0] == TEXT("FailWrites"))
			|| !World || World->WorldType != EWorldType::Game || !IsIsolatedProfile())
		{
			UE_LOG(LogTemp, Error, TEXT("SCALEBORN_PACKAGED_CHECKPOINT refused: cooked isolated F-drive profile required"));
			return;
		}
		FTSTicker::GetCoreTicker().AddTicker(TEXT("ScalebornPackagedCheckpointRecovery"), .05f,
			[Phase = Args[0], Game = TWeakObjectPtr<UWorld>(World), Started = FPlatformTime::Seconds()](float)
			{
				if (FPlatformTime::Seconds() - Started > 95.)
					return Finish(Phase, false, TEXT("Timed out waiting for the normal game startup"));
				auto* Player = Game.IsValid() ? Cast<AScalebornPlayerController>(Game->GetFirstPlayerController()) : nullptr;
				APawn* Pawn = Player ? Player->GetPawn() : nullptr;
				auto* Inventory = Pawn ? Pawn->FindComponentByClass<UScalebornInventoryComponent>() : nullptr;
				if (!Inventory || !Player->GetFabGameplay() || !Player->CanLoadProgress()
					|| Player->GetFabGameplay()->GetAttributeCount() == 0)
					return true;
				const auto* Memory = UScalebornResidentMemory::Find(Game.Get());
				if (!Memory || !Memory->HasCampaign(1))
					return true;
				if (Phase == TEXT("Stage"))
					return Stage(*Player, *Inventory);
				if (Phase == TEXT("Recover"))
					return Recover(*Player, *Inventory);
				if (Phase == TEXT("FailWrites"))
					return FailWrites(*Player, *Inventory);
				return Read(*Player, *Inventory);
			});
	}

	FAutoConsoleCommandWithWorldAndArgs Command(TEXT("scaleborn.TestPackagedCheckpointRecovery"),
		TEXT("Verify Stage, Recover, Read or FailWrites in a guarded packaged checkpoint profile."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Run));
}

#endif