#include "CoreMinimal.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "GameFramework/Character.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ScalebornMountedPilotGuard.h"
#include "ScalebornDragonActionComponent.h"
#include "ScalebornPlayerController.h"
#include "ScalebornRiderAnimationComponent.h"
#include "UObject/UnrealType.h"

// Editor-only fixture: this switch is unrelated to shoreline movement.
namespace ScalebornMountedPilotFixture
{
	FDelegateHandle CleanupHandle;
	FDelegateHandle PoseHandle;
	TWeakObjectPtr<USkeletalMeshComponent> ObservedMesh;
	void Settings(const TArray<FString>& Args, UWorld* World)
	{
		FString Slot;
		if (!IsInGameThread() || !World || World->WorldType != EWorldType::Editor || World->HasBegunPlay()
			|| !Args.IsEmpty() || !ScalebornMountedPilotGuard::GetFixtureSlot(Slot) || World->GetOutermost()->GetName() != TEXT("/Engine/Maps/Entry"))
		{
			UE_LOG(LogTemp, Warning, TEXT("MOUNTED_PILOT_SETTINGS_REJECTED scope world=%s"), *GetPathNameSafe(World));
			return;
		}
		UClass* SettingsClass = FindObject<UClass>(nullptr, TEXT("/Script/UnrealEd.EditorLoadingSavingSettings"));
		const FBoolProperty* AutoSave = SettingsClass ? FindFProperty<FBoolProperty>(SettingsClass, TEXT("bAutoSaveEnable")) : nullptr;
		const UObject* SettingsObject = SettingsClass ? SettingsClass->GetDefaultObject() : nullptr;
		if (!SettingsObject || !AutoSave || AutoSave->GetPropertyValue_InContainer(SettingsObject))
		{
			UE_LOG(LogTemp, Warning, TEXT("MOUNTED_PILOT_SETTINGS_REJECTED autosave state"));
			return;
		}
		const FString Directory = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("MountedPilotWitness"));
		const FString File = FPaths::Combine(Directory, Slot + TEXT(".txt"));
		const FString Body = FString::Printf(TEXT("%s\n%u\nautosave=false\n"), *Slot, FPlatformProcess::GetCurrentProcessId());
		if (!IFileManager::Get().MakeDirectory(*Directory, true)
			|| !FFileHelper::SaveStringToFile(Body, *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,
				&IFileManager::Get(), FILEWRITE_NoReplaceExisting)) return;
		UE_LOG(LogTemp, Display, TEXT("MOUNTED_PILOT_SETTINGS slot=%s autosave=0"), *Slot);
	}

	void ChangeCadence(const TArray<FString>& Args, UWorld* World)
	{
		FString Slot;
		if (!IsInGameThread() || !World || World->WorldType != EWorldType::PIE || !World->HasBegunPlay()
			|| World->GetNumPlayerControllers() != 1 || Args.Num() != 1 || !ScalebornMountedPilotGuard::GetFixtureSlot(Slot)
			|| CleanupHandle.IsValid() || !FApp::UseFixedTimeStep()
			|| !FMath::IsNearlyEqual(FApp::GetFixedDeltaTime(), 1.0 / 30.0, 1e-6)
			|| !FMath::IsNearlyEqual(static_cast<double>(World->GetDeltaSeconds()), 1.0 / 30.0, 1e-6)) return;
		const int32 FPS = Args[0] == TEXT("30") ? 30 : Args[0] == TEXT("60") ? 60 : Args[0] == TEXT("120") ? 120 : 0;
		if (FPS == 0) return;
		const auto* PC = Cast<AScalebornPlayerController>(World->GetFirstPlayerController());
		const auto* Dragon = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
		if (!PC || !PC->IsLocalController() || !PC->IsControllingDragon() || !Dragon) return;
		TArray<AActor*> Attached; Dragon->GetAttachedActors(Attached);
		int32 Seated = 0;
		for (const AActor* Actor : Attached)
		{
			const auto* Rider = Cast<ACharacter>(Actor);
			const auto* Anim = Rider ? Rider->FindComponentByClass<UScalebornRiderAnimationComponent>() : nullptr;
			if (Anim && Anim->IsSeated() && !Anim->IsRideTransitionActive()) ++Seated;
		}
		if (Seated != 1) return;
		USkeletalMeshComponent* Mesh = Dragon->GetMesh();
		const USkeletalMesh* Asset = Mesh ? Mesh->GetSkeletalMeshAsset() : nullptr;
		if (!Mesh || !Mesh->IsRegistered() || !Asset || Asset->GetPathName() != TEXT("/Game/Dragon/Meshes/SK_Dragon.SK_Dragon")) return;
		ObservedMesh = Mesh;
		PoseHandle = Mesh->RegisterOnBoneTransformsFinalizedDelegate(FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateLambda([]()
		{
			const USkeletalMeshComponent* PoseMesh = ObservedMesh.Get();
			const UWorld* PoseWorld = PoseMesh ? PoseMesh->GetWorld() : nullptr;
			const APlayerController* Player = PoseWorld ? PoseWorld->GetFirstPlayerController() : nullptr;
			if (!IsInGameThread() || !Player || Player->GetPawn() != PoseMesh->GetOwner()) return;
			UE_LOG(LogTemp, Display, TEXT("MOUNTED_PILOT_FINALIZED frame=%llu mesh=%s revision=%u"),
				static_cast<unsigned long long>(GFrameCounter), *PoseMesh->GetPathName(), PoseMesh->GetCurrentBoneTransformFrame());
		}));
		if (!PoseHandle.IsValid()) { ObservedMesh.Reset(); return; }
		CleanupHandle = FWorldDelegates::OnWorldCleanup.AddLambda([World, Slot](UWorld* CleaningWorld, bool, bool)
		{
			if (CleaningWorld != World) return;
			if (USkeletalMeshComponent* CleanupMesh = ObservedMesh.Get()) CleanupMesh->UnregisterOnBoneTransformsFinalizedDelegate(PoseHandle);
			PoseHandle.Reset(); ObservedMesh.Reset();
			FApp::SetFixedDeltaTime(1.0 / 30.0);
			UE_LOG(LogTemp, Display, TEXT("MOUNTED_PILOT_CADENCE_RESTORED slot=%s delta=%.9f"), *Slot, 1.0 / 30.0);
			FWorldDelegates::OnWorldCleanup.Remove(CleanupHandle); CleanupHandle.Reset();
		});
		if (!CleanupHandle.IsValid())
		{
			Mesh->UnregisterOnBoneTransformsFinalizedDelegate(PoseHandle);
			PoseHandle.Reset(); ObservedMesh.Reset();
			return;
		}
		FApp::SetFixedDeltaTime(1.0 / FPS);
		UE_LOG(LogTemp, Display, TEXT("MOUNTED_PILOT_CADENCE slot=%s fps=%d frame=%llu delta=%.9f"), *Slot, FPS,
			static_cast<unsigned long long>(GFrameCounter), 1.0 / FPS);
	}
	void State(const TArray<FString>& Args, UWorld* World)
	{
		FString Slot;
		if (!IsInGameThread() || !World || World->WorldType != EWorldType::PIE || !World->HasBegunPlay()
			|| World->GetNumPlayerControllers() != 1 || !Args.IsEmpty() || !ScalebornMountedPilotGuard::GetFixtureSlot(Slot)) return;
		const auto* PC = Cast<AScalebornPlayerController>(World->GetFirstPlayerController());
		const auto* Dragon = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
		const auto* Actions = Dragon ? Dragon->FindComponentByClass<UScalebornDragonActionComponent>() : nullptr;
		const auto* Mesh = Dragon ? Dragon->GetMesh() : nullptr;
		IConsoleVariable* Lock = IConsoleManager::Get().FindConsoleVariable(TEXT("scaleborn.Locomotion.DragonFootLock"), false);
		IConsoleVariable* Stride = IConsoleManager::Get().FindConsoleVariable(TEXT("scaleborn.Locomotion.DragonStride"), false);
		IConsoleVariable* Template = IConsoleManager::Get().FindConsoleVariable(TEXT("scaleborn.Locomotion.TemplateBlend"), false);
		IConsoleVariable* Rider = IConsoleManager::Get().FindConsoleVariable(TEXT("scaleborn.Locomotion.RiderRate"), false);
		if (!PC || !PC->IsLocalController() || !PC->IsControllingDragon() || !Actions || !Mesh || !Lock || !Stride || !Template || !Rider) return;
		ScalebornMountedPilotGuard::ObservePhase(*Dragon, *Mesh);
		UE_LOG(LogTemp, Display, TEXT("MOUNTED_PILOT_STATE frame=%llu slot=%s mesh=%s action=%s foot=%d stride=%d template=%d rider_rate=%d"),
			static_cast<unsigned long long>(GFrameCounter), *Slot, *Mesh->GetPathName(), *Actions->GetCurrentAction().ToString(),
			Lock->GetInt(), Stride->GetInt(), Template->GetInt(), Rider->GetInt());
	}
	FAutoConsoleCommandWithWorldAndArgs Command(TEXT("scaleborn.TestMountedPilotCadence"),
		TEXT("Set a verified mounted pilot fixture to fixed 30, 60 or 120 Hz."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ChangeCadence));
	FAutoConsoleCommandWithWorldAndArgs SettingsCommand(TEXT("scaleborn.TestMountedPilotSettings"),
		TEXT("Verify disabled autosave before this isolated mounted pilot starts."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Settings));
	FAutoConsoleCommandWithWorldAndArgs StateCommand(TEXT("scaleborn.TestMountedPilotState"),
		TEXT("Observe mounted pilot ownership and exact correction flags for the current frame."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&State));
}
#endif
