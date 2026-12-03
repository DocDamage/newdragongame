#include "CoreMinimal.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ScalebornPlayerController.h"
#include "ScalebornRiderAnimationComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogScalebornShoreCadenceFixture, Log, All);

namespace
{
	constexpr double MountDelta = 1.0 / 30.0;
	constexpr double ShoreDelta = 1.0 / 60.0;
	constexpr double Shore120Delta = 1.0 / 120.0;
	FDelegateHandle RestoreShoreCadenceHandle;
	FDelegateHandle ShorePoseFinalizedHandle;
	FDelegateHandle ShorePoseCleanupHandle;
	TWeakObjectPtr<USkeletalMeshComponent> ObservedShorePoseMesh;
	FDelegateHandle ShoreWorldPreHandle, ShoreWorldPostHandle;
	TWeakObjectPtr<UWorld> ObservedShoreWorld;
	TWeakObjectPtr<APawn> ObservedShorePawn;
	uint64 ShoreWorldTickSerial = 0;
	uint64 ShoreOpenWorldTick = 0;
	bool bShoreWorldTickOpen = false;


	bool GetIsolatedShoreFixtureSlot(FString& Slot)
	{
		const TCHAR* CommandLine = FCommandLine::Get();
		FString OptInSlot, Profile;
		const FString Prefix(TEXT("MasterRepairs_"));
		if (!FParse::Value(CommandLine, TEXT("ScalebornShore60AfterMount="), OptInSlot)
			|| !FParse::Value(CommandLine, TEXT("ScalebornFixtureSlot="), Slot)
			|| OptInSlot != Slot || !Slot.StartsWith(Prefix, ESearchCase::CaseSensitive)
			|| Slot.Len() != Prefix.Len() + 8
			|| !FParse::Value(CommandLine, TEXT("UserDir="), Profile)
			|| FPaths::IsRelative(Profile))
		{
			return false;
		}
		for (const TCHAR Digit : Slot.RightChop(Prefix.Len()))
		{
			if (!FChar::IsDigit(Digit) && (Digit < TEXT('a') || Digit > TEXT('f')))
			{
				return false;
			}
		}

		FString TestRoot = FPaths::Combine(FPlatformProcess::UserTempDir(), TEXT("ScalebornShoreProfiles"));
		FString EffectiveProfile = FPaths::ProjectUserDir();
		FString EffectiveSaved = FPaths::ProjectSavedDir();
		FPaths::NormalizeDirectoryName(Profile);
		FPaths::NormalizeDirectoryName(TestRoot);
		FPaths::NormalizeDirectoryName(EffectiveProfile);
		FPaths::NormalizeDirectoryName(EffectiveSaved);
		return FPaths::CollapseRelativeDirectories(Profile)
			&& FPaths::GetCleanFilename(Profile).StartsWith(TEXT("ScalebornShoreMatrix-beach-headless-1-"))
			&& FPaths::IsSamePath(FPaths::GetPath(Profile), TestRoot)
			&& FPaths::IsSamePath(Profile, EffectiveProfile)
			&& FPaths::IsSamePath(FPaths::Combine(Profile, TEXT("Saved")), EffectiveSaved);
	}

	bool IsNaturallyMounted(UWorld& World)
	{
		const auto* Player = Cast<AScalebornPlayerController>(World.GetFirstPlayerController());
		const APawn* Dragon = Player ? Player->GetPawn() : nullptr;
		if (!Dragon || !Player->IsLocalController() || !Player->IsControllingDragon())
		{
			return false;
		}
		TArray<AActor*> Attached;
		Dragon->GetAttachedActors(Attached);
		for (const AActor* Actor : Attached)
		{
			const auto* Rider = Cast<ACharacter>(Actor);
			const auto* Animation = Rider ? Rider->FindComponentByClass<UScalebornRiderAnimationComponent>() : nullptr;
			if (Animation && Animation->IsSeated() && !Animation->IsRideTransitionActive())
			{
				return true;
			}
		}
		return false;
	}

	void SwitchShoreFixture(const TArray<FString>& Args, UWorld* World, double TargetDelta, bool bRequire120Slot)
	{
		FString Slot, OptIn120;
		if (!IsInGameThread() || !World || World->WorldType != EWorldType::PIE || !World->HasBegunPlay()
			|| World->GetNumPlayerControllers() != 1 || !Args.IsEmpty()
			|| !GetIsolatedShoreFixtureSlot(Slot)
			|| (bRequire120Slot && (!FParse::Value(FCommandLine::Get(), TEXT("ScalebornShore120AfterMount="), OptIn120) || OptIn120 != Slot))
			|| RestoreShoreCadenceHandle.IsValid()
			|| !FApp::UseFixedTimeStep() || !FMath::IsNearlyEqual(FApp::GetFixedDeltaTime(), MountDelta, 1e-6)
			|| !FMath::IsNearlyEqual(static_cast<double>(World->GetDeltaSeconds()), MountDelta, 1e-6)
			|| !IsNaturallyMounted(*World))
		{
			UE_LOG(LogScalebornShoreCadenceFixture, Warning, TEXT("Rejected shore cadence switch. Expected isolated mounted fixed-30 PIE."));
			return;
		}

		RestoreShoreCadenceHandle = FWorldDelegates::OnWorldCleanup.AddLambda(
			[World, Slot](UWorld* CleaningWorld, bool, bool)
			{
				if (CleaningWorld != World)
				{
					return;
				}
				FApp::SetFixedDeltaTime(MountDelta);
				UE_LOG(LogScalebornShoreCadenceFixture, Display, TEXT("Restored %.9f slot=%s"), MountDelta, *Slot);
				FWorldDelegates::OnWorldCleanup.Remove(RestoreShoreCadenceHandle);
				RestoreShoreCadenceHandle.Reset();
			});
		FApp::SetFixedDeltaTime(TargetDelta);
		UE_LOG(LogScalebornShoreCadenceFixture, Display, TEXT("Set %.9f -> %.9f slot=%s"), MountDelta, TargetDelta, *Slot);
	}

	void SwitchShoreFixtureTo60(const TArray<FString>& Args, UWorld* World)
	{
		SwitchShoreFixture(Args, World, ShoreDelta, false);
	}

	void SwitchShoreFixtureTo120(const TArray<FString>& Args, UWorld* World)
	{
		SwitchShoreFixture(Args, World, Shore120Delta, true);
	}

	void ClearShorePoseWitness()
	{
		if (USkeletalMeshComponent* Mesh = ObservedShorePoseMesh.Get(); Mesh && ShorePoseFinalizedHandle.IsValid())
		{
			Mesh->UnregisterOnBoneTransformsFinalizedDelegate(ShorePoseFinalizedHandle);
		}
		FWorldDelegates::OnWorldPreActorTick.Remove(ShoreWorldPreHandle);
		FWorldDelegates::OnWorldPostActorTick.Remove(ShoreWorldPostHandle);
		ShoreWorldPreHandle.Reset();
		ShoreWorldPostHandle.Reset();
		ObservedShoreWorld.Reset();
		ObservedShorePawn.Reset();
		ShoreWorldTickSerial = ShoreOpenWorldTick = 0;
		bShoreWorldTickOpen = false;
		FWorldDelegates::OnWorldCleanup.Remove(ShorePoseCleanupHandle);
		ShorePoseFinalizedHandle.Reset();
		ShorePoseCleanupHandle.Reset();
		ObservedShorePoseMesh.Reset();
	}

	void LogFinalizedShorePose()
	{
		if (!IsInGameThread()) return;
		const USkeletalMeshComponent* Mesh = ObservedShorePoseMesh.Get();
		const UWorld* World = Mesh ? Mesh->GetWorld() : nullptr;
		const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
		if (!Player || Player->GetPawn() != Mesh->GetOwner()) return;

		UE_LOG(LogScalebornShoreCadenceFixture, Display, TEXT("SHORE_FINALIZED frame=%llu component=%s revision_frame=%u world_serial=%llu"),
			static_cast<unsigned long long>(GFrameCounter), *Mesh->GetPathName(), Mesh->GetCurrentBoneTransformFrame(), static_cast<unsigned long long>(ShoreWorldTickSerial));
	}

	bool IsAuthorizedShoreDelta(const FString& Slot, const UWorld& World)
	{
		if (FMath::IsNearlyEqual(FApp::GetFixedDeltaTime(), ShoreDelta, 1e-6)
			&& FMath::IsNearlyEqual(static_cast<double>(World.GetDeltaSeconds()), ShoreDelta, 1e-6)) return true;
		FString OptIn120;
		return FParse::Value(FCommandLine::Get(), TEXT("ScalebornShore120AfterMount="), OptIn120)
			&& OptIn120 == Slot && FMath::IsNearlyEqual(FApp::GetFixedDeltaTime(), Shore120Delta, 1e-6)
			&& FMath::IsNearlyEqual(static_cast<double>(World.GetDeltaSeconds()), Shore120Delta, 1e-6);
	}

	void ControlShorePoseWitness(const TArray<FString>& Args, UWorld* World)
	{
		FString Slot, OptIn;
		if (!IsInGameThread() || !World || World->WorldType != EWorldType::PIE || !World->HasBegunPlay()
			|| World->GetNumPlayerControllers() != 1 || Args.Num() != 1 || !GetIsolatedShoreFixtureSlot(Slot)
			|| !FParse::Value(FCommandLine::Get(), TEXT("ScalebornShorePoseWitness="), OptIn) || OptIn != Slot)
		{
			UE_LOG(LogScalebornShoreCadenceFixture, Warning, TEXT("SHORE_POSE_WITNESS_REJECT fixture_guard"));
			return;
		}

		if (Args[0] == TEXT("disarm"))
		{
			const USkeletalMeshComponent* Mesh = ObservedShorePoseMesh.Get();
			if (Mesh && Mesh->GetWorld() == World)
			{
				const bool bWorldArmed = ShoreWorldPreHandle.IsValid() && ShoreWorldPostHandle.IsValid();
				ClearShorePoseWitness();
				if (bWorldArmed) UE_LOG(LogScalebornShoreCadenceFixture, Display, TEXT("SHORE_WORLD_DISARMED slot=%s"), *Slot);
				UE_LOG(LogScalebornShoreCadenceFixture, Display, TEXT("SHORE_POSE_WITNESS_DISARMED slot=%s"), *Slot);
			}
			return;
		}

		APlayerController* Controller = World->GetFirstPlayerController();
		ACharacter* Dragon = Controller ? Cast<ACharacter>(Controller->GetPawn()) : nullptr;
		USkeletalMeshComponent* Mesh = Dragon ? Dragon->GetMesh() : nullptr;
		const USkeletalMesh* Asset = Mesh ? Mesh->GetSkeletalMeshAsset() : nullptr;
		if (Args[0] != TEXT("arm") || ShorePoseFinalizedHandle.IsValid() || !RestoreShoreCadenceHandle.IsValid()
			|| !FApp::UseFixedTimeStep() || !IsAuthorizedShoreDelta(Slot, *World)
			|| !IsNaturallyMounted(*World) || !Asset || !Mesh->IsRegistered()
			|| Asset->GetPathName() != TEXT("/Game/Dragon/Meshes/SK_Dragon.SK_Dragon"))
		{
			UE_LOG(LogScalebornShoreCadenceFixture, Warning, TEXT("SHORE_POSE_WITNESS_REJECT mount_mesh_or_cadence"));
			return;
		}

		ObservedShorePoseMesh = Mesh;
		ShorePoseFinalizedHandle = Mesh->RegisterOnBoneTransformsFinalizedDelegate(
			FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateStatic(&LogFinalizedShorePose));
		if (!ShorePoseFinalizedHandle.IsValid())
		{
			ObservedShorePoseMesh.Reset();
			UE_LOG(LogScalebornShoreCadenceFixture, Warning, TEXT("SHORE_POSE_WITNESS_REJECT delegate_registration"));
			return;
		}
		FString WorldWitnessSlot;
		if (FParse::Value(FCommandLine::Get(), TEXT("ScalebornShoreWorldTickWitness="), WorldWitnessSlot))
		{
			if (WorldWitnessSlot != Slot)
			{
				ClearShorePoseWitness();
				UE_LOG(LogScalebornShoreCadenceFixture, Warning, TEXT("SHORE_WORLD_REJECT slot"));
				return;
			}
			ObservedShoreWorld = World;
			ObservedShorePawn = Dragon;
			ShoreWorldPreHandle = FWorldDelegates::OnWorldPreActorTick.AddLambda([Slot](UWorld* TickWorld, ELevelTick TickType, float Delta)
			{
				if (!IsInGameThread() || TickWorld != ObservedShoreWorld.Get()) return;
				const APlayerController* PC = TickWorld->GetFirstPlayerController();
				const bool bOwner = PC && PC->IsLocalController() && PC->GetPawn() == ObservedShorePawn.Get();
				const bool bPreviousClosed = !bShoreWorldTickOpen;
				ShoreOpenWorldTick = ++ShoreWorldTickSerial;
				bShoreWorldTickOpen = true;
				UE_LOG(LogScalebornShoreCadenceFixture, Display, TEXT("SHORE_WORLD_PRE slot=%s serial=%llu frame=%llu world=%s pawn=%s owner=%d previous_closed=%d tick_type=%d delta=%.9f"),
					*Slot, static_cast<unsigned long long>(ShoreOpenWorldTick), static_cast<unsigned long long>(GFrameCounter),
					*TickWorld->GetPathName(), *GetPathNameSafe(ObservedShorePawn.Get()), bOwner, bPreviousClosed, int32(TickType), Delta);
			});
			ShoreWorldPostHandle = FWorldDelegates::OnWorldPostActorTick.AddLambda([Slot](UWorld* TickWorld, ELevelTick TickType, float Delta)
			{
				if (!IsInGameThread() || TickWorld != ObservedShoreWorld.Get()) return;
				const APlayerController* PC = TickWorld->GetFirstPlayerController();
				const bool bOwner = PC && PC->IsLocalController() && PC->GetPawn() == ObservedShorePawn.Get();
				UE_LOG(LogScalebornShoreCadenceFixture, Display, TEXT("SHORE_WORLD_POST slot=%s serial=%llu frame=%llu world=%s pawn=%s owner=%d was_open=%d tick_type=%d delta=%.9f"),
					*Slot, static_cast<unsigned long long>(ShoreOpenWorldTick), static_cast<unsigned long long>(GFrameCounter),
					*TickWorld->GetPathName(), *GetPathNameSafe(ObservedShorePawn.Get()), bOwner, bShoreWorldTickOpen, int32(TickType), Delta);
				bShoreWorldTickOpen = false;
			});
			if (!ShoreWorldPreHandle.IsValid() || !ShoreWorldPostHandle.IsValid())
			{
				ClearShorePoseWitness();
				UE_LOG(LogScalebornShoreCadenceFixture, Warning, TEXT("SHORE_WORLD_REJECT registration"));
				return;
			}
			UE_LOG(LogScalebornShoreCadenceFixture, Display, TEXT("SHORE_WORLD_ARMED slot=%s world=%s pawn=%s"), *Slot, *World->GetPathName(), *Dragon->GetPathName());
		}
		ShorePoseCleanupHandle = FWorldDelegates::OnWorldCleanup.AddLambda([World](UWorld* CleaningWorld, bool, bool)
		{
			if (CleaningWorld == World) ClearShorePoseWitness();
		});
		UE_LOG(LogScalebornShoreCadenceFixture, Display, TEXT("SHORE_POSE_WITNESS_ARMED slot=%s component=%s"), *Slot, *Mesh->GetPathName());
	}

	FAutoConsoleCommandWithWorldAndArgs ShoreCadenceFixtureCommand(TEXT("scaleborn.TestShoreCadence60"),
		TEXT("Switch an isolated, naturally mounted shore PIE fixture from fixed 30 to fixed 60."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SwitchShoreFixtureTo60));
	FAutoConsoleCommandWithWorldAndArgs ShoreCadence120FixtureCommand(TEXT("scaleborn.TestShoreCadence120"),
		TEXT("Switch an isolated, naturally mounted shore PIE fixture from fixed 30 to fixed 120."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SwitchShoreFixtureTo120));
	FAutoConsoleCommandWithWorldAndArgs ShorePoseFixtureCommand(TEXT("scaleborn.TestShorePoseFinalization"),
		TEXT("Arm or disarm the bone-finalization witness in an isolated fixed-60 or fixed-120 shore fixture."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ControlShorePoseWitness));
}

#endif
