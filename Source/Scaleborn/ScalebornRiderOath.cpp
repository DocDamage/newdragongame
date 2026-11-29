#include "ScalebornRiderActionComponent.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "ScalebornOathShard.h"
#include "ScalebornPlayerController.h"
#include "ScalebornRiderAnimationComponent.h"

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

void UScalebornRiderActionComponent::UpdateOathHiltProp()
{
	if (!OathHiltMesh || !Rider || !Rider->GetMesh()) return;
	const bool bCreateProp = !StowedOath;
	if (bCreateProp)
	{
		StowedOath = MakeProp(TEXT("ShatteredOathHilt"), OathHiltMesh);
		StowedOath->AttachToComponent(Rider->GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("pelvis"));
	}
	const bool bRestored = HasRestoredOath() && RestoredOathMesh;
	UStaticMesh* Desired = bRestored ? RestoredOathMesh.Get() : OathHiltMesh.Get();
	if (bCreateProp || StowedOath->GetStaticMesh() != Desired)
	{
		StowedOath->SetStaticMesh(Desired);
		StowedOath->SetRelativeTransform(bRestored ? FTransform(FRotator(135, 0, 55), FVector(-10, 10, -8))
			: FTransform(FRotator(165, 22, -16), FVector(3, 19, -4)));
	}
	StowedOath->SetVisibility(EquippedWeapon != EScalebornRiderWeapon::ShatteredOath);
}

void UScalebornRiderActionComponent::RefreshShatteredOath()
{
	if (EquippedWeapon == EScalebornRiderWeapon::ShatteredOath) SetEquippedWeapon(EquippedWeapon);
	UpdateOathHiltProp();
}

bool UScalebornRiderActionComponent::BeginOathStrike(const FAttackRequest& Request, int32 Index)
{
	const bool bRestored = HasRestoredOath() && RestoredOathMesh;
	const FName BasicClips[] = {TEXT("Fab/CloseCombat/SabreAdvance"), TEXT("Fab/CloseCombat/SabreSweep"), TEXT("Fab/CloseCombat/SabreSlash")};
	const FName SwordClips[] = {TEXT("Fab/CloseCombat/SwordSlash"), TEXT("Fab/CloseCombat/SwordAdvance"), TEXT("Fab/CloseCombat/SwordSweep")};
	const FName Clip = IsAirborne() ? FName(TEXT("Fab/AgileCombat/AirSabre"))
		: bRestored ? SwordClips[Index % UE_ARRAY_COUNT(SwordClips)] : BasicClips[Index % UE_ARRAY_COUNT(BasicClips)];
	WeaponPackStrike = {bRestored ? ResolveGameplayAnimation(Clip) : Clip, 1.35f, .42f, .78f,
		bRestored ? 230.f : 112.f, bRestored ? 38.f : 9.f};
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
