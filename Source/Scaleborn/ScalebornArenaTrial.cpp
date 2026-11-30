#include "ScalebornArenaTrial.h"

#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "ScalebornBeachSentry.h"
#include "ScalebornFabGameplay.h"
#include "ScalebornPlayerController.h"
#include "ScalebornRiderInteractable.h"

AScalebornArenaTrial::AScalebornArenaTrial()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = .25f;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("ArenaCenter")));
}

void AScalebornArenaTrial::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
	if (!Pawn || Pawn->ActorHasTag(TEXT("ScalebornDragon")) || bCleared || OpeningGuards.IsEmpty()
		|| ReinforcementPosts.IsEmpty() || !IsValid(RewardPost)
		|| FVector::DistSquared(Pawn->GetActorLocation(), GetActorLocation()) > FMath::Square(1750.0)) return;

	FActorSpawnParameters Spawn;
	Spawn.OverrideLevel = GetLevel();
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
	if (Round == 1)
	{
		if (OpeningGuards.ContainsByPredicate([](const AScalebornBeachSentry* Guard)
		{
			return IsValid(Guard) && Guard->GetHealth() > 0.f;
		})) return;

		for (; NextReinforcement < ReinforcementPosts.Num(); ++NextReinforcement)
		{
			const AActor* Post = ReinforcementPosts[NextReinforcement];
			if (!IsValid(Post)) continue;
			const FVector At = Post->GetActorLocation() + FVector(0, 0, 96.0);
			AScalebornBeachSentry* Guard = GetWorld()->SpawnActor<AScalebornBeachSentry>(At, Post->GetActorRotation(), Spawn);
			if (!Guard) return;
			Guard->SetRole(Post->ActorHasTag(TEXT("ScalebornLocationShield")) ? EScalebornBeachRole::Shield : EScalebornBeachRole::Charger);
			Guard->Tags.Add(TEXT("ScalebornSoutheastArenaReinforcement"));
			SecondRoundGuards.Add(Guard);
		}
		if (SecondRoundGuards.IsEmpty()) return;
		Round = 2;
		Player->ClientMessage(TEXT("Gladiator Arena: the second round enters"));
		return;
	}

	if (SecondRoundGuards.ContainsByPredicate([](const TWeakObjectPtr<AScalebornBeachSentry>& Guard)
	{
		const AScalebornBeachSentry* Sentry = Guard.Get();
		return Sentry && Sentry->GetHealth() > 0.f;
	})) return;

	// The configured hearth is nonblocking. Its marker sits on the floor beside the brazier.
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AScalebornRiderInteractable* Hearth = GetWorld()->SpawnActor<AScalebornRiderInteractable>(
		RewardPost->GetActorLocation(), RewardPost->GetActorRotation(), Spawn);
	if (!Hearth) return;
	Hearth->Configure(EScalebornInteraction::Hearth);
	Hearth->Tags.Add(TEXT("ScalebornSoutheastArenaReward"));
	if (auto* Controller = Cast<AScalebornPlayerController>(Player)) Controller->GetFabGameplay()->AwardDefeat();
	bCleared = true;
	Player->ClientMessage(TEXT("Gladiator Arena cleared. Resupply at the winners' brazier"));
	SetActorTickEnabled(false);
}
