#include "ScalebornPlayerController.h"

#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"
#include "EnhancedPlayerInput.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputKeyEventArgs.h"
#include "ScalebornFlightAnimComponent.h"
#include "ScalebornRiderActionComponent.h"
#include "ScalebornRiderAnimationComponent.h"
#include "UObject/ConstructorHelpers.h"

AScalebornPlayerController::AScalebornPlayerController()
{
	static ConstructorHelpers::FObjectFinder<UInputAction> MoveAction(TEXT("/Game/Input/Actions/IA_Move.IA_Move"));
	RiderMoveAction = MoveAction.Object;
	RiderContexts = {
		TSoftObjectPtr<UInputMappingContext>(FSoftObjectPath(TEXT("/Game/Input/IMC_Default.IMC_Default"))),
		TSoftObjectPtr<UInputMappingContext>(FSoftObjectPath(TEXT("/Game/Input/IMC_MouseLook.IMC_MouseLook"))),
	};
	DragonContexts = {
		TSoftObjectPtr<UInputMappingContext>(FSoftObjectPath(TEXT("/Game/Dragon/Input/IMC_Dragon_Default.IMC_Dragon_Default"))),
		TSoftObjectPtr<UInputMappingContext>(FSoftObjectPath(TEXT("/Game/Dragon/Input/IMC_Dragon_MouseLook.IMC_Dragon_MouseLook"))),
	};
}

void AScalebornPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (IsLocalController() && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 9.f, FColor::White,
			TEXT("LMB Attack   V Kick   R Swords   2 Axe   3 Bow   4 Swap model   RMB Aim / guard   Q Dodge / cancel   E Mount   F Fish\n"
			     "Gamepad   X / RT Attack   B Kick   RB Swords   D-pad Left Axe / Up Bow / Right Swap model / Down Fish\n"
			     "LT Aim / guard   LB Dodge / cancel   Y Mount   A Jump / take off"));
	}
}

void AScalebornPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindKey(EKeys::E, IE_Pressed, this, &AScalebornPlayerController::ToggleDragon);
	InputComponent->BindKey(EKeys::Gamepad_FaceButton_Top, IE_Pressed, this, &AScalebornPlayerController::ToggleDragon);
	// Same keys as the dragon's IA_Jump. The pack's jump never reaches flight from the keyboard, so take-off
	// (ground or water) is handled here; switching to flying straight away also cancels the pack's jump.
	InputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &AScalebornPlayerController::OnJumpPressed);
	InputComponent->BindKey(EKeys::Gamepad_FaceButton_Bottom, IE_Pressed, this, &AScalebornPlayerController::OnJumpPressed);
	InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AScalebornPlayerController::OnRiderAttack).bConsumeInput = false;
	InputComponent->BindKey(EKeys::V, IE_Pressed, this, &AScalebornPlayerController::OnRiderKick).bConsumeInput = false;
	InputComponent->BindKey(EKeys::R, IE_Pressed, this, &AScalebornPlayerController::OnRiderToggleBlades).bConsumeInput = false;
	InputComponent->BindKey(EKeys::Two, IE_Pressed, this, &AScalebornPlayerController::OnRiderToggleAxe).bConsumeInput = false;
	InputComponent->BindKey(EKeys::Three, IE_Pressed, this, &AScalebornPlayerController::OnRiderToggleBow).bConsumeInput = false;
	InputComponent->BindKey(EKeys::Four, IE_Pressed, this, &AScalebornPlayerController::OnRiderCycleWeaponModel).bConsumeInput = false;
	InputComponent->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &AScalebornPlayerController::OnRiderGuardPressed).bConsumeInput = false;
	InputComponent->BindKey(EKeys::RightMouseButton, IE_Released, this, &AScalebornPlayerController::OnRiderGuardReleased).bConsumeInput = false;
	InputComponent->BindKey(EKeys::Q, IE_Pressed, this, &AScalebornPlayerController::OnRiderEvade).bConsumeInput = false;
	InputComponent->BindKey(EKeys::F, IE_Pressed, this, &AScalebornPlayerController::OnRiderFish).bConsumeInput = false;
	InputComponent->BindKey(EKeys::Gamepad_RightTrigger, IE_Pressed, this, &AScalebornPlayerController::OnRiderAttack).bConsumeInput = false;
	InputComponent->BindKey(EKeys::Gamepad_FaceButton_Left, IE_Pressed, this, &AScalebornPlayerController::OnRiderAttack).bConsumeInput = false;
	InputComponent->BindKey(EKeys::Gamepad_FaceButton_Right, IE_Pressed, this, &AScalebornPlayerController::OnRiderKick).bConsumeInput = false;
	InputComponent->BindKey(EKeys::Gamepad_RightShoulder, IE_Pressed, this, &AScalebornPlayerController::OnRiderToggleBlades).bConsumeInput = false;
	InputComponent->BindKey(EKeys::Gamepad_LeftTrigger, IE_Pressed, this, &AScalebornPlayerController::OnRiderGuardPressed).bConsumeInput = false;
	InputComponent->BindKey(EKeys::Gamepad_LeftTrigger, IE_Released, this, &AScalebornPlayerController::OnRiderGuardReleased).bConsumeInput = false;
	InputComponent->BindKey(EKeys::Gamepad_LeftShoulder, IE_Pressed, this, &AScalebornPlayerController::OnRiderEvade).bConsumeInput = false;
	InputComponent->BindKey(EKeys::Gamepad_DPad_Down, IE_Pressed, this, &AScalebornPlayerController::OnRiderFish).bConsumeInput = false;
	InputComponent->BindKey(EKeys::Gamepad_DPad_Left, IE_Pressed, this, &AScalebornPlayerController::OnRiderToggleAxe).bConsumeInput = false;
	InputComponent->BindKey(EKeys::Gamepad_DPad_Up, IE_Pressed, this, &AScalebornPlayerController::OnRiderToggleBow).bConsumeInput = false;
	InputComponent->BindKey(EKeys::Gamepad_DPad_Right, IE_Pressed, this, &AScalebornPlayerController::OnRiderCycleWeaponModel).bConsumeInput = false;
}

void AScalebornPlayerController::SimulateKey(FName KeyName, bool bPressed)
{
	InputKey(FInputKeyEventArgs::CreateSimulated(FKey(KeyName), bPressed ? IE_Pressed : IE_Released, bPressed ? 1.f : 0.f));
}

void AScalebornPlayerController::OnJumpPressed()
{
	TakeOff();
}

bool AScalebornPlayerController::TakeOff()
{
	APawn* Dragon = !bSwitchingRide && IsControllingDragon() ? GetPawn() : nullptr;
	UScalebornFlightAnimComponent* Flight = Dragon ? Dragon->FindComponentByClass<UScalebornFlightAnimComponent>() : nullptr;
	// From water this climbs out with a barrel roll; flying mode then holds inside the water volume
	// (only a volume change re-enters swimming), and diving back into the sea makes the dragon swim again.
	return Flight && Flight->TryTakeOff();
}

bool AScalebornPlayerController::IsControllingDragon() const
{
	return GetPawn() && GetPawn()->ActorHasTag(DragonTag);
}

bool AScalebornPlayerController::HasRiderMovementInput() const
{
	return GetRiderMovementInput().SizeSquared() >= FMath::Square(0.1);
}

FVector2D AScalebornPlayerController::GetRiderMovementInput() const
{
	const UEnhancedPlayerInput* Input = Cast<UEnhancedPlayerInput>(PlayerInput);
	return Input && RiderMoveAction ? Input->GetActionValue(RiderMoveAction.Get()).Get<FVector2D>() : FVector2D::ZeroVector;
}

void AScalebornPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	if (!InPawn)
	{
		return;
	}
	// Unreal swimmers are neutrally buoyant (they hang at whatever depth they wade to). Float up instead: the
	// ocean's water volume ends just under the surface, so the character bobs with its head above water.
	if (ACharacter* Char = Cast<ACharacter>(InPawn))
	{
		Char->GetCharacterMovement()->Buoyancy = SwimBuoyancy;
	}

	const bool bDragon = InPawn->ActorHasTag(DragonTag);
	// Wing beats while flying (the pack's anim blueprint holds a glide pose in Flying mode). Added once;
	// it keeps running after the player switches back to Scarlett, so a hovering dragon keeps flapping.
	if (bDragon && !InPawn->FindComponentByClass<UScalebornFlightAnimComponent>())
	{
		UScalebornFlightAnimComponent* Flap = NewObject<UScalebornFlightAnimComponent>(InPawn, TEXT("ScalebornFlightAnim"));
		Flap->RegisterComponent();
		InPawn->AddInstanceComponent(Flap);
	}
	if (!bDragon)
	{
		Rider = InPawn;
	}
	ApplyContexts(bDragon ? DragonContexts : RiderContexts);
}

void AScalebornPlayerController::ApplyContexts(const TArray<TSoftObjectPtr<UInputMappingContext>>& Contexts)
{
	ULocalPlayer* LP = GetLocalPlayer();
	UEnhancedInputLocalPlayerSubsystem* Input = LP ? LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (!Input)
	{
		return;
	}
	Input->ClearAllMappings();
	for (const TSoftObjectPtr<UInputMappingContext>& Ctx : Contexts)
	{
		if (UInputMappingContext* Loaded = Ctx.LoadSynchronous())
		{
			Input->AddMappingContext(Loaded, 0);
		}
	}
}

APawn* AScalebornPlayerController::FindDragonNear(const APawn* From) const
{
	APawn* Best = nullptr;
	float BestDistSq = FMath::Square(DragonRange);
	for (TActorIterator<APawn> It(GetWorld()); It; ++It)
	{
		APawn* Candidate = *It;
		if (Candidate == From || !Candidate->ActorHasTag(DragonTag))
		{
			continue;
		}
		const float DistSq = FVector::DistSquared(Candidate->GetActorLocation(), From->GetActorLocation());
		if (DistSq <= BestDistSq)
		{
			Best = Candidate;
			BestDistSq = DistSq;
		}
	}
	return Best;
}

void AScalebornPlayerController::SwitchTo(APawn* NewPawn)
{
	APawn* PreviousPawn = GetPawn();
	Possess(NewPawn);
	if (PreviousPawn)
	{
		// Possess snaps the camera; start from the old view and blend over.
		SetViewTarget(PreviousPawn);
		SetViewTargetWithBlend(NewPawn, CameraBlendTime, VTBlend_Cubic);
	}
}

void AScalebornPlayerController::ToggleDragon()
{
	APawn* Current = GetPawn();
	UScalebornRiderAnimationComponent* Animation = IsValid(Rider) ? Rider->FindComponentByClass<UScalebornRiderAnimationComponent>() : nullptr;
	UScalebornRiderActionComponent* Actions = GetRiderActions();
	if (!Current || !Animation || bSwitchingRide || (Actions && Actions->IsLandingRollActive()))
	{
		return;
	}

	const bool bDismount = IsControllingDragon();
	APawn* Next = bDismount ? Rider.Get() : FindDragonNear(Current);
	ACharacter* Dragon = Cast<ACharacter>(bDismount ? Current : Next);
	if (!Dragon)
	{
		if (GEngine && IsLocalController())
		{
			GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Yellow, TEXT("Get closer to the dragon"));
		}
		return;
	}

	FScalebornRideFinished Finished = FScalebornRideFinished::CreateWeakLambda(this,
		[this, Target = TWeakObjectPtr<APawn>(Next)](bool bCompleted)
		{
			FinishRideSwitch(Target.Get(), bCompleted);
		});
	const bool bStarted = bDismount ? Animation->BeginDismount(MoveTemp(Finished)) : Animation->BeginMount(*Dragon, MoveTemp(Finished));
	if (bStarted)
	{
		if (Actions)
		{
			Actions->ResetActions();
		}
		bSwitchingRide = true;
		SetIgnoreMoveInput(true);
		if (!bDismount)
		{
			if (ACharacter* RiderCharacter = Cast<ACharacter>(Rider))
			{
				RiderCharacter->StopJumping();
			}
		}
	}
	else if (GEngine && IsLocalController())
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Yellow, bDismount
			? TEXT("There is no clear ground to dismount on this side.") : TEXT("Approach a still dragon on land or swim up beside it."));
	}
}

void AScalebornPlayerController::FinishRideSwitch(APawn* NewPawn, bool bCompleted)
{
	bSwitchingRide = false;
	SetIgnoreMoveInput(false);
	if (bCompleted && IsValid(NewPawn))
	{
		SetControlRotation(NewPawn->GetActorRotation());
		SwitchTo(NewPawn);
	}
	else if (GEngine && IsLocalController())
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Yellow, TEXT("Move to a clear spot beside the dragon and try again."));
	}
}

bool AScalebornPlayerController::IsRiderAimingBow() const
{
	const UScalebornRiderActionComponent* Actions = GetRiderActions();
	return Actions && Actions->IsAimingBow();
}

UScalebornRiderActionComponent* AScalebornPlayerController::GetRiderActions() const
{
	return IsValid(Rider) ? Rider->FindComponentByClass<UScalebornRiderActionComponent>() : nullptr;
}

void AScalebornPlayerController::OnRiderAttack()
{
	if (UScalebornRiderActionComponent* Actions = GetRiderActions())
	{
		Actions->Attack(false, GetRiderMovementInput());
	}
}

void AScalebornPlayerController::OnRiderKick()
{
	if (!IsControllingDragon())
	{
		if (UScalebornRiderActionComponent* Actions = GetRiderActions())
		{
			Actions->Attack(true, GetRiderMovementInput());
		}
	}
}

void AScalebornPlayerController::OnRiderToggleBlades()
{
	if (UScalebornRiderActionComponent* Actions = GetRiderActions())
	{
		Actions->ToggleBlades();
	}
}

void AScalebornPlayerController::OnRiderToggleAxe()
{
	if (UScalebornRiderActionComponent* Actions = GetRiderActions())
	{
		Actions->ToggleWeapon(EScalebornRiderWeapon::Axe);
	}
}

void AScalebornPlayerController::OnRiderToggleBow()
{
	if (UScalebornRiderActionComponent* Actions = GetRiderActions())
	{
		Actions->ToggleWeapon(EScalebornRiderWeapon::Bow);
	}
}

void AScalebornPlayerController::OnRiderCycleWeaponModel()
{
	if (UScalebornRiderActionComponent* Actions = GetRiderActions())
	{
		Actions->CycleWeaponModel();
	}
}

void AScalebornPlayerController::OnRiderGuardPressed()
{
	if (UScalebornRiderActionComponent* Actions = GetRiderActions())
	{
		Actions->SetGuarding(true);
	}
}

void AScalebornPlayerController::OnRiderGuardReleased()
{
	if (UScalebornRiderActionComponent* Actions = GetRiderActions())
	{
		Actions->SetGuarding(false);
	}
}

void AScalebornPlayerController::OnRiderEvade()
{
	if (UScalebornRiderActionComponent* Actions = GetRiderActions())
	{
		Actions->EvadeOrCancel();
	}
}

void AScalebornPlayerController::OnRiderFish()
{
	if (UScalebornRiderActionComponent* Actions = GetRiderActions())
	{
		Actions->Fish();
	}
}
