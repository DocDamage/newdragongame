#include "ScalebornFlightAnimComponent.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "ScalebornWater.h"
#include "GameFramework/PhysicsVolume.h"
#include "GameFramework/PlayerController.h"
#include "ScalebornPlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "ScalebornBurningComponent.h"
#include "ScalebornDragonActionComponent.h"

namespace
{
	TSoftObjectPtr<UAnimSequence> Clip(const TCHAR* Path) { return TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(Path)); }
	float SmoothStep(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }
}

UScalebornFlightAnimComponent::UScalebornFlightAnimComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	HoverAnim = Clip(TEXT("/Game/Scaleborn/Dragon/AS_Dragon_Hover_Tucked.AS_Dragon_Hover_Tucked"));
	FlyAnim = Clip(TEXT("/Game/Scaleborn/Dragon/AS_Dragon_Fly_Tucked.AS_Dragon_Fly_Tucked"));
	FastFlyAnim = Clip(TEXT("/Game/Scaleborn/Dragon/AS_Dragon_Fly_Fast_Tucked.AS_Dragon_Fly_Fast_Tucked"));
	WaterTakeOffAnim = Clip(TEXT("/Game/Scaleborn/Dragon/AS_Dragon_Fly_Ascend_Tucked.AS_Dragon_Fly_Ascend_Tucked"));
	LandTakeOffAnim = Clip(TEXT("/Game/Dragon/Animations/AS_Dragon_TakeOff.AS_Dragon_TakeOff"));
	GroundLandAnim = Clip(TEXT("/Game/Dragon/Animations/AS_Dragon_Land.AS_Dragon_Land"));
	LandReachAnim = Clip(TEXT("/Game/Scaleborn/Dragon/AS_Dragon_Hover_Reach.AS_Dragon_Hover_Reach"));
	DiveAnim = Clip(TEXT("/Game/Scaleborn/Dragon/AS_Dragon_Fly_Dive_Tucked.AS_Dragon_Fly_Dive_Tucked"));
	GlideAnim = Clip(TEXT("/Game/Scaleborn/Dragon/AS_Dragon_Glide_Tucked.AS_Dragon_Glide_Tucked"));
	RollAnim = Clip(TEXT("/Game/Scaleborn/Dragon/AS_Dragon_Fly_WingsFolded.AS_Dragon_Fly_WingsFolded"));
	CarryHoverAnim = Clip(TEXT("/Game/Scaleborn/Dragon/AS_Dragon_Hover_Carry.AS_Dragon_Hover_Carry"));
	CarryFlyAnim = Clip(TEXT("/Game/Scaleborn/Dragon/AS_Dragon_Fly_Carry.AS_Dragon_Fly_Carry"));
	// Built by Scripts/make_puff_material.py.
	PuffMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Scaleborn/FX/M_SB_Puff.M_SB_Puff")));
	BankLeftAnim = Clip(TEXT("/Game/Scaleborn/Dragon/AS_Dragon_Fly_Bank_L_Tucked.AS_Dragon_Fly_Bank_L_Tucked"));
	BankRightAnim = Clip(TEXT("/Game/Scaleborn/Dragon/AS_Dragon_Fly_Bank_R_Tucked.AS_Dragon_Fly_Bank_R_Tucked"));
	FireStartAnim = Clip(TEXT("/Game/Scaleborn/Dragon/AS_Dragon_Hover_Fire_Start_Tucked.AS_Dragon_Hover_Fire_Start_Tucked"));
	FireLoopAnim = Clip(TEXT("/Game/Scaleborn/Dragon/AS_Dragon_Hover_Fire_Loop_Tucked.AS_Dragon_Hover_Fire_Loop_Tucked"));
	FireEndAnim = Clip(TEXT("/Game/Scaleborn/Dragon/AS_Dragon_Hover_Fire_End_Tucked.AS_Dragon_Hover_Fire_End_Tucked"));
	FlyFireLoopAnim = Clip(TEXT("/Game/Scaleborn/Dragon/AS_Dragon_Fly_Fire_Breath_Tucked.AS_Dragon_Fly_Fire_Breath_Tucked"));
	// Built by Scripts/make_dragon_action_clips.py.
	auto Action = [](const TCHAR* Name)
	{
		return TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(FString::Printf(TEXT("/Game/Scaleborn/Dragon/Actions/AS_SB_Dragon_%s.AS_SB_Dragon_%s"), Name, Name)));
	};
	HardTurnLeftAnim = Action(TEXT("Fly_HardTurn_L"));
	HardTurnRightAnim = Action(TEXT("Fly_HardTurn_R"));
	HoverStrafeForwardAnim = Action(TEXT("Hover_Strafe_F"));
	HoverStrafeBackAnim = Action(TEXT("Hover_Strafe_B"));
	HoverStrafeLeftAnim = Action(TEXT("Hover_Strafe_L"));
	HoverStrafeRightAnim = Action(TEXT("Hover_Strafe_R"));
	BoostAnim = Action(TEXT("Fly_Boost"));
	AirBrakeAnim = Action(TEXT("Fly_AirBrake"));
	SwimStrokeAnim = Action(TEXT("Swim_Stroke"));
	SwimGlideAnim = Action(TEXT("Swim_Glide"));
	SwimSurfaceAnim = Action(TEXT("Swim_Surface"));
	LandHardAnim = Action(TEXT("Land_Hard"));
	LandDiveAnim = Action(TEXT("Land_Dive"));
	// Built by Scripts/make_fire_jet_material.py.
	FireJetMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Scaleborn/FX/M_SB_FireJet.M_SB_FireJet")));
	SprayMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Sphere.Sphere")));
	// Built by Scripts/make_water_spray_material.py.
	SprayMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Scaleborn/FX/M_SB_WaterSpray.M_SB_WaterSpray")));
}

void UScalebornFlightAnimComponent::OnUnregister()
{
	CancelIncrementalShore(TEXT("unregister"));
	Super::OnUnregister();
}

void UScalebornFlightAnimComponent::BeginPlay()
{
	Super::BeginPlay();
	ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	if (Dragon)
	{
		MeshBaseRelative = Dragon->GetMesh()->GetRelativeTransform();
		// The pack binds Space to Character::Jump, which pops the capsule up before the take-off clip has crouched
		// and pushed. Take-off is handled here instead, so the dragon doesn't jump on its own.
		Dragon->JumpMaxCount = 0;
		GroundTurnRate = Dragon->GetCharacterMovement()->RotationRate.Yaw;
		FlyMaxSpeedBase = Dragon->GetCharacterMovement()->MaxFlySpeed;
		SwimSpeedBase = Dragon->GetCharacterMovement()->MaxSwimSpeed;
		BuoyancyBase = Dragon->GetCharacterMovement()->Buoyancy;
		PrevYaw = Dragon->GetActorRotation().Yaw;

		// Bones the water gets flung from: wings count twice, as they sweep the widest arc in the roll.
		TArray<FName> Bones;
		Dragon->GetMesh()->GetBoneNames(Bones);
		for (const FName& Bone : Bones)
		{
			const FString B = Bone.ToString().ToLower();
			if (!B.StartsWith(TEXT("def-")))
			{
				continue;
			}
			if (B.Contains(TEXT("wing")))
			{
				FlingBones.Add(Bone);
				FlingBones.Add(Bone);
			}
			else if (B.Contains(TEXT("spine")) || B.Contains(TEXT("tail")) || B.Contains(TEXT("neck")) || B.Contains(TEXT("pelvis")))
			{
				FlingBones.Add(Bone);
			}
		}
		UE_LOG(LogTemp, Log, TEXT("ScalebornFlightAnim: %d spray bones"), FlingBones.Num());

		// World-space instanced droplets, one instance per particle.
		Spray = NewObject<UInstancedStaticMeshComponent>(Dragon, TEXT("WaterSpray"));
		Spray->SetStaticMesh(SprayMesh.LoadSynchronous());
		Spray->SetMaterial(0, SprayMaterial.LoadSynchronous());
		Spray->NumCustomDataFloats = 1;
		Spray->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Spray->SetCastShadow(false);
		Spray->SetCanEverAffectNavigation(false);
		Spray->SetMobility(EComponentMobility::Movable);
		Spray->SetupAttachment(Dragon->GetRootComponent());
		Spray->SetUsingAbsoluteLocation(true);
		Spray->SetUsingAbsoluteRotation(true);
		Spray->SetUsingAbsoluteScale(true);
		Spray->RegisterComponent();
		Spray->SetWorldTransform(FTransform::Identity);
		Dragon->AddInstanceComponent(Spray);

		// Flame jet blobs, like the spray: world-space instanced spheres, glowing additive.
		FireJet = NewObject<UInstancedStaticMeshComponent>(Dragon, TEXT("FireJet"));
		FireJet->SetStaticMesh(SprayMesh.LoadSynchronous());
		FireJet->SetMaterial(0, FireJetMaterial.LoadSynchronous());
		FireJet->NumCustomDataFloats = 2;
		FireJet->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		FireJet->SetCastShadow(false);
		FireJet->SetCanEverAffectNavigation(false);
		FireJet->SetMobility(EComponentMobility::Movable);
		FireJet->SetupAttachment(Dragon->GetRootComponent());
		FireJet->SetUsingAbsoluteLocation(true);
		FireJet->SetUsingAbsoluteRotation(true);
		FireJet->SetUsingAbsoluteScale(true);
		FireJet->RegisterComponent();
		FireJet->SetWorldTransform(FTransform::Identity);
		Dragon->AddInstanceComponent(FireJet);

		// The pack's flame effect sits fixed on the mesh root; it's moved to the mouth every frame while breathing.
		TInlineComponentArray<UNiagaraComponent*> Effects(Dragon);
		for (UNiagaraComponent* Fx : Effects)
		{
			if (Fx->GetName().Contains(TEXT("FireBreath")))
			{
				FireFX = Fx;
				FireFX->SetUsingAbsoluteLocation(true);
				FireFX->SetUsingAbsoluteRotation(true);
				FireFX->SetUsingAbsoluteScale(true);
				TArray<FNiagaraVariable> UserParams;
				FireFX->GetOverrideParameters().GetUserParameters(UserParams);
				for (const FNiagaraVariable& Var : UserParams)
				{
					UE_LOG(LogTemp, Log, TEXT("ScalebornFlightAnim: flame user parameter %s (%s)"), *Var.GetName().ToString(), *Var.GetType().GetName());
				}
			}
		}

	}
	// Load everything a take-off needs now, so the first take-off doesn't hitch on loading.
	for (const TSoftObjectPtr<UAnimSequence>* Soft : { &HoverAnim, &FlyAnim, &FastFlyAnim, &WaterTakeOffAnim, &LandTakeOffAnim, &GroundLandAnim, &LandReachAnim, &BankLeftAnim, &BankRightAnim, &DiveAnim, &GlideAnim, &RollAnim, &CarryHoverAnim, &CarryFlyAnim,
		&FireStartAnim, &FireLoopAnim, &FireEndAnim, &FlyFireLoopAnim, &HardTurnLeftAnim, &HardTurnRightAnim, &HoverStrafeForwardAnim,
		&HoverStrafeBackAnim, &HoverStrafeLeftAnim, &HoverStrafeRightAnim, &BoostAnim, &AirBrakeAnim, &SwimStrokeAnim, &SwimGlideAnim,
		&SwimSurfaceAnim, &LandHardAnim, &LandDiveAnim })
	{
		Soft->LoadSynchronous();
	}
}

bool UScalebornFlightAnimComponent::TryTakeOff()
{
	ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	UCharacterMovementComponent* Move = Dragon ? Dragon->GetCharacterMovement() : nullptr;
	if (!Move || Phase != EPhase::None)
	{
		return false;
	}
	CancelIncrementalShore(TEXT("takeoff"));
	if (MeshBaseRelative.Equals(FTransform::Identity))
	{
		MeshBaseRelative = Dragon->GetMesh()->GetRelativeTransform();
	}
	if (Move->IsSwimming() && bSubmerged)
	{
		return false;   // deep underwater Space swims up (TickSwim); take off once back at the surface
	}
	StopFire();
	MeshDrop = 0.f;

	if (Move->IsSwimming())
	{
		// Out of the water: flying straight away, a strong-flapping climb, and a barrel roll on the way up.
		Move->SetMovementMode(MOVE_Flying);
		Phase = EPhase::WaterClimb;
		PhaseTime = 0.f;
		PlayClip(3, WaterTakeOffAnim, 100000);
		// Where the sea is: the top of the swim volume, less the gap to the visible water surface.
		if (!WaterSurfaceBelow(Dragon->GetActorLocation(), SurfaceZ)) SurfaceZ = Dragon->GetActorLocation().Z;
		BreachLeft = BreachTime;
		BreachRate = BreachDrops / BreachTime;
		bLandingSplash = false;
		DripLeft = 0.f;
		PrevRoll = 0.f;
		return true;
	}
	if (Move->IsMovingOnGround())
	{
		if (UScalebornDragonActionComponent* Actions = Dragon->FindComponentByClass<UScalebornDragonActionComponent>();
			Actions && !Actions->YieldPassiveAction())
		{
			return false;
		}
		bCliffTakeOff = CanLaunchFromCliff(*Dragon);
		if (!BeginRiderCheck(*Dragon))
		{
			BeginGroundTakeOff(*Move, bCliffTakeOff);
		}
		return true;
	}
	return false;
}

void UScalebornFlightAnimComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	UCharacterMovementComponent* Move = Dragon ? Dragon->GetCharacterMovement() : nullptr;
	if (!Move)
	{
		return;
	}
	PhaseTime += DeltaTime;
	FlareTime = bGroundFlare ? FlareTime + DeltaTime : (Phase == EPhase::GroundLand ? FlareTime : 0.f);
	SinceDive = (bDiving || bPullingOut) ? 0.f : SinceDive + DeltaTime;
	TickSpray(DeltaTime);
	UpdateFlame(DeltaTime);
	TickFlames(DeltaTime);
	TickEffects(DeltaTime);
	TickCamera(DeltaTime);
	if (const auto* Actions = Dragon->FindComponentByClass<UScalebornDragonActionComponent>(); Actions && Actions->IsDowned())
		return;
	TickTalons(DeltaTime);
	if (TickShoreTransition(*Move, DeltaTime))
	{
		return;
	}

	switch (Phase)
	{
	case EPhase::RiderCheck:
		if (!Move->IsMovingOnGround() || ActionOwnsSlot())
		{
			StopClip();
			Phase = EPhase::None;
			return;
		}
		Dragon->ConsumeMovementInputVector();
		Move->StopMovementImmediately();
		if (PhaseTime >= 0.85f)
		{
			BeginGroundTakeOff(*Move, bCliffTakeOff && CanLaunchFromCliff(*Dragon));
		}
		return;

	case EPhase::CliffWindup:
		if (!Move->IsMovingOnGround() || ActionOwnsSlot())
		{
			StopClip();
			Phase = EPhase::None;
			return;
		}
		Dragon->ConsumeMovementInputVector();
		Move->StopMovementImmediately();
		if (PhaseTime >= 0.42f)
		{
			Move->SetMovementMode(MOVE_Flying);
			// The dragon Blueprint clears ground montages on the movement-mode switch.
			if (!IsTraversalAnimationPlaying())
			{
				PlayTraversalAnimation(ETraversalAnimation::CliffLaunch, PhaseTime);
			}
			Phase = EPhase::CliffGlide;
			PhaseTime = 0.f;
		}
		return;

	case EPhase::CliffGlide:
	{
		// Clear the rock with the wings folded, then convert the drop into a glide.
		const float Open = FMath::SmoothStep(0.2f, 0.78f, PhaseTime);
		Move->Velocity = Dragon->GetActorForwardVector() * FMath::Lerp(620.f, 1250.f, Open);
		Move->Velocity.Z = FMath::Lerp(-325.f, 90.f, Open);
		if (PhaseTime >= 0.84f)
		{
			FinishTakeOff();
		}
		return;
	}

	case EPhase::LandWindup:
		// Crouch and leap happen in the clip with the body on the ground: the legs really drive off it.
		// The take-off clip lifts the body about 2 m above its feet by its peak; flight clips carry the body at
		// that same height, so the capsule can start climbing there without the body jumping.
		if (!bRunTakeOff)
		{
			Move->Velocity.X = 0.f;
			Move->Velocity.Y = 0.f;
		}
		if (PhaseTime >= LandLiftDelay)
		{
			Move->SetMovementMode(MOVE_Flying);
			Phase = EPhase::LandClimb;
			PhaseTime = 0.f;
		}
		return;

	case EPhase::LandClimb:
	{
		// Carry on from the leap (it's still rising) behind the wing beats, a little forward, easing into a hover.
		const float A = FMath::Clamp(PhaseTime / LandClimbTime, 0.f, 1.f);
		Move->Velocity.Z = FMath::Lerp(LandLeapSpeed, 0.f, A) + LandClimbSpeed * FMath::Sin(PI * A);
		const float Forward = FMath::Max(LandForwardSpeed * (1.f - A), bRunTakeOff ? RunTakeOffCarry : 0.f);
		const FVector Fwd = Dragon->GetActorForwardVector() * Forward;
		Move->Velocity.X = Fwd.X;
		Move->Velocity.Y = Fwd.Y;
		if (A >= 1.f)
		{
			FinishTakeOff();   // hand over to the tucked flapping clips (blends out the take-off clip)
		}
		return;
	}

	case EPhase::WaterClimb:
	{
		const float A = FMath::Clamp(PhaseTime / WaterClimbTime, 0.f, 1.f);
		Move->Velocity.Z = WaterClimbSpeed * (1.f - A * A);
		// Nose swings up to the sky as it leaves the water, corkscrews about its own body while climbing,
		// then levels out at the top.
		const float Pitch = PitchUpDegrees * SmoothStep(A / 0.22f) * (1.f - SmoothStep((A - 0.72f) / 0.28f));
		ApplyRoll(RollDegrees * SmoothStep((A - 0.1f) / 0.62f), Pitch);
		// Wings fold in tight for the spin, then open again to beat up into the hover.
		const bool bSpinning = A >= 0.06f && A < 0.7f;
		if (bSpinning && ActiveClip != 15)
		{
			PlayClip(15, RollAnim, 100000);
		}
		else if (!bSpinning && A >= 0.7f && ActiveClip == 15)
		{
			PlayClip(3, WaterTakeOffAnim, 100000);
		}
		const float RollRate = DeltaTime > 0.f ? FMath::DegreesToRadians(RollAngle - PrevRoll) / DeltaTime : 0.f;
		PrevRoll = RollAngle;
		EmitBreach(DeltaTime);
		// Water streams off from the start; the roll flings it hardest at its fastest.
		EmitShakeOff(DeltaTime, RollRate, 0.35f + 0.65f * FMath::Clamp(FMath::Abs(RollRate) / 7.f, 0.f, 1.f));
		if (A >= 1.f)
		{
			ApplyRoll(0.f, 0.f);
			DripLeft = DripTime;   // a few drips keep falling after the roll
			FinishTakeOff();
		}
		return;
	}

	case EPhase::WaterLand:
	{
		const float LevelTime = FMath::Max(WaterLandTime, KINDA_SMALL_NUMBER);
		// A walkable bank terminates the landing immediately. A dry fall can finish
		// the level-out, while a swimmer keeps the original buoyancy settle window.
		if (Move->IsMovingOnGround() || Move->IsFlying()
			|| PhaseTime >= (Move->IsSwimming() ? FMath::Max(LevelTime, WaterSettleTime) : LevelTime))
		{
			ApplyRoll(0.f, 0.f);
			Phase = EPhase::None;
			PhaseTime = 0.f;
			return;
		}
		// Splash spreads out while the body settles level in the water.
		EmitBreach(DeltaTime);
		const float A = FMath::Clamp(PhaseTime / LevelTime, 0.f, 1.f);
		ApplyRoll(0.f, LandPitchStart * (1.f - SmoothStep(A)));
		// Settle in gently: no faster than the splash-down speed while dropping in, then the water soaks it up.
		if (!Move->IsSwimming())
		{
			Move->Velocity.Z = FMath::Max(Move->Velocity.Z, LandSinkSpeed);
		}
		else
		{
			// Water drag: kills the plunge, then lets buoyancy ease it to its floating depth without bobbing deep.
			Move->Velocity.Z = FMath::FInterpTo(Move->Velocity.Z, 0.f, DeltaTime, Move->Velocity.Z < 0.f ? 8.f : 3.f);
		}
		return;
	}

	case EPhase::GroundLand:
	{
		// Level the body while the clip takes the weight; hand back to the anim blueprint as the clip ends. The body
		// was lowered to meet the ground in the flare; let it rise back as the landing clip's pose blends in.
		// The montage blend is linear over BlendTime: the reaching pose (body lowered so its feet were on the ground)
		// hands over to the landing pose (feet on the ground with no lowering) at the same rate, so the feet stay put.
		MeshDrop = LandDropStart * FMath::Max(0.f, 1.f - PhaseTime / FMath::Max(BlendTime, 0.05f));
		ApplyRoll(0.f, LandPitchStart * (1.f - SmoothStep(PhaseTime / 0.35f)));
		// Landing into a run: once the feet have taken the weight, steering away cuts the settle short.
		if (PhaseTime > 0.4f && Move->GetLastInputVector().SizeSquared() > 0.04f)
		{
			MeshDrop = 0.f;
			ApplyRoll(0.f, 0.f);
			StopClip();
			Phase = EPhase::None;
			PhaseTime = 0.f;
			return;
		}
		Move->Velocity.X = 0.f;
		Move->Velocity.Y = 0.f;
		const UAnimSequence* Seq = GroundLandAnim.Get();
		if (PhaseTime >= (Seq ? Seq->GetPlayLength() : 2.f) - GroundTouchClipTime - BlendTime)
		{
			Phase = EPhase::None;
			PhaseTime = 0.f;
		}
		return;
	}

	case EPhase::Trick:
		TickTrick(DeltaTime);
		return;

	case EPhase::None:
	default:
		if (DripLeft > 0.f)
		{
			DripLeft -= DeltaTime;
			EmitShakeOff(DeltaTime, 0.f, 0.12f * FMath::Clamp(DripLeft / DripTime, 0.f, 1.f));
		}
		if (BreachLeft > 0.f)
		{
			EmitBreach(DeltaTime);   // a plunge's splash
		}
		// Flying: a weightier, wider turn than on the ground.
		Move->RotationRate.Yaw = Move->IsFlying() ? FlightTurnRate : GroundTurnRate;
		if (Move->IsFlying())
		{
			if (HandleTrickKeys())
			{
				return;
			}
			TickDive(DeltaTime);
		}
		if (Move->IsFlying() && TickFlightOverWater(DeltaTime))
		{
			return;   // just touched down (or plunged in)
		}
		if (Move->IsSwimming())
		{
			TickSwim(DeltaTime);
			TickUnderwaterActions(*Dragon, *Move, DeltaTime);
		}
		else
		{
			bSwimBrakeHeld = false;
		}
		TickSpeedModifiers(DeltaTime);
		if (ActionOwnsSlot())
		{
			return;   // an action clip (UScalebornDragonActionComponent) has the slot
		}
		if (TickFire(DeltaTime))
		{
			return;   // the fire clips own the slot
		}
		TickFlapping();
		return;
	}
}

bool UScalebornFlightAnimComponent::TickFire(float DeltaTime)
{
	ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	const UCharacterMovementComponent* Move = Dragon->GetCharacterMovement();
	const APlayerController* PC = Cast<APlayerController>(Dragon->GetController());
	const bool bKeyDown = Move->IsFlying() && PC
		&& (PC->IsInputKeyDown(EKeys::G) || (Cast<AScalebornPlayerController>(PC) && Cast<AScalebornPlayerController>(PC)->IsGamepadActionDown(EKeys::Gamepad_RightShoulder)));
	// A release only counts once it lasts a moment, so a one-frame dropout doesn't cut the breath short.
	FireReleaseTime = bKeyDown ? 0.f : FireReleaseTime + DeltaTime;
	const bool bHeld = Move->IsFlying() && (bKeyDown || (FireState != EFire::Off && FireReleaseTime < FireReleaseGrace));
	// Breathing fire, the dragon slows to a glide: the flame is simulated in world space, so at full speed the
	// dragon would fly through its own fire.
	UCharacterMovementComponent* MoveRW = Dragon->GetCharacterMovement();
	if (FireState != EFire::Off && Move->IsFlying())
	{
		if (SavedMaxFlySpeed < 0.f)
		{
			SavedMaxFlySpeed = MoveRW->MaxFlySpeed;
		}
		// Ease the top speed down so it brakes smoothly instead of stopping dead.
		MoveRW->MaxFlySpeed = FMath::FInterpTo(MoveRW->MaxFlySpeed, FireMaxSpeed, DeltaTime, 3.f);
	}
	else if (SavedMaxFlySpeed >= 0.f)
	{
		MoveRW->MaxFlySpeed = SavedMaxFlySpeed;
		SavedMaxFlySpeed = -1.f;
	}
	auto Length = [](const TSoftObjectPtr<UAnimSequence>& Soft)
	{
		const UAnimSequence* Seq = Soft.Get();
		return Seq ? Seq->GetPlayLength() : 1.f;
	};
	FireTime += DeltaTime;

	switch (FireState)
	{
	case EFire::Off:
		if (!bHeld)
		{
			return false;
		}
		FireState = EFire::Starting;
		FireTime = 0.f;
		PlayClip(5, FireStartAnim, 1);
		return true;

	case EFire::Starting:
		if (!bHeld)
		{
			BeginFireEnd();
			return true;
		}
		if (FireTime >= FireIgniteTime)
		{
			SetFlame(true);
		}
		if (FireTime >= Length(FireStartAnim) - BlendTime)
		{
			FireState = EFire::Looping;
			FireTime = 0.f;
			PlayClip(6, FireLoopAnim, 100000);
		}
		return true;

	case EFire::Looping:
		if (!bHeld)
		{
			BeginFireEnd();
		}
		else if (!FlyFireLoopAnim.IsNull())
		{
			// Flying on at speed: the pack's flying breath; slowed to a hover: the hover breath.
			const float Speed = Move->Velocity.Size();
			if (ActiveClip != 27 && Speed > FlySpeed + 150.f)
			{
				PlayClip(27, FlyFireLoopAnim, 100000);
			}
			else if (ActiveClip == 27 && Speed < FlySpeed)
			{
				PlayClip(6, FireLoopAnim, 100000);
			}
		}
		return true;

	case EFire::Ending:
	default:
		if (FireTime >= Length(FireEndAnim) - BlendTime || !Move->IsFlying())
		{
			FireState = EFire::Off;
			ActiveClip = -1;   // back to the speed-matched flapping clip
			return false;
		}
		return true;
	}
}

void UScalebornFlightAnimComponent::BeginFireEnd()
{
	FireState = EFire::Ending;
	FireTime = 0.f;
	SetFlame(false);
	PlayClip(7, FireEndAnim, 1);
}

void UScalebornFlightAnimComponent::StopFire()
{
	FireState = EFire::Off;
	SetFlame(false);
	if (SavedMaxFlySpeed >= 0.f)
	{
		if (ACharacter* Dragon = Cast<ACharacter>(GetOwner()))
		{
			Dragon->GetCharacterMovement()->MaxFlySpeed = SavedMaxFlySpeed;
		}
		SavedMaxFlySpeed = -1.f;
	}
}

bool UScalebornFlightAnimComponent::IsFlameOn() const
{
	return bFlameOn;
}

void UScalebornFlightAnimComponent::SetFlame(bool bOn)
{
	// Tracked here: a deactivated Niagara component still reports active while its last flames burn out,
	// which would stop a quick re-press from relighting it.
	if (!FireFX || bFlameOn == bOn)
	{
		return;
	}
	bFlameOn = bOn;
	if (bOn)
	{
		UpdateFlame(0.f);
		FireFX->Activate(true);
	}
	else
	{
		FireFX->Deactivate();   // stop emitting; flames already out finish burning
	}
}

void UScalebornFlightAnimComponent::UpdateFlame(float DeltaTime)
{
	// Keep the flame at the mouth, shooting where the open jaws point, and stream the flame jet from there.
	if (!bFlameOn)
	{
		return;
	}
	const ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	const USkeletalMeshComponent* Mesh = Dragon->GetMesh();
	// The tongue runs along the inside of the jaw, so it points where the open mouth faces.
	const FVector Root = Mesh->GetBoneLocation(TEXT("DEF-tongue_01"));
	const FVector Tip = Mesh->GetBoneLocation(TEXT("DEF-tongue_04"));
	const FVector Dir = (Tip - Root).GetSafeNormal();
	const FVector Mouth = Tip + Dir * MouthForward - FVector::UpVector * MouthDown;
	MouthPos = Mouth;
	MouthDir = Dir;
	TickFireHits(DeltaTime);
	if (FireFX)
	{
		FireFX->SetWorldScale3D(FVector(FireScale));
		FireFX->SetWorldLocationAndRotation(Mouth, (FRotationMatrix::MakeFromX(Dir).Rotator().Quaternion() * FireRotationOffset.Quaternion()));
	}

	// Each blob leaves with the dragon's own speed, so the fire stays ahead of it however fast it flies.
	const FVector BodyVel = Dragon->GetCharacterMovement()->Velocity;
	float Count = FireJetRate * DeltaTime + FlameCarry;
	for (; Count >= 1.f; Count -= 1.f)
	{
		FFlame& F = Flames.AddDefaulted_GetRef();
		const FVector Aim = FMath::VRandCone(Dir, FMath::DegreesToRadians(FireJetSpread));
		F.Pos = Mouth + Dir * FMath::FRandRange(0.f, 40.f) + FMath::VRand() * 8.f;
		F.Vel = Aim * FireJetSpeed * FMath::FRandRange(0.85f, 1.1f) + BodyVel;
		F.Life = FireJetLife * FMath::FRandRange(0.8f, 1.15f);
	}
	FlameCarry = Count;
}

void UScalebornFlightAnimComponent::TickFireHits(float DeltaTime)
{
	// What the flame touches: trace a fat sphere down the flame's reach a few times a second.
	FireHitClock += DeltaTime;
	if (FireHitClock < FireHitInterval)
	{
		return;
	}
	const float Interval = FireHitClock;
	FireHitClock = 0.f;

	ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	AController* Instigator = Dragon->GetController();
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornDragonFire), false, Dragon);
	// Never burn the dragon's own rider, her gear, or anything else riding on it.
	TArray<AActor*> Riding;
	Dragon->GetAttachedActors(Riding, true, true);
	Query.AddIgnoredActors(Riding);
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
	Objects.AddObjectTypesToQuery(ECC_Destructible);

	TArray<FHitResult> Hits;
	GetWorld()->SweepMultiByObjectType(Hits, MouthPos, MouthPos + MouthDir * FireReach, FQuat::Identity, Objects,
		FCollisionShape::MakeSphere(FireHitRadius), Query);
	Hits.Sort([](const FHitResult& A, const FHitResult& B) { return A.Distance < B.Distance; });

	TSet<AActor*> Done;
	for (const FHitResult& Hit : Hits)
	{
		AActor* Actor = Hit.GetActor();
		const UPrimitiveComponent* Part = Hit.GetComponent();
		if (!Actor || !Part || Done.Contains(Actor) || Actor->FindComponentByClass<UScalebornFlightAnimComponent>())
		{
			continue;
		}
		Done.Add(Actor);
		if (Actor->GetClass()->GetName().Contains(TEXT("Water")))
		{
			break;   // the sea puts the flame out
		}
		UGameplayStatics::ApplyDamage(Actor, FireDamagePerSecond * Interval, Instigator, Dragon, UScalebornFireDamage::StaticClass());

		// Small things burn whole; ground, cliffs and buildings catch fire where the flame struck, and stop it there.
		const FVector ImpactPoint = Hit.bStartPenetrating ? Part->Bounds.Origin : FVector(Hit.ImpactPoint);
		if (Part->Bounds.SphereRadius <= MaxIgniteRadius)
		{
			UScalebornBurningComponent::Ignite(Actor, Dragon, Instigator, BurnTime);
		}
		else
		{
			UScalebornBurningComponent::IgnitePatch(GetWorld(), ImpactPoint, Dragon, Instigator, BurnTime);
			break;
		}
	}
}

void UScalebornFlightAnimComponent::TickFlames(float DeltaTime)
{
	if (!FireJet || (Flames.IsEmpty() && FireJet->GetInstanceCount() == 0))
	{
		return;
	}
	for (int32 i = Flames.Num() - 1; i >= 0; --i)
	{
		FFlame& F = Flames[i];
		F.Age += DeltaTime;
		F.Vel *= FMath::Max(0.f, 1.f - 1.6f * DeltaTime);   // air slows the flame front
		F.Vel.Z += 250.f * DeltaTime;                        // hot gas rises
		F.Pos += F.Vel * DeltaTime;
		if (F.Age >= F.Life)
		{
			Flames.RemoveAtSwap(i, EAllowShrinking::No);
		}
	}
	TArray<FTransform> Xf;
	Xf.Reserve(Flames.Num());
	for (const FFlame& F : Flames)
	{
		// Tight and white-hot at the jaws, swelling and cooling to violet as it burns out.
		const float T = F.Age / F.Life;
		const float Size = FMath::Lerp(0.18f, 1.6f, FMath::Sqrt(T));
		const float Stretch = 1.f + FMath::Clamp(F.Vel.Size() / 2500.f, 0.f, 1.f);
		const FQuat Rot = FRotationMatrix::MakeFromZ(F.Vel.GetSafeNormal(UE_KINDA_SMALL_NUMBER, FVector::UpVector)).ToQuat();
		Xf.Emplace(Rot, F.Pos, FVector(Size, Size, Size * Stretch));
	}
	FireJet->ClearInstances();
	if (Xf.Num() > 0)
	{
		FireJet->AddInstances(Xf, /*bShouldReturnIndices*/ false, /*bWorldSpace*/ true);
		for (int32 i = 0; i < Flames.Num(); ++i)
		{
			const float T = Flames[i].Age / Flames[i].Life;
			const float Bright = FMath::Clamp(T / 0.06f, 0.f, 1.f) * (1.f - SmoothStep((T - 0.45f) / 0.55f));
			FireJet->SetCustomDataValue(i, 0, Bright * 0.55f, false);
			FireJet->SetCustomDataValue(i, 1, 1.f - T, false);
		}
		FireJet->MarkRenderStateDirty();
	}
}

void UScalebornFlightAnimComponent::TickFloat(float DeltaTime)
{
	// Unreal's buoyancy lets the dragon bob slowly between its back showing and only its head showing. Hold it
	// at a float line instead (back and folded wings above the water), easing towards it so it still rides gently.
	ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	UCharacterMovementComponent* Move = Dragon->GetCharacterMovement();
	float WaterZ = 0.f;
	if (!WaterSurfaceBelow(Dragon->GetActorLocation(), WaterZ))
	{
		return;
	}
	const float Target = WaterZ - FloatDepth;
	const float WantVz = FMath::Clamp((Target - Dragon->GetActorLocation().Z) * 2.5f, -250.f, 250.f);
	Move->Velocity.Z = FMath::FInterpTo(Move->Velocity.Z, WantVz, DeltaTime, 4.f);
}

void UScalebornFlightAnimComponent::TickVerticalInput()
{
	// The pack's flight controls only move on the flat; add climb and dive for the player flying the dragon.
	ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	const APlayerController* PC = Dragon ? Cast<APlayerController>(Dragon->GetController()) : nullptr;
	if (!PC)
	{
		return;
	}
	float Vertical = 0.f;
	if (PC->IsInputKeyDown(EKeys::SpaceBar) || (Cast<AScalebornPlayerController>(PC) && Cast<AScalebornPlayerController>(PC)->IsGamepadActionDown(EKeys::Gamepad_FaceButton_Bottom, true)))
	{
		Vertical += 1.f;
	}
	if (PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::C) || (Cast<AScalebornPlayerController>(PC) && Cast<AScalebornPlayerController>(PC)->IsGamepadActionDown(EKeys::Gamepad_FaceButton_Right, true)))
	{
		Vertical -= 1.f;
	}
	if (Vertical != 0.f)
	{
		Dragon->AddMovementInput(FVector::UpVector, Vertical);
	}
}

bool UScalebornFlightAnimComponent::WaterSurfaceBelow(const FVector& Location, float& OutSurfaceZ) const
{
	const auto* Dragon = CastChecked<ACharacter>(GetOwner());
	const auto* Move = Dragon->GetCharacterMovement();
	const APhysicsVolume* Active = Move->IsSwimming() ? Move->GetPhysicsVolume() : nullptr;
	return ScalebornWater::Immersion(*GetWorld(), Location, OutSurfaceZ, SurfaceBelowVolumeTop, Active)
		|| ScalebornWater::SurfaceBelow(*GetWorld(), Location, OutSurfaceZ, SurfaceBelowVolumeTop);
}

bool UScalebornFlightAnimComponent::TickFlightOverWater(float DeltaTime)
{
	ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	UCharacterMovementComponent* Move = Dragon->GetCharacterMovement();
	TickVerticalInput();

	// Coming down: rear back into a flare, then splash down when the belly meets the water, or, over land,
	// land like a bird (see below).
	float TargetPitch = 0.f;
	const FVector Loc = Dragon->GetActorLocation();
	float WaterZ = 0.f, GroundZ = 0.f;
	const bool bWater = WaterSurfaceBelow(Loc, WaterZ);
	const bool bGround = GroundBelow(Loc, GroundZ);
	// Shallows count as ground: the dragon lands on its feet and stands in them rather than floating.
	const bool bOverWater = bWater && (!bGround || WaterZ >= GroundZ + ShallowWaterDepth);
	const float Bottom = Loc.Z - Dragon->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const bool bWasFlaring = bGroundFlare;
	bGroundFlare = false;
	if (bOverWater)
	{
		const float Height = Bottom - WaterZ;
		if (Height <= 0.f && Move->Velocity.Z < 0.f)
		{
			// A stoop (or anything coming in this fast) goes straight in and under; otherwise settle on the surface.
			if (bDiving || bPullingOut || Move->Velocity.Z < -PlungeMinSpeed)
			{
				StartPlunge(WaterZ);
			}
			else
			{
				StartWaterLanding(WaterZ);
			}
			return true;
		}
		if (!bDiving && Move->Velocity.Z < -150.f && Height < FlareHeight)
		{
			// Rearing back brakes the dive: the closer to touching down, the slower it may sink.
			const float Near = FMath::Clamp(1.f - Height / FlareHeight, 0.f, 1.f);
			TargetPitch = FlarePitch * Near;
			Move->Velocity.Z = FMath::Max(Move->Velocity.Z, -FMath::Lerp(1500.f, 550.f, Near));
		}
	}
	else if (bGround)
	{
		// Like a bird: rear up steeply, brake with the wings, reach down with the legs, and set down when the
		// hind feet touch. Once flaring it keeps flaring (unless it climbs away), so it doesn't flicker.
		const float Height = Bottom - GroundZ;
		// Already resting on the ground while still in flight (held down onto it, or drifted onto a shore): land.
		if (Height <= 20.f && !bWasFlaring && Move->Velocity.Z <= 10.f)
		{
			StartGroundLanding(GroundZ);
			return true;
		}
		const bool bDescending = Move->Velocity.Z < (bWasFlaring ? 50.f : -150.f);
		if (bDescending && Height < GroundFlareHeight)
		{
			bGroundFlare = true;
			const float Near = FMath::Clamp(1.f - Height / GroundFlareHeight, 0.f, 1.f);
			TargetPitch = GroundFlarePitch * FMath::Min(1.f, Near * 2.f);
			// The wing beats shed the speed: sink rate eases to a gentle settle, forward speed bleeds off.
			Move->Velocity.Z = FMath::Max(Move->Velocity.Z, -FMath::Lerp(900.f, GroundTouchSinkSpeed, Near));
			const float Brake = FMath::Max(0.f, 1.f - 2.5f * DeltaTime);
			Move->Velocity.X *= Brake;
			Move->Velocity.Y *= Brake;
			// Touch down when the lowest hind toe reaches the ground, or, as a backstop, when the capsule is resting
			// on it (flying mode stops it a little above the floor, so allow a margin).
			const USkeletalMeshComponent* Mesh = Dragon->GetMesh();
			const float Toe = FMath::Min(Mesh->GetBoneLocation(TEXT("DEF-toe_L")).Z, Mesh->GetBoneLocation(TEXT("DEF-toe_R")).Z);
			// Flight poses carry the body well above the capsule's base, so lower the visible body over the last
			// few metres: the reaching feet arrive at the ground as the capsule does.
			const float FeetAboveBase = FMath::Max(0.f, Toe + MeshDrop - Bottom);
			const float WantDrop = FeetAboveBase * (1.f - FMath::Clamp(Height / GroundDropRange, 0.f, 1.f));
			MeshDrop = FMath::FInterpTo(MeshDrop, WantDrop, DeltaTime, 8.f);
			if (Toe - GroundZ <= 15.f || Height <= 20.f)
			{
				StartGroundLanding(GroundZ);
				return true;
			}
		}
	}
	if (!bGroundFlare)
	{
		MeshDrop = FMath::FInterpTo(MeshDrop, 0.f, DeltaTime, 4.f);
	}
	// Flight attitude, when not flaring to land: the nose follows the flight path and the body banks into turns.
	// A stoop and its pull-out may point the nose almost straight down.
	const bool bFlaring = bGroundFlare || TargetPitch != 0.f;
	const bool bSteep = bDiving || bPullingOut;
	TickAttitude(DeltaTime, bFlaring ? TargetPitch : TNumericLimits<float>::Max(), !bFlaring && !bSteep, bSteep ? 85.f : MaxFlightPitch);
	return false;
}

void UScalebornFlightAnimComponent::TickAttitude(float DeltaTime, float TargetPitch, bool bBank, float MaxPitch)
{
	// TargetPitch = Max(): follow the path (nose down in a dive, up in a climb); otherwise hold the given pitch.
	const ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	const UCharacterMovementComponent* Move = Dragon->GetCharacterMovement();
	const FVector Vel = Move->Velocity;
	const float Flat = FVector(Vel.X, Vel.Y, 0.f).Size();
	if (TargetPitch == TNumericLimits<float>::Max())
	{
		const float PathPitch = FMath::RadiansToDegrees(FMath::Atan2(Vel.Z, FMath::Max(Flat, 1.f)));
		const bool bSteep = bDiving || bPullingOut;
		TargetPitch = (Flat > 200.f || bSteep) ? FMath::Clamp(PathPitch * (bSteep ? 1.f : 0.6f), -MaxPitch, MaxPitch) : 0.f;
	}
	const float Yaw = Dragon->GetActorRotation().Yaw;
	const float YawRate = DeltaTime > 0.f ? FMath::FindDeltaAngleDegrees(PrevYaw, Yaw) / DeltaTime : 0.f;
	PrevYaw = Yaw;
	const float SpeedFactor = FMath::Clamp(Vel.Size() / FlySpeed, 0.f, 1.f);
	const float TargetBank = bBank ? FMath::Clamp(YawRate * BankPerTurnRate * SpeedFactor, -MaxBank, MaxBank) : 0.f;
	BankAngle = FMath::FInterpTo(BankAngle, TargetBank, DeltaTime, 3.f);
	const float NewPitch = FMath::FInterpTo(PitchAngle, TargetPitch, DeltaTime, bGroundFlare ? 3.5f : 4.f);
	// Positive roll lifts the right wing, so a right bank (right wing down) is a negative roll.
	ApplyRoll(-BankAngle, NewPitch);
}

bool UScalebornFlightAnimComponent::GroundBelow(const FVector& Location, float& OutGroundZ) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ScalebornGroundBelow), false, GetOwner());
	// Look through the swim volumes to the real ground or seabed underneath.
	ScalebornWater::IgnoreVolumes(*GetWorld(), Params);
	const FVector End = Location - FVector(0.f, 0.f, GroundTraceLength);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Location, End, ECC_Visibility, Params))
	{
		OutGroundZ = Hit.ImpactPoint.Z;
		return true;
	}
	return false;
}

void UScalebornFlightAnimComponent::StartGroundLanding(float GroundZ)
{
	// The landing clip begins with the body hovering GroundLandLift above where its feet will land, so put the
	// capsule on the ground now: the clip keeps the body where it was, then drops it onto its feet.
	ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	UCharacterMovementComponent* Move = Dragon->GetCharacterMovement();
	StopFire();
	Phase = EPhase::GroundLand;
	PhaseTime = 0.f;
	LandPitchStart = PitchAngle;
	FVector Loc = Dragon->GetActorLocation();
	Loc.Z = GroundZ + Dragon->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.f;
	Dragon->SetActorLocation(Loc, /*bSweep*/ true);
	Move->StopMovementImmediately();
	Move->SetMovementMode(MOVE_Walking);
	bGroundFlare = false;
	LandDropStart = MeshDrop;
	// Straight out of a stoop, or with too short a flare to shed the speed, it hits the ground hard: a deeper crouch.
	const bool bDiveLanding = SinceDive < DiveLandWindow && !LandDiveAnim.IsNull();
	const bool bHardLanding = !bDiveLanding && FlareTime < HardLandFlareTime && !LandHardAnim.IsNull();
	FlareTime = 0.f;
	EmitDust(FVector(Loc.X, Loc.Y, GroundZ), bDiveLanding || bHardLanding ? 520.f : 380.f, bDiveLanding || bHardLanding ? 190 : 110, 1.f);
	// From the moment the pack's landing clip puts its feet down: the knees take the weight, the body dips and
	// recovers, while the body levels out from its reared-up flare (rear feet first, then the front).
	PlayClip(4, bDiveLanding ? LandDiveAnim : bHardLanding ? LandHardAnim : GroundLandAnim, 1, GroundTouchClipTime);
}

void UScalebornFlightAnimComponent::StartWaterLanding(float WaterZ)
{
	ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	UCharacterMovementComponent* Move = Dragon->GetCharacterMovement();
	StopFire();
	Phase = EPhase::WaterLand;
	PhaseTime = 0.f;
	LandPitchStart = PitchAngle;
	SurfaceZ = WaterZ;

	// The water brakes it hard and it ducks under before floating back up.
	Move->Velocity.X *= 0.35f;
	Move->Velocity.Y *= 0.35f;
	Move->Velocity.Z = LandSinkSpeed;
	// Swimming if the body is already in the water volume; otherwise it falls the last bit and the volume
	// switches it to swimming.
	const APhysicsVolume* Volume = Move->GetPhysicsVolume();
	Move->SetMovementMode(Volume && Volume->bWaterVolume ? MOVE_Swimming : MOVE_Falling);
	StopClip();

	BreachLeft = LandSplashTime;
	BreachRate = LandSplashDrops / LandSplashTime;
	bLandingSplash = true;
	BreachCarry = 0.f;
}

void UScalebornFlightAnimComponent::FinishTakeOff()
{
	Phase = EPhase::None;
	PhaseTime = 0.f;
	ActiveClip = -1;    // let TickFlapping pick the speed-matched clip (blends from the take-off clip)
	TickFlapping();
}

void UScalebornFlightAnimComponent::ApplyRoll(float Degrees, float PitchDegrees)
{
	// Turn the mesh (not the capsule) about the actor origin (its body centre): roll about the body's long axis,
	// then pitch that axis nose-up.
	const ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	USkeletalMeshComponent* Mesh = Dragon ? Dragon->GetMesh() : nullptr;
	if (!Mesh)
	{
		return;
	}
	RollAngle = Degrees;
	PitchAngle = PitchDegrees;
	const FQuat Roll(FVector::ForwardVector, FMath::DegreesToRadians(Degrees));
	const FQuat Turn = FRotator(PitchDegrees, 0.f, 0.f).Quaternion() * Roll;
	FTransform T = MeshBaseRelative;
	T.SetRotation(Turn * MeshBaseRelative.GetRotation());
	T.SetLocation(Turn.RotateVector(MeshBaseRelative.GetLocation()) - FVector(0.f, 0.f, MeshDrop));
	Mesh->SetRelativeTransform(T);
}

void UScalebornFlightAnimComponent::TickFlapping()
{
	if (IsTraversalAnimationPlaying())
	{
		return;
	}
	const ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	const UCharacterMovementComponent* Move = Dragon ? Dragon->GetCharacterMovement() : nullptr;
	if (Move && Move->IsSwimming() && bSubmerged)
	{
		// Underwater: slow, powerful wing strokes like a sea turtle when moving, a gentle glide when drifting.
		const bool bStroking = Move->Velocity.Size() > (ActiveClip == 13 ? 120.f : 220.f);
		UAnimInstance* SwimAnim = Dragon->GetMesh() ? Dragon->GetMesh()->GetAnimInstance() : nullptr;
		const bool bPlaying = SwimAnim && ActiveMontage && SwimAnim->Montage_IsPlaying(ActiveMontage);
		const int32 WantSwim = bStroking ? 13 : 14;
		if (WantSwim != ActiveClip || !bPlaying)
		{
			// The swim clips (wings half swept, legs trailing, tail sculling); the flight clips if they're missing.
			const TSoftObjectPtr<UAnimSequence>& Stroke = SwimStrokeAnim.IsNull() ? FlyAnim : SwimStrokeAnim;
			const TSoftObjectPtr<UAnimSequence>& Drift = SwimGlideAnim.IsNull() ? GlideAnim : SwimGlideAnim;
			PlayClip(WantSwim, bStroking ? Stroke : Drift, 100000, 0.f, bStroking ? 0.55f : 0.6f);
		}
		return;
	}
	if (Move && Move->IsSwimming() && !SwimSurfaceAnim.IsNull())
	{
		// At the surface: paddling with the wings folded and the head held up, while it moves.
		UAnimInstance* SwimAnim = Dragon->GetMesh() ? Dragon->GetMesh()->GetAnimInstance() : nullptr;
		const bool bPlaying = SwimAnim && ActiveMontage && SwimAnim->Montage_IsPlaying(ActiveMontage);
		if (Move->Velocity.Size2D() > (ActiveClip == 26 ? 50.f : 90.f))
		{
			if (ActiveClip != 26 || !bPlaying)
			{
				PlayClip(26, SwimSurfaceAnim, 100000, 0.f, 0.85f);
			}
		}
		else
		{
			StopClip();
		}
		return;
	}
	if (!Move || !Move->IsFlying())
	{
		StopClip();
		return;
	}
	// Pick a clip by speed, with a little hysteresis so it doesn't flicker at the thresholds.
	const float Speed = Move->Velocity.Size();
	const float Margin = 100.f;
	int32 Want = 0;
	if (Speed > FastSpeed + (ActiveClip == 2 ? -Margin : Margin)) Want = 2;
	else if (Speed > FlySpeed + (ActiveClip == 1 || ActiveClip == 2 ? -Margin : Margin)) Want = 1;

	UAnimInstance* Anim = Dragon->GetMesh() ? Dragon->GetMesh()->GetAnimInstance() : nullptr;
	const bool bStillPlaying = Anim && ActiveMontage && Anim->Montage_IsPlaying(ActiveMontage);
	if (Want > 0 && FMath::Abs(BankAngle) > BankClipAngle)
	{
		// Banking: the pack's banking wing beats (9 left, 10 right); at speed in a steep bank the hard turn
		// (18 left, 19 right: body bent into it, inside wing half folded).
		const bool bHard = Speed > HardTurnMinSpeed && FMath::Abs(BankAngle) > HardTurnBank;
		Want = bHard ? (BankAngle > 0.f ? 19 : 18) : (BankAngle > 0.f ? 10 : 9);
	}
	if (Want == 0)
	{
		// Hovering but drifting: lean into the drift (20 forward, 21 back, 22 left, 23 right).
		const FVector Local = Dragon->GetActorTransform().InverseTransformVectorNoScale(Move->Velocity);
		if (FVector2D(Local.X, Local.Y).Size() > HoverStrafeSpeed + (ActiveClip >= 20 && ActiveClip <= 23 ? -40.f : 0.f))
		{
			Want = FMath::Abs(Local.X) >= FMath::Abs(Local.Y) ? (Local.X > 0.f ? 20 : 21) : (Local.Y > 0.f ? 23 : 22);
		}
	}
	if (bBoostHeld && Want != 0 && Want < 18)
	{
		Want = 24;   // boost: harder, deeper beats
	}
	if (bBrakeHeld)
	{
		Want = 25;   // air brake: reared up, wings cupped forward
	}
	if (HeldActor.IsValid())
	{
		Want = Want == 0 ? 16 : 17;   // carrying: legs hanging down gripping it
	}
	if (bGroundFlare)
	{
		Want = 8;   // landing: braking beats with the legs reaching for the ground
	}
	if (bDiving)
	{
		Want = 12;  // stoop: wings folded back
	}
	if (Want != ActiveClip || !bStillPlaying)
	{
		const TSoftObjectPtr<UAnimSequence>* Extra = Want == 18 ? &HardTurnLeftAnim : Want == 19 ? &HardTurnRightAnim
			: Want == 20 ? &HoverStrafeForwardAnim : Want == 21 ? &HoverStrafeBackAnim : Want == 22 ? &HoverStrafeLeftAnim
			: Want == 23 ? &HoverStrafeRightAnim : Want == 24 ? &BoostAnim : Want == 25 ? &AirBrakeAnim : nullptr;
		const TSoftObjectPtr<UAnimSequence>& Seq = Extra && !Extra->IsNull() ? *Extra
			: Want == 12 ? DiveAnim : Want == 8 ? LandReachAnim : Want == 16 ? CarryHoverAnim
			: Want == 17 ? CarryFlyAnim : Want == 9 || Want == 18 ? BankLeftAnim : Want == 10 || Want == 19 ? BankRightAnim
			: Want == 2 || Want == 24 ? FastFlyAnim : Want == 1 ? FlyAnim : HoverAnim;
		PlayClip(Want, Seq, 100000);
	}
}

void UScalebornFlightAnimComponent::PlayClip(int32 ClipId, const TSoftObjectPtr<UAnimSequence>& Soft, int32 Loops, float StartAt, float Rate, float BlendOverride)
{
	const ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	UAnimInstance* Anim = Dragon && Dragon->GetMesh() ? Dragon->GetMesh()->GetAnimInstance() : nullptr;
	UAnimSequence* Seq = Soft.LoadSynchronous();
	if (!Anim || !Seq)
	{
		return;
	}
	// A dynamic montage in the slot blends out whatever was playing there (the previous clip) by itself.
	const float ClipBlend = BlendOverride >= 0.f ? BlendOverride : BlendTime;
	ActiveMontage = Anim->PlaySlotAnimationAsDynamicMontage(Seq, SlotName, ClipBlend, ClipBlend, Rate, Loops, -1.f, StartAt);
	ActiveClip = ActiveMontage ? ClipId : -1;
}

bool UScalebornFlightAnimComponent::ActionOwnsSlot() const
{
	const UScalebornDragonActionComponent* Actions = GetOwner() ? GetOwner()->FindComponentByClass<UScalebornDragonActionComponent>() : nullptr;
	return Actions && Actions->OwnsSlot();
}

void UScalebornFlightAnimComponent::YieldSlotToAction()
{
	CancelIncrementalShore(TEXT("action_slot"));
	// The action's montage replaces ours in the slot; once it ends TickFlapping sees nothing playing and resumes.
	if (FireState != EFire::Off)
	{
		StopFire();
	}
	ActiveMontage = nullptr;
	ActiveClip = -1;
}

void UScalebornFlightAnimComponent::CancelForDownedDragon()
{
	CancelIncrementalShore(TEXT("downed"));
	auto* Dragon = CastChecked<ACharacter>(GetOwner());
	auto* Move = Dragon->GetCharacterMovement();
	if (Phase == EPhase::Trick) Move->bOrientRotationToMovement = bSavedOrientToMovement;
	StopFire();
	StopClip();
	DropHeld(false);
	Phase = EPhase::None;
	PhaseTime = 0.f;
	bDiving = bPullingOut = bGroundFlare = false;
	bFishStrikePending = bWading = bPreviouslySwimming = bLandingSplash = false;
	BreachLeft = DripLeft = MeshDrop = BankAngle = 0.f;
	SetFlightInputModifiers(false, false);
	if (FlyMaxSpeedBase > 0.f) Move->MaxFlySpeed = FlyMaxSpeedBase;
	ApplyRoll(0.f, 0.f);
}

void UScalebornFlightAnimComponent::SetBreathFlame(bool bOn)
{
	SetFlame(bOn);
}

void UScalebornFlightAnimComponent::SetFlightInputModifiers(bool bBoost, bool bBrake)
{
	bBoostHeld = bBoost;
	bBrakeHeld = bBrake;
}

void UScalebornFlightAnimComponent::TickSpeedModifiers(float DeltaTime)
{
	// Boost raises the top speed, the air brake lowers it and sheds speed; both leave the stoop and the fire alone.
	ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	UCharacterMovementComponent* Move = Dragon->GetCharacterMovement();
	const bool bFree = Move->IsFlying() && !bDiving && !bPullingOut && FireState == EFire::Off && FlyMaxSpeedBase > 0.f;
	if (bFree && (bBoostHeld || bBrakeHeld))
	{
		Move->MaxFlySpeed = FlyMaxSpeedBase * (bBoostHeld ? BoostSpeedScale : BrakeSpeedScale);
		bSpeedModded = true;
		if (bBrakeHeld && Move->Velocity.Size() > Move->MaxFlySpeed)
		{
			Move->Velocity *= FMath::Max(0.f, 1.f - 1.8f * DeltaTime);
		}
	}
	else if (bSpeedModded && !bDiving && !bPullingOut)
	{
		Move->MaxFlySpeed = FlyMaxSpeedBase;
		bSpeedModded = false;
	}
}

void UScalebornFlightAnimComponent::StopClip()
{
	if (ActiveClip < 0)
	{
		return;
	}
	const ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	if (UAnimInstance* Anim = Dragon && Dragon->GetMesh() ? Dragon->GetMesh()->GetAnimInstance() : nullptr)
	{
		if (ActiveMontage)
		{
			Anim->Montage_Stop(BlendTime, ActiveMontage);
		}
	}
	ActiveMontage = nullptr;
	ActiveClip = -1;
}

void UScalebornFlightAnimComponent::AddDrop(const FVector& Pos, const FVector& Vel, bool bMist)
{
	if (Drops.Num() >= MaxDrops)
	{
		return;
	}
	FDrop& D = Drops.AddDefaulted_GetRef();
	D.Pos = Pos;
	D.Vel = Vel;
	D.bMist = bMist;
	D.Life = bMist ? FMath::FRandRange(0.9f, 1.6f) : FMath::FRandRange(0.9f, 1.7f);
	// Mostly small droplets, a few big ones.
	D.Size = bMist ? FMath::FRandRange(0.8f, 1.8f) : FMath::Lerp(DropSizeMin, DropSizeMax, FMath::Pow(FMath::FRand(), 2.f));
}

void UScalebornFlightAnimComponent::EmitBreach(float DeltaTime)
{
	// A ring of water thrown up around the body as it bursts through the surface.
	if (BreachLeft <= 0.f)
	{
		return;
	}
	const ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	const float Step = FMath::Min(DeltaTime, BreachLeft);
	BreachLeft -= DeltaTime;
	const FVector Extent = Dragon->GetMesh()->Bounds.BoxExtent;
	const float Radius = FMath::Max(150.f, 0.55f * FMath::Max(Extent.X, Extent.Y));
	const FVector Centre(Dragon->GetActorLocation().X, Dragon->GetActorLocation().Y, SurfaceZ);
	float Count = BreachRate * Step + BreachCarry;
	for (; Count >= 1.f; Count -= 1.f)
	{
		const float Angle = FMath::FRandRange(0.f, 2.f * PI);
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		const bool bMist = FMath::FRand() < 0.1f;
		if (bLandingSplash)
		{
			// Splash-down: a crown of water thrown outward from round the body.
			const float R = Radius * FMath::FRandRange(0.5f, 1.15f);
			const float Up = bMist ? FMath::FRandRange(200.f, 500.f) : FMath::FRandRange(400.f, 1400.f);
			AddDrop(Centre + Out * R, Out * FMath::FRandRange(350.f, 1100.f) + FVector(0.f, 0.f, Up), bMist);
			continue;
		}
		const float R = Radius * FMath::Sqrt(FMath::FRandRange(0.1f, 1.f));
		const float Up = bMist ? FMath::FRandRange(250.f, 600.f) : FMath::FRandRange(600.f, 1700.f) * (1.15f - 0.5f * R / Radius);
		AddDrop(Centre + Out * R, Out * FMath::FRandRange(150.f, 550.f) + FVector(0.f, 0.f, Up), bMist);
	}
	BreachCarry = Count;
}

void UScalebornFlightAnimComponent::EmitShakeOff(float DeltaTime, float RollRate, float Strength)
{
	// Water flung off the body: each droplet leaves a bone with the body's speed plus the roll's spin at that point.
	const ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	const USkeletalMeshComponent* Mesh = Dragon ? Dragon->GetMesh() : nullptr;
	if (!Mesh || FlingBones.IsEmpty() || Strength <= 0.f)
	{
		return;
	}
	// The roll axis is the body's long axis, pitched up with the nose.
	const FVector Axis = Dragon->GetActorQuat().RotateVector(FRotator(PitchAngle, 0.f, 0.f).Vector());
	const FVector Origin = Dragon->GetActorLocation();
	const FVector BodyVel = Dragon->GetCharacterMovement()->Velocity;
	float Count = ShakeOffRate * Strength * DeltaTime + EmitCarry;
	for (; Count >= 1.f; Count -= 1.f)
	{
		const FVector Pos = Mesh->GetBoneLocation(FlingBones[FMath::RandHelper(FlingBones.Num())]) + FMath::VRand() * FMath::FRandRange(0.f, 40.f);
		FVector Arm = Pos - Origin;
		Arm -= Axis * FVector::DotProduct(Arm, Axis);           // lever arm, perpendicular to the roll axis
		const FVector Spin = FVector::CrossProduct(Axis, Arm) * RollRate;
		const FVector Fling = Arm.GetSafeNormal() * FMath::FRandRange(150.f, 500.f);
		const bool bMist = FMath::FRand() < 0.03f;
		AddDrop(Pos, BodyVel * 0.55f + Spin * 0.8f + Fling + FMath::VRand() * 150.f, bMist);
	}
	EmitCarry = Count;
}

void UScalebornFlightAnimComponent::TickSpray(float DeltaTime)
{
	if (!Spray || (Drops.IsEmpty() && Spray->GetInstanceCount() == 0))
	{
		return;
	}
	for (int32 i = Drops.Num() - 1; i >= 0; --i)
	{
		FDrop& D = Drops[i];
		D.Age += DeltaTime;
		const float Gravity = D.bMist ? 120.f : 980.f;
		const float Drag = D.bMist ? 2.2f : 0.35f;
		D.Vel.Z -= Gravity * DeltaTime;
		D.Vel *= FMath::Max(0.f, 1.f - Drag * DeltaTime);
		D.Pos += D.Vel * DeltaTime;
		const bool bBackInSea = !D.bMist && D.Vel.Z < 0.f && D.Pos.Z < SurfaceZ - 10.f;
		if (D.Age >= D.Life || bBackInSea)
		{
			Drops.RemoveAtSwap(i, EAllowShrinking::No);
		}
	}

	TArray<FTransform> Xf;
	TArray<float> Alpha;
	Xf.Reserve(Drops.Num());
	Alpha.Reserve(Drops.Num());
	for (const FDrop& D : Drops)
	{
		const float T = D.Age / D.Life;
		if (D.bMist)
		{
			// Mist puffs swell and thin out.
			Xf.Emplace(FQuat::Identity, D.Pos, FVector(D.Size * (0.6f + 0.8f * T)));
			Alpha.Add(0.07f * (1.f - T) * FMath::Clamp(T * 8.f, 0.f, 1.f));
		}
		else
		{
			// Droplets stretch along their motion and fade over the last third of their life.
			const float Stretch = FMath::Clamp(1.f + D.Vel.Size() / 500.f, 1.f, 5.f);
			const FQuat Rot = FRotationMatrix::MakeFromZ(D.Vel.GetSafeNormal(UE_KINDA_SMALL_NUMBER, FVector::UpVector)).ToQuat();
			Xf.Emplace(Rot, D.Pos, FVector(D.Size, D.Size, D.Size * Stretch));
			Alpha.Add(0.95f * FMath::Clamp((1.f - T) * 3.f, 0.f, 1.f));
		}
	}
	Spray->ClearInstances();
	if (Xf.Num() > 0)
	{
		Spray->AddInstances(Xf, /*bShouldReturnIndices*/ false, /*bWorldSpace*/ true);
		for (int32 i = 0; i < Alpha.Num(); ++i)
		{
			Spray->SetCustomDataValue(i, 0, Alpha[i], false);
		}
		Spray->MarkRenderStateDirty();
	}
}
