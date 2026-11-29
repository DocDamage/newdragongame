#include "ScalebornOathShard.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "ScalebornPlayerController.h"

namespace ScalebornOath
{
	const TCHAR* const Gates[] = {TEXT("Oath.Wreck"), TEXT("Oath.Cave"), TEXT("Oath.Keep"),
		TEXT("Oath.Desert"), TEXT("Oath.Volcano")};
	static_assert(UE_ARRAY_COUNT(Gates) == ShardCount);
	const FString SaveSlot(TEXT("ScalebornShatteredOath"));

	FName GateForShard(int32 Index)
	{
		return Index >= 0 && Index < ShardCount ? FName(Gates[Index]) : NAME_None;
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

void AScalebornPlayerController::LoadOathProgress()
{
	if (GetWorld()->WorldType != EWorldType::PIE && UGameplayStatics::DoesSaveGameExist(ScalebornOath::SaveSlot, 0))
	{
		OathProgress = Cast<UScalebornOathProgress>(UGameplayStatics::LoadGameFromSlot(ScalebornOath::SaveSlot, 0));
	}
	if (!OathProgress) OathProgress = NewObject<UScalebornOathProgress>(this);
}

void AScalebornPlayerController::SaveOathProgress()
{
	if (GetWorld()->WorldType != EWorldType::PIE && !UGameplayStatics::SaveGameToSlot(OathProgress, ScalebornOath::SaveSlot, 0))
	{
		UE_LOG(LogTemp, Warning, TEXT("Could not save Shattered Oath progress"));
	}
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
	SaveOathProgress();
	return true;
}
