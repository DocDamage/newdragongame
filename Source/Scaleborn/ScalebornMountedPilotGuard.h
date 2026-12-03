#pragma once

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "CoreMinimal.h"
#include "HAL/PlatformProcess.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

class ACharacter;
class USkeletalMeshComponent;
namespace ScalebornMountedPilotGuard
{
	void ObservePhase(const ACharacter& Character, const USkeletalMeshComponent& Mesh);
	inline bool GetFixtureSlot(FString& Slot)
	{
		FString Probe, Profile;
		const TCHAR* Cmd = FCommandLine::Get();
		if (!FParse::Param(Cmd, TEXT("nop4")) || !FParse::Value(Cmd, TEXT("ScalebornFixtureSlot="), Slot)
			|| !FParse::Value(Cmd, TEXT("ScalebornMountedPilot="), Probe) || Slot != Probe
			|| !Slot.StartsWith(TEXT("MountedPilot_"), ESearchCase::CaseSensitive) || Slot.Len() != 21
			|| !FParse::Value(Cmd, TEXT("UserDir="), Profile) || FPaths::IsRelative(Profile)) return false;
		for (const TCHAR Digit : Slot.Right(8))
			if (!FChar::IsDigit(Digit) && (Digit < TEXT('a') || Digit > TEXT('f'))) return false;
		FString Effective = FPaths::ProjectUserDir();
		FString Saved = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
		FString Parent = FPaths::GetPath(Profile), Temp = FPlatformProcess::UserTempDir();
		FPaths::NormalizeDirectoryName(Profile); FPaths::NormalizeDirectoryName(Effective);
		FPaths::NormalizeDirectoryName(Parent); FPaths::NormalizeDirectoryName(Temp);
		FPaths::NormalizeDirectoryName(Saved);
		return FPaths::CollapseRelativeDirectories(Profile) && FPaths::IsSamePath(Profile, Effective)
			&& FPaths::IsSamePath(Parent, Temp)
			&& FPaths::GetCleanFilename(Profile) == FString::Printf(TEXT("ScalebornMountedPilot_%s"), *Slot.Right(8))
			&& FPaths::IsSamePath(FPaths::Combine(Profile, TEXT("Saved")), Saved);
	}
}
#endif
