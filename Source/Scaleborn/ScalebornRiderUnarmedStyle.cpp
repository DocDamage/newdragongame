#include "ScalebornRiderActionComponent.h"

#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ScalebornRiderAnimationComponent.h"

namespace ScalebornUnarmedStyle
{
	FName Capoeira(const TCHAR* Name)
	{
		return FName(FString::Printf(TEXT("Mixamo/Capoeira/%s"), Name));
	}

	FScalebornCombatMove Kick(const TCHAR* Name, float Impact, float Damage, bool bHeavy = false)
	{
		return {Capoeira(Name), 1.40f, Impact, FMath::Max(.70f, Impact + .22f), 170.f, Damage, bHeavy};
	}

	const FScalebornCombatMove Standing[] = {
		Kick(TEXT("Martelo_2"), .39f, 15.f), Kick(TEXT("Queshada_1"), .42f, 17.f),
		Kick(TEXT("Armada"), .49f, 18.f), Kick(TEXT("Meia_Lua_De_Frente"), .47f, 18.f),
		Kick(TEXT("Chapa_Giratoria"), .49f, 19.f), Kick(TEXT("Armada_To_Esquiva"), .46f, 20.f)
	};
	const FScalebornCombatMove Advance[] = {
		Kick(TEXT("Bencao"), .44f, 17.f), Kick(TEXT("Pontera"), .41f, 18.f),
		Kick(TEXT("Martelo_3"), .44f, 19.f), Kick(TEXT("Chapa_2"), .48f, 20.f)
	};
	const FScalebornCombatMove Retreat[] = {
		Kick(TEXT("Rasteira_1"), .46f, 16.f), Kick(TEXT("Meia_Lua_De_Compasso_Back"), .53f, 20.f),
		Kick(TEXT("Rasteira_2"), .44f, 18.f)
	};
	const FScalebornCombatMove Turn[] = {
		Kick(TEXT("Queshada_2"), .45f, 17.f), Kick(TEXT("Chapa_Giratoria_2"), .52f, 20.f),
		Kick(TEXT("Meia_Lua_De_Compasso"), .54f, 22.f)
	};
	const FScalebornCombatMove Finisher[] = {
		Kick(TEXT("Chapaeu_De_Couro"), .56f, 24.f, true), Kick(TEXT("Martelo_Do_Chau"), .54f, 24.f, true),
		Kick(TEXT("Martelo_Do_Chau_Sem_Mao"), .54f, 25.f, true)
	};
}

bool UScalebornRiderActionComponent::HasUnarmedStyle() const
{
	return UnarmedStyle != EUnarmedStyle::Default && EquippedWeapon == EScalebornRiderWeapon::None
		&& !HasDrawnBlades() && IsOnFoot() && !IsCrawling() && !IsPushingWheelbarrow() && !CarriedCrate.IsValid();
}

void UScalebornRiderActionComponent::CycleUnarmedStyle()
{
	if (!CanUseActions() || !IsOnFoot() || CombatAction != ECombatAction::None
		|| FishingPhase != EScalebornFishingPhase::Idle || HasDrawnBlades() || EquippedWeapon != EScalebornRiderWeapon::None) return;
	switch (UnarmedStyle)
	{
	case EUnarmedStyle::Default:
		UnarmedStyle = EUnarmedStyle::Boxing;
		ShowMessage(TEXT("Unarmed style: Boxing"));
		break;
	case EUnarmedStyle::Boxing:
		UnarmedStyle = EUnarmedStyle::Capoeira;
		ShowMessage(TEXT("Unarmed style: Capoeira"));
		break;
	case EUnarmedStyle::Capoeira:
		UnarmedStyle = EUnarmedStyle::Default;
		ShowMessage(TEXT("Unarmed style: Default"));
		break;
	}
}

bool UScalebornRiderActionComponent::TickUnarmedStyleLocomotion(const FVector& Input, float LookYaw, float DeltaTime)
{
	if (!HasUnarmedStyle() || Animation->IsPlayingGroundLanding()) return false;
	using namespace ScalebornUnarmedStyle;
	const bool bMoving = !Input.IsNearlyZero();
	FName Clip;
	if (UnarmedStyle == EUnarmedStyle::Boxing)
	{
		if (!bMoving || bSprintHeld || bSneakHeld || bRunLikeHellHeld) return false;
		Clip = TEXT("Mixamo/Field_Combat/Boxing_Walking");
	}
	else if (!bMoving)
	{
		Clip = Capoeira(bSneakHeld ? TEXT("Ginga_Variation_2") : bSprintHeld ? TEXT("Ginga_Variation_3") : TEXT("Ginga_Variation_1"));
	}
	else
	{
		const FVector Local = FRotator(0.f, LookYaw, 0.f).UnrotateVector(Input);
		Clip = FMath::Abs(Local.Y) > FMath::Abs(Local.X)
			? Capoeira(Local.Y < 0.0 ? TEXT("Ginga_Sideways_1") : TEXT("Ginga_Sideways_2"))
			: Capoeira(Local.X < 0.0 ? TEXT("Ginga_Backward") : TEXT("Ginga_Forward"));
	}
	if (Animation->GetActiveRiderAnimation() != Clip && !Animation->PlayRiderAnimation(Clip, true, 1.f, true, true)) return false;
	SetParagonMovement(bMoving ? (bSneakHeld ? 115.f : bSprintHeld ? 290.f : 185.f) : 0.f,
		UnarmedStyle == EUnarmedStyle::Capoeira && bMoving, LookYaw, DeltaTime);
	LocomotionClip = Clip;
	BackJogPhase = EBackJogPhase::None;
	bIdleTurnInitialized = false;
	return true;
}

bool UScalebornRiderActionComponent::BeginUnarmedStyleEvade(const FVector2D& Stick, bool bAcrobatics, bool bSideSkip)
{
	if (!HasUnarmedStyle()) return false;
	using namespace ScalebornUnarmedStyle;
	const bool bLateral = FMath::Abs(Stick.X) >= .35 && FMath::Abs(Stick.X) > FMath::Abs(Stick.Y);
	const FRotator Look(0.f, Rider->GetControlRotation().Yaw, 0.f);
	FName Clip;
	float Distance;
	if (UnarmedStyle == EUnarmedStyle::Boxing)
	{
		if (!bLateral) return false;
		const TCHAR* Size = bSideSkip ? TEXT("Short") : bAcrobatics ? TEXT("Long") : TEXT("Medium");
		const TCHAR* Side = Stick.X < 0.0 ? TEXT("Left") : TEXT("Right");
		Clip = FName(FString::Printf(TEXT("Mixamo/Field_Movement/%s_%s_Side_Step"), Size, Side));
		Distance = bSideSkip ? 61.f : bAcrobatics ? 157.f : 104.f;
	}
	else if (bAcrobatics)
	{
		Clip = Capoeira(bLateral ? (Stick.X < 0.0 ? TEXT("Au") : TEXT("Ginga_Sideways_To_Au"))
			: Stick.Y > .35 ? TEXT("Au_To_Role") : TEXT("Macaco_Side"));
		Distance = 142.f;
	}
	else
	{
		Clip = Capoeira(bSideSkip && !bLateral ? TEXT("Troca_1")
			: bLateral ? (Stick.X < 0.0 ? TEXT("Esquiva_1") : TEXT("Esquiva_2"))
			: Stick.Y < -.35 ? TEXT("Esquiva_3") : Stick.Y > .35 ? TEXT("Esquiva_4") : TEXT("Esquiva_5"));
		Distance = 74.f;
	}
	const float Length = Animation->GetClipLength(Clip);
	if (Length <= 0.f || !BeginCombat(ECombatAction::Evade, Clip, false, FMath::Max(1.f, Length / .72f), true)) return false;
	StopParagonLocomotion();
	Rider->GetCharacterMovement()->StopMovementImmediately();
	Rider->SetActorRotation(Look);
	const FVector Direction = bLateral ? FVector(0.f, FMath::Sign(Stick.X), 0.f)
		: FVector(Stick.Y > .35 ? 1.f : -1.f, 0.f, 0.f);
	EvadeTravel = Look.RotateVector(Direction) * Distance;
	return true;
}

bool UScalebornRiderActionComponent::BeginCapoeiraStrike(const FAttackRequest& Request, int32 Index)
{
	if (!HasUnarmedStyle() || UnarmedStyle != EUnarmedStyle::Capoeira) return false;
	using namespace ScalebornUnarmedStyle;
	TArrayView<const FScalebornCombatMove> Moves = MakeArrayView(Standing);
	int32 VariantOffset = 0;
	if (Request.bKick || Request.bHeavy)
	{
		Moves = MakeArrayView(Finisher);
		VariantOffset = Request.Direction == EAttackDirection::Forward ? 1 : Request.Direction == EAttackDirection::Side ? 2 : 0;
	}
	else
	{
		switch (Request.Direction)
		{
		case EAttackDirection::Forward: Moves = MakeArrayView(Advance); break;
		case EAttackDirection::Back: Moves = MakeArrayView(Retreat); break;
		case EAttackDirection::Side: Moves = MakeArrayView(Turn); break;
		default: break;
		}
	}
	const FVector Facing = Request.Facing.IsNearlyZero() ? FRotator(0.f, Rider->GetControlRotation().Yaw, 0.f).Vector()
		: Request.Facing;
	return BeginStrike(Moves[(Index + VariantOffset) % Moves.Num()], Index, Facing, true);
}

bool UScalebornRiderActionComponent::PlayCapoeiraRoutine()
{
	if (!HasUnarmedStyle() || UnarmedStyle != EUnarmedStyle::Capoeira) return false;
	const TCHAR* const Routines[] = {
		TEXT("Mixamo/Capoeira/Capoeira"), TEXT("Mixamo/Capoeira/Capoeira_2"), TEXT("Mixamo/Capoeira/Capoeira_3")
	};
	if (!StartTechnique(ETechniqueAction::Emote, Routines[CapoeiraRoutine], 1.f, false)) return false;
	CapoeiraRoutine = (CapoeiraRoutine + 1) % UE_ARRAY_COUNT(Routines);
	return true;
}
