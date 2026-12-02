#include "ScalebornWorldBoss.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "HAL/IConsoleManager.h"
#include "ScalebornCollision.h"

namespace
{
	TAutoConsoleVariable<bool> SkeletalHitTargets(TEXT("scaleborn.Boss.SkeletalHitTargets"), false,
		TEXT("Use animated visibility-query hit regions for Infernal and Ironhide. Set before the encounter streams in."));

	struct FHitRegion
	{
		const TCHAR* Part;
		const TCHAR* From;
		const TCHAR* To;
		float Radius;
	};

	// World-space dimensions for these two imported profiles. Wings, horns and gear do not receive target shapes.
	const FHitRegion Infernal[] = {
		{TEXT("Head"), TEXT("Bip01-Head"), TEXT("Bip01-HeadNub"), 25.f},
		{TEXT("UpperBody"), TEXT("Bip01-Spine1"), TEXT("Bip01-Spine3"), 55.f},
		{TEXT("LowerBody"), TEXT("Bip01-Pelvis"), TEXT("Bip01-Spine1"), 47.f},
		{TEXT("LeftArm"), TEXT("Bip01-L-UpperArm"), TEXT("Bip01-L-Forearm"), 22.f},
		{TEXT("RightArm"), TEXT("Bip01-R-UpperArm"), TEXT("Bip01-R-Forearm"), 22.f},
		{TEXT("LeftForearm"), TEXT("Bip01-L-Forearm"), TEXT("Bip01-L-Hand"), 19.f},
		{TEXT("RightForearm"), TEXT("Bip01-R-Forearm"), TEXT("Bip01-R-Hand"), 19.f},
		{TEXT("LeftLeg"), TEXT("Bip01-L-Thigh"), TEXT("Bip01-L-Calf"), 27.f},
		{TEXT("RightLeg"), TEXT("Bip01-R-Thigh"), TEXT("Bip01-R-Calf"), 27.f},
		{TEXT("LeftCalf"), TEXT("Bip01-L-Calf"), TEXT("Bip01-L-Foot"), 19.f},
		{TEXT("RightCalf"), TEXT("Bip01-R-Calf"), TEXT("Bip01-R-Foot"), 19.f},
	};
	const FHitRegion Ironhide[] = {
		{TEXT("Head"), TEXT("neck_01"), TEXT("head"), 21.f},
		{TEXT("UpperBody"), TEXT("spine_01"), TEXT("spine_03"), 61.f},
		{TEXT("LowerBody"), TEXT("pelvis"), TEXT("spine_01"), 49.f},
		{TEXT("LeftArm"), TEXT("upperarm_l"), TEXT("lowerarm_l"), 30.f},
		{TEXT("RightArm"), TEXT("upperarm_r"), TEXT("lowerarm_r"), 30.f},
		{TEXT("LeftForearm"), TEXT("lowerarm_l"), TEXT("hand_l"), 27.f},
		{TEXT("RightForearm"), TEXT("lowerarm_r"), TEXT("hand_r"), 27.f},
		{TEXT("LeftLeg"), TEXT("thigh_l"), TEXT("calf_l"), 30.f},
		{TEXT("RightLeg"), TEXT("thigh_r"), TEXT("calf_r"), 30.f},
		{TEXT("LeftCalf"), TEXT("calf_l"), TEXT("foot_l"), 24.f},
		{TEXT("RightCalf"), TEXT("calf_r"), TEXT("foot_r"), 24.f},
	};

	TConstArrayView<FHitRegion> Profile(EScalebornBoss Boss)
	{
		if (Boss == EScalebornBoss::Infernal) return MakeArrayView(Infernal);
		if (Boss == EScalebornBoss::Ironhide) return MakeArrayView(Ironhide);
		return {};
	}
}

void AScalebornWorldBoss::ConfigureHitTargets()
{
	DisableHitTargets();
	for (UCapsuleComponent* Target : HitTargets) Target->DestroyComponent();
	HitTargets.Reset();
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ScalebornCollision::Projectile, ECR_Block);
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPose;
	const auto Regions = Profile(Kind);
	if (!IsSkeletalHitTargetPilotEnabled() || Regions.IsEmpty()) return;

	auto* BossMesh = GetMesh();
	for (const FHitRegion& Region : Regions)
	{
		if (BossMesh->GetBoneIndex(Region.From) == INDEX_NONE || BossMesh->GetBoneIndex(Region.To) == INDEX_NONE)
		{
			UE_LOG(LogTemp, Warning, TEXT("%s hit regions missing joint for %s (%s to %s)"),
				*GetName(), Region.Part, Region.From, Region.To);
			return;
		}
	}
	for (const FHitRegion& Region : Regions)
	{
		auto* Target = NewObject<UCapsuleComponent>(this, FName(*FString::Printf(TEXT("Damage%s"), Region.Part)));
		Target->SetupAttachment(GetRootComponent());
		Target->SetAbsolute(false, false, true);
		Target->SetGenerateOverlapEvents(false);
		Target->SetCollisionObjectType(ECC_WorldDynamic);
		Target->SetCollisionResponseToAllChannels(ECR_Ignore);
		Target->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Target->SetCollisionResponseToChannel(ScalebornCollision::Projectile, ECR_Block);
		Target->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Target->InitCapsuleSize(Region.Radius, Region.Radius);
		AddInstanceComponent(Target);
		Target->RegisterComponent();
		HitTargets.Add(Target);
	}
	BossMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	HitTargetPoseHandle = BossMesh->RegisterOnBoneTransformsFinalizedDelegate(
		FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &AScalebornWorldBoss::UpdateHitTargets));
	UpdateHitTargets();
}

void AScalebornWorldBoss::UpdateHitTargets()
{
	if (Health <= 0.f || bRouteDormant) return;
	const auto Regions = Profile(Kind);
	const auto* BossMesh = GetMesh();
	for (int32 Index = 0; Index < HitTargets.Num(); ++Index)
	{
		const FHitRegion& Region = Regions[Index];
		auto* Target = HitTargets[Index].Get();
		const FVector A = BossMesh->GetBoneLocation(Region.From);
		const FVector B = BossMesh->GetBoneLocation(Region.To);
		const FVector Span = B - A;
		if (Span.IsNearlyZero()) continue;
		const float HalfHeight = .5f * Span.Length() + Region.Radius;
		Target->SetWorldLocationAndRotation((A + B) * .5, FQuat::FindBetweenNormals(FVector::UpVector, Span.GetSafeNormal()));
		if (!FMath::IsNearlyEqual(Target->GetUnscaledCapsuleHalfHeight(), HalfHeight, .5f))
			Target->SetCapsuleHalfHeight(HalfHeight, false);
		if (Target->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
			Target->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	}
	if (GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Visibility) != ECR_Ignore
		&& HitTargets[0]->GetCollisionEnabled() == ECollisionEnabled::QueryOnly
		&& HitTargets[1]->GetCollisionEnabled() == ECollisionEnabled::QueryOnly)
	{
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
		GetCapsuleComponent()->SetCollisionResponseToChannel(ScalebornCollision::Projectile, ECR_Ignore);
	}
}

bool AScalebornWorldBoss::IsSkeletalHitTargetPilotEnabled()
{
	return SkeletalHitTargets.GetValueOnGameThread();
}

bool AScalebornWorldBoss::UsesSkeletalHitTargets() const
{
	return !HitTargets.IsEmpty() && GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Visibility) == ECR_Ignore;
}

bool AScalebornWorldBoss::AcceptsHitComponent(const UPrimitiveComponent* Component) const
{
	if (!UsesSkeletalHitTargets()) return true;
	const auto* Part = Cast<UCapsuleComponent>(Component);
	return Part && HitTargets.Contains(Part) && Part->IsQueryCollisionEnabled();
}

void AScalebornWorldBoss::DisableHitTargets()
{
	if (HitTargetPoseHandle.IsValid())
	{
		GetMesh()->UnregisterOnBoneTransformsFinalizedDelegate(HitTargetPoseHandle);
		HitTargetPoseHandle.Reset();
	}
	for (UCapsuleComponent* Target : HitTargets) Target->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AScalebornWorldBoss::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	DisableHitTargets();
	Super::EndPlay(EndPlayReason);
}
