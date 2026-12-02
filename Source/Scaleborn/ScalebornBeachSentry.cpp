#include "ScalebornBeachSentry.h"

#include "Misc/ScopeExit.h"
#include "ScalebornNpcSmokingComponent.h"
#include "ScalebornBallista.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Collision/RopeBoneCapsuleProvider.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "ScalebornArrow.h"
#include "ScalebornFabGameplay.h"
#include "ScalebornGuardBreakDamage.h"
#include "ScalebornHitReaction.h"
#include "ScalebornRiderActionComponent.h"
#include "ScalebornRiderAnimationComponent.h"
#include "ScalebornPlayerController.h"
#include "UObject/ConstructorHelpers.h"

AScalebornBeachSentry::AScalebornBeachSentry()
{
	AmbientSmoking = CreateDefaultSubobject<UScalebornNpcSmokingComponent>(TEXT("AmbientSmoking"));
	PrimaryActorTick.bCanEverTick = true;
	Tags.Add(TEXT("ScalebornDamageable"));
	GetCapsuleComponent()->InitCapsuleSize(38.f, 90.f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	GetMesh()->SetRelativeLocationAndRotation(FVector(0, 0, -90), FRotator(0, -90, 0));
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Body(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"));
	GetMesh()->SetSkeletalMeshAsset(Body.Object);
	CreateDefaultSubobject<URopeBoneCapsuleProvider>(TEXT("RopeWrapColliders"))->SkeletalMesh = GetMesh();

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bRunPhysicsWithNoController = true;
	Movement->bCanWalkOffLedges = false;
	Movement->bOrientRotationToMovement = false;
	Movement->MaxAcceleration = 1250.f;
	Movement->BrakingDecelerationWalking = 1500.f;

	Shield = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RoundShield"));
	Shield->SetupAttachment(GetMesh(), TEXT("lowerarm_l"));
	Shield->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shield->SetRelativeLocation(FVector(13, 5, -12));
	Shield->SetRelativeRotation(FRotator(0, 0, 90));
	Shield->SetRelativeScale3D(FVector(0.62, 0.62, 0.07));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Disk(TEXT("/Engine/BasicShapes/Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Wood(TEXT("/Game/PIrateIsland/Materials/M_Wood_Planks"));
	Shield->SetStaticMesh(Disk.Object);
	Shield->SetMaterial(0, Wood.Object);
	Shield->SetVisibility(false);

	DeckBow = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DeckBow"));
	DeckBow->SetupAttachment(GetMesh(), TEXT("hand_l"));
	DeckBow->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DeckBow->SetRelativeRotation(FRotator(-18, -35, 52));
	DeckBow->SetRelativeScale3D(FVector(0.75));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Bow(TEXT("/Game/Scaleborn/Rider/Weapons/BowFlex/SM_AnimalSkinBow"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Arrow(TEXT("/Game/Scaleborn/Rider/Weapons/WoodArrow/historic_medieval_weapon_arrow_wood_03_xjsjfcp_high/StaticMeshes/SM_WoodArrow"));
	DeckBow->SetStaticMesh(Bow.Object);
	DeckBow->SetVisibility(false);
	DeckArrowMesh = Arrow.Object;
}

void AScalebornBeachSentry::SetShield(bool bEnabled)
{
	SetRole(bEnabled ? EScalebornBeachRole::Shield : EScalebornBeachRole::Sentry);
}

void AScalebornBeachSentry::SetRole(EScalebornBeachRole NewRole)
{
	Role = NewRole;
	const bool bEnabled = Role == EScalebornBeachRole::Shield;
	bShield = bEnabled;
	MaximumHealth = Health = bEnabled ? 145.f : Role == EScalebornBeachRole::Charger ? 160.f : Role == EScalebornBeachRole::Archer ? 90.f : 115.f;
	Shield->SetVisibility(bEnabled);
	DeckBow->SetVisibility(Role == EScalebornBeachRole::Archer);
	if (Role == EScalebornBeachRole::Drummer)
	{
		if (UStaticMesh* Drum = LoadObject<UStaticMesh>(nullptr,
			TEXT("/Game/PIrateIsland/StaticMeshes/Props/WoodBarrel_01a/SM_WoodBarrel_01a.SM_WoodBarrel_01a")))
		{
			DeckBow->SetStaticMesh(Drum);
			DeckBow->AttachToComponent(GetRootComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
			const FBoxSphereBounds Bounds = Drum->GetBounds();
			const double Scale = 19.0 / FMath::Max(1.0, Bounds.BoxExtent.Z);
			DeckBow->SetRelativeTransform(FTransform(FQuat::Identity, FVector(50, 0, -36) - Bounds.Origin * Scale, FVector(Scale)));
			DeckBow->SetVisibility(true);
		}
	}
	SetCanBeDamaged(!IsCrew());
	if (IsCrew())
	{
		Tags.Remove(TEXT("ScalebornDamageable"));
	}
	else
	{
		Tags.AddUnique(TEXT("ScalebornDamageable"));
	}
	ChangeState(EState::Patrol);
	Play(Role == EScalebornBeachRole::Archer ? TEXT("DeckBowIdle") : TEXT("SentryIdle"), true);
}

void AScalebornBeachSentry::HearDistraction(const FVector& Point)
{
	if (IsCrew() || (State != EState::Patrol && State != EState::Investigate && State != EState::Alert)
		|| FVector::DistSquared(GetActorLocation(), Point) > FMath::Square(1150.f)
		|| FVector::DistSquared2D(Home, Point) > FMath::Square(975.0))
	{
		return;
	}
	ChangeState(EState::Investigate);
	InvestigationPoint = Point;
	Play(TEXT("SentryPatrol"), true, 0.9f);
}

void AScalebornBeachSentry::Greet(const ACharacter& Rider)
{
	if (IsCrew())
	{
		SetActorRotation((Rider.GetActorLocation() - GetActorLocation()).GetSafeNormal2D().Rotation());
		ChangeState(EState::Patrol);
		Play(Role == EScalebornBeachRole::Drummer ? TEXT("CrewDrum") : TEXT("CrewWave"), false);
	}
}

bool AScalebornBeachSentry::CanJoinPairedMove() const
{
	return !IsCrew() && CanBeDamaged() && Health > 0.f && !Ballista.IsValid() && !PairedRider.IsValid()
		&& GetCharacterMovement()->IsMovingOnGround();
}

bool AScalebornBeachSentry::PlayPairedAnimation(ACharacter& Rider, FName Id, UAnimSequence& Clip, float Duration, bool bLoop)
{
	if (bExecutionVictim || (!IsPairedWith(Rider) && !CanJoinPairedMove()) || Duration <= 0.f || !GetMesh()->GetSkeletalMeshAsset()
		|| Clip.GetSkeleton() != GetMesh()->GetSkeletalMeshAsset()->GetSkeleton()) return false;
	ChangeState(EState::React);
	PairedRider = &Rider;
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetMesh()->PlayAnimation(&Clip, bLoop);
	GetMesh()->SetPlayRate(Clip.GetPlayLength() / Duration);
	ActiveClip = Id;
	return true;
}

void AScalebornBeachSentry::EndPairedAnimation()
{
	if (!bExecutionVictim) EndExecutionVictim();
}

bool AScalebornBeachSentry::CanBeExecuted(bool bPrompted) const
{
	return CanJoinPairedMove() && (!bPrompted || State == EState::React || Health <= MaximumHealth * .25f);
}

EScalebornExecutionEnemyRole AScalebornBeachSentry::GetExecutionRole() const
{
	if (Health <= 0.f || !CanBeDamaged()) return EScalebornExecutionEnemyRole::None;
	return bShield || Role == EScalebornBeachRole::Charger ? EScalebornExecutionEnemyRole::Heavy : EScalebornExecutionEnemyRole::Quick;
}

bool AScalebornBeachSentry::BlocksDamageFrom(const AActor* Source, bool bBreaksGuard) const
{
	const FVector Incoming = Source ? (Source->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() : GetActorForwardVector();
	const double Forward = FVector::DotProduct(Incoming, GetActorForwardVector());
	const double Side = FVector::DotProduct(Incoming, GetActorRightVector());
	const bool bFromAbove = Source && Source->GetActorLocation().Z - GetActorLocation().Z > 90.f;
	return bShield && !bBreaksGuard && ((State == EState::Overhead && bFromAbove)
		|| ((State == EState::Guard || State == EState::Alert) && Forward >= 0.0 && FMath::Abs(Side) <= FMath::Abs(Forward)));
}

bool AScalebornBeachSentry::WouldDieFrom(float Damage, const AActor& Attacker, bool bBreaksGuard) const
{
	return Health > 0.f && Damage * (BlocksDamageFrom(&Attacker, bBreaksGuard) ? .12f : 1.f) >= Health;
}

bool AScalebornBeachSentry::BeginExecutionVictim(ACharacter& Attacker, UAnimSequence& Clip, float Duration)
{
	if (!CanBeExecuted(false) || !PlayPairedAnimation(Attacker, Clip.GetFName(), Clip, Duration, false)) return false;
	bExecutionVictim = true;
	ExecutionPreviousTickOption = GetMesh()->VisibilityBasedAnimTickOption;
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	return true;
}

bool AScalebornBeachSentry::IsExecutionVictim(const ACharacter& Attacker) const
{
	return bExecutionVictim && IsPairedWith(Attacker);
}

void AScalebornBeachSentry::OnExecutionImpact(int32 Index, bool bFatal, const FVector& Point)
{
	if (!bExecutionVictim || (bFatal && Health <= 0.f)) return;
	if (ACharacter* Attacker = PairedRider.Get())
	{
		UScalebornFabGameplay::SpawnBlood(*this, Attacker, Point);
		if (bFatal) ApplyFatalExecutionDamage(*this, *Attacker, Health);
	}
}

void AScalebornBeachSentry::EndExecutionVictim(bool bRagdoll, FVector StrikeDirection)
{
	const bool bWasExecution = bExecutionVictim;
	bExecutionVictim = false;
	if (!PairedRider.IsValid() && !PairedRider.IsStale()) return;
	PairedRider.Reset();
	if (Health > 0.f)
	{
		GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		ChangeState(EState::Patrol);
		Play(TEXT("SentryIdle"), true);
	}
	else if (bWasExecution && bRagdoll)
	{
		if (!RagdollExecutionVictim(*this, StrikeDirection)) Play(TEXT("SentryDeathBack"), false);
	}
	else if (bWasExecution && GetMesh()->GetSingleNodeInstance())
	{
		GetMesh()->SetPosition(GetMesh()->GetSingleNodeInstance()->GetLength(), false);
		GetMesh()->Stop();
	}
	if (bWasExecution) GetMesh()->VisibilityBasedAnimTickOption = ExecutionPreviousTickOption;
}

void AScalebornBeachSentry::BeginPlay()
{
	Super::BeginPlay();
	Home = GetActorLocation();
	PatrolOffset = GetActorRightVector() * 130.f;
	Library = LoadObject<UScalebornRiderAnimationLibrary>(nullptr,
		TEXT("/Game/Scaleborn/Rider/Fab/DA_ScarlettFabAnimations.DA_ScarlettFabAnimations"));
	ParagonLibrary = LoadObject<UScalebornRiderAnimationLibrary>(nullptr,
		TEXT("/Game/Scaleborn/Rider/Fab/DA_ScarlettParagonAnimations.DA_ScarlettParagonAnimations"));
	Play(TEXT("SentryIdle"), true);
}

void AScalebornBeachSentry::Play(const TCHAR* Clip, bool bLoop, float Rate)
{
	const FName Id(*(FString(TEXT("Fab/Paragon/")) + Clip));
	if (ActiveClip == Id)
	{
		return;
	}
	const TSoftObjectPtr<UAnimSequence>* Asset = ParagonLibrary ? ParagonLibrary->Clips.Find(Id) : nullptr;
	if (!Asset && Library)
	{
		Asset = Library->Clips.Find(Id);
	}
	if (UAnimSequence* Sequence = Asset ? Asset->LoadSynchronous() : nullptr)
	{
		GetMesh()->PlayAnimation(Sequence, bLoop);
		GetMesh()->SetPlayRate(Rate);
		ActiveClip = Id;
		ClipTime = Sequence->GetPlayLength() / Rate;
	}
}

void AScalebornBeachSentry::ChangeState(EState NewState)
{
	if (NewState != EState::Patrol) AmbientSmoking->Stop();
	State = NewState;
	ActiveClip = NAME_None;
	Elapsed = 0.f;
	ClipTime = 0.f;
	GuardTimeInReach = 0.f;
	bHit = false;
	if (State != EState::Chase && State != EState::Patrol && State != EState::ChargeRun)
	{
		GetCharacterMovement()->StopMovementImmediately();
	}
}

bool AScalebornBeachSentry::CanSee(const ACharacter& Target) const
{
	const FVector Eyes = GetActorLocation() + FVector(0, 0, 33);
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(BeachSentrySight), false, this);
	Query.AddIgnoredActor(&Target);
	return !GetWorld()->LineTraceSingleByObjectType(Hit, Eyes, Target.GetActorLocation() + FVector(0, 0, 25),
		FCollisionObjectQueryParams(ECC_WorldStatic), Query);
}

void AScalebornBeachSentry::Move(const FVector& Direction, float Speed)
{
	GetCharacterMovement()->MaxWalkSpeed = Speed;
	AddMovementInput(Direction.GetSafeNormal2D(), 1.f, true);
}

void AScalebornBeachSentry::Patrol()
{
	if (AmbientSmoking->IsSmoking()) return;
	const FVector Destination = Home + (bPatrolReturn ? -PatrolOffset : PatrolOffset);
	const FVector Direction = Destination - GetActorLocation();
	if (Direction.SizeSquared2D() < FMath::Square(30.f))
	{
		Play(TEXT("SentryIdle"), true);
		if (Elapsed >= 2.1f)
		{
			bPatrolReturn = !bPatrolReturn;
			Elapsed = 0.f;
		}
		return;
	}
	if (Elapsed >= 0.75f)
	{
		SetActorRotation(Direction.GetSafeNormal2D().Rotation());
		Play(TEXT("SentryPatrol"), true, 0.85f);
		Move(Direction, 157.f);
	}
}

void AScalebornBeachSentry::Guard(const ACharacter& Target, const FVector& Direction, double Distance)
{
	GuardTimeInReach = Distance <= 184.f ? GuardTimeInReach + GetWorld()->GetDeltaSeconds() : 0.f;
	if (GuardTimeInReach >= 1.65f)
	{
		BeginAttack();
		return;
	}
	if (Distance > 175.f)
	{
		Play(TEXT("ShieldForward"), true);
		Move(Direction, 135.f);
	}
	else if (Distance < 109.f)
	{
		Play(TEXT("ShieldBack"), true);
		Move(-Direction, 105.f);
	}
	else
	{
		const FVector Right = GetActorRightVector();
		const double LateralInput = FVector::DotProduct(Target.GetLastMovementInputVector(), Right);
		const double LateralVelocity = FVector::DotProduct(Target.GetVelocity(), Right);
		const bool bLateralInput = FMath::Abs(LateralInput) >= 0.25;
		if (bLateralInput || FMath::Abs(LateralVelocity) >= 65.0)
		{
			const double Sign = FMath::Sign(bLateralInput ? LateralInput : LateralVelocity);
			Play(Sign < 0.0 ? TEXT("ShieldLeft") : TEXT("ShieldRight"), true);
			Move(Right * Sign, 100.f);
		}
		else
		{
			Play(TEXT("ShieldIdle"), true);
		}
	}
}

void AScalebornBeachSentry::BeginAttack()
{
	static const TCHAR* Clips[] = { TEXT("SentryAttack"), TEXT("SentryAttackAlternate"), TEXT("SentryAttackHeavy") };
	ChangeState(EState::Attack);
	Play(Clips[AttackVariant], false, AttackVariant == 2 ? 1.f : 1.25f);
	if (ActiveClip.IsNone())
	{
		Play(Clips[0], false, 1.25f);
	}
	AttackVariant = (AttackVariant + 1) % UE_ARRAY_COUNT(Clips);
}

void AScalebornBeachSentry::SignalAllies(const ACharacter& Target)
{
	for (TActorIterator<AScalebornBeachSentry> Ally(GetWorld()); Ally; ++Ally)
	{
		if (Ally->State == EState::Patrol
			&& !Ally->IsCrew()
			&& FVector::DistSquared2D(GetActorLocation(), Ally->GetActorLocation()) < FMath::Square(2200.0)
			&& FVector::DistSquared2D(Target.GetActorLocation(), Ally->GetActorLocation()) < FMath::Square(1750.0))
		{
			Ally->bCanSignal = false;
			Ally->CalledAlertUntil = GetWorld()->GetTimeSeconds() + 4.0;
			Ally->ChangeState(EState::Alert);
			Ally->SetActorRotation((Target.GetActorLocation() - Ally->GetActorLocation()).GetSafeNormal2D().Rotation());
			Ally->Play(Ally->bShield ? TEXT("ShieldDeploy") : TEXT("SentryAlert"), false);
		}
	}
}

void AScalebornBeachSentry::Fight(ACharacter& Target)
{
	const FVector Direction = Target.GetActorLocation() - GetActorLocation();
	const double Distance = Direction.Size2D();
	if (State != EState::Attack && Distance > 1.f)
	{
		SetActorRotation(Direction.GetSafeNormal2D().Rotation());
	}
	switch (State)
	{
	case EState::Alert:
		if (Elapsed >= ClipTime)
		{
			if (bCanSignal)
			{
				bCanSignal = false;
				ChangeState(EState::Signal);
				Play(TEXT("SentryPoint"), false, 1.65f);
			}
			else
			{
				ChangeState(bShield ? EState::Guard : EState::Chase);
			}
		}
		break;
	case EState::Signal:
		if (!bHit && Elapsed >= FMath::Min(ClipTime * 0.36f, 0.82f))
		{
			bHit = true;
			SignalAllies(Target);
		}
		if (Elapsed >= FMath::Min(ClipTime, 1.14f))
		{
			ChangeState(EState::Chase);
		}
		break;
	case EState::Chase:
		if (bShield && GuardCooldown <= 0.f && Distance <= 300.f)
		{
			ChangeState(EState::Alert);
			Play(TEXT("ShieldDeploy"), false);
		}
		else if (Distance <= 173.f)
		{
			BeginAttack();
		}
		else
		{
			Play(TEXT("SentryChase"), true, 1.15f);
			Move(Direction, 280.f);
		}
		break;
	case EState::Guard:
		Guard(Target, Direction, Distance);
		break;
	case EState::Attack:
		if (!bHit && Elapsed >= ClipTime * 0.42f)
		{
			bHit = true;
			if (Direction.SizeSquared() < FMath::Square(198.f)
				&& FVector::DotProduct(Direction.GetSafeNormal2D(), GetActorForwardVector()) > 0.60f && CanSee(Target))
			{
				UScalebornRiderActionComponent* Actions = Target.FindComponentByClass<UScalebornRiderActionComponent>();
				if (Actions && Actions->TryParry(*this))
				{
					GuardCooldown = 1.8f;
					ChangeState(EState::React);
					Play(TEXT("SentryHitFront"), false, 0.85f);
					return;
				}
				UGameplayStatics::ApplyDamage(&Target, bShield ? 32.f : 13.f, nullptr, this, UDamageType::StaticClass());
			}
		}
		if (Elapsed >= ClipTime + 0.5f)
		{
			ChangeState(EState::Chase);
		}
		break;
	default:
		break;
	}
}

void AScalebornBeachSentry::FireDeckArrow(ACharacter& Target)
{
	const FVector Origin = GetMesh()->GetSocketLocation(TEXT("hand_l"));
	FVector Aim = Target.GetActorLocation() + FVector::UpVector * 16.f;
	const double Flight = FVector::Distance(Origin, Aim) / AScalebornArrow::Speed;
	Aim += Target.GetVelocity() * FMath::Min(Flight, 0.23);
	Aim.Z -= 0.5 * GetWorld()->GetGravityZ() * AScalebornArrow::GravityScale * FMath::Square(Flight);
	const FVector Direction = (Aim - Origin).GetSafeNormal();
	FActorSpawnParameters Spawn;
	Spawn.Owner = this;
	Spawn.Instigator = this;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AScalebornArrow* Arrow = GetWorld()->SpawnActor<AScalebornArrow>(Origin, Direction.Rotation(), Spawn))
	{
		Arrow->Launch(DeckArrowMesh, Direction, this, 21.f);
		for (TActorIterator<AScalebornBeachSentry> Ally(GetWorld()); Ally; ++Ally)
		{
			Arrow->IgnoreActor(*Ally);
		}
	}
}

void AScalebornBeachSentry::FightAsSpecialist(ACharacter& Target, const FVector& Direction)
{
	const double Distance = Direction.Size2D();
	const bool bArcher = Role == EScalebornBeachRole::Archer;
	if (State != EState::ChargeRun)
	{
		SetActorRotation(Direction.GetSafeNormal2D().Rotation());
	}
	if (State == EState::Entrance)
	{
		if (Elapsed >= FMath::Min(ClipTime, 1.05f))
		{
			ChangeState(EState::Chase);
			if (!bArcher)
			{
				Play(TEXT("DeckChargerEntranceHold"), true);
			}
		}
		return;
	}
	if (!bEntrancePlayed)
	{
		bEntrancePlayed = true;
		ChangeState(EState::Entrance);
		const bool bAirTarget = Target.ActorHasTag(TEXT("ScalebornDragon")) && Target.GetCharacterMovement()->IsFlying();
		Play(bArcher ? (bAirTarget ? TEXT("DeckArcherEntranceAlt") : TEXT("DeckArcherEntrance")) : TEXT("DeckChargerEntrance"), false, 1.35f);
		return;
	}
	if (bArcher)
	{
		switch (State)
		{
		case EState::BowDraw:
			if (Elapsed >= ClipTime)
			{
				ChangeState(EState::BowAim);
				Play(TEXT("PowerHold"), true);
			}
			break;
		case EState::BowAim:
			if (Elapsed >= 0.42f)
			{
				ChangeState(EState::BowFire);
				Play(TEXT("PowerFire"), false, 1.35f);
			}
			break;
		case EState::BowFire:
			if (!bHit && Elapsed >= ClipTime * 0.16f)
			{
				bHit = true;
				if (CanSee(Target)) FireDeckArrow(Target);
			}
			if (Elapsed >= ClipTime + 0.75f)
			{
				ChangeState(EState::BowDraw);
				Play(TEXT("PowerDraw"), false, 1.45f);
			}
			break;
		default:
			ChangeState(EState::BowDraw);
			Play(TEXT("PowerDraw"), false, 1.45f);
			break;
		}
		return;
	}
	if (ActiveClip == FName(TEXT("Fab/Paragon/DeckChargerEntranceHold")) && Elapsed < 0.36f)
	{
		return;
	}
	switch (State)
	{
	case EState::ChargeReady:
		if (Elapsed >= FMath::Min(ClipTime, 0.66f))
		{
			ChangeState(EState::ChargeRun);
			Play(TEXT("ChargeRun"), false, 1.25f);
		}
		break;
	case EState::ChargeRun:
		Move(GetActorForwardVector(), 735.f);
		if (!bHit && Distance < 190.0 && FMath::Abs(Direction.Z) < 135.0
			&& FVector::DotProduct(Direction.GetSafeNormal2D(), GetActorForwardVector()) > 0.56 && CanSee(Target))
		{
			bHit = true;
			if (UScalebornRiderActionComponent* Actions = Target.FindComponentByClass<UScalebornRiderActionComponent>();
				!Actions || !Actions->TryParry(*this))
			{
				UGameplayStatics::ApplyDamage(&Target, 74.f, nullptr, this, UDamageType::StaticClass());
			}
		}
		if (bHit || Elapsed >= FMath::Max(ClipTime, 0.55f))
		{
			const bool bConnected = bHit;
			ChangeState(EState::ChargeRecover);
			Play(bConnected ? TEXT("ChargeHit") : TEXT("ChargeMiss"), false, 1.25f);
			ChargeCooldown = 2.5f;
		}
		break;
	case EState::ChargeRecover:
		if (Elapsed >= ClipTime) ChangeState(EState::Chase);
		break;
	default:
		if (ChargeCooldown <= 0.f && Distance > 240.0 && Distance < 900.0)
		{
			ChangeState(EState::ChargeReady);
			Play(TEXT("ChargeReady"), false, 1.2f);
		}
		else
		{
			Fight(Target);
		}
		break;
	}
}

void AScalebornBeachSentry::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ON_SCOPE_EXIT
	{
		const bool bIdleClip = ActiveClip == TEXT("Fab/Paragon/SentryIdle") || ActiveClip == TEXT("Fab/Paragon/DeckBowIdle");
		AmbientSmoking->Update(DeltaSeconds, Health > 0.f && State == EState::Patrol
			&& !PairedRider.IsValid() && bIdleClip);
	};
	if (PairedRider.IsValid()) return;
	if (PairedRider.IsStale()) EndExecutionVictim();
	Elapsed += DeltaSeconds;
	GuardCooldown = FMath::Max(0.f, GuardCooldown - DeltaSeconds);
	ChargeCooldown = FMath::Max(0.f, ChargeCooldown - DeltaSeconds);
	if (IsCrew())
	{
		if (Elapsed >= ClipTime) Play(TEXT("SentryIdle"), true);
		return;
	}
	APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	ACharacter* Target = PlayerController ? Cast<ACharacter>(PlayerController->GetPawn()) : nullptr;
	if (TickBallista(Target, DeltaSeconds)) return;
	const auto* Rider = Target ? Target->FindComponentByClass<UScalebornRiderActionComponent>() : nullptr;
	const double Distance = Target ? FVector::DistSquared(Target->GetActorLocation(), GetActorLocation()) : TNumericLimits<double>::Max();
	const bool bClose = Distance <= FMath::Square(Rider && Rider->IsSneaking() ? 315.f : 645.f);
	const double PursuitRange = GetWorld()->GetTimeSeconds() < CalledAlertUntil ? 1750.0 : 1050.0;
	const bool bCanPursue = Rider && Distance <= FMath::Square(PursuitRange)
		&& FVector::DistSquared2D(Home, GetActorLocation()) <= FMath::Square(675.f);
	if (State == EState::React)
	{
		if (Elapsed >= ClipTime)
		{
			ChangeState(bCanPursue ? EState::Chase : EState::Patrol);
		}
		return;
	}
	const FVector Direction = Target ? Target->GetActorLocation() - GetActorLocation() : FVector::ZeroVector;
	const bool bFlyingDragon = Target && Target->ActorHasTag(TEXT("ScalebornDragon")) && Target->GetCharacterMovement()->IsFlying();
	if (bFlyingDragon && bShield && GuardCooldown <= 0.f && Direction.SizeSquared2D() < FMath::Square(980.f)
		&& Direction.Z > 130.f && Direction.Z < 1850.f)
	{
		if (State != EState::Overhead)
		{
			ChangeState(EState::Overhead);
			Play(TEXT("OverheadRaise"), false, 1.25f);
		}
		else if (Elapsed >= ClipTime || ActiveClip != FName(TEXT("Fab/Paragon/OverheadRaise")))
		{
			SetActorRotation(Direction.GetSafeNormal2D().Rotation());
			const bool bAdvance = Direction.Size2D() > 430.0;
			Play(bAdvance ? TEXT("OverheadMove") : TEXT("OverheadHold"), true);
			if (bAdvance) Move(Direction, 118.f);
		}
		return;
	}
	if (State == EState::Overhead)
	{
		ChangeState(EState::Patrol);
		Play(TEXT("SentryIdle"), true);
	}
	if (State == EState::Investigate)
	{
		const FVector ToNoise = InvestigationPoint - GetActorLocation();
		if (Elapsed >= 4.2f)
		{
			ChangeState(EState::Patrol);
			Play(TEXT("SentryIdle"), true);
		}
		else if (ToNoise.SizeSquared2D() > FMath::Square(65.0) && Role != EScalebornBeachRole::Archer)
		{
			SetActorRotation(ToNoise.GetSafeNormal2D().Rotation());
			Move(ToNoise, 155.f);
		}
		else
		{
			SetActorRotation(ToNoise.GetSafeNormal2D().Rotation());
			Play(Role == EScalebornBeachRole::Archer ? TEXT("DeckBowIdle") : TEXT("SentryIdle"), true);
		}
		return;
	}
	if (Role == EScalebornBeachRole::Archer)
	{
		if (Target && (Rider || bFlyingDragon) && Distance < FMath::Square(2400.0) && CanSee(*Target))
		{
			FightAsSpecialist(*Target, Direction);
		}
		else if (State != EState::Patrol)
		{
			ChangeState(EState::Patrol);
			Play(TEXT("DeckBowIdle"), true);
		}
		return;
	}
	if (Role == EScalebornBeachRole::Charger && Target && ((bCanPursue && CanSee(*Target))
		|| State == EState::ChargeReady || State == EState::ChargeRun || State == EState::ChargeRecover))
	{
		FightAsSpecialist(*Target, Direction);
		return;
	}
	if (State == EState::Patrol)
	{
		if (bCanPursue && bClose && CanSee(*Target))
		{
			bCanSignal = !bShield;
			ChangeState(EState::Alert);
			Play(bShield ? TEXT("ShieldDeploy") : TEXT("SentryAlert"), false);
		}
		else
		{
			Patrol();
		}
	}
	else if (bCanPursue)
	{
		Fight(*Target);
	}
	else
	{
		ChangeState(EState::Patrol);
		Play(TEXT("SentryIdle"), true);
	}
}

float AScalebornBeachSentry::TakeDamage(float Damage, const FDamageEvent& Event, AController* DamageInstigator, AActor* Causer)
{
	if (State == EState::Dead || Damage <= 0.f)
	{
		return 0.f;
	}
	const bool bExecutionDamage = bExecutionVictim && IsFatalExecutionDamage(PairedRider, Event, Causer);
	EndPairedAnimation();
	const AActor* Source = DamageInstigator && DamageInstigator->GetPawn() ? DamageInstigator->GetPawn() : Causer;
	const FVector Incoming = Source ? (Source->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() : GetActorForwardVector();
	const double Forward = FVector::DotProduct(Incoming, GetActorForwardVector());
	const double Side = FVector::DotProduct(Incoming, GetActorRightVector());
	const bool bFromFront = Forward >= 0.0;
	const bool bFromSide = FMath::Abs(Side) > FMath::Abs(Forward);
	const bool bGuardBreak = Event.DamageTypeClass && Event.DamageTypeClass->IsChildOf(UScalebornGuardBreakDamage::StaticClass());
	const bool bBlocked = !bExecutionDamage && BlocksDamageFrom(Source, bGuardBreak);
	const float Taken = Super::TakeDamage(bBlocked ? Damage * 0.12f : Damage, Event, DamageInstigator, Causer);
	Health = FMath::Max(0.f, Health - Taken);
	if (Taken > 0.f && !bBlocked && !bExecutionDamage)
		UScalebornFabGameplay::SpawnBlood(*this, Source);
	if (Health <= 0.f)
	{
		if (AScalebornPlayerController* Player = Cast<AScalebornPlayerController>(DamageInstigator))
			Player->GetFabGameplay()->AwardDefeat();
		if (AScalebornBallista* Weapon = Ballista.Get()) Weapon->SetGunner(nullptr);
		ChangeState(EState::Dead);
		SetCanBeDamaged(false);
		if (!bExecutionDamage)
		{
			EndExecutionVictim();
			Play(bFromSide ? (Side < 0.0 ? TEXT("SentryDeathLeft") : TEXT("SentryDeathRight"))
				: (bFromFront ? TEXT("SentryDeathFront") : TEXT("SentryDeathBack")), false);
			if (ActiveClip.IsNone()) Play(bFromFront ? TEXT("SentryDeathFront") : TEXT("SentryDeathBack"), false);
		}
		SetActorEnableCollision(false);
		GetCharacterMovement()->DisableMovement();
		SetActorTickEnabled(false);
		SetLifeSpan(18.f);
	}
	else if (Taken > 0.f && !bBlocked && !bExecutionVictim)
	{
		if (bGuardBreak)
		{
			GuardCooldown = 5.f;
		}
		ChangeState(EState::React);
		using namespace ScalebornHitReaction;
		const FVector ImpactDirection = ScalebornHitReaction::Incoming(*this, Source, Event);
		const double ImpactFront = FVector::DotProduct(ImpactDirection, GetActorForwardVector());
		const EKind Direction = Directional(ImpactFront,
			FVector::DotProduct(ImpactDirection, GetActorRightVector()));
		const EKind Kind = Select(Direction, Taken, Event);
		const TCHAR* Name = ClipNames[static_cast<int32>(Kind)];
		const FString Path = FString::Printf(TEXT("/Game/Scaleborn/World/Population/Sentry/%s.%s"), Name, Name);
		const USkeletalMesh* Body = GetMesh()->GetSkeletalMeshAsset();
		if (UAnimSequence* Sequence = Kind != EKind::Front || ImpactFront >= 0.0
			? LoadObject<UAnimSequence>(nullptr, *Path, nullptr, LOAD_Quiet | LOAD_NoWarn) : nullptr;
			Sequence && Body && Sequence->GetSkeleton() == Body->GetSkeleton())
		{
			GetMesh()->PlayAnimation(Sequence, false);
			GetMesh()->SetPlayRate(1.f);
			ActiveClip = Sequence->GetFName();
			ClipTime = Sequence->GetPlayLength();
			return Taken;
		}
		const TCHAR* FacingClip = ImpactFront >= 0.0 ? TEXT("SentryHitFront") : TEXT("SentryHitBack");
		Play(Direction == EKind::Left ? TEXT("SentryHitLeft")
			: Direction == EKind::Right ? TEXT("SentryHitRight") : FacingClip, false, 1.25f);
		if (ActiveClip.IsNone()) Play(FacingClip, false, 1.25f);
	}
	return Taken;
}

void AScalebornBeachSentry::AssignBallista(AScalebornBallista& Weapon)
{
	Ballista = &Weapon;
	Weapon.SetGunner(this);
	ChangeState(EState::Patrol);
	Play(TEXT("SentryIdle"), true);
}

bool AScalebornBeachSentry::TickBallista(ACharacter* Target, float DeltaSeconds)
{
	AScalebornBallista* Weapon = Ballista.Get();
	if (!Weapon || !Weapon->IsOperational() || Weapon->GetGunner() != this)
	{
		Ballista.Reset();
		return false;
	}
	GetCharacterMovement()->StopMovementImmediately();
	if (State == EState::React)
	{
		Weapon->UpdateAim(nullptr, DeltaSeconds);
		if (Elapsed >= ClipTime) ChangeState(EState::Patrol);
		return true;
	}
	const bool bWinding = Weapon->UpdateAim(Target, DeltaSeconds);
	SetActorRotation(FRotator(0, Weapon->GetLauncherFacing().Yaw, 0));
	if (LastBallistaShot != Weapon->GetShotsFired())
	{
		LastBallistaShot = Weapon->GetShotsFired();
		ChangeState(EState::BowFire);
		Play(TEXT("PowerFire"), false, 1.45f);
	}
	else if (State != EState::BowFire || Elapsed >= ClipTime)
	{
		const EState Next = bWinding ? EState::BowAim : EState::Patrol;
		if (State != Next) ChangeState(Next);
		Play(bWinding ? TEXT("PowerHold") : TEXT("SentryIdle"), true);
	}
	return true;
}
