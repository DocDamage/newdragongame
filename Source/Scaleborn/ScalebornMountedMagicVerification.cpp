#include "CoreMinimal.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ScalebornFabGameplay.h"
#include "ScalebornPlayerController.h"
#include "ScalebornPracticeTarget.h"
#include "ScalebornRiderActionComponent.h"

namespace
{
	void SetMountedMagicFixtureStats(const TArray<FString>& Args, UWorld* World)
	{
		FString Root;
		FString SavedDirectory = FPaths::ProjectSavedDir();
		FPaths::NormalizeDirectoryName(SavedDirectory);
		if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 2
			|| !FParse::Value(FCommandLine::Get(), TEXT("ScalebornFixtureRoot="), Root)
			|| !FPaths::GetCleanFilename(Root).StartsWith(TEXT("ScalebornMountedMagic-"))
			|| !FPaths::IsSamePath(SavedDirectory, Root / TEXT("Saved")))
			return;
		float Strength, Intelligence;
		if (!LexTryParseString(Strength, *Args[0]) || !LexTryParseString(Intelligence, *Args[1])
			|| !FMath::IsFinite(Strength) || !FMath::IsFinite(Intelligence))
			return;
		const auto* PC = Cast<AScalebornPlayerController>(World->GetFirstPlayerController());
		auto* Gameplay = PC ? PC->GetFabGameplay() : nullptr;
		TArray<AActor*> Riders;
		if (!Gameplay || !PC->GetPawn()) return;
		PC->GetPawn()->GetAttachedActors(Riders);
		const auto* Rider = Riders.FindByPredicate([](const AActor* Actor)
		{
			return Actor && Actor->FindComponentByClass<UScalebornRiderActionComponent>();
		});
		if (!Rider) return;

		FScalebornPlayerSnapshot Stats;
		Gameplay->CapturePlayerStats(Stats);
		Stats.BaseAttributes.Add(TEXT("E_attributeType::NewEnumerator4"), Strength);
		Stats.BaseAttributes.Add(TEXT("E_attributeType::NewEnumerator7"), Intelligence);
		Gameplay->RestorePlayerStats(&Stats);
		const FVector Point = (*Rider)->GetActorLocation() + (*Rider)->GetActorForwardVector() * 100 + FVector(0, 0, 16);
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (auto* Target = World->SpawnActor<AScalebornPracticeTarget>(Point, FRotator::ZeroRotator, Spawn))
		{
			// Keep the collision witness independent of the training prop's mesh and pivot.
			auto* Bounds = NewObject<UBoxComponent>(Target);
			Target->AddInstanceComponent(Bounds);
			Bounds->SetupAttachment(Target->GetRootComponent());
			Bounds->SetBoxExtent(FVector(32, 52, 90));
			Bounds->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
			Bounds->RegisterComponent();
			Target->Tags.Add(TEXT("QA.MountedMagicTarget"));
		}
		UE_LOG(LogTemp, Display, TEXT("SCALEBORN_MOUNTED_MAGIC_STATS melee=%.3f magic=%.3f"),
			UScalebornFabGameplay::ScaleRiderDamage(PC, EScalebornRiderDamage::Melee, 1.f),
			UScalebornFabGameplay::ScaleRiderDamage(PC, EScalebornRiderDamage::Magic, 1.f));
	}

	FAutoConsoleCommandWithWorldAndArgs MountedMagicFixtureStats(
		TEXT("scaleborn.TestMountedMagicStats"),
		TEXT("Set Strength and Intelligence in the isolated mounted magic PIE fixture."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SetMountedMagicFixtureStats));
}
#endif
