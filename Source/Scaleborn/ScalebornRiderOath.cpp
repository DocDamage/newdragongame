#include "ScalebornRiderActionComponent.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "ScalebornOathShard.h"
#include "ScalebornOutfitComponent.h"
#include "ScalebornPlayerController.h"
#include "ScalebornRiderAnimationComponent.h"

namespace
{
	const FVector OathCarryOffset(-10, 10, -8);
}

bool UScalebornRiderActionComponent::HasRestoredOath() const
{
	const auto* Controller = Rider ? Cast<AScalebornPlayerController>(Rider->GetController()) : nullptr;
	if (!Controller && Rider)
	{
		const APawn* Mount = Cast<APawn>(Rider->GetAttachParentActor());
		Controller = Mount ? Cast<AScalebornPlayerController>(Mount->GetController()) : nullptr;
	}
	return Controller && Controller->GetOathShardCount() == ScalebornOath::ShardCount;
}

void UScalebornRiderActionComponent::SetOathWeaponProp()
{
	const FQuat Hand = FQuat::FindBetweenNormals(FVector::UpVector, FVector(0.075, -0.057, 0.996).GetSafeNormal());
	const FVector Grip(-6.56, -.58, .13);
	HeldWeapon->SetRelativeTransform(FTransform(Hand, Grip));
}

void UScalebornRiderActionComponent::UpdateStowedOath()
{
	if (!HasRestoredOath())
	{
		if (StowedOath) StowedOath->SetVisibility(false);
		return;
	}
	if (!RestoredOathMesh || !Rider || !Rider->GetMesh()) return;
	if (!StowedOath)
	{
		StowedOath = MakeProp(TEXT("StowedShatteredOath"), RestoredOathMesh);
		StowedOath->AttachToComponent(Rider->GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("pelvis"));
		StowedOath->SetRelativeTransform(FTransform(FRotator(135, 0, 55), OathCarryOffset));
		RefreshWearableWeaponFit();
	}
	StowedOath->SetVisibility(EquippedWeapon != EScalebornRiderWeapon::ShatteredOath);
}

void UScalebornRiderActionComponent::RefreshWearableWeaponFit()
{
	if ((!Quiver && !StowedOath) || !Rider) return;
	const auto* OutfitComponent = Rider->FindComponentByClass<UScalebornOutfitComponent>();
	const FVector2f Clearance = OutfitComponent ? OutfitComponent->GetWeaponCarryClearance() : FVector2f::ZeroVector;
	if (Quiver) Quiver->SetRelativeLocation(QuiverRestOffset + QuiverOutward * Clearance.Y);
	if (StowedOath)
		StowedOath->SetRelativeLocation(OathCarryOffset + OathCarryOffset.GetSafeNormal2D() * Clearance.X);
}

void UScalebornRiderActionComponent::RefreshShatteredOath()
{
	UpdateStowedOath();
}

bool UScalebornRiderActionComponent::BeginOathStrike(const FAttackRequest& Request, int32 Index)
{
	if (!HasRestoredOath()) return false;
	const FName SwordClips[] = {TEXT("Fab/CloseCombat/SwordSlash"), TEXT("Fab/CloseCombat/SwordAdvance"), TEXT("Fab/CloseCombat/SwordSweep")};
	const FName Clip = IsAirborne() ? FName(TEXT("Fab/AgileCombat/AirSabre"))
		: SwordClips[Index % UE_ARRAY_COUNT(SwordClips)];
	WeaponPackStrike = {ResolveGameplayAnimation(Clip), 1.35f, .42f, .78f, 230.f, 38.f};
	return BeginStrike(WeaponPackStrike, Index, Request.Facing);
}

AScalebornOathShard* UScalebornRiderActionComponent::FindOathShard() const
{
	if (!CanUseActions() || !IsOnFoot() || CombatAction != ECombatAction::None || FishingPhase != EScalebornFishingPhase::Idle)
	{
		return nullptr;
	}
	const auto* Controller = Cast<AScalebornPlayerController>(Rider->GetController());
	if (!Controller) return nullptr;
	const FRotator Look(0, Controller->GetControlRotation().Yaw, 0);
	const FVector Eyes = Rider->GetActorLocation() + FVector::UpVector * 35.0;
	double Nearest = FMath::Square(188.0);
	AScalebornOathShard* Found = nullptr;
	for (TActorIterator<AScalebornOathShard> It(GetWorld()); It; ++It)
	{
		if (Controller->HasOathShard(It->GetShardIndex())) continue;
		const FVector Marker = It->GetActorLocation() + FVector::UpVector * 85.0;
		const FVector Offset = Marker - Eyes;
		const double Distance = Offset.SizeSquared();
		if (Distance >= Nearest || FVector::DotProduct(Offset.GetSafeNormal2D(), Look.Vector()) < .53) continue;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(OathShardReach), false, Rider);
		Query.AddIgnoredActor(*It);
		if (GetWorld()->LineTraceTestByChannel(Eyes, Marker, ECC_Visibility, Query)) continue;
		Nearest = Distance;
		Found = *It;
	}
	return Found;
}
