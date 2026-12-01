#include "ScalebornPlayerController.h"

#include "Components/InputComponent.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"
#include "EnhancedPlayerInput.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Character.h"
#include "Templates/Invoke.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "InputKeyEventArgs.h"
#include "Misc/ConfigCacheIni.h"
#include "ScalebornDragonActionComponent.h"
#include "ScalebornFabGameplay.h"
#include "ScalebornHyperSite.h"
#include "ScalebornKillCamComponent.h"
#include "ScalebornFlightAnimComponent.h"
#include "ScalebornRiderActionComponent.h"
#include "ScalebornRiderAnimationComponent.h"
#include "UObject/ConstructorHelpers.h"

AScalebornPlayerController::AScalebornPlayerController()
{
	FabGameplay = CreateDefaultSubobject<UScalebornFabGameplay>(TEXT("FabGameplay"));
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
	LoadGamepadSettings();
	ApplyContexts(IsControllingDragon() ? DragonContexts : RiderContexts);
	if (GConfig) GConfig->GetBool(TEXT("Scaleborn.Executions"), TEXT("bKillCamEnabled"), bKillCamEnabled, GGameUserSettingsIni);
	if (IsLocalController() && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 9.f, FColor::White,
			TEXT("LMB Attack   V Kick   R Swords   2 Axe   3 Bow   4 Swap model   RMB Aim / guard   Q Dodge / cancel   E Mount   F Fish\n"
			     "Gamepad   RT Attack   RB Heavy   LT Aim / guard   LB Swap / hold for weapon wheel\n"
			     "A Jump / climb   B Dodge / drop   X Technique / reload   Y Interact   View Map\n"
			     "Alt Heavy / charged bow   Ctrl Sneak   Shift Sprint   C Dive   G Ground cast   H Hover   T Sword throw\n"
			     "X Grapple   B Recall   F5 Meditate   F6 Wait   F7 Quiet signal\n"
			     "5 Air flourish   Shift+C Shield dive   6 Blade flourish   7 Bow balance   8 Salute   9 Celebrate\n"
			     "Z Grab ledge or rope   A/D Shimmy   W / Space Climb   S / Q Drop from ledge\n"
			     "W/S Pump rope swing   Space Jump off   Q Let go   Ctrl+E Grounded neck slide\n"
			     "1 Spear / staff   0 Hammer   - Knife   = Greatsword   ] Sword and shield   L Torch\n"
			     "Caps Lock Change spear grip   Hammer 4 selects move   Shift+4 changes hammer\n"
			     ", Pistol   . Rifle   R Reload   4 Change sword   Shift+4 Change shield\n"
			     "Shift+, Twin handguns   Shift+- Twin daggers   Alt Volley or heavy strike\n"
			     "Backslash Shuriken   Shift+Backslash Chain knives   4 Swap model\n"
			     "/ Staff   - Dagger/knife   O Restored Shattered Oath   Esc / F4 / Menu Pause\n"
			     "Spear / blades: F8 animation group   F9 animation   Shift reverses   LMB play\n"
			     "Ctrl+F8 Mixamo group   Ctrl+F9 Mixamo animation   Shift reverses   F10 play / stop\n"
			     "F2 Rider animations   F3 Replay selected animation\n"
			     "Shift Sprint   double-tap and hold Shift Run Like Hell\n"
			     "Left Shift+Q with A/D Cartwheel or W Parkour roll   Ctrl+Q with A/D Side skip   Right Shift+W Skipping\n"
			     "J Channel   K Ward dragon   N Distraction   P Plant / recall sword   Y Mark / strike   I Crew gesture   U Camp\n"
			     "MMB Lock on   [ / ] Switch target   Hold M Psychokinesis   Tab Stats\n"
			     "Dragon underwater   Tab Brake   Tab+A/D Pivot   Z Catch fish\n"
			     "Jump off in flight   E / Y    Air roll   Q / B    Flip   Space / A    Dive   C"));
	}
}

void AScalebornPlayerController::ScalebornKillCam(bool bEnabled)
{
	bKillCamEnabled = bEnabled;
	if (IsLocalController() && GConfig)
	{
		GConfig->SetBool(TEXT("Scaleborn.Executions"), TEXT("bKillCamEnabled"), bKillCamEnabled, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
}

void AScalebornPlayerController::PlayBossKillCam(ACharacter& Boss, FName ImpactBone)
{
	if (APawn* Scarlett = Rider.Get())
	{
		if (auto* KillCam = Scarlett->FindComponentByClass<UScalebornKillCamComponent>())
			KillCam->StartBossShot(*this, Boss, ImpactBone);
	}
}

void AScalebornPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	FabGameplay->BindInput(*InputComponent);
	InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AScalebornPlayerController::TogglePauseMenu);
	InputComponent->BindKey(EKeys::F4, IE_Pressed, this, &AScalebornPlayerController::TogglePauseMenu);
	InputComponent->BindKey(EKeys::Gamepad_Special_Right, IE_Pressed, this, &AScalebornPlayerController::TogglePauseMenu);
	InputComponent->BindKey(EKeys::E, IE_Released, this, &AScalebornPlayerController::CancelFabInteraction).bConsumeInput = false;
	InputComponent->BindKey(EKeys::Insert, IE_Pressed, this, &AScalebornPlayerController::ToggleDynamicRope);
	InputComponent->BindKey(EKeys::F2, IE_Pressed, this, &AScalebornPlayerController::ToggleRiderAnimationBrowser);
	InputComponent->BindKey(EKeys::F3, IE_Pressed, this, &AScalebornPlayerController::ReplayRiderCatalogAnimation);
	InputComponent->BindKey(EKeys::E, IE_Pressed, this, &AScalebornPlayerController::ToggleDragon);
	// Same keys as the dragon's IA_Jump. The pack's jump never reaches flight from the keyboard, so take-off
	// (ground or water) is handled here; switching to flying straight away also cancels the pack's jump.
	InputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &AScalebornPlayerController::OnJumpPressed);
	InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AScalebornPlayerController::OnRiderAttack).bConsumeInput = false;
	InputComponent->BindKey(EKeys::V, IE_Pressed, this, &AScalebornPlayerController::OnRiderKick).bConsumeInput = false;
	InputComponent->BindKey(EKeys::R, IE_Pressed, this, &AScalebornPlayerController::OnRiderToggleBlades).bConsumeInput = false;
	InputComponent->BindKey(EKeys::Two, IE_Pressed, this, &AScalebornPlayerController::OnRiderToggleAxe).bConsumeInput = false;
	InputComponent->BindKey(EKeys::One, IE_Pressed, this, &AScalebornPlayerController::OnRiderTogglePolearm).bConsumeInput = false;
	InputComponent->BindKey(EKeys::Three, IE_Pressed, this, &AScalebornPlayerController::OnRiderToggleBow).bConsumeInput = false;
	InputComponent->BindKey(EKeys::Four, IE_Pressed, this, &AScalebornPlayerController::OnRiderCycleWeaponModel).bConsumeInput = false;
	InputComponent->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &AScalebornPlayerController::OnRiderGuardPressed).bConsumeInput = false;
	InputComponent->BindKey(EKeys::RightMouseButton, IE_Released, this, &AScalebornPlayerController::OnRiderGuardReleased).bConsumeInput = false;
	InputComponent->BindKey(EKeys::Q, IE_Pressed, this, &AScalebornPlayerController::OnRiderEvade).bConsumeInput = false;
	InputComponent->BindKey(EKeys::C, IE_Pressed, this, &AScalebornPlayerController::OnRiderDive).bConsumeInput = false;
	InputComponent->BindKey(EKeys::F, IE_Pressed, this, &AScalebornPlayerController::OnRiderFish).bConsumeInput = false;

	const auto BindHeld = [this](FKey Key, auto Callback, bool bBindRelease)
	{
		const auto Bind = [this, Key, Callback](EInputEvent Event, bool bPressed)
		{
			FInputKeyBinding Binding(FInputChord(Key), Event);
			Binding.bConsumeInput = false;
			Binding.KeyDelegate.GetDelegateForManualSet().BindWeakLambda(this, [this, Callback, bPressed]
			{
				if (UScalebornRiderActionComponent* Actions = GetRiderActions())
				{
					Invoke(Callback, *Actions, bPressed);
				}
			});
			InputComponent->KeyBindings.Add(MoveTemp(Binding));
		};
		Bind(IE_Pressed, true);
		if (bBindRelease)
		{
			Bind(IE_Released, false);
		}
	};
	BindHeld(EKeys::Delete, [this](UScalebornRiderActionComponent&, bool bPressed) { SetDynamicRopePull(bPressed); }, true);
	BindHeld(EKeys::Zero, [](UScalebornRiderActionComponent& Actions, bool) { Actions.ToggleWeapon(EScalebornRiderWeapon::Hammer); }, false);
	BindHeld(EKeys::Hyphen, [this](UScalebornRiderActionComponent& Actions, bool)
	{
		const bool bPair = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
		Actions.ToggleWeapon(bPair ? EScalebornRiderWeapon::DualDaggers : EScalebornRiderWeapon::Knife);
	}, false);
	BindHeld(EKeys::Equals, [](UScalebornRiderActionComponent& Actions, bool) { Actions.ToggleWeapon(EScalebornRiderWeapon::GreatSword); }, false);
	BindHeld(EKeys::RightBracket, [](UScalebornRiderActionComponent& Actions, bool) { Actions.ToggleWeapon(EScalebornRiderWeapon::SwordShield); }, false);
	BindHeld(EKeys::L, [](UScalebornRiderActionComponent& Actions, bool) { Actions.ToggleWeapon(EScalebornRiderWeapon::Torch); }, false);
	BindHeld(EKeys::Slash, [](UScalebornRiderActionComponent& Actions, bool) { Actions.ToggleStaff(); }, false);
	BindHeld(EKeys::O, [](UScalebornRiderActionComponent& Actions, bool)
	{
		if (Actions.GetEquippedWeapon() == EScalebornRiderWeapon::ShatteredOath) Actions.ToggleWeapon(EScalebornRiderWeapon::ShatteredOath);
		else if (Actions.CanUseFabEquipment()) Actions.EquipLoadout(TEXT("ShatteredOath"), true);
	}, false);
	BindHeld(EKeys::Comma, [this](UScalebornRiderActionComponent& Actions, bool)
	{
		const bool bPair = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
		Actions.ToggleWeapon(bPair ? EScalebornRiderWeapon::DualPistols : EScalebornRiderWeapon::Pistol);
	}, false);
	BindHeld(EKeys::Backslash, [this](UScalebornRiderActionComponent& Actions, bool)
	{
		const bool bChain = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
		Actions.ToggleWeapon(bChain ? EScalebornRiderWeapon::ChainKnives : EScalebornRiderWeapon::Shuriken);
	}, false);
	BindHeld(EKeys::Period, [](UScalebornRiderActionComponent& Actions, bool) { Actions.ToggleWeapon(EScalebornRiderWeapon::Rifle); }, false);
	BindHeld(EKeys::CapsLock, [this](UScalebornRiderActionComponent& Actions, bool)
	{
		Actions.ChangeSpearGrip(IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift));
	}, false);
	for (const FKey Key : {EKeys::F8, EKeys::F9})
	{
		BindHeld(Key, [this, Key](UScalebornRiderActionComponent& Actions, bool)
		{
			const bool bReverse = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
			if (IsInputKeyDown(EKeys::LeftControl) || IsInputKeyDown(EKeys::RightControl))
			{
				Actions.CycleMixamoAnimation(Key == EKeys::F8, bReverse);
			}
			else
			{
				Actions.CycleWeaponPackAnimation(Key == EKeys::F8, bReverse);
			}
		}, false);
	}
	BindHeld(EKeys::F10, [](UScalebornRiderActionComponent& Actions, bool) { Actions.PlayMixamoAnimation(); }, false);
	BindHeld(EKeys::LeftControl, &UScalebornRiderActionComponent::SetSneaking, true);
	BindHeld(EKeys::LeftShift, &UScalebornRiderActionComponent::SetSprinting, true);
	BindHeld(EKeys::RightShift, &UScalebornRiderActionComponent::SetSkipping, true);
	BindHeld(EKeys::M, [](UScalebornRiderActionComponent& Actions, bool) { Actions.CycleUnarmedStyle(); }, false);
	BindHeld(EKeys::X, [](UScalebornRiderActionComponent& Actions, bool) { Actions.ToggleCrawl(); }, false);
	const auto Traverse = [](UScalebornRiderActionComponent& Actions, bool) { Actions.TryTraversal(); };
	BindHeld(EKeys::Z, [this, Traverse](UScalebornRiderActionComponent& Actions, bool bHeld)
	{
		if (IsInputKeyDown(EKeys::LeftControl) && Actions.TryClimbDown()) return;
		Traverse(Actions, bHeld);
	}, false);
	const auto BindTechnique = [&BindHeld](FKey Key, EScalebornRiderTechnique Technique, bool bBindRelease = false)
	{
		BindHeld(Key, [Technique](UScalebornRiderActionComponent& Actions, bool bPressed)
		{
			Actions.UseTechnique(Technique, bPressed);
		}, bBindRelease);
	};
	BindTechnique(EKeys::LeftAlt, EScalebornRiderTechnique::HeavyAttack, true);
	BindTechnique(EKeys::G, EScalebornRiderTechnique::GroundCast, true);
	BindTechnique(EKeys::H, EScalebornRiderTechnique::HoverCast, true);
	BindTechnique(EKeys::T, EScalebornRiderTechnique::SwordThrow, true);
	BindTechnique(EKeys::X, EScalebornRiderTechnique::Grapple);
	BindTechnique(EKeys::B, EScalebornRiderTechnique::Recall);
	BindTechnique(EKeys::F5, EScalebornRiderTechnique::Meditate);
	BindTechnique(EKeys::F6, EScalebornRiderTechnique::Wait);
	BindTechnique(EKeys::F7, EScalebornRiderTechnique::QuietSignal);
	InputComponent->BindKey(EKeys::Five, IE_Pressed, this, &AScalebornPlayerController::OnRiderAerialFlourish);
	BindTechnique(EKeys::Six, EScalebornRiderTechnique::DaggerFlourish);
	BindTechnique(EKeys::Seven, EScalebornRiderTechnique::BowBalance);
	BindTechnique(EKeys::Eight, EScalebornRiderTechnique::Salute);
	BindTechnique(EKeys::Nine, EScalebornRiderTechnique::Celebrate);
	BindTechnique(EKeys::J, EScalebornRiderTechnique::Portal, true);
	BindTechnique(EKeys::K, EScalebornRiderTechnique::Ward, true);
	BindTechnique(EKeys::N, EScalebornRiderTechnique::Distraction, true);
	BindTechnique(EKeys::P, EScalebornRiderTechnique::PlantSword);
	BindTechnique(EKeys::Y, EScalebornRiderTechnique::Shadowstrike, true);
	BindTechnique(EKeys::I, EScalebornRiderTechnique::CrewGesture);
	BindTechnique(EKeys::U, EScalebornRiderTechnique::Camp);
}

void AScalebornPlayerController::SimulateKey(FName KeyName, bool bPressed)
{
	InputKey(FInputKeyEventArgs::CreateSimulated(FKey(KeyName), bPressed ? IE_Pressed : IE_Released, bPressed ? 1.f : 0.f));
}

void AScalebornPlayerController::SimulateMouseMotion(FVector2D Delta)
{
	InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseX, IE_Axis, Delta.X, 1));
	InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseY, IE_Axis, Delta.Y, 1));
}

void AScalebornPlayerController::OnJumpPressed()
{
	if (UScalebornRiderActionComponent* Actions = GetRiderActions(); Actions && Actions->TryTraversalJump())
	{
		return;
	}
	if (!TryAerialFlip())
	{
		TakeOff();
	}
}

bool AScalebornPlayerController::TakeOff()
{
	const UScalebornRiderActionComponent* Actions = GetRiderActions();
	APawn* Dragon = !bSwitchingRide && IsControllingDragon() && (!Actions || !Actions->IsDefeated()) ? GetPawn() : nullptr;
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
	ResetGamepadHolds();
	PendingDragonControls.Reset();
	bSaddleCombat = bDragonStalking = false;
	CloseRiderAnimationBrowser();
	ClearFabRiderInput();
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
	if (bDragon)
	{
		EnsureDragonActions(InPawn);
	}
	if (!bDragon)
	{
		if (Rider != InPawn) RiderSpawnTransform = InPawn->GetActorTransform();
		Rider = InPawn;
		if (!OathProgress) LoadOathProgress();
		FabGameplay->SetRider(InPawn);
		InstallFabRiderSystems(*InPawn);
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
	for (const TArray<TSoftObjectPtr<UInputMappingContext>>* Previous : {&RiderContexts, &DragonContexts})
	{
		for (const auto& Context : *Previous)
		{
			if (UInputMappingContext* Loaded = Context.Get()) Input->RemoveMappingContext(Loaded);
		}
	}
	for (UInputMappingContext* Previous : ActiveGameplayContexts) Input->RemoveMappingContext(Previous);
	ActiveGameplayContexts.Reset();
	for (const TSoftObjectPtr<UInputMappingContext>& Ctx : Contexts)
	{
		if (UInputMappingContext* Loaded = Ctx.LoadSynchronous())
		{
			auto* Gameplay = DuplicateObject<UInputMappingContext>(Loaded, this);
			TArray<FEnhancedActionKeyMapping> Mappings = Gameplay->GetMappings();
			for (const FEnhancedActionKeyMapping& Mapping : Mappings)
			{
				const FKey Key = Mapping.Key;
				if (Key.IsGamepadKey() && (!Key.IsAnalog() || Key == EKeys::Gamepad_LeftTriggerAxis || Key == EKeys::Gamepad_RightTriggerAxis))
				{
					Gameplay->UnmapKey(Mapping.Action, Key);
				}
			}
			for (int32 Index = 0; Index < Gameplay->GetMappings().Num(); ++Index)
			{
				auto& Mapping = Gameplay->GetMapping(Index);
				const FKey Key = Mapping.Key;
				if (!Key.IsGamepadKey() || !Key.IsAnalog()) continue;
				Mapping.Modifiers.RemoveAll([](const UInputModifier* Modifier) { return Modifier && Modifier->IsA<UInputModifierDeadZone>(); });
				auto* DeadZone = NewObject<UInputModifierDeadZone>(Gameplay);
				DeadZone->LowerThreshold = GamepadDeadZone;
				Mapping.Modifiers.Insert(DeadZone, 0);
				if (Key == EKeys::Gamepad_Right2D || Key == EKeys::Gamepad_RightX || Key == EKeys::Gamepad_RightY)
				{
					const float Pitch = bInvertGamepadLook ? -GamepadLookSensitivity : GamepadLookSensitivity;
					auto* LookScale = NewObject<UInputModifierScalar>(Gameplay);
					LookScale->Scalar = Key == EKeys::Gamepad_RightY ? FVector(Pitch) : FVector(GamepadLookSensitivity, Pitch, 1.f);
					Mapping.Modifiers.Insert(LookScale, 1);
				}
			}
			ActiveGameplayContexts.Add(Gameplay);
			Input->AddMappingContext(Gameplay, 0);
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
	if (IsWeaponWheelOpen() || AScalebornHyperSite::IsPicking(*this)) return;
	APawn* Current = GetPawn();
	UScalebornRiderAnimationComponent* Animation = GetRiderAnimation();
	UScalebornRiderActionComponent* Actions = GetRiderActions();
	if (!Current || !Animation || bSwitchingRide || Animation->IsRideTransitionActive()
		|| (Actions && (Actions->IsDefeated() || Actions->IsLandingRollActive() || Actions->IsCrawling())))
	{
		return;
	}
	if (IsRiderAerialDismount())
	{
		ACharacter* Dragon = AerialDragon.Get();
		const UScalebornDragonActionComponent* DragonActions = Dragon ? Dragon->FindComponentByClass<UScalebornDragonActionComponent>() : nullptr;
		if (!bCatchRequested && Dragon && Dragon->GetCharacterMovement()->IsFlying() && (!DragonActions || !DragonActions->IsDowned()))
		{
			bCatchRequested = true;
			bPreviousDragonAirPhysics = Dragon->GetCharacterMovement()->bRunPhysicsWithNoController;
			Dragon->GetCharacterMovement()->bRunPhysicsWithNoController = true;
		}
		return;
	}

	const bool bDismount = IsControllingDragon();
	APawn* Next = bDismount ? Rider.Get() : FindDragonNear(Current);
	if (!bDismount && Actions)
	{
		if (Next && Actions->IsSmokingCannabis()) Actions->StowCannabis(true);
		else if (Actions->TryWorldInteraction()) return;
	}
	ACharacter* Dragon = Cast<ACharacter>(bDismount ? Current : Next);
	if (!Dragon)
	{
		if (GEngine && IsLocalController())
		{
			GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Yellow, TEXT("Get closer to the dragon"));
		}
		return;
	}

	const UCharacterMovementComponent* DragonMovement = Dragon->GetCharacterMovement();
	ACharacter* DepartedDragon = bDismount && (DragonMovement->IsFlying() || DragonMovement->IsFalling()) ? Dragon : nullptr;
	FScalebornRideFinished Finished = FScalebornRideFinished::CreateWeakLambda(this,
		[this, Target = TWeakObjectPtr<APawn>(Next), Departed = TWeakObjectPtr<ACharacter>(DepartedDragon)](bool bCompleted)
		{
			FinishRideSwitch(Target.Get(), Departed.Get(), bCompleted);
		});
	const bool bNeckSlide = IsInputKeyDown(EKeys::LeftControl);
	const bool bStarted = bDismount ? Animation->BeginDismount(MoveTemp(Finished), bNeckSlide) : Animation->BeginMount(*Dragon, MoveTemp(Finished));
	if (bStarted)
	{
		if (Actions)
		{
			Actions->ResetActions();
		}
		if (UScalebornDragonActionComponent* DragonActions = EnsureDragonActions(Dragon); DragonActions && bDismount)
		{
			DragonActions->OnRiderDismounting(Animation->IsRideClipOnLeft(), Animation->IsAirDismount());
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

UScalebornDragonActionComponent* AScalebornPlayerController::EnsureDragonActions(APawn* Dragon) const
{
	if (!Dragon || !Dragon->ActorHasTag(DragonTag))
	{
		return nullptr;
	}
	UScalebornDragonActionComponent* Actions = Dragon->FindComponentByClass<UScalebornDragonActionComponent>();
	if (!Actions)
	{
		Actions = NewObject<UScalebornDragonActionComponent>(Dragon, TEXT("ScalebornDragonActions"));
		Actions->RegisterComponent();
		Dragon->AddInstanceComponent(Actions);
	}
	return Actions;
}

UScalebornDragonActionComponent* AScalebornPlayerController::GetNearbyDragonActions() const
{
	return GetPawn() && !IsControllingDragon() ? EnsureDragonActions(FindDragonNear(GetPawn())) : nullptr;
}

void AScalebornPlayerController::DragonHit(float Amount, float FromAngle)
{
	// Testing: hurt the nearest dragon (or the one being flown) from a direction around it (0 front, 90 right).
	APawn* Dragon = IsControllingDragon() ? GetPawn() : nullptr;
	if (!Dragon && GetPawn())
	{
		Dragon = FindDragonNear(GetPawn());
	}
	if (UScalebornDragonActionComponent* Actions = EnsureDragonActions(Dragon))
	{
		const FVector Dir = FRotator(0.f, Dragon->GetActorRotation().Yaw + FromAngle, 0.f).Vector();
		Actions->ApplyDragonDamage(Amount, Dragon->GetActorLocation() + Dir * 800.f);
	}
}

void AScalebornPlayerController::DragonAction(FName ClipId)
{
	// Testing: play any of the dragon's action clips by id (see UScalebornDragonActionComponent::Clips).
	APawn* Dragon = IsControllingDragon() ? GetPawn() : nullptr;
	if (!Dragon && GetPawn())
	{
		Dragon = FindDragonNear(GetPawn());
	}
	if (UScalebornDragonActionComponent* Actions = EnsureDragonActions(Dragon))
	{
		Actions->PlayAction(ClipId, 1.f, 5);
	}
}

void AScalebornPlayerController::FinishRideSwitch(APawn* NewPawn, ACharacter* DepartedDragon, bool bCompleted)
{
	bSwitchingRide = false;
	SetIgnoreMoveInput(false);
	if (bCompleted && IsValid(NewPawn))
	{
		if (auto* DragonActions = EnsureDragonActions(NewPawn)) DragonActions->OnRiderMounted();
		SetControlRotation(NewPawn->GetActorRotation());
		SwitchTo(NewPawn);
		if (ACharacter* RiderCharacter = Cast<ACharacter>(NewPawn); RiderCharacter && DepartedDragon)
		{
			UScalebornRiderAnimationComponent* Animation = GetRiderAnimation();
			const TOptional<FScalebornDismountMomentum> Momentum = Animation
				? Animation->ConsumeDismountMomentum() : TOptional<FScalebornDismountMomentum>();
			BeginAerialDismount(*RiderCharacter, *DepartedDragon, false, Momentum ? &Momentum.GetValue() : nullptr);
		}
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

bool AScalebornPlayerController::ShouldShowRiderReticle() const
{
	const UScalebornRiderActionComponent* Actions = GetRiderActions();
	return Actions && !Actions->IsDefeated() && (Actions->IsAimingBow() || Actions->IsAimingFirearm() || Actions->IsAimingTechnique());
}

UScalebornRiderActionComponent* AScalebornPlayerController::GetRiderActions() const
{
	return IsValid(Rider) ? Rider->FindComponentByClass<UScalebornRiderActionComponent>() : nullptr;
}

UScalebornRiderAnimationComponent* AScalebornPlayerController::GetRiderAnimation() const
{
	return IsValid(Rider) ? Rider->FindComponentByClass<UScalebornRiderAnimationComponent>() : nullptr;
}

void AScalebornPlayerController::OnRiderAttack()
{
	if (AScalebornHyperSite::IsPicking(*this)) return;
	if (UScalebornRiderActionComponent* Actions = GetRiderActions())
	{
		if (!IsWeaponWheelOpen()) Actions->Attack(false, GetRiderMovementInput());
	}
}

void AScalebornPlayerController::OnRiderKick()
{
	if (!IsControllingDragon())
	{
		if (UScalebornRiderActionComponent* Actions = GetRiderActions())
		{
			if (IsWeaponWheelOpen()) return;
			if ((IsInputKeyDown(EKeys::LeftAlt) || IsInputKeyDown(EKeys::Gamepad_LeftTrigger))
				&& Actions->TryAuthoredPairedAction(true)) return;
			Actions->Attack(true, GetRiderMovementInput());
		}
	}
}

void AScalebornPlayerController::OnRiderToggleBlades()
{
	if (UScalebornRiderActionComponent* Actions = GetRiderActions())
	{
		if (!Actions->ReloadFirearm()) Actions->ToggleBlades();
	}
}

void AScalebornPlayerController::OnRiderToggleAxe()
{
	if (UScalebornRiderActionComponent* Actions = GetRiderActions())
	{
		Actions->ToggleWeapon(EScalebornRiderWeapon::Axe);
	}
}

void AScalebornPlayerController::OnRiderTogglePolearm()
{
	if (UScalebornRiderActionComponent* Actions = GetRiderActions())
	{
		Actions->ToggleWeapon(EScalebornRiderWeapon::Polearm);
	}
}

void AScalebornPlayerController::OnRiderToggleBow()
{
	if (UScalebornRiderActionComponent* Actions = GetRiderActions())
	{
		Actions->ToggleWeapon(EScalebornRiderWeapon::Bow);
	}
}

FString AScalebornPlayerController::GetWeaponPackPrompt() const
{
	const UScalebornRiderActionComponent* Actions = GetRiderActions();
	if (!Actions)
	{
		return FString();
	}
	const FName Primary = GetQuickSwapSlot(0);
	const FName Secondary = GetQuickSwapSlot(1);
	const FName Next = Actions->GetCurrentLoadout() == Primary || Primary.IsNone() ? Secondary : Primary;
	const FString Ammo = Actions->GetFirearmAmmoPrompt();
	if (Actions->CanComboToQuickSwap(Next))
	{
		const FString Combo = GamepadButtonLabel(EKeys::Gamepad_LeftShoulder) + TEXT("  Quick-swap combo");
		return Ammo.IsEmpty() ? Combo : Ammo + TEXT("   ") + Combo;
	}
	if (!Ammo.IsEmpty()) return Ammo;
	const FString Mixamo = Actions->GetMixamoPrompt();
	return Mixamo.IsEmpty() ? Actions->GetWeaponPackPrompt() : Mixamo;
}

FString AScalebornPlayerController::GetTraversalPrompt() const
{
	const UScalebornRiderActionComponent* Actions = GetRiderActions();
	if (!Actions) return FString();
	const FString InteractButton = GamepadButtonLabel(EKeys::Gamepad_FaceButton_Top);
	if (IsControllingDragon()) return FString::Printf(TEXT("E / %s Dismount"), *InteractButton);
	if (Actions->IsSmokingCannabis() && FindDragonNear(GetPawn()))
		return FString::Printf(TEXT("E / %s Put away joint and mount"), *InteractButton);
	const FString Interaction = Actions->GetWorldInteractionPrompt();
	FString Prompt = Interaction.IsEmpty() ? Actions->GetTraversalPrompt() : Interaction;
	if (Prompt.IsEmpty() && Actions->CanUseFabEquipment())
	{
		if (FindDragonNear(GetPawn())) Prompt = TEXT("E / Y Mount");
		else if (GetWorld())
		{
			const double Now = GetWorld()->GetTimeSeconds();
			if (Now >= NextFishingPromptProbe)
			{
				NextFishingPromptProbe = Now + .30;
				bFishingPromptAvailable = Actions->CanStartFishing();
			}
			if (bFishingPromptAvailable) Prompt = TEXT("F / Y Fish");
		}
	}
	if (Actions->GetFishingPhase() == EScalebornFishingPhase::Bite) Prompt = TEXT("F / Y Reel in");
	Prompt.ReplaceInline(TEXT("E / Y"), *(TEXT("E / ") + InteractButton));
	Prompt.ReplaceInline(TEXT("F / Y"), *(TEXT("F / ") + InteractButton));
	Prompt.ReplaceInline(TEXT("Q / B"), *(TEXT("Q / ") + GamepadButtonLabel(EKeys::Gamepad_FaceButton_Right)));
	return Prompt;
}

void AScalebornPlayerController::OnRiderCycleWeaponModel()
{
	if (UScalebornRiderActionComponent* Actions = GetRiderActions())
	{
		Actions->CycleWeaponModel(IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift));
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
	if (TryAerialRoll())
	{
		return;
	}
	if (UScalebornRiderActionComponent* Actions = GetRiderActions())
	{
		if (Actions->StowCannabis()) return;
		const bool bKeyboard = WasInputKeyJustPressed(EKeys::Q);
		const bool bSideSkip = bKeyboard && (IsInputKeyDown(EKeys::LeftControl) || IsInputKeyDown(EKeys::RightControl));
		const bool bAcrobatics = bKeyboard && IsInputKeyDown(EKeys::LeftShift) && !bSideSkip;
		FVector2D Stick = GetRiderMovementInput();
		if (bAcrobatics || bSideSkip)
		{
			const FVector2D Keys(static_cast<int32>(IsInputKeyDown(EKeys::D)) - static_cast<int32>(IsInputKeyDown(EKeys::A)),
				static_cast<int32>(IsInputKeyDown(EKeys::W)) - static_cast<int32>(IsInputKeyDown(EKeys::S)));
			if (!Keys.IsNearlyZero())
			{
				Stick = Keys;
			}
		}
		Actions->EvadeOrCancel(Stick, bAcrobatics, bSideSkip);
	}
}

void AScalebornPlayerController::OnRiderDive()
{
	if (UScalebornRiderActionComponent* Actions = GetRiderActions(); Actions && !IsControllingDragon())
	{
		const ACharacter* RiderCharacter = Cast<ACharacter>(GetPawn());
		if (IsRiderAerialDismount() && RiderCharacter && WillLandWithin(*RiderCharacter, 0.22f))
		{
			return;
		}
		const bool bShield = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::Gamepad_LeftTrigger);
		Actions->UseTechnique(bShield ? EScalebornRiderTechnique::ShieldDive : EScalebornRiderTechnique::DiveAttack, true);
		if (Actions->IsDiveAttacking())
		{
			LandingRollUntil = -1.0;
		}
	}
}

void AScalebornPlayerController::OnRiderFish()
{
	if (UScalebornRiderActionComponent* Actions = GetRiderActions())
	{
		Actions->Fish();
	}
}

void AScalebornPlayerController::RespawnScarlett(ACharacter& Scarlett)
{
	if (Rider.Get() != &Scarlett) return;
	EndAerialDismount();
	if (UScalebornRiderActionComponent* Actions = GetRiderActions()) Actions->EndDefeat();
	const FVector Spawn = RiderSpawnTransform.GetLocation();
	if (!Scarlett.TeleportTo(Spawn, RiderSpawnTransform.Rotator(), false, false))
	{
		for (const FVector& Offset : {FVector(110, 0, 35), FVector(-110, 0, 35), FVector(0, 110, 35), FVector(0, -110, 35)})
		{
			if (Scarlett.TeleportTo(Spawn + Offset, RiderSpawnTransform.Rotator(), false, false)) break;
		}
	}
	if (GetPawn() != &Scarlett) Possess(&Scarlett);
	SetViewTarget(&Scarlett);
	SetControlRotation(RiderSpawnTransform.Rotator());
	Scarlett.GetCharacterMovement()->SetMovementMode(MOVE_Falling);
}
