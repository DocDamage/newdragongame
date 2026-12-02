#include "CoreMinimal.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ScalebornArrow.h"
#include "ScalebornWorldBoss.h"
#include "TimerManager.h"

namespace
{
	constexpr float TestDamage = 18.f;

	AScalebornArrow* Fire(UWorld& World, APawn& Rider, const FVector& Origin, const FVector& Direction)
	{
		FActorSpawnParameters Params;
		Params.Owner = &Rider;
		Params.Instigator = &Rider;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		auto* Arrow = World.SpawnActor<AScalebornArrow>(Origin, Direction.Rotation(), Params);
		if (Arrow) Arrow->Launch(nullptr, Direction, nullptr, TestDamage);
		return Arrow;
	}

	void VerifyProjectile(const TArray<FString>& Args, UWorld* World)
	{
		FString Slot;
		FParse::Value(FCommandLine::Get(), TEXT("ScalebornFixtureSlot="), Slot);
		if (!World || World->WorldType != EWorldType::PIE || !Slot.StartsWith(TEXT("BossProjectile")) || Args.Num() != 1) return;
		APlayerController* Player = World->GetFirstPlayerController();
		APawn* Rider = Player ? Player->GetPawn() : nullptr;
		if (!Rider) return;

		AScalebornWorldBoss* Boss = nullptr;
		for (TActorIterator<AScalebornWorldBoss> It(World); It; ++It)
			if (It->GetEncounterId() == FName(*Args[0])) { Boss = *It; break; }
		if (!Boss || !Boss->UsesSkeletalHitTargets())
		{
			UE_LOG(LogTemp, Error, TEXT("SCALEBORN_BOSS_PROJECTILE missing active hit regions for %s"), *Args[0]);
			return;
		}

		TInlineComponentArray<UCapsuleComponent*> Capsules(Boss);
		FVector Start, Direction;
		FHitResult Hit;
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornProjectileFixture), false, Rider);
		for (const auto* Part : Capsules)
		{
			if (!Boss->AcceptsHitComponent(Part) || !Part->GetName().Contains(TEXT("Body"))) continue;
			for (int32 Index = 0; Index < 8; ++Index)
			{
				Direction = FRotator(0.f, Index * 45.f, 0.f).Vector();
				Start = Part->GetComponentLocation() - Direction * 440.0;
				if (World->LineTraceSingleByChannel(Hit, Start, Part->GetComponentLocation(), ECC_Visibility, Query)
					&& Hit.GetActor() == Boss && Boss->AcceptsHitComponent(Hit.GetComponent()) && Hit.Distance > 190.0) break;
				Hit = FHitResult();
			}
			if (Hit.bBlockingHit) break;
		}
		if (!Hit.bBlockingHit)
		{
			UE_LOG(LogTemp, Error, TEXT("SCALEBORN_BOSS_PROJECTILE no clear firing lane for %s"), *Args[0]);
			return;
		}

		AActor* Cover = World->SpawnActor<AActor>();
		auto* Box = NewObject<UBoxComponent>(Cover);
		Box->InitBoxExtent(FVector(12, 80, 100));
		Box->SetMobility(EComponentMobility::Movable);
		Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		Cover->SetRootComponent(Box);
		Cover->AddInstanceComponent(Box);
		Box->RegisterComponent();
		Cover->SetActorLocationAndRotation(Start + Direction * 125.0, Direction.Rotation());

		const float Health = Boss->GetHealth();
		const bool bTick = Boss->IsActorTickEnabled();
		const float AnimRate = Boss->GetMesh()->GlobalAnimRateScale;
		Boss->SetActorTickEnabled(false);
		Boss->GetMesh()->GlobalAnimRateScale = 0.f;
		auto* CoveredArrow = Fire(*World, *Rider, Start, Direction);
		FTimerHandle CoverTimer;
		World->GetTimerManager().SetTimer(CoverTimer, [World, Boss = TWeakObjectPtr<AScalebornWorldBoss>(Boss),
			Rider = TWeakObjectPtr<APawn>(Rider), Cover = TWeakObjectPtr<AActor>(Cover),
			CoveredArrow = TWeakObjectPtr<AScalebornArrow>(CoveredArrow), Start, Direction, Health, bTick, AnimRate]
		{
			if (!Boss.IsValid() || !Rider.IsValid() || !Cover.IsValid()) return;
			const bool bCovered = CoveredArrow.IsValid() && CoveredArrow->GetAttachParentActor() == Cover.Get()
				&& FMath::IsNearlyEqual(Boss->GetHealth(), Health, .01f);
			Cover->Destroy();
			if (CoveredArrow.IsValid()) CoveredArrow->Destroy();
			auto* Arrow = Fire(*World, *Rider.Get(), Start, Direction);
			FTimerHandle HitTimer;
			World->GetTimerManager().SetTimer(HitTimer, [Boss, Arrow = TWeakObjectPtr<AScalebornArrow>(Arrow), Health, bTick, AnimRate, bCovered]
			{
				if (!Boss.IsValid()) return;
				const USceneComponent* Parent = Arrow.IsValid() ? Arrow->GetRootComponent()->GetAttachParent() : nullptr;
				const auto* Part = Cast<UPrimitiveComponent>(Parent);
				const float Damage = Health - Boss->GetHealth();
				const bool bHit = Part && Part->GetOwner() == Boss.Get() && Boss->AcceptsHitComponent(Part);
				UE_LOG(LogTemp, Display, TEXT("SCALEBORN_BOSS_PROJECTILE %s %s covered=%d damage=%.2f component=%s"),
					bCovered && bHit && FMath::IsNearlyEqual(Damage, TestDamage, .01f) ? TEXT("PASS") : TEXT("FAIL"),
					*Boss->GetEncounterId().ToString(), bCovered, Damage, *GetNameSafe(Part));
				if (Arrow.IsValid()) Arrow->Destroy();
				Boss->GetMesh()->GlobalAnimRateScale = AnimRate;
				Boss->SetActorTickEnabled(bTick);
			}, .3f, false);
		}, .3f, false);
	}

	FAutoConsoleCommandWithWorldAndArgs ProjectileVerification(TEXT("scaleborn.TestBossProjectile"),
		TEXT("Use the isolated PIE fixture to compare covered and exposed arrow paths for a live boss."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&VerifyProjectile));
}

#endif
