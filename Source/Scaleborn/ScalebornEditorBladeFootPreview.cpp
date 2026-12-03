#include "CoreMinimal.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimSequence.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ScalebornRiderAnimationComponent.h"
#include "ScalebornGroundMotion.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogBladePreviewFixture, Log, All);

namespace ScalebornBladeFootPreviewFixture
{
	const FName ClipKeys[] = {
		TEXT("Combat/Sword/Locomotion/WalkF"), TEXT("Combat/Sword/Locomotion/WalkB")
	};
	const TCHAR* AssetNames[] = { TEXT("WalkF"), TEXT("WalkB") };
	const TCHAR* OriginalAssetPaths[] = {
		TEXT("/Game/Scaleborn/Rider/Retargeted/Sword/WalkF.WalkF"),
		TEXT("/Game/Scaleborn/Rider/Retargeted/Sword/WalkB.WalkB")
	};

	TWeakObjectPtr<UWorld> FixtureWorld;
	TWeakObjectPtr<UScalebornRiderAnimationComponent> FixtureOwner;
	TStrongObjectPtr<UAnimSequence> OriginalClips[2];
	TStrongObjectPtr<UAnimSequence> PreviewClipsHeld[2];
	TWeakObjectPtr<UScalebornGroundMotion> AliasOwner;
	bool bAliasWasRegistered = false;
	FDelegateHandle WorldCleanupHandle;
	bool bSettingsWitnessIssued = false;
	bool bSettingsWitnessEverIssued = false;
	FString SettingsWitnessPath;

	bool SameFixtureDirectory(FString Left, FString Right)
	{
		FPaths::NormalizeDirectoryName(Left);
		FPaths::NormalizeDirectoryName(Right);
		return FPaths::IsSamePath(Left, Right);
	}

	bool IsAutosaveDisabled()
	{
		UClass* SettingsClass = FindObject<UClass>(nullptr, TEXT("/Script/UnrealEd.EditorLoadingSavingSettings"));
		const FBoolProperty* AutosaveProperty = SettingsClass ? FindFProperty<FBoolProperty>(SettingsClass, TEXT("bAutoSaveEnable")) : nullptr;
		const UObject* Settings = SettingsClass ? SettingsClass->GetDefaultObject() : nullptr;
		return Settings && AutosaveProperty && !AutosaveProperty->GetPropertyValue_InContainer(Settings);
	}

	void RestoreOriginalClips(UWorld* World)
	{
		if (!World || FixtureWorld.Get() != World)
		{
			UE_LOG(LogBladePreviewFixture, Error, TEXT("BLADE_PREVIEW_REJECTED restore world"));
			return;
		}
		UScalebornRiderAnimationComponent* Component = FixtureOwner.Get();
		bool bRestored = Component && Component->GetWorld() == World
			&& OriginalClips[0].IsValid() && OriginalClips[1].IsValid();
		if (bRestored)
		{
			for (int32 Index = 0; Index < 2; ++Index)
			{
				Component->RegisterExecutionAnimation(ClipKeys[Index], OriginalClips[Index].Get());
				bRestored &= Component->GetPairedAnimation(ClipKeys[Index]) == OriginalClips[Index].Get();
			}
		}
		if (bAliasWasRegistered)
		{
			UScalebornGroundMotion* Ground = AliasOwner.Get();
			const bool bAliasesCleared = Ground && Ground->GetWorld() == World && Ground->ClearBladePreviewAliases();
			bRestored &= bAliasesCleared;
			if (bAliasesCleared) UE_LOG(LogBladePreviewFixture, Display, TEXT("BLADE_PREVIEW_METADATA_REMOVED"));
		}
		bAliasWasRegistered = false;
		AliasOwner.Reset();
		PreviewClipsHeld[0].Reset();
		PreviewClipsHeld[1].Reset();
		FixtureWorld.Reset();
		FixtureOwner.Reset();
		OriginalClips[0].Reset();
		OriginalClips[1].Reset();
		if (WorldCleanupHandle.IsValid())
		{
			FWorldDelegates::OnWorldCleanup.Remove(WorldCleanupHandle);
			WorldCleanupHandle.Reset();
		}
		if (bRestored)
		{
			UE_LOG(LogBladePreviewFixture, Display, TEXT("BLADE_PREVIEW_RESTORED"));
		}
		else
		{
			UE_LOG(LogBladePreviewFixture, Error, TEXT("BLADE_PREVIEW_REJECTED restore"));
		}
	}

	void RunPreviewCommand(const TArray<FString>& Args, UWorld* World)
	{
		FString Slot, OptIn, Profile;
		const bool bGameThread = IsInGameThread();
		const bool bHasWorld = World != nullptr;
		const bool bOneArgument = Args.Num() == 1;
		const bool bHasSlot = FParse::Value(FCommandLine::Get(), TEXT("ScalebornFixtureSlot="), Slot);
		const bool bHasOptIn = FParse::Value(FCommandLine::Get(), TEXT("ScalebornBladePreview="), OptIn);
		const bool bSlotMatches = bHasSlot && bHasOptIn && Slot == OptIn && Slot.StartsWith(TEXT("PlanPilot_")) && Slot.Len() == 18;
		const bool bHasProfile = FParse::Value(FCommandLine::Get(), TEXT("UserDir="), Profile);
		const bool bAbsoluteProfile = bHasProfile && !FPaths::IsRelative(Profile);
		const bool bUserDirMatches = bAbsoluteProfile && SameFixtureDirectory(Profile, FPaths::ProjectUserDir());
		const bool bTempParentMatches = bAbsoluteProfile && SameFixtureDirectory(FPaths::GetPath(Profile), FPlatformProcess::UserTempDir());
		const bool bSavedDirMatches = bAbsoluteProfile && SameFixtureDirectory(FPaths::Combine(Profile, TEXT("Saved")), FPaths::ProjectSavedDir());
		const bool bNoSourceControl = FParse::Param(FCommandLine::Get(), TEXT("nop4"));
		const bool bProfileNameMatches = bHasProfile && FPaths::GetCleanFilename(Profile).StartsWith(TEXT("ScalebornBlade-single_blade_walk_"));
		if (!bGameThread || !bHasWorld || !bOneArgument || !bSlotMatches || !bAbsoluteProfile || !bUserDirMatches
			|| !bTempParentMatches || !bSavedDirMatches || !bNoSourceControl || !bProfileNameMatches)
		{
			UE_LOG(LogBladePreviewFixture, Error,
				TEXT("BLADE_PREVIEW_REJECTED guard thread=%d world=%d args=%d slot=%d absolute=%d userdir=%d temp_parent=%d saved=%d nop4=%d name=%d"),
				bGameThread, bHasWorld, bOneArgument, bSlotMatches, bAbsoluteProfile, bUserDirMatches,
				bTempParentMatches, bSavedDirMatches, bNoSourceControl, bProfileNameMatches);
			return;
		}
		for (const TCHAR Character : Slot.Right(8))
		{
			if (!FChar::IsDigit(Character) && (Character < TEXT('a') || Character > TEXT('f')))
			{
				UE_LOG(LogBladePreviewFixture, Error, TEXT("BLADE_PREVIEW_REJECTED token"));
				return;
			}
		}
		if (Args[0] == TEXT("settings"))
		{
			if (World->WorldType != EWorldType::Editor || World->GetOutermost()->GetName() != TEXT("/Engine/Maps/Entry")
				|| bSettingsWitnessEverIssued || FixtureWorld.IsValid() || !IsAutosaveDisabled())
			{
				UE_LOG(LogBladePreviewFixture, Error, TEXT("BLADE_PREVIEW_REJECTED settings"));
				return;
			}
			const FString WitnessDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("BladePreviewWitness"));
			const FString WitnessPath = FPaths::Combine(WitnessDir, Slot + TEXT(".txt"));
			const FString Witness = FString::Printf(TEXT("%s\n%u\nautosave=false\n"), *Slot, FPlatformProcess::GetCurrentProcessId());
			if (!IFileManager::Get().MakeDirectory(*WitnessDir, true)
				|| !FFileHelper::SaveStringToFile(Witness, *WitnessPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,
					&IFileManager::Get(), FILEWRITE_NoReplaceExisting))
			{
				UE_LOG(LogBladePreviewFixture, Error, TEXT("BLADE_PREVIEW_REJECTED witness write"));
				return;
			}
			SettingsWitnessPath = WitnessPath;
			bSettingsWitnessIssued = true;
			bSettingsWitnessEverIssued = true;
			UE_LOG(LogBladePreviewFixture, Display, TEXT("BLADE_PREVIEW_SETTINGS_VERIFIED slot=%s"), *Slot);
			return;
		}
		if (World->WorldType != EWorldType::PIE || !World->HasBegunPlay() || World->GetNumPlayerControllers() != 1)
		{
			UE_LOG(LogBladePreviewFixture, Error, TEXT("BLADE_PREVIEW_REJECTED world"));
			return;
		}
		if (Args[0] == TEXT("restore"))
		{
			RestoreOriginalClips(World);
			return;
		}
		if (Args[0] != TEXT("inject") || FixtureOwner.IsValid() || FixtureWorld.IsValid() || WorldCleanupHandle.IsValid()
			|| !bSettingsWitnessIssued || SettingsWitnessPath.IsEmpty()
			|| IFileManager::Get().FileExists(*SettingsWitnessPath) || !IsAutosaveDisabled())
		{
			UE_LOG(LogBladePreviewFixture, Error, TEXT("BLADE_PREVIEW_REJECTED action"));
			return;
		}

		bSettingsWitnessIssued = false; // Consume once, even when a subsequent owner/asset check rejects.
		APlayerController* Player = World->GetFirstPlayerController();
		APawn* Pawn = Player && Player->IsLocalController() ? Player->GetPawn() : nullptr;
		UScalebornRiderAnimationComponent* Component = Pawn ? Pawn->FindComponentByClass<UScalebornRiderAnimationComponent>() : nullptr;
		if (!Component || Component->GetWorld() != World)
		{
			UE_LOG(LogBladePreviewFixture, Error, TEXT("BLADE_PREVIEW_REJECTED owner"));
			return;
		}

		const FString Root = FString::Printf(TEXT("/Game/Scaleborn/Verification/BladeFootPreview_%s"), *Slot.Right(8));
		UAnimSequence* PreviewClips[2];
		UAnimSequence* ExistingClips[2];
		for (int32 Index = 0; Index < 2; ++Index)
		{
			const FString Package = Root / AssetNames[Index];
			const FString Object = Package + TEXT(".") + AssetNames[Index];
			PreviewClips[Index] = FindObject<UAnimSequence>(nullptr, *Object);
			ExistingClips[Index] = Component->GetPairedAnimation(ClipKeys[Index]);
			const FString Filename = FPackageName::LongPackageNameToFilename(Package, FPackageName::GetAssetPackageExtension());
			if (!PreviewClips[Index] || !ExistingClips[Index] || ExistingClips[Index]->GetPathName() != OriginalAssetPaths[Index]
				|| FPlatformFileManager::Get().GetPlatformFile().FileExists(*Filename))
			{
				UE_LOG(LogBladePreviewFixture, Error, TEXT("BLADE_PREVIEW_REJECTED asset %d"), Index);
				return;
			}
		}

		FixtureWorld = World;
		FixtureOwner = Component;
		for (int32 Index = 0; Index < 2; ++Index)
		{
			OriginalClips[Index].Reset(ExistingClips[Index]);
		}
		FString MetadataOptIn;
		const bool bMetadataRequested = FParse::Value(FCommandLine::Get(), TEXT("ScalebornBladePreviewMetadata="), MetadataOptIn);
		if (bMetadataRequested)
		{
			UScalebornGroundMotion* Ground = World->GetSubsystem<UScalebornGroundMotion>();
			if (MetadataOptIn != Slot || !Ground || !Ground->RegisterBladePreviewAliases(ExistingClips, PreviewClips, Root))
			{
				UE_LOG(LogBladePreviewFixture, Error, TEXT("BLADE_PREVIEW_REJECTED metadata"));
				RestoreOriginalClips(World);
				return;
			}
			AliasOwner = Ground;
			bAliasWasRegistered = true;
			for (int32 Index = 0; Index < 2; ++Index) PreviewClipsHeld[Index].Reset(PreviewClips[Index]);
			if (Ground->FindClip(*PreviewClips[0]) == nullptr || Ground->FindClip(*PreviewClips[1]) == nullptr)
			{
				UE_LOG(LogBladePreviewFixture, Error, TEXT("BLADE_PREVIEW_REJECTED metadata lookup"));
				RestoreOriginalClips(World);
				return;
			}
			UE_LOG(LogBladePreviewFixture, Display, TEXT("BLADE_PREVIEW_METADATA_REGISTERED slot=%s"), *Slot);
		}
		for (int32 Index = 0; Index < 2; ++Index)
		{
			Component->RegisterExecutionAnimation(ClipKeys[Index], PreviewClips[Index]);
		}
		if (Component->GetPairedAnimation(ClipKeys[0]) != PreviewClips[0]
			|| Component->GetPairedAnimation(ClipKeys[1]) != PreviewClips[1])
		{
			UE_LOG(LogBladePreviewFixture, Error, TEXT("BLADE_PREVIEW_REJECTED injection"));
			RestoreOriginalClips(World);
			return;
		}

		WorldCleanupHandle = FWorldDelegates::OnWorldCleanup.AddLambda(
			[World](UWorld* CleaningWorld, bool, bool)
			{
				if (CleaningWorld == World && FixtureWorld.Get() == World)
				{
					RestoreOriginalClips(World);
				}
			});
		UE_LOG(LogBladePreviewFixture, Display, TEXT("BLADE_PREVIEW_INJECTED slot=%s root=%s"), *Slot, *Root);
	}

	FAutoConsoleCommandWithWorldAndArgs PreviewCommand(
		TEXT("scaleborn.TestBladeFootPreview"), TEXT("Isolated unsaved blade foot preview."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunPreviewCommand));
}

#endif
