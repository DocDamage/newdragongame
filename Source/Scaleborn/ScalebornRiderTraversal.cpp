#include "ScalebornRiderActionComponent.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ScalebornPlayerController.h"
#include "ScalebornRiderAnimationComponent.h"
#include "ScalebornSwingRope.h"

namespace
{
	const FName Vault(TEXT("Fab/Traversal/Vault"));
	const FName Mantle(TEXT("Fab/Traversal/MantleLow"));
	const FName LedgeHang(TEXT("Fab/Traversal/LedgeHang"));
	const FName PullUp(TEXT("Fab/Traversal/LedgePullUp"));
	const FName LedgeReach(TEXT("Traversal/LedgeReach"));
	const FName LedgeReachBraced(TEXT("Traversal/LedgeReachBraced"));
	const FName LedgeHold(TEXT("Traversal/LedgeHold"));
	const FName ShimmyLeft(TEXT("Traversal/ShimmyLeft"));
	const FName ShimmyRight(TEXT("Traversal/ShimmyRight"));
	const FName LedgeClimb(TEXT("Traversal/LedgeClimb"));
	const FName LedgeClimbBraced(TEXT("Traversal/LedgeClimbBraced"));
	const FName LedgeDrop(TEXT("Traversal/LedgeDrop"));
	constexpr double GripHeight = 182.0;
	constexpr double GripDepth = 44.0;
	constexpr int32 Reaching = 0;
	constexpr int32 Hanging = 1;
	constexpr int32 Climbing = 2;
	constexpr int32 Hopping = 3;
	constexpr int32 Descending = 4;
}

bool UScalebornRiderActionComponent::TryClimbDown()
{
	if (!CanUseActions() || !IsOnFoot() || IsCrawling() || CombatAction != ECombatAction::None
		|| FishingPhase != EScalebornFishingPhase::Idle || IsPushingWheelbarrow() || CarriedCrate.IsValid()) return false;
	const FName Clip = PreferRiderClip(TEXT("Mixamo/Traversal_Transitions/Ledge_Descent"), TEXT("Mixamo/Climbing/Climbing_Down"));
	if (Clip.IsNone()) return false;

	const UCapsuleComponent* Capsule = Rider->GetCapsuleComponent();
	const double Radius = Capsule->GetScaledCapsuleRadius();
	const double HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const FVector Origin = Rider->GetActorLocation();
	const FVector Feet = Origin - FVector::UpVector * HalfHeight;
	const FVector Out = FRotator(0.f, Rider->GetControlRotation().Yaw, 0.f).Vector();
	const FCollisionObjectQueryParams StaticObjects(ECC_WorldStatic);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScarlettLedgeDown), false, Rider);
	UCharacterMovementComponent* Movement = Rider->GetCharacterMovement();
	const FVector Near = Feet - FVector::UpVector * 61.0;
	const FVector Beyond = Near + Out * (Radius + 105.0);
	FHitResult Wall;
	if (!GetWorld()->LineTraceSingleByObjectType(Wall, Beyond, Near, StaticObjects, Query)
		|| FMath::Abs(Wall.ImpactNormal.Z) > .35 || FVector::DotProduct(Out, Wall.ImpactNormal) < .72) return false;

	const FVector Lip = Wall.ImpactPoint + Wall.ImpactNormal.GetSafeNormal2D() * (Radius + 10.0);
	const FVector Top(Lip.X, Lip.Y, Feet.Z);
	FHitResult Lower;
	if (!GetWorld()->LineTraceSingleByObjectType(Lower, Top + FVector::UpVector * 12.0,
		Top - FVector::UpVector * 325.0, StaticObjects, Query) || !Movement->IsWalkable(Lower)) return false;
	const double Height = Feet.Z - Lower.ImpactPoint.Z;
	if (Height < 110.0 || Height > 315.0) return false;
	const FVector Across(Lip.X, Lip.Y, Origin.Z + 8.0);
	const FVector Destination = Lower.ImpactPoint + FVector::UpVector * (HalfHeight + 4.0);
	if (!TraversalCapsuleFits(Destination) || !TraversalPathClear(Origin, Across)
		|| !TraversalPathClear(Across, Destination)) return false;
	const float Rate = Animation->GetClipLength(Clip) / 1.55f;
	if (!BeginCombat(ECombatAction::Technique, Clip, false, Rate, true)) return false;

	TechniqueAction = ETechniqueAction::Traversal;
	TechniqueStage = Descending;
	TechniqueOrigin = Origin;
	TechniqueAnchor = Across;
	TechniqueTarget = Destination;
	LedgeWall = Wall.GetComponent();
	Rider->SetActorRotation((-Wall.ImpactNormal.GetSafeNormal2D()).Rotation());
	Movement->StopMovementImmediately();
	Movement->SetMovementMode(MOVE_Flying);
	bTechniqueFlying = true;
	LockMovement();
	return true;
}

bool UScalebornRiderActionComponent::TryTraversal()
{
	if (TechniqueAction == ETechniqueAction::Traversal && TechniqueStage == Hanging)
	{
		return BeginLedgeClimb();
	}
	if (!CanUseActions() || CombatAction != ECombatAction::None || Animation->IsSeated()
		|| FishingPhase != EScalebornFishingPhase::Idle || (!IsOnFoot() && !IsAirborne()))
	{
		return false;
	}
	if (AScalebornSwingRope* Rope = FindSwingRope(); Rope && BeginRopeSwing(*Rope))
	{
		return true;
	}

	const UCapsuleComponent* Capsule = Rider->GetCapsuleComponent();
	const double Radius = Capsule->GetScaledCapsuleRadius();
	const double HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const FVector Origin = Rider->GetActorLocation();
	const FVector FeetLocation = Origin - FVector::UpVector * HalfHeight;
	const FVector Forward = FRotator(0.f, Rider->GetController()->GetControlRotation().Yaw, 0.f).Vector();
	const FCollisionObjectQueryParams StaticObjects(ECC_WorldStatic);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScarlettLedge), false, Rider);
	UWorld* World = GetWorld();
	UCharacterMovementComponent* Movement = Rider->GetCharacterMovement();
	FHitResult Wall;
	const bool bAirborne = IsAirborne();
	const auto TraceWall = [&](double Height)
	{
		const FVector Start = FeetLocation + FVector::UpVector * Height;
		return World->LineTraceSingleByObjectType(Wall, Start, Start + Forward * (Radius + 112.0), StaticObjects, Query)
			&& FMath::Abs(Wall.ImpactNormal.Z) <= 0.38 && FVector::DotProduct(Forward, Wall.ImpactNormal) <= -0.55;
	};
	if (!(bAirborne ? TraceWall(105.0) || TraceWall(64.0) || TraceWall(29.0) : TraceWall(51.0)))
	{
		return false;
	}

	const FVector TowardLedge = (-Wall.ImpactNormal).GetSafeNormal2D();
	const FVector AlongLedge = FVector::CrossProduct(FVector::UpVector, TowardLedge);
	const FVector InsideEdge = Wall.ImpactPoint + TowardLedge * (Radius + 12.0);
	FHitResult Top;
	for (const FVector Sample : { InsideEdge, InsideEdge + TowardLedge * 34.0,
		InsideEdge + AlongLedge * (Radius * 0.8), InsideEdge - AlongLedge * (Radius * 0.8) })
	{
		const FVector Start(Sample.X, Sample.Y, FeetLocation.Z + 325.0);
		const FVector End(Sample.X, Sample.Y, Wall.ImpactPoint.Z + 3.0);
		FHitResult Surface;
		if (World->LineTraceSingleByObjectType(Surface, Start, End, StaticObjects, Query) && Movement->IsWalkable(Surface))
		{
			Top = Surface;
			break;
		}
	}
	if (!Top.IsValidBlockingHit())
	{
		return false;
	}

	FVector Destination = Top.ImpactPoint + FVector::UpVector * (HalfHeight + 8.0);
	const double Rise = Top.ImpactPoint.Z - FeetLocation.Z;
	const bool bHang = bAirborne || Rise >= 122.0;
	const FVector Lip(Wall.ImpactPoint.X, Wall.ImpactPoint.Y, Top.ImpactPoint.Z);
	const double CrossingHeight = Top.ImpactPoint.Z + HalfHeight + 12.0;
	FVector Hang = FVector::ZeroVector;
	FVector Approach = FVector::ZeroVector;
	bool bUseMixamo = false;
	double GripOffset = 0.0;
	if (bHang)
	{
		const double PreferredOffset = FMath::Max(GripDepth, Radius + 5.0);
		const auto FindHang = [&](double BelowLip, double Offset)
		{
			const FVector Candidate = Lip - TowardLedge * Offset - FVector::UpVector * BelowLip;
			const FVector Lift(Origin.X, Origin.Y, Candidate.Z);
			if (TraversalCapsuleFits(Candidate) && TraversalPathClear(Origin, Lift) && TraversalPathClear(Lift, Candidate))
			{
				Hang = Candidate;
				Approach = Lift;
				GripOffset = Offset;
				return true;
			}
			return false;
		};
		if ((bAirborne || Rise >= 185.0) && Animation->GetClipLength(LedgeReach) > 0.f)
		{
			bUseMixamo = FindHang(GripHeight - HalfHeight, PreferredOffset);
		}
		if (!bUseMixamo && !FindHang(32.0, Radius + 9.0) && !FindHang(32.0, Radius + 24.0))
		{
			return false;
		}
	}
	FName Clip = bHang ? (bUseMixamo ? LedgeReach : LedgeHang) : Mantle;
	if (!bHang && Rise <= 101.0)
	{
		FVector FarSide = Wall.ImpactPoint + TowardLedge * (Radius * 2.0 + 118.0);
		FarSide.Z = Top.ImpactPoint.Z + 15.0;
		FHitResult Floor;
		if (World->LineTraceSingleByObjectType(Floor, FarSide, FarSide - FVector::UpVector * (Rise + 65.0), StaticObjects, Query)
			&& Floor.ImpactPoint.Z < Top.ImpactPoint.Z - 30.0 && Movement->IsWalkable(Floor))
		{
			Destination = Floor.ImpactPoint + FVector::UpVector * (HalfHeight + 5.0);
			Clip = Vault;
		}
	}
	const FName DefaultClip = Clip;
	Clip = ResolveGameplayAnimation(Clip);
	if (bUseMixamo && bAirborne && Clip == LedgeReach) Clip = PreferRiderClip(LedgeReachBraced, LedgeReach);
	if (DefaultClip == Vault && Clip == Vault)
	{
		const FName Parkour = HasDrawnBlades() ? FName(TEXT("Mixamo/Field_Movement/Jumping_Over_Into_Combat"))
			: Rise <= 68.0 ? FName(TEXT("Mixamo/Field_Movement/Jump_Over")) : FName(TEXT("Mixamo/Field_Movement/Vault_Over_Box"));
		Clip = PreferRiderClip(Parkour, Vault);
	}
	const float Rate = bUseMixamo ? Animation->GetClipLength(Clip) / 0.38f
		: DefaultClip == Vault && Clip != Vault ? FMath::Max(1.0f, Animation->GetClipLength(Clip) / .81f) : bHang ? 1.f : 1.2f;
	if ((!bHang && !TraversalCapsuleFits(Destination)) || !BeginCombat(ECombatAction::Technique, Clip, bHang && !bUseMixamo, Rate, Clip != DefaultClip))
	{
		return false;
	}

	if (AScalebornPlayerController* Controller = Cast<AScalebornPlayerController>(Rider->GetController()))
	{
		Controller->EndAerialDismount();
	}
	TechniqueAction = ETechniqueAction::Traversal;
	TechniqueStage = bHang ? Reaching : Climbing;
	TechniqueOrigin = Origin;
	TechniqueTarget = Destination;
	TechniqueAnchor = FVector(Origin.X, Origin.Y, CrossingHeight);
	LedgeHangLocation = Hang;
	LedgeApproachLocation = Approach;
	LedgeLip = Lip;
	LedgeForward = TowardLedge;
	LedgeGripOffset = GripOffset;
	LedgeWall = Wall.GetComponent();
	bMixamoLedge = bUseMixamo;
	if (bMixamoLedge)
	{
		LedgeMeshOrigin = Rider->GetMesh()->GetRelativeLocation();
	}
	bLedgeForwardReleased = false;
	bTechniqueFlying = true;
	Movement->StopMovementImmediately();
	Movement->SetMovementMode(MOVE_Flying);
	Rider->SetActorRotation(TowardLedge.Rotation());
	LockMovement();
	return true;
}

bool UScalebornRiderActionComponent::TraversalCapsuleFits(const FVector& Center) const
{
	const UCapsuleComponent* Capsule = Rider->GetCapsuleComponent();
	return !GetWorld()->OverlapBlockingTestByChannel(Center, FQuat::Identity, Capsule->GetCollisionObjectType(),
		Capsule->GetCollisionShape(-2.f), FCollisionQueryParams(SCENE_QUERY_STAT(TraversalClearance), false, Rider),
		FCollisionResponseParams(Capsule->GetCollisionResponseToChannels()));
}

bool UScalebornRiderActionComponent::TraversalPathClear(const FVector& From, const FVector& To) const
{
	const UCapsuleComponent* Capsule = Rider->GetCapsuleComponent();
	FHitResult Hit;
	return !GetWorld()->SweepSingleByChannel(Hit, From, To, FQuat::Identity, Capsule->GetCollisionObjectType(),
		Capsule->GetCollisionShape(), FCollisionQueryParams(SCENE_QUERY_STAT(TraversalClearance), false, Rider),
		FCollisionResponseParams(Capsule->GetCollisionResponseToChannels()));
}

bool UScalebornRiderActionComponent::BeginLedgeClimb()
{
	const FVector Origin = Rider->GetActorLocation();
	const FVector AboveHang(Origin.X, Origin.Y, TechniqueAnchor.Z);
	const FVector AboveDeck(TechniqueTarget.X, TechniqueTarget.Y, TechniqueAnchor.Z);
	if (!TraversalCapsuleFits(TechniqueTarget) || !TraversalPathClear(Origin, AboveHang)
		|| !TraversalPathClear(AboveHang, AboveDeck) || !TraversalPathClear(AboveDeck, TechniqueTarget))
	{
		ShowMessage(TEXT("Climb-up blocked"));
		return false;
	}
	const FName DefaultClip = bMixamoLedge ? LedgeClimb : PullUp;
	const FName Assigned = ResolveGameplayAnimation(DefaultClip);
	const FName Clip = bMixamoLedge && !HasDrawnBlades() && Assigned == LedgeClimb
		? PreferRiderClip(LedgeClimbBraced, Assigned) : Assigned;
	const float Duration = bMixamoLedge ? 1.55f : Animation->GetClipLength(DefaultClip) / 1.25f;
	if (!BeginCombat(ECombatAction::Technique, Clip, false, Animation->GetClipLength(Clip) / FMath::Max(0.01f, Duration), Clip != DefaultClip))
	{
		return false;
	}
	TechniqueOrigin = Origin;
	TechniqueStage = Climbing;
	return true;
}

bool UScalebornRiderActionComponent::TryShimmy(double Distance)
{
	const UCapsuleComponent* Capsule = Rider->GetCapsuleComponent();
	const double Radius = Capsule->GetScaledCapsuleRadius();
	const double HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const FVector Along = FVector::CrossProduct(FVector::UpVector, LedgeForward);
	const FVector Near = LedgeLip + Along * Distance - FVector::UpVector * 30.0;
	const FCollisionObjectQueryParams StaticObjects(ECC_WorldStatic);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScarlettShimmy), false, Rider);
	FHitResult Wall, Top;
	if (!GetWorld()->LineTraceSingleByObjectType(Wall, Near - LedgeForward * (Radius + 34.0), Near + LedgeForward * 12.0, StaticObjects, Query)
		|| FMath::Abs(Wall.ImpactNormal.Z) > 0.38 || FVector::DotProduct(-Wall.ImpactNormal, LedgeForward) < 0.88)
	{
		return false;
	}
	const FVector Forward = (-Wall.ImpactNormal).GetSafeNormal2D();
	const FVector Deck = Wall.ImpactPoint + Forward * (Radius + 12.0);
	if (!GetWorld()->LineTraceSingleByObjectType(Top, Deck + FVector::UpVector * 70.0,
		Deck + FVector::UpVector * 3.0, StaticObjects, Query) || !Rider->GetCharacterMovement()->IsWalkable(Top)
		|| FMath::Abs(Top.ImpactPoint.Z - LedgeLip.Z) > 18.0)
	{
		return false;
	}
	const FVector Lip(Wall.ImpactPoint.X, Wall.ImpactPoint.Y, Top.ImpactPoint.Z);
	const FVector NewHang = Lip - Forward * LedgeGripOffset - FVector::UpVector * (bMixamoLedge ? GripHeight - HalfHeight : 32.0);
	if (!TraversalCapsuleFits(NewHang) || !TraversalPathClear(Rider->GetActorLocation(), NewHang))
	{
		return false;
	}
	Rider->SetActorLocationAndRotation(NewHang, Forward.Rotation(), true);
	LedgeLip = Lip;
	LedgeForward = Forward;
	LedgeWall = Wall.GetComponent();
	LedgeHangLocation = NewHang;
	TechniqueTarget = Top.ImpactPoint + FVector::UpVector * (HalfHeight + 8.0);
	TechniqueAnchor.Z = Lip.Z + HalfHeight + 12.0;
	return true;
}

bool UScalebornRiderActionComponent::BeginLedgeHop(double Direction)
{
	const FName DefaultClip(Direction < 0.0 ? TEXT("Mixamo/Climbing/Free_Hang_Hop_Left") : TEXT("Mixamo/Climbing/Free_Hang_Hop_Right"));
	const FName Clip = ResolveGameplayAnimation(DefaultClip);
	const double Sign = FMath::Sign(Direction);
	if (!TryShimmy(Sign * 4.0) || !BeginCombat(ECombatAction::Technique, Clip, false, 1.f, true))
	{
		return false;
	}
	LedgeHopDirection = Sign;
	TechniqueStage = Hopping;
	return true;
}

bool UScalebornRiderActionComponent::TryTraversalJump()
{
	if (TechniqueAction == ETechniqueAction::RopeSwing)
	{
		ReleaseRopeSwing(true);
		return true;
	}
	if (TechniqueAction == ETechniqueAction::Traversal && TechniqueStage == Hanging)
	{
		const AScalebornPlayerController* Controller = Cast<AScalebornPlayerController>(Rider->GetController());
		const double Side = Controller ? Controller->GetRiderMovementInput().X : 0.0;
		if (FMath::Abs(Side) < 0.45 || !BeginLedgeHop(Side))
		{
			BeginLedgeClimb();
		}
		return true;
	}
	return false;
}

void UScalebornRiderActionComponent::UpdateLedgeGrip(float DeltaTime, bool bHolding)
{
	if (!LedgeMeshOrigin.IsSet())
	{
		return;
	}
	USkeletalMeshComponent* Mesh = Rider->GetMesh();
	FVector Offset = Mesh->GetRelativeLocation();
	const double BaseZ = LedgeMeshOrigin->Z;
	double TargetZ = BaseZ;
	if (bHolding)
	{
		const double HandZ = (Mesh->GetSocketLocation(TEXT("hand_l")).Z + Mesh->GetSocketLocation(TEXT("hand_r")).Z) * 0.5;
		TargetZ = FMath::Clamp(Offset.Z + LedgeLip.Z - HandZ, BaseZ - 48.0, BaseZ + 48.0);
	}
	// Adjust only the rendered pose after animation evaluation. The capsule stays on
	// its collision-checked path even when the animation blueprint offsets the hips.
	Offset.Z = FMath::FInterpTo(Offset.Z, TargetZ, static_cast<double>(DeltaTime), 20.0);
	Mesh->SetRelativeLocation(Offset);
}

void UScalebornRiderActionComponent::RestoreLedgeMesh()
{
	if (LedgeMeshOrigin.IsSet())
	{
		Rider->GetMesh()->SetRelativeLocation(LedgeMeshOrigin.GetValue());
		LedgeMeshOrigin.Reset();
	}
}

bool UScalebornRiderActionComponent::TryTraversalDrop()
{
	if (TechniqueAction == ETechniqueAction::RopeSwing)
	{
		ReleaseRopeSwing(false);
		return true;
	}
	if (TechniqueAction != ETechniqueAction::Traversal)
	{
		return false;
	}
	const bool bRelease = bMixamoLedge && TechniqueStage == Hanging;
	FinishTechnique();
	if (bRelease)
	{
		const FName Clip = ResolveGameplayAnimation(LedgeDrop);
		Animation->PlayRiderAnimation(Clip, false, 1.65f, false, Clip != LedgeDrop);
		Rider->LaunchCharacter(-LedgeForward * 75.0 - FVector::UpVector * 110.0, true, true);
	}
	return true;
}

FString UScalebornRiderActionComponent::GetTraversalPrompt() const
{
	if (TechniqueAction == ETechniqueAction::RopeSwing)
	{
		return TEXT("W/S or stick Pump   Space / Pad A Jump off   Q / LB Let go");
	}
	if (TechniqueAction == ETechniqueAction::Traversal && TechniqueStage == Hanging)
	{
		return TEXT("A/D Shimmy   A/D + Space Hop   W / Space Climb   S / Q Drop");
	}
	return CanUseActions() && Rider && Rider->GetController() && CombatAction == ECombatAction::None
		&& (IsOnFoot() || IsAirborne()) && FindSwingRope()
		? TEXT("Z / L3 Grab rope") : FString();
}

void UScalebornRiderActionComponent::TickTraversal(float DeltaTime, float Progress)
{
	if (!LedgeWall.IsValid())
	{
		FinishTechnique();
		return;
	}
	if (TechniqueStage == Descending)
	{
		const FVector Desired = Progress < .41f
			? FMath::Lerp(TechniqueOrigin, TechniqueAnchor, FMath::SmoothStep(0.f, .41f, Progress))
			: FMath::Lerp(TechniqueAnchor, TechniqueTarget, FMath::SmoothStep(.41f, 1.f, Progress));
		FHitResult Block;
		Rider->SetActorLocation(Desired, true, &Block);
		if (Block.IsValidBlockingHit() || Block.bStartPenetrating || Progress >= 1.f) FinishTechnique();
		return;
	}
	if (TechniqueStage == Hopping)
	{
		UpdateLedgeGrip(DeltaTime, true);
		if (Progress >= 1.f || !TryShimmy(LedgeHopDirection * 125.0 * FMath::Min(DeltaTime, 0.05f)))
		{
			TechniqueStage = Hanging;
		}
		return;
	}
	if (TechniqueStage == Hanging)
	{
		UpdateLedgeGrip(DeltaTime, true);
		const AScalebornPlayerController* Controller = Cast<AScalebornPlayerController>(Rider->GetController());
		const FVector2D Input = Controller ? Controller->GetRiderMovementInput() : FVector2D::ZeroVector;
		if (Input.Y < -0.55)
		{
			TryTraversalDrop();
			return;
		}
		if (Input.Y < 0.25)
		{
			bLedgeForwardReleased = true;
		}
		else if (bLedgeForwardReleased && Input.Y > 0.55 && FMath::Abs(Input.X) < 0.45)
		{
			bLedgeForwardReleased = false;
			if (BeginLedgeClimb())
			{
				return;
			}
		}
		const bool bMoving = FMath::Abs(Input.X) > 0.22 && TryShimmy(Input.X * 57.0 * FMath::Min(DeltaTime, 0.05f));
		const FName DefaultClip = !bMixamoLedge ? LedgeHang : !bMoving ? LedgeHold : Input.X < 0 ? ShimmyLeft : ShimmyRight;
		const FName Clip = ResolveGameplayAnimation(DefaultClip);
		if (ActionClip != Clip && !BeginCombat(ECombatAction::Technique, Clip, true, bMoving ? 1.35f : 1.f, Clip != DefaultClip))
		{
			FinishTechnique();
		}
		return;
	}

	FVector Desired;
	const float ReachTime = bMixamoLedge ? 0.38f : 0.25f;
	if (TechniqueStage == Reaching)
	{
		Desired = Elapsed < 0.10f ? FMath::Lerp(TechniqueOrigin, LedgeApproachLocation, FMath::SmoothStep(0.f, 0.10f, Elapsed))
			: FMath::Lerp(LedgeApproachLocation, LedgeHangLocation, FMath::SmoothStep(0.10f, ReachTime, Elapsed));
	}
	else
	{
		UpdateLedgeGrip(DeltaTime, false);
		const FVector Rise(TechniqueOrigin.X, TechniqueOrigin.Y, TechniqueAnchor.Z);
		const FVector AcrossLedge(TechniqueTarget.X, TechniqueTarget.Y, TechniqueAnchor.Z);
		Desired = Progress < 0.40f ? FMath::Lerp(TechniqueOrigin, Rise, FMath::SmoothStep(0.f, 0.40f, Progress))
			: Progress < 0.80f ? FMath::Lerp(Rise, AcrossLedge, FMath::SmoothStep(0.40f, 0.80f, Progress))
			: FMath::Lerp(AcrossLedge, TechniqueTarget, FMath::SmoothStep(0.80f, 1.0f, Progress));
	}
	FHitResult Block;
	Rider->SetActorLocation(Desired, true, &Block);
	if (Block.IsValidBlockingHit() || Block.bStartPenetrating)
	{
		FinishTechnique();
	}
	else if (TechniqueStage == Reaching && Elapsed >= ReachTime)
	{
		TechniqueStage = Hanging;
		const FName Hold = ResolveGameplayAnimation(LedgeHold);
		if ((bMixamoLedge || Hold != LedgeHold)
			&& !BeginCombat(ECombatAction::Technique, bMixamoLedge ? Hold : ResolveGameplayAnimation(LedgeHang), true, 1.f, Hold != LedgeHold))
		{
			FinishTechnique();
		}
	}
	else if (TechniqueStage == Climbing && Progress >= 1.f)
	{
		FinishTechnique();
	}
}
