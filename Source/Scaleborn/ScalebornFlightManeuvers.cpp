// Aerobatics, the high-altitude stoop, plunging into the sea and swimming underwater, for
// UScalebornFlightAnimComponent (declared in ScalebornFlightAnimComponent.h).
//
// The tricks follow how aerobatic aircraft fly them: the body always points along its flight path, the loop is a big
// circle about a dragon's length in radius flown fast and slowing over the top, and the Immelmann, Split-S and
// hammerhead are the standard half-loop / half-roll / stall-turn combinations. Each trick is a function of normalised
// time giving the body's forward and up directions and a speed scale; velocity follows the forward direction.

#include "ScalebornFlightAnimComponent.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PhysicsVolume.h"
#include "GameFramework/PlayerController.h"
#include "ScalebornPlayerController.h"

namespace
{
	float Ease(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }

	/** A turned towards B by Deg degrees (A and B perpendicular unit vectors). */
	FVector Swing(const FVector& A, const FVector& B, float Deg)
	{
		const float R = FMath::DegreesToRadians(Deg);
		return A * FMath::Cos(R) + B * FMath::Sin(R);
	}

	const TArray<FKey>& RiseKeys()
	{
		static const TArray<FKey> Keys = { EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom };
		return Keys;
	}
}

bool UScalebornFlightAnimComponent::IsKeyHeld(const TArray<FKey>& Keys) const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!PC)
	{
		return false;
	}
	for (const FKey& Key : Keys)
	{
		const auto* Player = Cast<AScalebornPlayerController>(PC);
		if (Key.IsGamepadKey() ? Player && Player->IsGamepadActionDown(Key, true) : PC->IsInputKeyDown(Key))
		{
			return true;
		}
	}
	return false;
}

bool UScalebornFlightAnimComponent::IsDiveInputHeld() const
{
	static const TArray<FKey> Keys = { EKeys::LeftControl, EKeys::C, EKeys::Gamepad_FaceButton_Right };
	return IsKeyHeld(Keys);
}

bool UScalebornFlightAnimComponent::HeightAboveSurface(float& OutHeight, bool& bOutOverWater) const
{
	const ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	const FVector Loc = Dragon->GetActorLocation();
	const float Bottom = Loc.Z - Dragon->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	float WaterZ = 0.f, GroundZ = 0.f;
	const bool bWater = WaterSurfaceBelow(Loc, WaterZ);
	const bool bGround = GroundBelow(Loc, GroundZ);
	if (!bWater && !bGround)
	{
		return false;
	}
	bOutOverWater = bWater && (!bGround || WaterZ >= GroundZ + ShallowWaterDepth);
	OutHeight = Bottom - (bOutOverWater ? WaterZ : GroundZ);
	return true;
}

// ---------------------------------------------------------------------------------------------------------- tricks

bool UScalebornFlightAnimComponent::HandleTrickKeys()
{
	const APlayerController* PC = Cast<APlayerController>(Cast<APawn>(GetOwner())->GetController());
	if (!PC)
	{
		return false;
	}
	struct FBinding { FKey Key; EScalebornTrick Trick; };
	static const FBinding Bindings[] = {
		{ EKeys::B, EScalebornTrick::Loop },
		{ EKeys::One, EScalebornTrick::AileronRoll },
		{ EKeys::Two, EScalebornTrick::BarrelRoll },
		{ EKeys::Three, EScalebornTrick::Immelmann }, { EKeys::Four, EScalebornTrick::SplitS },
		{ EKeys::Five, EScalebornTrick::Hammerhead },
	};
	for (const FBinding& Binding : Bindings)
	{
		if (PC->WasInputKeyJustPressed(Binding.Key))
		{
			return TryTrick(Binding.Trick);
		}
	}
	return false;
}

float UScalebornFlightAnimComponent::TrickDuration(EScalebornTrick Trick) const
{
	// Half and full loops take as long as the circle takes to fly at about the average speed through it.
	const float HalfLoop = PI * LoopRadius / FMath::Max(TrickSpeed * 0.85f, 1.f);
	switch (Trick)
	{
	case EScalebornTrick::Loop:        return 2.f * HalfLoop;
	case EScalebornTrick::AileronRoll: return AileronRollTime;
	case EScalebornTrick::BarrelRoll:  return BarrelRollTime;
	case EScalebornTrick::Immelmann:   return HalfLoop + 0.8f;
	case EScalebornTrick::SplitS:      return 0.8f + HalfLoop * 0.85f;
	case EScalebornTrick::Hammerhead:
	default:                           return HammerheadTime;
	}
}

bool UScalebornFlightAnimComponent::TryTrick(EScalebornTrick Trick)
{
	ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	UCharacterMovementComponent* Move = Dragon ? Dragon->GetCharacterMovement() : nullptr;
	if (!Move || !Move->IsFlying() || Phase != EPhase::None)
	{
		return false;
	}
	// Figures that finish lower need the room to do it.
	float Height = 0.f;
	bool bOverWater = false;
	if ((Trick == EScalebornTrick::SplitS || Trick == EScalebornTrick::Hammerhead)
		&& HeightAboveSurface(Height, bOverWater) && Height < TrickMinHeight)
	{
		return false;
	}
	StopFire();
	bDiving = false;
	bPullingOut = false;
	bGroundFlare = false;
	MeshDrop = 0.f;
	BankAngle = 0.f;

	FVector Flat(Move->Velocity.X, Move->Velocity.Y, 0.f);
	if (Flat.Size() < 100.f)
	{
		Flat = Dragon->GetActorForwardVector();
	}
	TrickF = Flat.GetSafeNormal2D();
	TrickR = FVector::CrossProduct(FVector::UpVector, TrickF);
	TrickSpeed = FMath::Max(Flat.Size(), TrickMinSpeed);
	ActiveTrick = Trick;
	TrickTime = TrickDuration(Trick);

	// The capsule keeps its heading through the figure; the body does the turning. Square it up to the path.
	Dragon->SetActorRotation(TrickF.Rotation());
	PrevYaw = Dragon->GetActorRotation().Yaw;
	bSavedOrientToMovement = Move->bOrientRotationToMovement;
	Move->bOrientRotationToMovement = false;
	Move->MaxFlySpeed = FMath::Max(FlyMaxSpeedBase, TrickSpeed * 1.5f);

	Phase = EPhase::Trick;
	PhaseTime = 0.f;
	// Rolls: wings folded tight against the body (RollAnim) so it spins like a dart, opening again as it rolls
	// out. Pulling figures are flown with strong wing beats.
	const bool bRoll = Trick == EScalebornTrick::AileronRoll || Trick == EScalebornTrick::BarrelRoll;
	PlayClip(11, bRoll ? RollAnim : WaterTakeOffAnim, 100000);
	return true;
}

void UScalebornFlightAnimComponent::EvalTrick(float U, FVector& Fwd, FVector& Up, float& Speed) const
{
	const FVector F = TrickF, R = TrickR, Z = FVector::UpVector;
	const float HalfLoop = PI * LoopRadius / FMath::Max(TrickSpeed * 0.85f, 1.f);
	switch (ActiveTrick)
	{
	case EScalebornTrick::Loop:
	{
		// Pitch steadily through 360 degrees; fastest at the bottom, slowest inverted over the top.
		const float Theta = 360.f * U;
		Fwd = Swing(F, Z, Theta);
		Up = Swing(Z, -F, Theta);
		Speed = 1.f - 0.35f * FMath::Sin(PI * U);
		return;
	}
	case EScalebornTrick::AileronRoll:
	{
		// Straight ahead (nose a touch high so it doesn't sink), rolling right through 360 degrees.
		Fwd = (F + Z * 0.06f * FMath::Sin(PI * U)).GetSafeNormal();
		Up = Swing(Z, R, 360.f * Ease(U));
		Speed = 1.f;
		return;
	}
	case EScalebornTrick::BarrelRoll:
	{
		// A roll flown round a corkscrew: the path circles the original line while the body rolls with it.
		const float Phi = 360.f * U;
		const FVector Around = Swing(Z, R, Phi);
		Fwd = Swing(F, Around, 24.f * FMath::Sin(PI * U));
		Up = Around;
		Speed = 1.f;
		return;
	}
	case EScalebornTrick::Immelmann:
	{
		// Half loop up to inverted heading back, then a half roll upright.
		const float K = HalfLoop / TrickTime;
		if (U < K)
		{
			const float Theta = 180.f * Ease(U / K);
			Fwd = Swing(F, Z, Theta);
			Up = Swing(Z, -F, Theta);
			Speed = 1.f - 0.3f * Ease(U / K);
		}
		else
		{
			Fwd = -F;
			Up = Swing(-Z, R, 180.f * Ease((U - K) / (1.f - K)));
			Speed = 0.7f;
		}
		return;
	}
	case EScalebornTrick::SplitS:
	{
		// Half roll to inverted, then pull through a half loop down, coming out heading back and faster.
		const float K = 0.8f / TrickTime;
		if (U < K)
		{
			Fwd = F;
			Up = Swing(Z, R, 180.f * Ease(U / K));
			Speed = 1.f;
		}
		else
		{
			const float T = Ease((U - K) / (1.f - K));
			const float Theta = 180.f * T;
			Fwd = Swing(F, -Z, Theta);
			Up = Swing(-Z, -F, Theta);
			Speed = 1.f + 0.35f * T;
		}
		return;
	}
	case EScalebornTrick::Hammerhead:
	default:
	{
		// Pull to vertical, climb until nearly stopped, pivot over the top, dive, pull out heading back.
		const float A = 0.2f, B = 0.42f, C = 0.6f, D = 0.82f;
		if (U < A)
		{
			const float T = U / A;
			Fwd = Swing(F, Z, 90.f * Ease(T));
			Up = Swing(Z, -F, 90.f * Ease(T));
			Speed = FMath::Lerp(1.f, 0.6f, T);
		}
		else if (U < B)
		{
			Fwd = Z;
			Up = -F;
			Speed = FMath::Lerp(0.6f, 0.06f, Ease((U - A) / (B - A)));
		}
		else if (U < C)
		{
			Fwd = Swing(Z, R, 180.f * Ease((U - B) / (C - B)));   // cartwheel over sideways
			Up = -F;
			Speed = 0.06f;
		}
		else if (U < D)
		{
			Fwd = -Z;
			Up = -F;
			Speed = FMath::Lerp(0.06f, 1.f, (U - C) / (D - C));
		}
		else
		{
			const float T = Ease((U - D) / (1.f - D));
			Fwd = Swing(-Z, -F, 90.f * T);
			Up = Swing(-F, Z, 90.f * T);
			Speed = 1.f;
		}
		return;
	}
	}
}

void UScalebornFlightAnimComponent::SetBodyFrame(const FVector& Fwd, const FVector& Up)
{
	ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	USkeletalMeshComponent* Mesh = Dragon->GetMesh();
	const FQuat Body = FRotationMatrix::MakeFromXZ(Fwd, Up).ToQuat();
	const FQuat Rel = Dragon->GetActorQuat().Inverse() * Body;
	FTransform T = MeshBaseRelative;
	T.SetRotation(Rel * MeshBaseRelative.GetRotation());
	T.SetLocation(Rel.RotateVector(MeshBaseRelative.GetLocation()));
	Mesh->SetRelativeTransform(T);
	PitchAngle = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Fwd.Z, -1.f, 1.f)));
	RollAngle = 0.f;
}

void UScalebornFlightAnimComponent::TickTrick(float DeltaTime)
{
	ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	UCharacterMovementComponent* Move = Dragon->GetCharacterMovement();
	const float U = FMath::Clamp(PhaseTime / FMath::Max(TrickTime, 0.1f), 0.f, 1.f);
	FVector Fwd, Up;
	float Speed = 1.f;
	EvalTrick(U, Fwd, Up, Speed);
	Move->Velocity = Fwd * TrickSpeed * Speed;
	SetBodyFrame(Fwd, Up);
	if (U >= 1.f || !Move->IsFlying())
	{
		// Out of the figure: face the new heading and carry on flying.
		FVector Heading(Fwd.X, Fwd.Y, 0.f);
		Heading = Heading.Size() > 0.1f ? Heading.GetSafeNormal() : TrickF;
		Dragon->SetActorRotation(Heading.Rotation());
		PrevYaw = Dragon->GetActorRotation().Yaw;
		// Figures that reverse direction (Immelmann, Split-S, hammerhead): swing the camera round behind the new
		// heading too, or flying on would steer the dragon straight back the way it came.
		if (FVector::DotProduct(Heading, TrickF) < 0.f)
		{
			if (APlayerController* PC = Cast<APlayerController>(Dragon->GetController()))
			{
				const FRotator Control = PC->GetControlRotation();
				PC->SetControlRotation(FRotator(Control.Pitch, Heading.Rotation().Yaw, 0.f));
			}
		}
		Move->bOrientRotationToMovement = bSavedOrientToMovement;
		Move->MaxFlySpeed = FlyMaxSpeedBase;
		Move->Velocity = Heading * FMath::Min(TrickSpeed * Speed, FlyMaxSpeedBase);
		BankAngle = 0.f;
		ApplyRoll(0.f, 0.f);
		Phase = EPhase::None;
		PhaseTime = 0.f;
		ActiveClip = -1;
	}
}

// ------------------------------------------------------------------------------------------------------- high dive

void UScalebornFlightAnimComponent::TickDive(float DeltaTime)
{
	ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	UCharacterMovementComponent* Move = Dragon->GetCharacterMovement();
	const APlayerController* PC = Cast<APlayerController>(Dragon->GetController());
	const bool bKey = IsDiveInputHeld();

	if (bPullingOut)
	{
		// Swing the flight path back up to level, keeping the speed, then let it bleed back to normal top speed.
		PullOutTime += DeltaTime;
		const float Speed = Move->Velocity.Size();
		FVector Flat(Move->Velocity.X, Move->Velocity.Y, 0.f);
		Flat = Flat.Size() > 10.f ? Flat.GetSafeNormal() : Dragon->GetActorForwardVector();
		const FVector Dir = Speed > 10.f ? Move->Velocity / Speed : Flat;
		const FVector NewDir = (Dir + (Flat - Dir) * FMath::Min(1.f, 3.f * DeltaTime)).GetSafeNormal();
		Move->Velocity = NewDir * Speed;
		if (NewDir.Z > -0.08f || PullOutTime > 1.5f)
		{
			bPullingOut = false;
			Move->MaxFlySpeed = FlyMaxSpeedBase;
		}
		return;
	}

	float Height = 0.f;
	bool bOverWater = false;
	const bool bHasSurface = HeightAboveSurface(Height, bOverWater);
	if (!bDiving)
	{
		if (!bKey || !bHasSurface || Height < DiveMinHeight || bGroundFlare)
		{
			return;
		}
		bDiving = true;
		StopFire();
	}

	// Over land, pull out in time; into the sea it keeps going and plunges in.
	const float Speed = Move->Velocity.Size();
	const bool bTooLow = bHasSurface && !bOverWater && Height < FMath::Max(PullOutMinHeight, Speed * PullOutLeadTime);
	if (!bKey || bTooLow)
	{
		EndDive();
		return;
	}
	// Fold the wings and drop: head DiveAngle below the horizon the way the camera faces, accelerating hard.
	Move->MaxFlySpeed = DiveMaxSpeed;
	const FVector Aim = PC ? FRotator(0.f, PC->GetControlRotation().Yaw, 0.f).Vector() : Dragon->GetActorForwardVector();
	const FVector Want = Swing(Aim, -FVector::UpVector, DiveAngle);
	const FVector Dir = Speed > 50.f ? Move->Velocity / Speed : Want;
	const FVector NewDir = (Dir + (Want - Dir) * FMath::Min(1.f, 2.5f * DeltaTime)).GetSafeNormal();
	Move->Velocity = NewDir * FMath::Min(DiveMaxSpeed, Speed + DiveAcceleration * DeltaTime);
}

void UScalebornFlightAnimComponent::EndDive()
{
	bDiving = false;
	bPullingOut = true;
	PullOutTime = 0.f;
}

// ------------------------------------------------------------------------------------------ plunge and underwater

void UScalebornFlightAnimComponent::StartPlunge(float WaterZ)
{
	ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	UCharacterMovementComponent* Move = Dragon->GetCharacterMovement();
	StopFire();
	bDiving = false;
	bPullingOut = false;
	bGroundFlare = false;
	Move->MaxFlySpeed = FlyMaxSpeedBase;
	SurfaceZ = WaterZ;

	// Straight in: the water takes some of the speed at once and the rest over the next second or so (TickSwim).
	const FVector Entry = Move->Velocity * 0.6f;
	const APhysicsVolume* Volume = Move->GetPhysicsVolume();
	Move->SetMovementMode(Volume && Volume->bWaterVolume ? MOVE_Swimming : MOVE_Falling);
	Move->Velocity = Entry;
	bSubmerged = true;

	// A rush of bubbles behind it, and a big crown of spray where it went in.
	EmitBubbles(Dragon->GetActorLocation(), 350.f, 220);
	BreachLeft = 0.35f;
	BreachRate = PlungeSplashDrops / 0.35f;
	bLandingSplash = true;
	BreachCarry = 0.f;
}

void UScalebornFlightAnimComponent::TickSwim(float DeltaTime)
{
	ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	UCharacterMovementComponent* Move = Dragon->GetCharacterMovement();
	float WaterZ = 0.f;
	if (!WaterSurfaceBelow(Dragon->GetActorLocation(), WaterZ))
	{
		TickFloat(DeltaTime);
		return;
	}
	const float Depth = (WaterZ - FloatDepth) - Dragon->GetActorLocation().Z;   // below the floating line
	const bool bDown = IsDiveInputHeld();
	const bool bUp = IsKeyHeld(RiseKeys());
	if (!bSubmerged && bDown)
	{
		bSubmerged = true;   // dive under from the surface
	}
	if (bSubmerged && !bDown && Depth < 40.f && Move->Velocity.Z > -50.f)
	{
		bSubmerged = false;  // back up at the surface
		PlayTraversalAnimation(ETraversalAnimation::Resurface);
	}

	if (!bSubmerged)
	{
		Move->MaxSwimSpeed = SwimSpeedBase;
		Move->Buoyancy = BuoyancyBase;
		// Floated into the shallows: stand up on the seabed and wade, rather than hang its legs through the sand.
		float SeabedZ = 0.f;
		const float Base = Dragon->GetActorLocation().Z - Dragon->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		if (GroundBelow(Dragon->GetActorLocation(), SeabedZ) && Base - SeabedZ < WadeDepth
			&& CanUseWadingFloor(*Move, Base, SeabedZ))
		{
			ApplyRoll(0.f, 0.f);
			BankAngle = 0.f;
			bWading = true;
			Move->SetMovementMode(MOVE_Walking);
			PlayTraversalAnimation(ETraversalAnimation::SwimToWade);
			return;
		}
		TickAttitude(DeltaTime, 0.f, false, 0.f);   // settle level on the surface
		TickFloat(DeltaTime);
		return;
	}

	// Underwater: neutrally buoyant, faster than the surface paddle; dive key down, Space up, otherwise hold depth.
	Move->MaxSwimSpeed = UnderwaterSwimSpeed;
	Move->Buoyancy = 1.f;
	const float Vertical = (bUp ? 1.f : 0.f) - (bDown ? 1.f : 0.f);
	if (Vertical != 0.f)
	{
		Dragon->AddMovementInput(FVector::UpVector, Vertical);
	}
	else
	{
		Move->Velocity.Z = FMath::FInterpTo(Move->Velocity.Z, 0.f, DeltaTime, 2.f);
	}
	// Water drag soaks up a plunge down to swimming speed.
	if (Move->Velocity.Size() > UnderwaterSwimSpeed)
	{
		Move->Velocity *= FMath::Max(0.f, 1.f - UnderwaterDrag * DeltaTime);
	}
	// Swim like it flies: nose along the path, banking into turns.
	TickAttitude(DeltaTime, TNumericLimits<float>::Max(), true, 60.f);
}
