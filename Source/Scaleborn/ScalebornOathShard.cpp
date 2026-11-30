#include "ScalebornOathShard.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "ScalebornHUD.h"
#include "ScalebornPlayerController.h"

namespace ScalebornOath
{
	static const FShardTask ShardTasks[] = {
		{TEXT("Oath.Wreck"), NSLOCTEXT("ScalebornOath", "WreckTask", "The Drowned Watch"),
			NSLOCTEXT("ScalebornOath", "WreckClue", "Follow the tide to the ribs of a ship that never sailed home.")},
		{TEXT("Oath.Cave"), NSLOCTEXT("ScalebornOath", "CaveTask", "The Eighth Footfall"),
			NSLOCTEXT("ScalebornOath", "CaveClue", "Where daylight ends, listen for eight feet in the dark.")},
		{TEXT("Oath.Keep"), NSLOCTEXT("ScalebornOath", "KeepTask", "The Cold Crown"),
			NSLOCTEXT("ScalebornOath", "KeepClue", "Behind old battlements, a dead oath still keeps watch.")},
		{TEXT("Oath.Desert"), NSLOCTEXT("ScalebornOath", "DesertTask", "The Sandbound Toll"),
			NSLOCTEXT("ScalebornOath", "DesertClue", "Find the narrow throat where dunes swallow the road.")},
		{TEXT("Oath.Volcano"), NSLOCTEXT("ScalebornOath", "VolcanoTask", "The Ember Vigil"),
			NSLOCTEXT("ScalebornOath", "VolcanoClue", "Where the mountain bleeds fire, seek the stone that will not burn.")},
	};
	static_assert(UE_ARRAY_COUNT(ShardTasks) == ShardCount);

	TConstArrayView<FShardTask> Tasks()
	{
		return MakeArrayView(ShardTasks);
	}

	FName GateForShard(int32 Index)
	{
		return Index >= 0 && Index < ShardCount ? ShardTasks[Index].Gate : NAME_None;
	}
}

AScalebornOathShard::AScalebornOathShard()
{
	PrimaryActorTick.bCanEverTick = false;
	Pedestal = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OathPedestal"));
	SetRootComponent(Pedestal);
	Pedestal->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShardMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BladeShard"));
	ShardMesh->SetupAttachment(Pedestal);
	ShardMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("ShardGlow"));
	Glow->SetupAttachment(ShardMesh);
	Glow->SetAttenuationRadius(320.f);
}

void AScalebornOathShard::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	UpdateMesh();
}

void AScalebornOathShard::BeginPlay()
{
	Super::BeginPlay();
	RefreshGate();
}

void AScalebornOathShard::Configure(int32 Index)
{
	check(Index >= 0 && Index < ScalebornOath::ShardCount);
	ShardIndex = Index;
	UpdateMesh();
	RefreshGate();
}

void AScalebornOathShard::UpdateMesh()
{
	const int32 Piece = ShardIndex + 1;
	const FString Path = FString::Printf(TEXT("/Game/Scaleborn/Rider/Weapons/Loadouts/ShatteredShard%d/SM_ShatteredShard%d"), Piece, Piece);
	ShardMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *Path));
	Pedestal->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder")));
	Pedestal->SetWorldScale3D(FVector(1.2, 1.2, .45));
	ShardMesh->SetRelativeLocationAndRotation(FVector(0, 0, 135), FRotator(5, Piece * 31.f, -22));
	ShardMesh->SetWorldScale3D(FVector(2.10));
}

void AScalebornOathShard::RefreshGate()
{
	const auto* Player = Cast<AScalebornPlayerController>(GetWorld()->GetFirstPlayerController());
	const bool bCollected = Player && Player->HasOathShard(ShardIndex);
	const bool bOpen = Player && Player->IsOathBossDefeated(GetGateId());
	ShardMesh->SetVisibility(!bCollected);
	Glow->SetVisibility(!bCollected);
	Glow->SetLightColor(bOpen ? FLinearColor(.25f, .6f, 1.f) : FLinearColor(1.f, .26f, .10f));
	Glow->SetIntensity(bOpen ? 2900.f : 850.f);
}

FString AScalebornOathShard::GetUsePrompt(const AScalebornPlayerController& Controller) const
{
	if (Controller.HasOathShard(ShardIndex)) return FString();
	return Controller.IsOathBossDefeated(GetGateId()) ? TEXT("E / Y Claim Shattered Oath shard")
		: TEXT("Shattered Oath shard sealed. Defeat the local boss.");
}

bool AScalebornOathShard::TryClaim(AScalebornPlayerController& Controller)
{
	if (!Controller.ClaimOathShard(ShardIndex, GetGateId())) return false;
	RefreshGate();
	return true;
}

bool AScalebornPlayerController::MarkOathBossDefeated(FName GateId)
{
	if (!OathProgress || GateId.IsNone()) return false;
	for (int32 Index = 0; Index < ScalebornOath::ShardCount; ++Index)
	{
		if (GateId != ScalebornOath::GateForShard(Index)) continue;
		if (OathProgress->DefeatedGates.Contains(GateId)) return true;
		OathProgress->DefeatedGates.Add(GateId);
		for (TActorIterator<AScalebornOathShard> Shard(GetWorld()); Shard; ++Shard)
		{
			if (Shard->GetGateId() == GateId) Shard->RefreshGate();
		}
		if (auto* HUD = GetHUD<AScalebornHUD>()) HUD->NotifyOathShardReady(Index);
		SaveOathProgress();
		return true;
	}
	return false;
}

bool AScalebornPlayerController::IsOathBossDefeated(FName GateId) const
{
	return OathProgress && OathProgress->DefeatedGates.Contains(GateId);
}

bool AScalebornPlayerController::IsOptionalBossDefeated(FName BossId) const
{
	return OathProgress && OathProgress->DefeatedOptionalBosses.Contains(BossId);
}

void AScalebornPlayerController::MarkOptionalBossDefeated(FName BossId)
{
	if (OathProgress && !BossId.IsNone() && !OathProgress->DefeatedOptionalBosses.Contains(BossId))
	{
		OathProgress->DefeatedOptionalBosses.Add(BossId);
		SaveOathProgress();
	}
}

bool AScalebornPlayerController::HasOathShard(int32 Index) const
{
	return OathProgress && Index >= 0 && Index < ScalebornOath::ShardCount
		&& (OathProgress->CollectedMask & (1 << Index)) != 0;
}

int32 AScalebornPlayerController::GetOathShardCount() const
{
	int32 Count = 0;
	for (int32 Index = 0; Index < ScalebornOath::ShardCount; ++Index)
	{
		if (HasOathShard(Index)) ++Count;
	}
	return Count;
}

bool AScalebornPlayerController::ClaimOathShard(int32 Index, FName GateId)
{
	if (!IsOathBossDefeated(GateId) || GateId != ScalebornOath::GateForShard(Index) || HasOathShard(Index)) return false;
	OathProgress->CollectedMask |= (1 << Index);
	const int32 Count = GetOathShardCount();
	if (Count == ScalebornOath::ShardCount)
	{
		if (auto* Inventory = TrackedInventory.Get()) Inventory->SetOathRestored(true);
	}
	if (auto* HUD = GetHUD<AScalebornHUD>()) HUD->NotifyOathShardClaimed(Count);
	SaveOathProgress();
	return true;
}
