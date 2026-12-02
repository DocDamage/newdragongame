#include "ScalebornRiderActionComponent.h"

#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "ScalebornBeachSentry.h"
#include "ScalebornDragonActionComponent.h"
#include "ScalebornFabGameplay.h"
#include "ScalebornPlayerController.h"
#include "ScalebornRiderAnimationComponent.h"

namespace
{
	const TCHAR* StandUp = TEXT("Fab/MotifectMartialArts/wrestling_stand_up_defense");
}

bool UScalebornRiderActionComponent::BeginAdvancedTechnique(EScalebornRiderTechnique Technique)
{
	if (Technique == EScalebornRiderTechnique::AirBrake)
	{
		return IsAirborne() && !bAirBrakeSpent && Rider->GetVelocity().Z < -140.f
			&& StartTechnique(ETechniqueAction::AirBrake, TEXT("AirBrakeCast"), 1.85f, false);
	}
	if (!IsOnFoot())
	{
		return false;
	}
	switch (Technique)
	{
	case EScalebornRiderTechnique::Portal:
		return StartTechnique(ETechniqueAction::Portal, TEXT("PortalStart"), 1.6f);
	case EScalebornRiderTechnique::Ward:
		if (const AScalebornPlayerController* Player = Cast<AScalebornPlayerController>(Rider->GetController()))
		{
			WardDragon = Player->GetNearbyDragonActions();
		}
		if (!WardDragon.IsValid() || WardDragon->IsDowned())
		{
			ShowMessage(TEXT("Get closer to the dragon to cast a ward"));
			return false;
		}
		Rider->SetActorRotation((WardDragon->GetOwner()->GetActorLocation() - Rider->GetActorLocation()).GetSafeNormal2D().Rotation());
		return StartTechnique(ETechniqueAction::Ward, TEXT("WardPrepare"), 1.5f);
	case EScalebornRiderTechnique::Distraction:
		return StartTechnique(ETechniqueAction::Distraction, TEXT("CharmPrepare"), 1.5f);
	case EScalebornRiderTechnique::PlantSword:
	{
		if (bSwordPlanted)
		{
			if (EquippedWeapon != EScalebornRiderWeapon::None
				|| FVector::DistSquared(Rider->GetActorLocation(), PlantedBladeTransform.GetLocation()) > FMath::Square(2000.f))
			{
				ShowMessage(TEXT("Stow your weapon and get within reach of the planted sword"));
				return false;
			}
			if (!StartTechnique(ETechniqueAction::PlantSword, TEXT("PlantedSwordRecall"), 1.8f))
			{
				return false;
			}
			TechniqueStage = 2;
			return true;
		}
		if (BladeStyle != EScalebornBladeStyle::Dual || !RightBlade)
		{
			ShowMessage(TEXT("Draw both swords and aim at a surface to plant a blade"));
			return false;
		}
		FHitResult Hit;
		const UCharacterMovementComponent* Movement = Rider->GetCharacterMovement();
		FCollisionQueryParams Query(SCENE_QUERY_STAT(PlantBlade), false, Rider);
		if (UClass* WaterBody = FindObject<UClass>(nullptr, TEXT("/Script/Water.WaterBody")))
		{
			for (TActorIterator<AActor> Body(GetWorld(), WaterBody); Body; ++Body)
			{
				Query.AddIgnoredActor(*Body);
			}
		}
		const FCollisionObjectQueryParams Ground(ECC_WorldStatic);
		const auto IsPlantable = [&](const FHitResult& Surface)
		{
			if (!Surface.GetComponent() || Surface.GetComponent()->GetCollisionObjectType() != ECC_WorldStatic
				|| !Movement->IsWalkable(Surface))
			{
				return false;
			}
			FHitResult Wall;
			return !GetWorld()->LineTraceSingleByObjectType(Wall, Rider->GetActorLocation() + FVector::UpVector * 20.f,
				Surface.ImpactPoint + FVector::UpVector * 36.f, Ground, Query);
		};
		if (!FindTechniqueTarget(Hit, 1650.f) || !IsPlantable(Hit))
		{
			const FRotator Look(0.f, Rider->GetController()->GetControlRotation().Yaw, 0.f);
			bool bFoundSite = false;
			for (const float Distance : { 270.f, 185.f, 105.f })
			{
				const FVector Spot = Rider->GetActorLocation() + Look.Vector() * Distance;
				if (GetWorld()->LineTraceSingleByObjectType(Hit, Spot + FVector::UpVector * 125.f,
					Spot - FVector::UpVector * 250.f, Ground, Query) && IsPlantable(Hit))
				{
					bFoundSite = true;
					break;
				}
			}
			if (!bFoundSite)
			{
				ShowMessage(TEXT("Aim toward clear, solid ground or a deck"));
				return false;
			}
		}
		if (!PlantedBlade)
		{
			PlantedBlade = MakeProp(TEXT("PlantedSword"), BladeMesh);
			if (!PlantedBlade)
			{
				return false;
			}
			PlantedBlade->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
			PlantedBlade->SetVisibility(false);
		}
		const FVector Extent = BladeMesh->GetBounds().BoxExtent;
		const int32 Axis = Extent.X >= Extent.Y && Extent.X >= Extent.Z ? 0 : Extent.Y >= Extent.Z ? 1 : 2;
		FVector BladeAxis = FVector::ZeroVector;
		BladeAxis[Axis] = 1.0;
		const FQuat Pose = FQuat::FindBetweenNormals(BladeAxis, -FVector::UpVector);
		const FVector Scale = RightBlade->GetComponentScale();
		const FVector Grip = Hit.ImpactPoint + FVector::UpVector * (Extent[Axis] * Scale[Axis] * 0.70);
		PlantedBladeTransform = FTransform(Pose, Grip - Pose.RotateVector(BladeMesh->GetBounds().Origin * Scale), Scale);
		return StartTechnique(ETechniqueAction::PlantSword, TEXT("SwordPlant"), 1.45f);
	}
	case EScalebornRiderTechnique::Shadowstrike:
		return StartTechnique(ETechniqueAction::Shadowstrike, TEXT("ShadowMark"), 1.75f);
	case EScalebornRiderTechnique::CrewGesture:
	{
		AScalebornBeachSentry* Nearby = nullptr;
		double BestDistance = FMath::Square(410.f);
		for (TActorIterator<AScalebornBeachSentry> Crew(GetWorld()); Crew; ++Crew)
		{
			const double Distance = FVector::DistSquared(Crew->GetActorLocation(), Rider->GetActorLocation());
			if (Crew->IsCrew() && Distance < BestDistance)
			{
				Nearby = *Crew;
				BestDistance = Distance;
			}
		}
		static const TCHAR* Gestures[] = { TEXT("CrewWave"), TEXT("DialogueOfferFlower"), TEXT("DialogueDismiss"), TEXT("DialogueShrug") };
		if (!StartTechnique(ETechniqueAction::Emote, Gestures[CrewGestureIndex], 1.f, false))
		{
			return false;
		}
		CrewGestureIndex = (CrewGestureIndex + 1) % UE_ARRAY_COUNT(Gestures);
		if (Nearby)
		{
			Rider->SetActorRotation((Nearby->GetActorLocation() - Rider->GetActorLocation()).GetSafeNormal2D().Rotation());
			Nearby->Greet(*Rider);
		}
		return true;
	}
	case EScalebornRiderTechnique::Camp:
		for (TActorIterator<AActor> Site(GetWorld()); Site; ++Site)
		{
			if (Site->ActorHasTag(TEXT("ScalebornCampfire"))
				&& FVector::DistSquared(Site->GetActorLocation(), Rider->GetActorLocation()) < FMath::Square(340.f))
			{
				const APlayerController* Player = Cast<APlayerController>(Rider->GetController());
				const bool bRest = Player && Player->IsInputKeyDown(EKeys::LeftShift);
				Rider->SetActorRotation((Site->GetActorLocation() - Rider->GetActorLocation()).GetSafeNormal2D().Rotation());
				const bool bStarted = StartTechnique(ETechniqueAction::Emote,
					bRest ? TEXT("Fab/Camp/RestByFire") : TEXT("Fab/Camp/WarmHands"), 1.f, false);
				if (bStarted && bRest)
				{
					if (const AScalebornPlayerController* RiderPlayer = Cast<AScalebornPlayerController>(Player))
						RiderPlayer->GetFabGameplay()->RestoreAtCamp();
				}
				return bStarted;
			}
		}
		ShowMessage(TEXT("Approach the beach campfire"));
		return false;
	default:
		return false;
	}
}

bool UScalebornRiderActionComponent::CancelAdvancedTechnique()
{
	if (TechniqueAction == ETechniqueAction::Portal && TechniqueStage < 2)
	{
		NextTechniqueClip(TEXT("PortalCancel"), false, 1.6f);
		TechniqueStage = 3;
		return true;
	}
	if (TechniqueAction == ETechniqueAction::Shadowstrike && TechniqueStage < 2)
	{
		NextTechniqueClip(TEXT("ShadowCancel"), false, 1.6f);
		TechniqueStage = 5;
		return true;
	}
	if (TechniqueAction == ETechniqueAction::Knockdown && TechniqueStage == 1)
	{
		if (bKnockedDownForward)
		{
			const FName Rise(TEXT("Mixamo/Ground_Recovery/Recover_From_Front"));
			NextTechniqueClip(*Rise.ToString(), false, FMath::Max(1.f, Animation->GetClipLength(Rise) / 1.35f));
			return true;
		}
		const FName KipUp = PreferRiderClip(TEXT("Mixamo/Ground_Recovery/Kip_Up"));
		if (KipUp.IsNone()) NextTechniqueClip(StandUp, false, 2.1f);
		else NextTechniqueClip(*KipUp.ToString(), false, 2.1f);
		return true;
	}
	return false;
}

void UScalebornRiderActionComponent::ClearAdvancedTechnique()
{
	MarkedTarget.Reset();
	WardDragon.Reset();
	PortalPulseTime = 0.f;
	bKnockedDownForward = false;
	bAerialGrapple = false;
	if (TechniqueMarker)
	{
		TechniqueMarker->DestroyComponent();
		TechniqueMarker = nullptr;
	}
	if (TechniqueAction == ETechniqueAction::PlantSword && PlantedBlade)
	{
		PlantedBlade->SetWorldTransform(PlantedBladeTransform);
		PlantedBlade->SetVisibility(bSwordPlanted);
		if (!bSwordPlanted && BladeStyle == EScalebornBladeStyle::Single && EquippedWeapon == EScalebornRiderWeapon::None)
		{
			SetBladeStyle(EScalebornBladeStyle::Dual);
		}
	}
}

void UScalebornRiderActionComponent::ClearPlantedSword()
{
	bSwordPlanted = false;
	if (PlantedBlade)
	{
		PlantedBlade->SetVisibility(false);
	}
}

void UScalebornRiderActionComponent::KickOffGrapple()
{
	const FVector Away = (Rider->GetActorLocation() - TechniqueAnchor).GetSafeNormal2D();
	if (TechniqueLine)
	{
		TechniqueLine->DestroyComponent();
		TechniqueLine = nullptr;
	}
	NextTechniqueClip(TEXT("AirGrappleKick"), false, 1.55f);
	if (TechniqueAction == ETechniqueAction::Grapple)
	{
		Rider->LaunchCharacter(Away * 620.f + FVector::UpVector * 360.f, true, true);
	}
}

void UScalebornRiderActionComponent::DamageAlongTechniquePath(const FVector& From, const FVector& To, float Radius, float Damage)
{
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ReturningBlade), false, Rider);
	const FCollisionShape Shape = FCollisionShape::MakeSphere(Radius);
	FVector End = To;
	FHitResult Wall;
	if (GetWorld()->SweepSingleByObjectType(Wall, From, End, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(6.f), Query))
	{
		End = Wall.Location;
	}
	TArray<FHitResult> Hits;
	GetWorld()->SweepMultiByObjectType(Hits, From, End, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_TO_BITFIELD(ECC_Pawn) | ECC_TO_BITFIELD(ECC_WorldDynamic)), Shape, Query);
	TSet<AActor*> Damaged;
	for (const FHitResult& Hit : Hits)
	{
		AActor* Target = Hit.GetActor();
		if (Target && Target->CanBeDamaged() && Target->ActorHasTag(TEXT("ScalebornDamageable")) && !Damaged.Contains(Target))
		{
			Damaged.Add(Target);
			UGameplayStatics::ApplyDamage(Target, Damage, Rider->GetController(), Rider, UDamageType::StaticClass());
		}
	}
}

void UScalebornRiderActionComponent::TickAdvancedTechnique(float DeltaTime, float Progress)
{
	const bool bEnd = Progress >= 0.95f;
	UCharacterMovementComponent* Move = Rider->GetCharacterMovement();
	const FRotator Facing(0.f, Rider->GetController()->GetControlRotation().Yaw, 0.f);
	switch (TechniqueAction)
	{
	case ETechniqueAction::Portal:
		if (TechniqueStage == 0 && bEnd)
		{
			NextTechniqueClip(TEXT("PortalLoop"), true);
			if (TechniqueAction == ETechniqueAction::Portal)
			{
				TechniqueMarker = MakeProp(TEXT("PortalFocus"), BobberMesh);
			}
			if (TechniqueMarker)
			{
				TechniqueMarker->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
				TechniqueMarker->SetWorldScale3D(FVector(0.32));
				TechniqueMarker->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr,
					TEXT("/Game/LevelPrototyping/Interactable/JumpPad/Assets/Materials/M_SimpleGlow.M_SimpleGlow")));
			}
		}
		else if (TechniqueStage == 1)
		{
			Rider->SetActorRotation(Facing);
			FHitResult Hit;
			const bool bAim = FindTechniqueTarget(Hit, 2350.f);
			if (TechniqueMarker)
			{
				TechniqueMarker->SetVisibility(bAim);
				if (bAim) TechniqueMarker->SetWorldLocation(Hit.ImpactPoint + FVector::UpVector * 42.f);
			}
			PortalPulseTime -= DeltaTime;
			if (bAim && PortalPulseTime <= 0.f)
			{
				ApplyAreaImpact(Hit.ImpactPoint + FVector::UpVector * 45.f, 170.f, 12.f);
				PortalPulseTime = 0.42f;
			}
			if (bTechniqueReleased || Elapsed >= 3.5f)
			{
				NextTechniqueClip(Animation->GetClipLength(TEXT("Fab/Paragon/PortalCastFast")) > 0.05f
					? TEXT("PortalCastFast") : TEXT("PortalFinish"), false, 1.5f);
			}
		}
		else if (TechniqueStage >= 2 && bEnd) FinishTechnique();
		break;
	case ETechniqueAction::Ward:
		if (TechniqueStage == 0 && bEnd) NextTechniqueClip(TEXT("WardHold"), true);
		else if (TechniqueStage == 1 && (bTechniqueReleased || Elapsed >= 1.6f)) NextTechniqueClip(TEXT("WardCast"), false, 1.5f);
		else if (TechniqueStage == 2)
		{
			if (!bImpactApplied && Progress >= 0.32f)
			{
				bImpactApplied = true;
				if (UScalebornDragonActionComponent* Dragon = WardDragon.Get(); Dragon
					&& FVector::DistSquared(Dragon->GetOwner()->GetActorLocation(), Rider->GetActorLocation()) <= FMath::Square(2250.f))
				{
					Dragon->ApplyRiderWard(10.f);
					ShowMessage(TEXT("Dragon warded"));
				}
			}
			if (bEnd) FinishTechnique();
		}
		break;
	case ETechniqueAction::Distraction:
		if (TechniqueStage == 0 && bEnd) NextTechniqueClip(TEXT("CharmHold"), true);
		else if (TechniqueStage == 1)
		{
			Rider->SetActorRotation(Facing);
			if (bTechniqueReleased || Elapsed >= 2.5f)
			{
				FHitResult Hit;
				if (!FindTechniqueTarget(Hit, 1550.f))
				{
					ShowMessage(TEXT("Aim at a surface for the distraction"));
					FinishTechnique();
					break;
				}
				TechniqueTarget = Hit.ImpactPoint + FVector::UpVector * 10.f;
				NextTechniqueClip(TEXT("CharmThrow"), false, 1.4f);
			}
		}
		else if (TechniqueStage == 2)
		{
			if (Progress >= 0.28f && !TechniqueMarker && !bImpactApplied)
			{
				TechniqueMarker = MakeProp(TEXT("NoiseCharm"), BobberMesh);
				if (TechniqueMarker)
				{
					TechniqueMarker->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
					TechniqueMarker->SetWorldScale3D(FVector(0.18));
				}
				TechniqueOrigin = Rider->GetMesh()->GetSocketLocation(TEXT("hand_r"));
			}
			const float Travel = FMath::Clamp((Progress - 0.28f) / 0.51f, 0.f, 1.f);
			if (TechniqueMarker)
			{
				TechniqueMarker->SetWorldLocation(FMath::Lerp(TechniqueOrigin, TechniqueTarget, Travel)
					+ FVector::UpVector * (FMath::Sin(Travel * UE_PI) * 140.f));
			}
			if (Travel >= 1.f && !bImpactApplied)
			{
				bImpactApplied = true;
				for (TActorIterator<AScalebornBeachSentry> Guard(GetWorld()); Guard; ++Guard) Guard->HearDistraction(TechniqueTarget);
				DrawDebugSphere(GetWorld(), TechniqueTarget, 45.f, 12, FColor::Yellow, false, 0.45f);
			}
			if (bEnd) FinishTechnique();
		}
		break;
	case ETechniqueAction::PlantSword:
		if (TechniqueStage == 0)
		{
			if (Progress >= 0.24f && !bImpactApplied)
			{
				bImpactApplied = true;
				PlantedBladeFlightStart = RightBlade->GetComponentLocation();
				SetBladeStyle(EScalebornBladeStyle::Single);
				PlantedBlade->SetVisibility(true);
			}
			if (bImpactApplied)
			{
				const float Travel = FMath::Clamp((Progress - 0.24f) / 0.51f, 0.f, 1.f);
				PlantedBlade->SetWorldTransform(FTransform(PlantedBladeTransform.GetRotation(),
					FMath::Lerp(PlantedBladeFlightStart, PlantedBladeTransform.GetLocation(), Travel), PlantedBladeTransform.GetScale3D()));
				if (Travel >= 1.f) bSwordPlanted = true;
			}
			if (bEnd)
			{
				bSwordPlanted = true;
				NextTechniqueClip(TEXT("PlantedSwordStance"), false, 1.4f);
			}
		}
		else if (TechniqueStage == 1 && (bEnd || Elapsed >= 0.48f)) FinishTechnique();
		else if (TechniqueStage == 2)
		{
			const FVector Hand = RightBlade->GetComponentLocation();
			const float Travel = FMath::Clamp((Progress - 0.20f) / 0.55f, 0.f, 1.f);
			if (Travel > 0.f && !bImpactApplied)
			{
				bImpactApplied = true;
				DamageAlongTechniquePath(PlantedBladeTransform.GetLocation() + FVector::UpVector * 30.f, Hand, 70.f, 34.f);
			}
			if (PlantedBlade && bSwordPlanted)
			{
				PlantedBlade->SetWorldLocation(FMath::Lerp(PlantedBladeTransform.GetLocation(), Hand, Travel));
			}
			if (Travel >= 1.f && bSwordPlanted)
			{
				ClearPlantedSword();
				SetBladeStyle(EScalebornBladeStyle::Dual);
				NextTechniqueClip(TEXT("SwordCatch"), false, 1.45f);
			}
		}
		else if (TechniqueStage == 3 && bEnd) FinishTechnique();
		break;
	case ETechniqueAction::Shadowstrike:
		if (TechniqueStage == 0 && bEnd) NextTechniqueClip(TEXT("ShadowTarget"), true);
		else if (TechniqueStage == 1)
		{
			Rider->SetActorRotation(Facing);
			FHitResult Hit;
			MarkedTarget = FindTechniqueTarget(Hit, 1050.f) && Hit.GetActor() && Hit.GetActor()->ActorHasTag(TEXT("ScalebornDamageable"))
				&& FVector::DistSquared(Hit.GetActor()->GetActorLocation(), Rider->GetActorLocation()) < FMath::Square(660.f)
				? Hit.GetActor() : nullptr;
			if (bTechniqueReleased || Elapsed >= 2.5f)
			{
				if (MarkedTarget.IsValid())
				{
					NextTechniqueClip(TEXT("ShadowStart"), false, 1.75f);
				}
				else
				{
					CancelAdvancedTechnique();
				}
			}
		}
		else if (TechniqueStage == 2)
		{
			const AActor* Target = MarkedTarget.Get();
			if (!Target || !Target->CanBeDamaged())
			{
				FinishTechnique();
				break;
			}
			const FVector Offset = Target->GetActorLocation() - Rider->GetActorLocation();
			const FVector Toward = Offset.GetSafeNormal2D();
			Rider->SetActorRotation(Toward.Rotation());
			Rider->AddActorWorldOffset(Toward * FMath::Clamp(Offset.Size2D() - 105.0, 0.0, 1550.0 * DeltaTime), true);
			if (bEnd || Offset.Size2D() <= 110.f) NextTechniqueClip(TEXT("ShadowMid"), false, 1.45f);
		}
		else if (TechniqueStage == 3)
		{
			if (Progress >= 0.30f && !bImpactApplied)
			{
				bImpactApplied = true;
				ApplyAreaImpact(Rider->GetActorLocation() + Rider->GetActorForwardVector() * 95.f, 138.f, 42.f);
			}
			if (bEnd) NextTechniqueClip(TEXT("ShadowEnd"), false, 1.5f);
		}
		else if (TechniqueStage >= 4 && bEnd) FinishTechnique();
		break;
	case ETechniqueAction::AirBrake:
		if (IsAirborne() && Progress >= 0.17f && !bImpactApplied)
		{
			bImpactApplied = true;
			bAirBrakeSpent = true;
			Move->Velocity.Z = FMath::Max(Move->Velocity.Z, -190.0);
		}
		if (bEnd || !IsAirborne()) FinishTechnique();
		break;
	case ETechniqueAction::Knockdown:
		if (TechniqueStage == 0 && bEnd)
		{
			NextTechniqueClip(bKnockedDownForward ? TEXT("Mixamo/Ground_Recovery/Prone_Hold") : TEXT("GroundDownIdle"), true);
		}
		else if (TechniqueStage == 1 && Elapsed >= 1.1f)
		{
			const FName Recovery = PreferRiderClip(bKnockedDownForward ? FName(TEXT("Mixamo/Ground_Recovery/Recover_From_Front"))
				: FName(TEXT("Mixamo/Ground_Recovery/Recover_From_Back")),
				TEXT("Mixamo/Hit_Reactions/Getting_Up"));
			if (Recovery.IsNone()) NextTechniqueClip(StandUp, false, 2.1f);
			else NextTechniqueClip(*Recovery.ToString(), false, FMath::Max(1.f, Animation->GetClipLength(Recovery) / 1.65f));
		}
		else if (TechniqueStage == 2 && bEnd) FinishTechnique();
		else if (TechniqueStage == 3)
		{
			if (Progress >= 0.42f && !bImpactApplied)
			{
				bImpactApplied = true;
				ApplyAreaImpact(Rider->GetActorLocation() + Rider->GetActorForwardVector() * 75.f, 155.f, 32.f);
			}
			if (bEnd) FinishTechnique();
		}
		break;
	default:
		break;
	}
}
