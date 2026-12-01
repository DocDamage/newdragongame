#include "ScalebornRiderActionComponent.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "ScalebornArrow.h"
#include "ScalebornRiderAnimationComponent.h"

void UScalebornRiderActionComponent::RequestShurikenThrow()
{
	if (!CanUseActions() || !IsOnFoot() || CombatAction != ECombatAction::None || FishingPhase != EScalebornFishingPhase::Idle) return;
	if (BeginCombat(ECombatAction::ShurikenThrow, TEXT("Fab/Paragon/SwordThrow"), false, 1.65f, true))
	{
		Rider->SetActorRotation(FRotator(0.f, Rider->GetControlRotation().Yaw, 0.f));
	}
}

void UScalebornRiderActionComponent::TickShurikenThrow(float Progress)
{
	if (!bImpactApplied && Progress >= .35f)
	{
		bImpactApplied = true;
		const APlayerController* Controller = Cast<APlayerController>(Rider->GetController());
		if (Controller && HeldWeapon && HeldWeapon->GetStaticMesh())
		{
			FVector View;
			FRotator Look;
			Controller->GetPlayerViewPoint(View, Look);
			FCollisionQueryParams Query(SCENE_QUERY_STAT(ScarlettShurikenAim), true, Rider);
			TArray<AActor*> AttachedActors;
			Rider->GetAttachedActors(AttachedActors);
			Query.AddIgnoredActors(AttachedActors);
			FHitResult Aim;
			const FVector AimEnd = View + Look.Vector() * 3200.0;
			const FVector Target = GetWorld()->LineTraceSingleByChannel(Aim, View, AimEnd, ECC_Visibility, Query)
				? Aim.ImpactPoint : AimEnd;
			const FVector Origin = HeldWeapon->GetComponentLocation();
			const FVector Direction = (Target - Origin).GetSafeNormal();
			if (!Direction.IsNearlyZero())
			{
				FActorSpawnParameters Spawn;
				Spawn.Owner = Rider;
				Spawn.Instigator = Rider;
				Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				if (AScalebornArrow* Star = GetWorld()->SpawnActor<AScalebornArrow>(Origin, Direction.Rotation(), Spawn))
				{
					Star->LaunchShuriken(HeldWeapon->GetStaticMesh(), Direction);
					for (AActor* Attached : AttachedActors) Star->IgnoreActor(Attached);
				}
			}
		}
	}
	if (bImpactApplied && Progress >= .66f && UsePendingQuickSwap()) return;
	if (Progress >= 1.f || (bImpactApplied && Animation->GetActiveRiderAnimation() != ActionClip))
	{
		CombatAction = ECombatAction::None;
		ClearCombo();
	}
}

FTransform UScalebornRiderActionComponent::GetChainKnifeTransform(bool bLeft, float Progress) const
{
	const USkeletalMeshComponent* Mesh = Rider->GetMesh();
	const FTransform Grip = bLeft ? LeftChainGrip : RightChainGrip;
	const FTransform Hand = Mesh->GetSocketTransform(bLeft ? TEXT("hand_l") : TEXT("hand_r"));
	FTransform Pose = Grip * Hand;
	if (!bLeft)
	{
		if (const TOptional<FVector> Goal = GetChainGrappleBladeGoal(Progress); Goal.IsSet())
		{
			const FVector Start = Pose.GetLocation();
			FVector End = Goal.GetValue();
			const FVector Direction = (End - Start).GetSafeNormal();
			if (Direction.IsNearlyZero()) return Pose;
			FHitResult Wall;
			const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScarlettChainGrappleBlade), false, Rider);
			if (GetWorld()->SweepSingleByObjectType(Wall, Start, End, FQuat::Identity,
				FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(9.f), Query))
			{
				End = Wall.Location;
			}
			Pose.SetLocation(End);
			Pose.SetRotation(FRotationMatrix::MakeFromZX(Direction, FVector::UpVector).ToQuat());
			return Pose;
		}
	}
	const uint8 HandFlag = bLeft ? 2 : 1;
	if (CombatAction != ECombatAction::Attack || !ActiveMove || !(DaggerHands & HandFlag))
	{
		return Pose;
	}

	const float Contact = bLeft == bDaggerLeadLeft ? ActiveMove->Impact : DaggerFollowImpact;
	const float Extend = FMath::SmoothStep(Contact - .21f, Contact - .025f, Progress)
		* (1.f - FMath::SmoothStep(Contact + .045f, Contact + .21f, Progress));
	if (Extend <= KINDA_SMALL_NUMBER) return Pose;

	const float Windup = 1.f - FMath::SmoothStep(Contact - .20f, Contact, Progress);
	const float Follow = FMath::SmoothStep(Contact, Contact + .16f, Progress);
	const float Sweep = ChainKnifeTrajectory.WindupYaw * Windup + ChainKnifeTrajectory.FollowYaw * Follow;
	const FVector Axis = FVector::UpVector;
	const FVector Forward = Rider->GetActorForwardVector().RotateAngleAxis(Sweep * (bLeft ? -1.f : 1.f), Axis);
	const float Pitch = bDaggerDownward ? -30.f : ChainKnifeTrajectory.Pitch;
	const float Slope = FMath::Tan(FMath::DegreesToRadians(Pitch + ChainKnifeTrajectory.PitchTravel * (Follow - Windup)));
	const FVector Direction = (Forward + Axis * Slope).GetSafeNormal();
	const float Reach = FMath::Max(ActiveMove->Reach, ActiveMove->bBreaksGuard ? 255.f : 201.f);
	const FVector Start = Pose.GetLocation();
	FVector End = Start + Direction * (Extend * Reach);
	FHitResult Wall;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScarlettChainReach), false, Rider);
	if (GetWorld()->SweepSingleByObjectType(Wall, Start, End, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic),
		FCollisionShape::MakeSphere(9.f), Query))
	{
		End = Wall.Location;
	}

	Pose.SetLocation(End);
	Pose.SetRotation(FQuat::Slerp(Pose.GetRotation(), FRotationMatrix::MakeFromZX(Direction, Axis).ToQuat(), Extend));
	return Pose;
}

void UScalebornRiderActionComponent::UpdateThrownWeaponProps()
{
	const float Progress = Elapsed / FMath::Max(PhaseLength, .01f);
	if (EquippedWeapon == EScalebornRiderWeapon::Shuriken && HeldWeapon
		&& CombatAction != ECombatAction::MixamoMotion && CombatAction != ECombatAction::CatalogMotion)
	{
		HeldWeapon->SetVisibility(CombatAction != ECombatAction::ShurikenThrow || !bImpactApplied || Progress >= .87f);
	}

	const bool bVisible = EquippedWeapon == EScalebornRiderWeapon::ChainKnives && IsValid(ChainLinkMesh)
		&& HeldWeapon && OffHandWeapon && HeldWeapon->IsVisible() && OffHandWeapon->IsVisible();
	if (!bVisible)
	{
		if (ChainLinks) ChainLinks->SetVisibility(false);
		return;
	}
	if (!ChainLinks)
	{
		ChainLinks = NewObject<UInstancedStaticMeshComponent>(Rider, TEXT("ChainKnifeLinks"));
		ChainLinks->SetupAttachment(Rider->GetRootComponent());
		ChainLinks->SetStaticMesh(ChainLinkMesh);
		ChainLinks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ChainLinks->SetCanEverAffectNavigation(false);
		Rider->AddInstanceComponent(ChainLinks);
		ChainLinks->RegisterComponent();
	}

	TArray<FTransform, TInlineAllocator<96>> Segments;
	for (bool bLeft : {false, true})
	{
		UStaticMeshComponent* Blade = bLeft ? OffHandWeapon.Get() : HeldWeapon.Get();
		const FTransform Pose = GetChainKnifeTransform(bLeft, Progress);
		Blade->SetWorldTransform(Pose);
		const FVector Anchor = Rider->GetMesh()->GetSocketLocation(bLeft ? TEXT("lowerarm_l") : TEXT("lowerarm_r")) * .64
			+ Rider->GetMesh()->GetSocketLocation(bLeft ? TEXT("hand_l") : TEXT("hand_r")) * .36;
		const FVector Pommel = Pose.TransformPosition(FVector(0, 0, Blade->GetStaticMesh()->GetBoundingBox().Min.Z));
		const double Distance = FVector::Distance(Anchor, Pommel);
		const bool bTaut = !bLeft && TechniqueAction == ETechniqueAction::ChainGrapple;
		const int32 Links = FMath::Clamp(FMath::CeilToInt(Distance / 7.0), 2, bTaut ? 76 : 48);
		const double Sag = bTaut ? 5.0 : FMath::Clamp(8.0 + Distance * .045, 8.0, 21.0);
		const auto Point = [&](double T)
		{
			return FMath::Lerp(Anchor, Pommel, T) - FVector::UpVector * (4.0 * Sag * T * (1.0 - T));
		};
		for (int32 Index = 0; Index < Links; ++Index)
		{
			const FVector A = Point(static_cast<double>(Index) / Links);
			const FVector B = Point(static_cast<double>(Index + 1) / Links);
			const FQuat Turn = FRotationMatrix::MakeFromX(B - A).ToQuat();
			const FQuat Twist(FVector::ForwardVector, Index % 2 ? UE_HALF_PI : 0.0);
			Segments.Emplace(Turn * Twist, (A + B) * .5);
		}
	}
	ChainLinks->SetVisibility(true);
	if (ChainLinks->GetInstanceCount() == Segments.Num())
	{
		ChainLinks->BatchUpdateInstancesTransforms(0, MakeArrayView(Segments), true, true, true);
	}
	else
	{
		ChainLinks->ClearInstances();
		ChainLinks->AddInstances(TArray<FTransform>(Segments), false, true, false);
	}
}
