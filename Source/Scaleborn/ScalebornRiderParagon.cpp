#include "ScalebornRiderActionComponent.h"
#include "ScalebornFabGameplay.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "ScalebornPlayerController.h"
#include "ScalebornRiderAnimationComponent.h"

namespace
{
	FName Paragon(const TCHAR* Clip)
	{
		return FCString::Strchr(Clip, TEXT('/')) ? FName(Clip) : FName(*(FString(TEXT("Fab/Paragon/")) + Clip));
	}

	const FName SneakClips[] = { Paragon(TEXT("SneakForward")), Paragon(TEXT("SneakBack")),
		Paragon(TEXT("SneakLeft")), Paragon(TEXT("SneakRight")) };
	const FName SprintStart = Paragon(TEXT("SprintStart"));
	const FName SprintLoop = Paragon(TEXT("SprintLoop"));
	const FName RunLikeHell(TEXT("Locomotion/RunLikeHell"));
	const FName Skipping(TEXT("Locomotion/Skipping"));
	const FName SprintStop = Paragon(TEXT("SprintStop"));
	const FName SprintPivot = Paragon(TEXT("SprintPivot"));
	const FName SprintUphill = Paragon(TEXT("SprintUphill"));
	const FName SprintDownhill = Paragon(TEXT("SprintDownhill"));
	const FName TurnLeft = Paragon(TEXT("TurnLeft"));
	const FName TurnRight = Paragon(TEXT("TurnRight"));
	const FName TurnBackLeft = Paragon(TEXT("TurnBackLeft"));
	const FName TurnBackRight = Paragon(TEXT("TurnBackRight"));
	enum EGroundRestStage : int32
	{
		FinishSittingBeforeStanding = -1, SittingDown, Seated, StandingUp, ExerciseStart, ExerciseEnd
	};
	const TCHAR* GroundSit = TEXT("Mixamo/Seated_And_Floor/Ground_Sit");
	const TCHAR* GroundSitHold = TEXT("Mixamo/Seated_And_Floor/Sitting_On_Ground_Idle");
	const TCHAR* GroundStand = TEXT("Mixamo/Seated_And_Floor/Ground_Stand");
	const FName CrouchEnter(TEXT("Mixamo/Posture/Standing_To_Crouched"));
	const FName CrouchHold(TEXT("Mixamo/Posture/Crouch_Hold"));
	const FName CrouchExit(TEXT("Mixamo/Posture/Crouch_Rise"));
	const FName CrouchSettle(TEXT("Mixamo/Posture/Settle_Into_Crouch"));
	const FName CrouchDeep(TEXT("Mixamo/Posture/Deep_Crouch_Hold"));
	const FName CrouchLeft(TEXT("Mixamo/Posture/Crouch_Rise_Left"));
	const FName CrouchRight(TEXT("Mixamo/Posture/Crouch_Rise_Right"));

	const TCHAR* KatanaGroundPound = TEXT("Combat/Sword/Air/GroundPound");
	const TCHAR* KatanaGroundPoundLanding = TEXT("Combat/Sword/Air/GroundPoundLanding");
	const TCHAR* KatanaSeatedRest = TEXT("Combat/Sword/Poses/SeatedSwordRest");

	struct FBackwardJogClips
	{
		FName Loop;
		FName Start;
		FName Stop;
		FName CircleLeft;
		FName CircleRight;
		FName Uphill;
		FName Downhill;
		FName Pivot;
		FName ToForward[2];
		FName FromForward[2];
	};

	const FBackwardJogClips BackwardJog[] = {
		{ Paragon(TEXT("JogBack")), Paragon(TEXT("JogBackStart")), Paragon(TEXT("JogBackStop")),
			Paragon(TEXT("JogBackCircleLeft")), Paragon(TEXT("JogBackCircleRight")), Paragon(TEXT("JogBackUphill")),
			Paragon(TEXT("JogBackDownhill")), Paragon(TEXT("JogBackPivot")),
			{ Paragon(TEXT("JogBackToForwardLeft")), Paragon(TEXT("JogBackToForwardRight")) },
			{ Paragon(TEXT("JogBackFromForwardLeft")), Paragon(TEXT("JogBackFromForwardRight")) } },
		{ Paragon(TEXT("JogBackArmed")), Paragon(TEXT("JogBackArmedStart")), Paragon(TEXT("JogBackArmedStop")),
			Paragon(TEXT("JogBackArmedCircleLeft")), Paragon(TEXT("JogBackArmedCircleRight")), Paragon(TEXT("JogBackArmedUphill")),
			Paragon(TEXT("JogBackArmedDownhill")), Paragon(TEXT("JogBackArmedPivot")),
			{ Paragon(TEXT("JogBackArmedToForwardLeft")), Paragon(TEXT("JogBackArmedToForwardRight")) },
			{ Paragon(TEXT("JogBackArmedFromForwardLeft")), Paragon(TEXT("JogBackArmedFromForwardRight")) } },
	};
	const FName FastArmedJogSpin[] = {
		Paragon(TEXT("JogBackArmedFromForwardLeftAlt")), Paragon(TEXT("JogBackArmedFromForwardRightAlt"))
	};
}

bool UScalebornRiderActionComponent::StartTechnique(ETechniqueAction Action, const TCHAR* Clip, float PlayRate, bool bLock, bool bLoop)
{
	const bool bQualified = FCString::Strchr(Clip, TEXT('/')) != nullptr;
	const FName Id = bQualified ? ResolveGameplayAnimation(FName(Clip)) : Paragon(Clip);
	if (!BeginCombat(ECombatAction::Technique, Id, bLoop || Action == ETechniqueAction::Sword, PlayRate, bQualified))
	{
		return false;
	}
	TechniqueAction = Action;
	TechniqueStage = 0;
	bTechniqueReleased = false;
	if (bLock)
	{
		Rider->GetCharacterMovement()->StopMovementImmediately();
		if (!MovementLockController.IsValid())
		{
			LockMovement();
		}
	}
	return true;
}

void UScalebornRiderActionComponent::NextTechniqueClip(const TCHAR* Clip, bool bLoop, float PlayRate)
{
	const bool bQualified = FCString::Strchr(Clip, TEXT('/')) != nullptr;
	const FName DefaultClip = bQualified ? FName(Clip) : Paragon(Clip);
	const FName Chosen = ResolveGameplayAnimation(DefaultClip);
	if (BeginCombat(ECombatAction::Technique, Chosen, bLoop, PlayRate, bQualified || Chosen != DefaultClip))
	{
		++TechniqueStage;
	}
	else
	{
		FinishTechnique();
	}
}

void UScalebornRiderActionComponent::ReattachTechniqueBlade()
{
	if (bBladeDetached && RightBlade)
	{
		RightBlade->AttachToComponent(Rider->GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, BladeSocket);
		RightBlade->SetRelativeTransform(BladeGrip);
	}
	bBladeDetached = false;
}

void UScalebornRiderActionComponent::FinishTechnique(bool bStopAnimation, bool bUseBufferedInput)
{
	if (TechniqueAction == ETechniqueAction::None)
	{
		return;
	}
	if (bStopAnimation && Animation->GetActiveRiderAnimation() == ActionClip)
	{
		Animation->StopRiderAnimation();
	}
	ReattachTechniqueBlade();
	ClearFurnitureRest();
	RestoreLedgeMesh();
	ClearSwingRope();
	ClearAdvancedTechnique();
	ClearPairedAction();
	ClearExecution();
	ClearChainGrapple();
	CoverWall.Reset();
	if (DiveShield)
	{
		DiveShield->SetVisibility(false);
	}
	if (TechniqueLine)
	{
		TechniqueLine->DestroyComponent();
		TechniqueLine = nullptr;
	}
	if (bTechniqueFlying && Rider->GetCharacterMovement()->IsFlying())
	{
		UCharacterMovementComponent* Movement = Rider->GetCharacterMovement();
		Movement->StopMovementImmediately();
		Movement->SetMovementMode(TechniqueAction == ETechniqueAction::HoverCast ? MOVE_Walking : MOVE_Falling);
	}
	bTechniqueFlying = false;
	TechniqueAction = ETechniqueAction::None;
	CombatAction = ECombatAction::None;
	UnlockMovement();
	if (!bUseBufferedInput || !UseBufferedCombatInput(false))
	{
		ClearCombo();
	}
}

bool UScalebornRiderActionComponent::FindTechniqueTarget(FHitResult& Hit, float Range) const
{
	const APlayerController* Controller = Cast<APlayerController>(Rider->GetController());
	if (!Controller)
	{
		return false;
	}
	FVector View;
	FRotator Rotation;
	if (TechniqueAction == ETechniqueAction::GroundCast && IsAirborne())
	{
		// The camera can still be blending away from the dragon when Scarlett releases the spell.
		View = Rider->GetActorLocation() + FVector(0, 0, 50);
		Rotation = Controller->GetControlRotation();
	}
	else
	{
		Controller->GetPlayerViewPoint(View, Rotation);
	}
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScarlettTechniqueAim), false, Rider);
	return GetWorld()->LineTraceSingleByChannel(Hit, View, View + Rotation.Vector() * Range, ECC_Visibility, Query);
}

bool UScalebornRiderActionComponent::IsAimingTechnique() const
{
	return (TechniqueAction == ETechniqueAction::GroundCast && TechniqueStage < 2)
		|| (TechniqueAction == ETechniqueAction::Sword && TechniqueStage == 0)
		|| ((TechniqueAction == ETechniqueAction::Portal || TechniqueAction == ETechniqueAction::Distraction
			|| TechniqueAction == ETechniqueAction::Shadowstrike) && TechniqueStage < 2);
}

bool UScalebornRiderActionComponent::FindGrappleAnchor(FVector& Point) const
{
	const APlayerController* Controller = Cast<APlayerController>(Rider->GetController());
	if (!Controller)
	{
		return false;
	}
	FVector View;
	FRotator Rotation;
	Controller->GetPlayerViewPoint(View, Rotation);
	TArray<AActor*> Anchors;
	UGameplayStatics::GetAllActorsWithTag(GetWorld(), TEXT("ScalebornGrappleAnchor"), Anchors);
	double BestAlignment = 0.97;
	bool bFound = false;
	for (const AActor* Anchor : Anchors)
	{
		FVector Center;
		FVector Extent;
		Anchor->GetActorBounds(true, Center, Extent);
		const FVector Candidate = Center + FVector(0, 0, 0.58 * Extent.Z);
		const double Alignment = FVector::DotProduct((Candidate - View).GetSafeNormal(), Rotation.Vector());
		if (Alignment <= BestAlignment || FVector::DistSquared(Candidate, Rider->GetActorLocation()) > FMath::Square(1600.f))
		{
			continue;
		}
		FCollisionQueryParams Query(SCENE_QUERY_STAT(ScarlettGrappleAim), false, Rider);
		Query.AddIgnoredActor(Anchor);
		FHitResult Block;
		if (!GetWorld()->LineTraceSingleByObjectType(Block, View, Candidate, FCollisionObjectQueryParams(ECC_WorldStatic), Query))
		{
			BestAlignment = Alignment;
			Point = Candidate;
			bFound = true;
		}
	}
	return bFound;
}

void UScalebornRiderActionComponent::CaptureRoost()
{
	const FVector SpawnLocation = Rider->GetActorLocation();
	for (TActorIterator<ACharacter> Dragon(GetWorld()); Dragon; ++Dragon)
	{
		if (!Dragon->ActorHasTag(TEXT("ScalebornDragon")))
		{
			continue;
		}
		const FVector Location = Dragon->GetActorLocation();
		const FVector Side = (SpawnLocation - Location).GetSafeNormal2D();
		const double CapsuleHeight = Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		Roost = SpawnLocation;
		for (const double Offset : { 420.0, 565.0, 705.0 })
		{
			const FVector Site = Location + Side * Offset;
			const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScarlettRoost), false, Rider);
			FHitResult Ground;
			if (GetWorld()->LineTraceSingleByObjectType(Ground, Site + FVector(0, 0, 200), Site - FVector(0, 0, 750),
				FCollisionObjectQueryParams(ECC_WorldStatic), Query) && Ground.ImpactNormal.Z >= 0.75 && Ground.ImpactPoint.Z > 200.0)
			{
				Roost = Ground.ImpactPoint + FVector(0, 0, CapsuleHeight + 4.f);
				break;
			}
		}
		return;
	}
}

void UScalebornRiderActionComponent::ApplyAreaImpact(const FVector& Center, float Radius, float Damage)
{
	const auto Channel = TechniqueAction == ETechniqueAction::GroundCast || TechniqueAction == ETechniqueAction::HoverCast
		? EScalebornRiderDamage::Magic : EScalebornRiderDamage::Melee;
	Damage = UScalebornFabGameplay::ScaleRiderDamage(Rider->GetController(), Channel, Damage);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ScarlettAreaAttack), false, Rider);
	FCollisionObjectQueryParams Objects(ECC_Pawn);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	TArray<FOverlapResult> Hits;
	GetWorld()->OverlapMultiByObjectType(Hits, Center, FQuat::Identity, Objects, FCollisionShape::MakeSphere(Radius), Query);
	TSet<AActor*> Damaged;
	for (const FOverlapResult& Hit : Hits)
	{
		AActor* Target = Hit.GetActor();
		if (Target && Target->CanBeDamaged() && Target->ActorHasTag(TEXT("ScalebornDamageable")) && !Damaged.Contains(Target))
		{
			FHitResult Obstacle;
			if (!GetWorld()->LineTraceSingleByObjectType(Obstacle, Center, Target->GetActorLocation(),
				FCollisionObjectQueryParams(ECC_WorldStatic), Query))
			{
				Damaged.Add(Target);
				UGameplayStatics::ApplyDamage(Target, Damage, Rider->GetController(), Rider, UDamageType::StaticClass());
			}
		}
	}
}

void UScalebornRiderActionComponent::UseTechnique(EScalebornRiderTechnique Technique, bool bPressed)
{
	if (Technique == EScalebornRiderTechnique::HeavyAttack)
	{
		HeavyAttack(bPressed);
		return;
	}
	if (!bPressed)
	{
		if (Technique == TechniqueInput)
		{
			bTechniqueReleased = true;
		}
		return;
	}
	if (Technique == EScalebornRiderTechnique::Wait && TryStandFromFurniture()) return;
	if (TechniqueAction == ETechniqueAction::GroundRest)
	{
		if (Technique == EScalebornRiderTechnique::Wait || Technique == EScalebornRiderTechnique::Meditate)
		{
			if (Technique == EScalebornRiderTechnique::Meditate && TechniqueStage == Seated)
			{
				const FName Exercise = PreferRiderClip(TEXT("Mixamo/Seated_And_Floor/Start_Bicycle_Sit_Up"));
				if (Exercise.IsNone()) return;
				NextTechniqueClip(*Exercise.ToString(), false, 1.8f);
				if (TechniqueAction == ETechniqueAction::GroundRest) TechniqueStage = ExerciseStart;
			}
			else if (Technique == EScalebornRiderTechnique::Wait) StandFromGroundRest();
			return;
		}
		FinishTechnique();
	}
	if (TechniqueAction == ETechniqueAction::Emote)
	{
		const bool bStandUp = Technique == EScalebornRiderTechnique::Wait && ActionClip == KatanaSeatedRest;
		FinishTechnique();
		if (bStandUp) return;
	}
	if (Technique == EScalebornRiderTechnique::Grapple && TechniqueAction == ETechniqueAction::Grapple
		&& bAerialGrapple && TechniqueStage == 2)
	{
		KickOffGrapple();
		return;
	}
	if (!CanUseActions() || CombatAction != ECombatAction::None || FishingPhase != EScalebornFishingPhase::Idle)
	{
		return;
	}
	const AScalebornPlayerController* Controller = Cast<AScalebornPlayerController>(Rider->GetController());
	const bool bDragonFall = Controller && Controller->IsRiderAerialDismount() && IsAirborne();
	TechniqueInput = Technique;
	if (BeginAdvancedTechnique(Technique == EScalebornRiderTechnique::HoverCast && IsAirborne()
		? EScalebornRiderTechnique::AirBrake : Technique))
	{
		return;
	}
	if ((Technique == EScalebornRiderTechnique::DiveAttack || Technique == EScalebornRiderTechnique::ShieldDive) && IsAirborne())
	{
		const bool bShield = Technique == EScalebornRiderTechnique::ShieldDive;
		if (!bShield && IsSingleKatanaEquipped() && BeginKatanaGroundPound(FRotator(0.f, Rider->GetController()->GetControlRotation().Yaw, 0.f).Vector()))
		{
			return;
		}
		if (StartTechnique(bShield ? ETechniqueAction::ShieldDive : ETechniqueAction::Dive,
			bShield ? TEXT("ShieldDive") : TEXT("Dive"), bShield ? 1.35f : 1.4f, false))
		{
			TechniqueInput = Technique;
			if (!bDragonFall)
			{
				LockMovement();
			}
			if (bShield && !DiveShield)
			{
				DiveShield = MakeProp(TEXT("ScarlettDiveShield"), LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
				if (DiveShield)
				{
					DiveShield->AttachToComponent(Rider->GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("lowerarm_l"));
					DiveShield->SetRelativeTransform(FTransform(FRotator(0, 0, 90), FVector(13, 5, -12), FVector(0.62, 0.62, 0.07)));
					DiveShield->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/PIrateIsland/Materials/M_Wood_Planks.M_Wood_Planks")));
				}
			}
			if (bShield && DiveShield)
			{
				DiveShield->SetVisibility(true);
			}
		}
		return;
	}
	if (Technique == EScalebornRiderTechnique::GroundCast && bDragonFall)
	{
		TechniqueInput = Technique;
		StartTechnique(ETechniqueAction::GroundCast, TEXT("GroundCastStart"), 1.5f, false);
		return;
	}
	if (Technique == EScalebornRiderTechnique::Grapple && IsAirborne())
	{
		if (FindGrappleAnchor(TechniqueAnchor)
			&& StartTechnique(ETechniqueAction::Grapple, TEXT("GrappleStart"), 1.9f, false))
		{
			const FVector Toward = (TechniqueAnchor - Rider->GetActorLocation()).GetSafeNormal2D();
			TechniqueTarget = TechniqueAnchor - Toward * 110.f;
			bAerialGrapple = true;
		}
		return;
	}
	if (!IsOnFoot())
	{
		return;
	}
	TechniqueInput = Technique;
	switch (Technique)
	{
	case EScalebornRiderTechnique::GroundCast:
		if ((!IsStaffEquipped() && !bSneakHeld)
			|| !StartTechnique(ETechniqueAction::GroundCast, TEXT("Mixamo/Field_Combat/Casting_Spell"), 1.65f))
		{
			StartTechnique(ETechniqueAction::GroundCast, TEXT("GroundCastStart"));
		}
		break;
	case EScalebornRiderTechnique::HoverCast:
		StartTechnique(ETechniqueAction::HoverCast, TEXT("HoverStart"), 1.65f);
		break;
	case EScalebornRiderTechnique::SwordThrow:
		if (BladeStyle == EScalebornBladeStyle::Dual && RightBlade)
		{
			StartTechnique(ETechniqueAction::Sword, TEXT("SwordAim"));
		}
		break;
	case EScalebornRiderTechnique::Grapple:
		{
			if (FindGrappleAnchor(TechniqueAnchor))
			{
				const FVector TowardAnchor = (TechniqueAnchor - Rider->GetActorLocation()).GetSafeNormal2D();
				TechniqueTarget = TechniqueAnchor - TowardAnchor * 72.f;
				StartTechnique(ETechniqueAction::Grapple, TEXT("GrappleStart"), 1.5f);
			}
			else
			{
				ShowMessage(TEXT("Aim at a grapple anchor."));
			}
		}
		break;
	case EScalebornRiderTechnique::Recall:
		if (Roost.IsSet())
		{
			StartTechnique(ETechniqueAction::Recall, TEXT("RecallStart"), 2.6f);
		}
		break;
	case EScalebornRiderTechnique::Meditate:
		StartTechnique(ETechniqueAction::Emote, TEXT("Meditate"), 1.f, false);
		break;
	case EScalebornRiderTechnique::Wait:
		if (IsSingleKatanaEquipped() && StartTechnique(ETechniqueAction::Emote, KatanaSeatedRest, 1.f, false, true))
		{
			Rider->GetCharacterMovement()->StopMovementImmediately();
			UseRightHandKatana();
		}
		else if (EquippedWeapon != EScalebornRiderWeapon::None || HasDrawnBlades() || IsCrawling()
			|| IsPushingWheelbarrow() || CarriedCrate.IsValid() || (Controller && Controller->HasRiderMovementInput())
			|| Animation->GetClipLength(GroundSitHold) <= 0.f || Animation->GetClipLength(GroundStand) <= 0.f
			|| !StartTechnique(ETechniqueAction::GroundRest, GroundSit, 1.75f))
		{
			StartTechnique(ETechniqueAction::Emote, TEXT("Waiting"), 1.f, false);
		}
		break;
	case EScalebornRiderTechnique::QuietSignal:
		StartTechnique(ETechniqueAction::Emote, TEXT("QuietSignal"), 1.f, false);
		break;
	case EScalebornRiderTechnique::DaggerFlourish:
		if (BladeStyle == EScalebornBladeStyle::Dual) StartTechnique(ETechniqueAction::Emote, TEXT("DaggerFlourish"), 1.f, false);
		break;
	case EScalebornRiderTechnique::BowBalance:
		if (EquippedWeapon == EScalebornRiderWeapon::Bow) StartTechnique(ETechniqueAction::Emote, TEXT("BowBalance"), 1.f, false);
		break;
	case EScalebornRiderTechnique::Salute:
		StartTechnique(ETechniqueAction::Emote, TEXT("Salute"), 1.f, false);
		break;
	case EScalebornRiderTechnique::Celebrate:
		if (!PlayCapoeiraRoutine()) StartTechnique(ETechniqueAction::Emote, TEXT("Celebrate"), 1.f, false);
		break;
	default:
		break;
	}
}

bool UScalebornRiderActionComponent::BeginKatanaGroundPound(const FVector& Facing)
{
	if (!StartTechnique(ETechniqueAction::Dive, KatanaGroundPound, 1.15f, false)) return false;
	LockMovement();
	Rider->SetActorRotation(Facing.Rotation());
	Rider->LaunchCharacter(Facing * 100.f - FVector::UpVector * 380.f, true, true);
	bImpactApplied = true; // This dive already launched. The attack resolves upon landing.
	UseRightHandKatana();
	return true;
}

bool UScalebornRiderActionComponent::BeginDiveLanding(const FHitResult& Hit)
{
	if (!IsDiveAttacking() || TechniqueStage != 0)
	{
		return false;
	}
	TechniqueTarget = Hit.ImpactPoint + FVector(0, 0, 65);
	Rider->GetCharacterMovement()->StopMovementImmediately();
	if (ActionClip == KatanaGroundPound)
	{
		if (Rider->GetCharacterMovement()->IsInWater())
		{
			FinishTechnique();
			return false;
		}
		NextTechniqueClip(KatanaGroundPoundLanding, false, 1.65f);
		if (IsDiveAttacking())
		{
			UseRightHandKatana();
			bImpactApplied = true;
			ApplyAreaImpact(TechniqueTarget, 170.f, 36.f);
		}
		return IsDiveAttacking();
	}
	NextTechniqueClip(TechniqueAction == ETechniqueAction::ShieldDive ? TEXT("ShieldDiveRecover") : TEXT("DiveLand"), false, 1.4f);
	return IsDiveAttacking();
}

void UScalebornRiderActionComponent::TickTechnique(float DeltaTime)
{
	UCharacterMovementComponent* Movement = Rider->GetCharacterMovement();
	if (!Rider->GetController() || Movement->IsInWater() || Animation->IsSeated())
	{
		FinishTechnique();
		return;
	}
	const float Progress = Elapsed / FMath::Max(PhaseLength, 0.01f);
	const bool bEnd = Progress >= 0.95f;
	const FRotator Facing(0.f, Rider->GetController()->GetControlRotation().Yaw, 0.f);
	const auto* Player = Cast<AScalebornPlayerController>(Rider->GetController());
	switch (TechniqueAction)
	{
	case ETechniqueAction::WorldUse:
		TickWorldInteraction(Progress);
		break;
	case ETechniqueAction::Cover:
		TickFieldCover(DeltaTime, Progress);
		break;
	case ETechniqueAction::PairedAction:
		TickPairedAction(DeltaTime, Progress);
		break;
	case ETechniqueAction::ChainGrapple:
		TickChainGrapple(Progress);
		break;
	case ETechniqueAction::Traversal:
		TickTraversal(DeltaTime, Progress);
		break;
	case ETechniqueAction::RopeSwing:
		TickRopeSwing(DeltaTime);
		break;
	case ETechniqueAction::BackEvade:
		if (TechniqueStage < 2)
		{
			Rider->AddActorWorldOffset(-Rider->GetActorForwardVector() * 310.f * DeltaTime, true);
		}
		if (bEnd && TechniqueStage == 0) NextTechniqueClip(TEXT("BackEvadeMid"), false, 2.6f);
		else if (bEnd && TechniqueStage == 1) NextTechniqueClip(TEXT("BackEvadeEnd"), false, 1.6f);
		else if (bEnd) FinishTechnique(true, true);
		break;
	case ETechniqueAction::Stagger:
		if (bEnd && TechniqueStage == 0) NextTechniqueClip(TEXT("StaggerLoop"), true);
		else if (TechniqueStage == 1 && Elapsed >= 0.65f) NextTechniqueClip(TEXT("StaggerEnd"), false, 1.25f);
		else if (bEnd && TechniqueStage == 2) FinishTechnique();
		break;
	case ETechniqueAction::Dive:
	case ETechniqueAction::ShieldDive:
		if (TechniqueStage == 0)
		{
			if (Progress >= (TechniqueAction == ETechniqueAction::ShieldDive ? 0.40f : 0.26f) && !bImpactApplied)
			{
				bImpactApplied = true;
				Rider->SetActorRotation(Facing);
				Rider->LaunchCharacter(Facing.Vector() * 510.f - FVector(0, 0, 1550.f), true, true);
			}
			if (Elapsed > 4.f) FinishTechnique();
		}
		else
		{
			if (Progress >= 0.15f && !bImpactApplied)
			{
				bImpactApplied = true;
				const bool bShield = TechniqueAction == ETechniqueAction::ShieldDive;
				ApplyAreaImpact(TechniqueTarget, bShield ? 230.f : 190.f, bShield ? 42.f : 35.f);
			}
			if (bEnd) FinishTechnique();
		}
		break;
	case ETechniqueAction::GroundCast:
		if (TechniqueStage < 2) Rider->SetActorRotation(Facing);
		if (bEnd && TechniqueStage == 0)
		{
			NextTechniqueClip(TEXT("GroundCastHold"), true);
		}
		else if (TechniqueStage == 1 && (bTechniqueReleased || Elapsed >= 3.f))
		{
			FHitResult Hit;
			if (FindTechniqueTarget(Hit, 2400.f))
			{
				TechniqueTarget = Hit.ImpactPoint + FVector(0, 0, 65);
				const FName Fire = PreferRiderClip(TEXT("Mixamo/Field_Combat/Fireball"));
				if (Fire.IsNone() || ResolveGameplayAnimation(Paragon(TEXT("GroundCastFire"))) != Paragon(TEXT("GroundCastFire")))
					NextTechniqueClip(TEXT("GroundCastFire"), false, 1.35f);
				else
					NextTechniqueClip(*Fire.ToString(), false, 2.6f);
			}
			else
			{
				ShowMessage(TEXT("Aim at a surface within reach."));
				FinishTechnique();
			}
		}
		else if (TechniqueStage == 2)
		{
			if (Progress >= (ActionClip == TEXT("Mixamo/Field_Combat/Fireball") ? .55f : .36f) && !bImpactApplied)
			{
				bImpactApplied = true;
				ApplyAreaImpact(TechniqueTarget, 210.f, 32.f);
			}
			if (bEnd) FinishTechnique();
		}
		break;
	case ETechniqueAction::HoverCast:
		if (bEnd && TechniqueStage == 0)
		{
			bTechniqueFlying = true;
			Movement->SetMovementMode(MOVE_Flying);
			NextTechniqueClip(TEXT("HoverLoop"), true);
		}
		else if (TechniqueStage == 1 && ((bTechniqueReleased && Elapsed >= 0.28f) || Elapsed >= 2.7f))
		{
			NextTechniqueClip(TEXT("HoverLand"), false, 1.25f);
		}
		else if (TechniqueStage == 2)
		{
			if (!bImpactApplied && Progress >= 0.35f)
			{
				bImpactApplied = true;
				ApplyAreaImpact(Rider->GetActorLocation(), 260.f, 30.f);
			}
			if (bEnd) FinishTechnique();
		}
		break;
	case ETechniqueAction::Sword:
		if (TechniqueStage == 0)
		{
			Rider->SetActorRotation(Facing);
			if (bTechniqueReleased || Elapsed >= 2.5f)
			{
				FHitResult Hit;
				TechniqueTarget = FindTechniqueTarget(Hit, 1500.f) ? Hit.ImpactPoint
					: Rider->GetActorLocation() + Facing.Vector() * 1150.f;
				NextTechniqueClip(TEXT("SwordThrow"), false, 1.55f);
			}
		}
		else if (TechniqueStage == 1)
		{
			if (!bBladeDetached && Progress >= 0.33f)
			{
				BladeGrip = RightBlade->GetRelativeTransform();
				BladeSocket = RightBlade->GetAttachSocketName();
				TechniqueOrigin = RightBlade->GetComponentLocation();
				RightBlade->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
				bBladeDetached = true;
			}
			if (bBladeDetached)
			{
				const float Travel = FMath::Clamp((Progress - 0.33f) / 0.44f, 0.f, 1.f);
				RightBlade->SetWorldLocationAndRotation(FMath::Lerp(TechniqueOrigin, TechniqueTarget, Travel),
					Facing + FRotator(0, 0, Travel * 720.f));
				if (Travel >= 1.f && !bImpactApplied)
				{
					bImpactApplied = true;
					ApplyAreaImpact(TechniqueTarget, 95.f, 36.f);
				}
			}
			if (bEnd) NextTechniqueClip(TEXT("SwordCatch"), false, 1.35f);
		}
		else
		{
			if (bBladeDetached)
			{
				const FVector Hand = Rider->GetMesh()->GetSocketTransform(BladeSocket).TransformPosition(BladeGrip.GetLocation());
				RightBlade->SetWorldLocation(FMath::Lerp(TechniqueTarget, Hand, FMath::Clamp(Progress / 0.64f, 0.f, 1.f)));
				if (Progress >= 0.64f) ReattachTechniqueBlade();
			}
			if (bEnd) FinishTechnique();
		}
		break;
	case ETechniqueAction::Grapple:
		if (TechniqueStage < 2)
		{
			const FVector Direction = TechniqueTarget - Rider->GetActorLocation();
			Rider->SetActorRotation(Direction.GetSafeNormal2D().Rotation());
		}
		if (bEnd && TechniqueStage == 0)
		{
			NextTechniqueClip(TEXT("GrappleCast"), false, 1.9f);
		}
		else if (TechniqueStage == 1 && Progress >= 0.43f)
		{
			TechniqueLine = MakeProp(TEXT("GrappleLine"), FishingLineMesh);
			if (!bAerialGrapple)
			{
				bTechniqueFlying = true;
				Movement->SetMovementMode(MOVE_Flying);
			}
			const FName Flight = bAerialGrapple ? PreferRiderClip(TEXT("Mixamo/Field_Movement/Flying")) : NAME_None;
			if (Flight.IsNone()) NextTechniqueClip(TEXT("GrapplePull"), false, 1.f);
			else NextTechniqueClip(*Flight.ToString(), false, 1.7f);
		}
		else if (TechniqueStage == 2)
		{
			const FVector Direction = TechniqueTarget - Rider->GetActorLocation();
			const double Distance = Direction.Size();
			FHitResult Block;
			if (bAerialGrapple)
			{
				Movement->Velocity = Direction.GetSafeNormal() * FMath::Clamp(Distance * 2.5, 330.0, 1800.0);
			}
			else
			{
				Rider->AddActorWorldOffset(Direction.GetSafeNormal() * FMath::Min(1450.0 * DeltaTime, FMath::Max(0.0, Distance - 40.0)), true, &Block);
			}
			if (TechniqueLine)
			{
				const FVector Hand = Rider->GetMesh()->GetSocketLocation(TEXT("hand_r"));
				const FVector Line = TechniqueAnchor - Hand;
				TechniqueLine->SetWorldLocationAndRotation(Hand + Line * 0.5, FRotationMatrix::MakeFromZ(Line).Rotator());
				TechniqueLine->SetWorldScale3D(FVector(0.025, 0.025, Line.Size() / 100.0));
			}
			if (bAerialGrapple && (Distance <= 96.0 || bEnd))
			{
				KickOffGrapple();
			}
			else if (Block.bBlockingHit || Distance <= 42.f || bEnd) FinishTechnique();
		}
		else if (TechniqueStage == 3 && bEnd) FinishTechnique();
		break;
	case ETechniqueAction::Recall:
		if (bEnd && TechniqueStage == 0)
		{
			NextTechniqueClip(TEXT("RecallLoop"), true);
		}
		else if (TechniqueStage == 1 && Elapsed >= 0.65f)
		{
			if (!Rider->TeleportTo(Roost.GetValue(), Rider->GetActorRotation()))
			{
				ShowMessage(TEXT("The roost is obstructed."));
			}
			NextTechniqueClip(TEXT("RecallEnd"));
		}
		else if (bEnd && TechniqueStage == 2) FinishTechnique();
		break;
	case ETechniqueAction::FurnitureRest:
		TickFurnitureRest(Progress, Player && Player->HasRiderMovementInput());
		break;
	case ETechniqueAction::GroundRest:
		if (!IsOnFoot())
		{
			FinishTechnique();
		}
		else if ((TechniqueStage == SittingDown || TechniqueStage == Seated) && Player && Player->HasRiderMovementInput())
		{
			StandFromGroundRest();
		}
		else if (TechniqueStage == SittingDown && bEnd) NextTechniqueClip(GroundSitHold, true);
		else if (TechniqueStage == FinishSittingBeforeStanding && bEnd) StandFromGroundRest();
		else if (TechniqueStage == ExerciseStart && bEnd)
		{
			NextTechniqueClip(TEXT("Mixamo/Seated_And_Floor/End_Bicycle_Sit_Up"), false, 2.4f);
		}
		else if ((TechniqueStage == StandingUp || TechniqueStage == ExerciseEnd) && bEnd) FinishTechnique();
		break;
	case ETechniqueAction::Emote:
		if ((bEnd && ActionClip != KatanaSeatedRest) || Movement->GetCurrentAcceleration().SizeSquared() > FMath::Square(10.f)
			|| !IsOnFoot()) FinishTechnique();
		break;
	default:
		TickAdvancedTechnique(DeltaTime, Progress);
		break;
	}
}

void UScalebornRiderActionComponent::StandFromGroundRest()
{
	if (TechniqueStage == SittingDown)
	{
		TechniqueStage = FinishSittingBeforeStanding;
	}
	else if (TechniqueStage == Seated || TechniqueStage == FinishSittingBeforeStanding)
	{
		if (TechniqueStage == FinishSittingBeforeStanding && Elapsed < PhaseLength * .95f) return;
		NextTechniqueClip(GroundStand, false, 2.8f);
		if (TechniqueAction == ETechniqueAction::GroundRest) TechniqueStage = StandingUp;
	}
}

bool UScalebornRiderActionComponent::TickSneakPosture(bool bMoving, float LookYaw, float DeltaTime)
{
	if (EquippedWeapon != EScalebornRiderWeapon::None || HasDrawnBlades() || IsPushingWheelbarrow()
		|| CarriedCrate.IsValid() || bMoving) return false;

	const bool bTurn = LocomotionClip == CrouchLeft || LocomotionClip == CrouchRight;
	const bool bRising = bTurn || LocomotionClip == CrouchExit;
	const bool bAlreadyLow = LocomotionClip == CrouchEnter || LocomotionClip == CrouchHold
		|| LocomotionClip == CrouchSettle || LocomotionClip == CrouchDeep;
	constexpr float EnterRate = 1.55f;
	constexpr float SettleRate = 1.85f;
	constexpr float RiseRate = 2.9f;
	constexpr float TurnRate = 1.4f;
	FName Clip;
	float Rate = 1.f;
	if (bSneakHeld)
	{
		if (LocomotionClip == CrouchEnter && LocomotionTime < Animation->GetClipLength(CrouchEnter) / EnterRate)
			return true;
		if (LocomotionClip == CrouchSettle && LocomotionTime < Animation->GetClipLength(CrouchSettle) / SettleRate)
			return true;
		Clip = bAlreadyLow || bRising ? CrouchHold : CrouchEnter;
		if (LocomotionClip == CrouchSettle || LocomotionClip == CrouchDeep)
			Clip = PreferRiderClip(CrouchDeep, CrouchHold);
		else if (LocomotionClip == CrouchHold && LocomotionTime >= .85f)
			Clip = PreferRiderClip(CrouchSettle, CrouchHold);
		Rate = Clip == CrouchEnter ? EnterRate : Clip == CrouchSettle ? SettleRate : 1.f;
	}
	else if (bAlreadyLow)
	{
		const float Turn = FMath::FindDeltaAngleDegrees(Rider->GetActorRotation().Yaw, LookYaw);
		Clip = FMath::Abs(Turn) >= 95.f ? PreferRiderClip(Turn < 0.f ? CrouchLeft : CrouchRight, CrouchExit) : CrouchExit;
		Rate = Clip == CrouchExit ? RiseRate : TurnRate;
		bIdleTurnInitialized = false;
	}
	else if (bRising)
	{
		return LocomotionTime < Animation->GetClipLength(LocomotionClip) / (bTurn ? TurnRate : RiseRate);
	}
	if (Clip.IsNone()) return false;
	if (LocomotionClip != Clip)
	{
		const bool bLoop = Clip == CrouchHold || Clip == CrouchDeep;
		const bool bInPlace = Clip != CrouchLeft && Clip != CrouchRight;
		if (!Animation->PlayRiderAnimation(Clip, bLoop, Rate, false, bInPlace)) return false;
		LocomotionClip = Clip;
		LocomotionTime = 0.f;
	}
	SetParagonMovement(bSneakHeld ? 145.f : 0.f, false, LookYaw, DeltaTime);
	return true;
}

void UScalebornRiderActionComponent::SetSneaking(bool bHeld)
{
	bSneakHeld = bHeld;
}

void UScalebornRiderActionComponent::SetSprinting(bool bHeld)
{
	if (bHeld && !bSprintHeld)
	{
		StowCannabis(true);
		const double Now = GetWorld()->GetTimeSeconds();
		bRunLikeHellHeld = Now - LastSprintPressTime <= 0.33;
		LastSprintPressTime = Now;
	}
	else if (!bHeld)
	{
		bRunLikeHellHeld = false;
	}
	bSprintHeld = bHeld;
}

void UScalebornRiderActionComponent::SetParagonMovement(float Speed, bool bFaceCamera, float LookYaw, float DeltaTime)
{
	UCharacterMovementComponent* Move = Rider->GetCharacterMovement();
	if (Speed > 0.f)
	{
		if (!LocomotionSpeed.IsSet()) LocomotionSpeed = Move->MaxWalkSpeed;
		Move->MaxWalkSpeed = Speed;
	}
	else if (LocomotionSpeed.IsSet())
	{
		Move->MaxWalkSpeed = LocomotionSpeed.GetValue();
		LocomotionSpeed.Reset();
	}
	if (bFaceCamera)
	{
		if (!LocomotionOrientation.IsSet()) LocomotionOrientation = Move->bOrientRotationToMovement != 0;
		Move->bOrientRotationToMovement = false;
		const float Yaw = FMath::FixedTurn(Rider->GetActorRotation().Yaw, LookYaw, 610.f * DeltaTime);
		Rider->SetActorRotation(FRotator(0.f, Yaw, 0.f));
	}
	else if (LocomotionOrientation.IsSet())
	{
		Move->bOrientRotationToMovement = LocomotionOrientation.GetValue();
		LocomotionOrientation.Reset();
	}
}

void UScalebornRiderActionComponent::StopParagonLocomotion(bool bRestoreMovement)
{
	if (bRestoreMovement) SetParagonMovement(0.f, false, 0.f, 0.f);
	if (!LocomotionClip.IsNone() && Animation->GetActiveRiderAnimation() == LocomotionClip)
	{
		Animation->StopRiderAnimation();
	}
	LocomotionClip = NAME_None;
	LocomotionTime = 0.f;
	FirearmLocomotion = {};
	BackJogPhase = EBackJogPhase::None;
	BackJogTransition = NAME_None;
}

bool UScalebornRiderActionComponent::SelectBackwardJog(const FVector& Input, float LookYaw, FName& Clip, bool& bLoop, float& Rate)
{
	const FRotator Look(0.f, LookYaw, 0.f);
	const FVector Local = Look.UnrotateVector(Input);
	const bool bBack = Local.X < -0.53;
	const bool bArmed = HasDrawnBlades() || EquippedWeapon != EScalebornRiderWeapon::None;
	const FBackwardJogClips& Clips = BackwardJog[bArmed ? 1 : 0];
	const FVector Velocity = Rider->GetVelocity();
	const double Alignment = FVector::DotProduct(Input, Velocity.GetSafeNormal2D());
	const bool bHasStride = Velocity.SizeSquared2D() > FMath::Square(145.0);
	const float YawDelta = FMath::FindDeltaAngleDegrees(Rider->GetActorRotation().Yaw, LookYaw);
	const int32 TurnSide = YawDelta < 0.f ? 0 : 1;
	const auto Transition = [&](FName Name, float Duration)
	{
		Clip = Name;
		if (Clip != LocomotionClip) Rate = FMath::Max(0.75f, Animation->GetClipLength(Name) / Duration);
		return true;
	};

	if (bBack)
	{
		if (BackJogPhase == EBackJogPhase::FromForward && LocomotionTime < 0.52f)
			return Transition(BackJogTransition, 0.52f);
		if (BackJogPhase == EBackJogPhase::Start && LocomotionTime < 0.34f)
			return Transition(Clips.Start, 0.34f);
		if (BackJogPhase != EBackJogPhase::Loop && BackJogPhase != EBackJogPhase::Start
			&& BackJogPhase != EBackJogPhase::FromForward)
		{
			if (bHasStride && Alignment > 0.56 && FMath::Abs(YawDelta) > 105.f)
			{
				BackJogPhase = EBackJogPhase::FromForward;
				BackJogTransition = bArmed && Velocity.SizeSquared2D() >= FMath::Square(390.0)
					? FastArmedJogSpin[TurnSide] : Clips.FromForward[TurnSide];
				return Transition(BackJogTransition, 0.52f);
			}
			BackJogPhase = EBackJogPhase::Start;
			return Transition(Clips.Start, 0.34f);
		}
		BackJogPhase = EBackJogPhase::Loop;
		const double Grade = -FVector::DotProduct(Input, Rider->GetCharacterMovement()->CurrentFloor.HitResult.ImpactNormal);
		Clip = Grade > 0.13 ? Clips.Uphill : Grade < -0.13 ? Clips.Downhill
			: Local.Y < -0.3 ? Clips.CircleLeft : Local.Y > 0.3 ? Clips.CircleRight : Clips.Loop;
		bLoop = true;
		return true;
	}

	if ((BackJogPhase == EBackJogPhase::ToForward || BackJogPhase == EBackJogPhase::Pivot)
		&& !Input.IsNearlyZero() && LocomotionTime < 0.52f)
		return Transition(BackJogTransition, 0.52f);
	if (Input.IsNearlyZero() && (BackJogPhase == EBackJogPhase::Start || BackJogPhase == EBackJogPhase::Loop
		|| BackJogPhase == EBackJogPhase::FromForward || (BackJogPhase == EBackJogPhase::Stop && LocomotionTime < 0.32f)))
	{
		BackJogPhase = EBackJogPhase::Stop;
		return Transition(Clips.Stop, 0.32f);
	}
	if (Local.X > 0.53 && bHasStride && (BackJogPhase == EBackJogPhase::Start || BackJogPhase == EBackJogPhase::Loop))
	{
		if (Alignment > 0.56 && FMath::Abs(YawDelta) > 105.f)
		{
			BackJogPhase = EBackJogPhase::ToForward;
			BackJogTransition = Clips.ToForward[TurnSide];
			return Transition(BackJogTransition, 0.52f);
		}
		if (Alignment < -0.46)
		{
			BackJogPhase = EBackJogPhase::Pivot;
			BackJogTransition = Clips.Pivot;
			return Transition(BackJogTransition, 0.52f);
		}
	}
	BackJogPhase = EBackJogPhase::None;
	return false;
}

bool UScalebornRiderActionComponent::TickParagonLocomotion(float DeltaTime)
{
	if (!IsOnFoot())
	{
		PreviousStairPosition.Reset();
		PreviousStairInput = FVector::ZeroVector;
		StairDirection = 0;
		StopParagonLocomotion();
		bIdleTurnInitialized = false;
		return false;
	}
	UCharacterMovementComponent* Movement = Rider->GetCharacterMovement();
	const FVector Acceleration = Movement->GetCurrentAcceleration();
	const bool bMoving = Acceleration.SizeSquared2D() > FMath::Square(10.f);
	const FVector Input = bMoving ? Acceleration.GetSafeNormal2D() : FVector::ZeroVector;
	const bool bSprintStride = LocomotionClip == SprintLoop || LocomotionClip == SprintUphill || LocomotionClip == SprintDownhill
		|| LocomotionClip == RunLikeHell;
	const float LookYaw = Rider->GetController()->GetControlRotation().Yaw;
	const FRotator Look(0.f, LookYaw, 0.f);
	if (TickStairLocomotion(Input, LookYaw, DeltaTime)) return true;
	if (TickUnarmedStyleLocomotion(Input, LookYaw, DeltaTime)) return true;
	if (IsDualWielding() && TickDualWieldLocomotion(Input, LookYaw, DeltaTime)) return true;
	if (!IsDualWielding() && HasFirearm() && TickFirearmLocomotion(Input, LookYaw, DeltaTime)) return true;
	if (!IsPushingWheelbarrow() && bRunLikeHellHeld && !bSneakHeld && bMoving && FVector::DotProduct(Input, Look.Vector()) > 0.35
		&& (Animation->GetActiveRiderAnimation() == RunLikeHell || Animation->PlayRiderAnimation(RunLikeHell, true)))
	{
		const float NormalSpeed = LocomotionSpeed.Get(Movement->MaxWalkSpeed);
		SetParagonMovement(FMath::Max(1000.f, NormalSpeed * 1.55f), false, LookYaw, DeltaTime);
		LocomotionClip = RunLikeHell;
		Animation->UpdateGroundLoopRate(LocomotionClip, DeltaTime);
		BackJogPhase = EBackJogPhase::None;
		bIdleTurnInitialized = false;
		return true;
	}
	if (!IsPushingWheelbarrow() && bSkipHeld && !bSprintHeld && !bSneakHeld && !IsCrawling() && bMoving && FVector::DotProduct(Input, Look.Vector()) > 0.35
		&& (Animation->GetActiveRiderAnimation() == Skipping || Animation->PlayRiderAnimation(Skipping, true)))
	{
		SetParagonMovement(120.f, false, LookYaw, DeltaTime);
		LocomotionClip = Skipping;
		Animation->UpdateGroundLoopRate(LocomotionClip, DeltaTime);
		BackJogPhase = EBackJogPhase::None;
		bIdleTurnInitialized = false;
		return true;
	}
	if (TickGameplayLocomotion(Input, LookYaw, DeltaTime))
	{
		return true;
	}
	if (EquippedWeapon == EScalebornRiderWeapon::Hammer)
	{
		StopParagonLocomotion(false);
		const float NormalSpeed = LocomotionSpeed.Get(Movement->MaxWalkSpeed);
		const bool bRunning = bSprintHeld && bMoving && !bSneakHeld;
		const float Speed = bSneakHeld ? 145.f : bRunning ? FMath::Max(625.f, NormalSpeed) : FMath::Min(275.f, NormalSpeed);
		SetParagonMovement(Speed, bMoving, LookYaw, DeltaTime);
		return false;
	}
	LocomotionTime += DeltaTime;
	if (TickSneakPosture(bMoving, LookYaw, DeltaTime)) return true;
	FName Desired;
	bool bLoop = false;
	float Rate = 1.f;
	const FName Pivot = EquippedWeapon == EScalebornRiderWeapon::None && !HasDrawnBlades()
		? PreferRiderClip(TEXT("Mixamo/Field_Movement/Sprint_Pivot"), SprintPivot) : SprintPivot;
	const bool bPivoting = LocomotionClip == SprintPivot || LocomotionClip == Pivot;
	const bool bExistingSprint = bSprintHeld && (bSprintStride || LocomotionClip == SprintStart || bPivoting);
	const bool bJogWasLooping = BackJogPhase == EBackJogPhase::Loop;
	if (bSneakHeld || bExistingSprint) BackJogPhase = EBackJogPhase::None;
	const bool bJog = !bSneakHeld && !bExistingSprint && SelectBackwardJog(Input, LookYaw, Desired, bLoop, Rate);
	if (bSneakHeld)
	{
		SetParagonMovement(145.f, true, LookYaw, DeltaTime);
		const FVector Local = Rider->GetActorTransform().InverseTransformVectorNoScale(Rider->GetVelocity());
		if (Local.SizeSquared2D() >= FMath::Square(16.f))
		{
			const int32 Direction = FMath::Abs(Local.Y) > FMath::Abs(Local.X) ? (Local.Y < 0.f ? 2 : 3) : (Local.X < 0.f ? 1 : 0);
			Desired = SneakClips[Direction];
			bLoop = true;
		}
	}
	else if (!bJog && bSprintHeld && bMoving)
	{
		const FVector Velocity = Rider->GetVelocity();
		const bool bReversing = bSprintStride && Velocity.SizeSquared2D() > FMath::Square(275.f)
			&& FVector::DotProduct(Input, Velocity.GetSafeNormal2D()) < -0.55;
		if (bReversing || (bPivoting && LocomotionTime < 0.40f))
		{
			Desired = Pivot;
			Rate = FMath::Max(1.f, Animation->GetClipLength(Pivot) / 0.46f);
		}
		else if (bSprintStride || bPivoting || (LocomotionClip == SprintStart && LocomotionTime >= 0.36f))
		{
			const double Grade = -FVector::DotProduct(Input, Movement->CurrentFloor.HitResult.ImpactNormal);
			Desired = Grade > 0.16 ? SprintUphill : Grade < -0.16 ? SprintDownhill : SprintLoop;
			bLoop = true;
			Rate = 1.1f;
		}
		else
		{
			Desired = SprintStart;
			Rate = 2.2f;
		}
	}
	else if (!bJog && (LocomotionClip == SprintStart || bSprintStride || bPivoting
		|| (LocomotionClip == SprintStop && LocomotionTime < 0.40f && !bMoving)))
	{
		Desired = SprintStop;
		Rate = 2.6f;
	}
	else if (!bJog && (LocomotionClip == TurnLeft || LocomotionClip == TurnRight || LocomotionClip == TurnBackLeft || LocomotionClip == TurnBackRight))
	{
		if (!bMoving && LocomotionTime < 0.68f)
		{
			return true;
		}
		if (!bMoving)
		{
			const float Turn = LocomotionClip == TurnBackLeft ? -180.f : LocomotionClip == TurnBackRight ? 180.f
				: LocomotionClip == TurnLeft ? -90.f : 90.f;
			Rider->AddActorWorldRotation(FRotator(0.f, Turn, 0.f));
		}
	}
	else if (!bJog && bIdleTurnInitialized && !bMoving && !bSprintHeld && Rider->GetVelocity().SizeSquared2D() < FMath::Square(24.f)
		&& EquippedWeapon == EScalebornRiderWeapon::None && !HasDrawnBlades())
	{
		const float DeltaYaw = FMath::FindDeltaAngleDegrees(IdleTurnYaw, LookYaw);
		if (FMath::Abs(DeltaYaw) >= 75.f)
		{
			const bool bReverse = FMath::Abs(DeltaYaw) >= 145.f;
			Desired = bReverse ? (DeltaYaw < 0.f ? TurnBackLeft : TurnBackRight) : (DeltaYaw < 0.f ? TurnLeft : TurnRight);
			Rate = bReverse ? FMath::Max(1.f, Animation->GetClipLength(Desired) / 0.76f) : 1.85f;
			IdleTurnYaw = LookYaw;
		}
	}
	if (!bIdleTurnInitialized || bMoving || bSneakHeld)
	{
		bIdleTurnInitialized = true;
		IdleTurnYaw = LookYaw;
	}
	if (!bSneakHeld)
	{
		const float NormalSpeed = LocomotionSpeed.Get(Movement->MaxWalkSpeed);
		const bool bBackSpeed = bJog && BackJogPhase != EBackJogPhase::ToForward && BackJogPhase != EBackJogPhase::Pivot;
		const float Speed = bBackSpeed ? FMath::Min(320.f, NormalSpeed) : bSprintHeld && bMoving && !bJog
			? FMath::Max(625.f, NormalSpeed) : 0.f;
		SetParagonMovement(Speed, bJog, LookYaw, DeltaTime);
	}
	if (Desired == LocomotionClip)
	{
		if (bLoop && bMoving) Animation->UpdateGroundLoopRate(Desired, DeltaTime);
		return !Desired.IsNone();
	}
	if (Desired.IsNone())
	{
		if (!LocomotionClip.IsNone() && Animation->GetActiveRiderAnimation() == LocomotionClip) Animation->StopRiderAnimation();
		LocomotionClip = NAME_None;
		return false;
	}
	if (Animation->PlayRiderAnimation(Desired, bLoop, Rate, bJogWasLooping && bJog && bLoop))
	{
		LocomotionClip = Desired;
		LocomotionTime = 0.f;
		if (bLoop && bMoving) Animation->UpdateGroundLoopRate(Desired, DeltaTime);
		return true;
	}
	return false;
}
