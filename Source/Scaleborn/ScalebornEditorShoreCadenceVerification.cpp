#include "CoreMinimal.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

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
	FDelegateHandle RestoreShoreCadenceHandle;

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

	void SwitchShoreFixtureTo60(const TArray<FString>& Args, UWorld* World)
	{
		FString Slot;
		if (!IsInGameThread() || !World || World->WorldType != EWorldType::PIE || !World->HasBegunPlay()
			|| World->GetNumPlayerControllers() != 1 || !Args.IsEmpty()
			|| !GetIsolatedShoreFixtureSlot(Slot) || RestoreShoreCadenceHandle.IsValid()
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
		FApp::SetFixedDeltaTime(ShoreDelta);
		UE_LOG(LogScalebornShoreCadenceFixture, Display, TEXT("Set %.9f -> %.9f slot=%s"), MountDelta, ShoreDelta, *Slot);
	}

	FAutoConsoleCommandWithWorldAndArgs ShoreCadenceFixtureCommand(TEXT("scaleborn.TestShoreCadence60"),
		TEXT("Switch an isolated, naturally mounted shore PIE fixture from fixed 30 to fixed 60."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SwitchShoreFixtureTo60));
}

#endif
