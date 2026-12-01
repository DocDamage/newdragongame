#include "ScalebornPlayerController.h"

#include "CometforgeDialogueWidget.h"
#include "CoreGlobals.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/ConfigCacheIni.h"
#include "ScalebornFabGameplay.h"
#include "ScalebornFabWeaponWheel.h"
#include "ScalebornFlightAnimComponent.h"
#include "ScalebornHyperSite.h"
#include "ScalebornRiderActionComponent.h"
#include "ScalebornWorldMap.h"

namespace
{
	using EWheel = UScalebornFabWeaponWheel::EMode;
	constexpr double HoldTime = .30;
	const TCHAR* SettingsSection = TEXT("Scaleborn.Controller");
	const FKey Buttons[] = {
		EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Right,
		EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_FaceButton_Top,
		EKeys::Gamepad_LeftShoulder, EKeys::Gamepad_RightShoulder,
		EKeys::Gamepad_LeftTrigger, EKeys::Gamepad_RightTrigger,
		EKeys::Gamepad_LeftThumbstick, EKeys::Gamepad_RightThumbstick,
		EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right,
	};
}

FKey AScalebornPlayerController::GetBoundGamepadButton(FKey DefaultKey) const
{
	if (const FKey* Key = GamepadBindings.Find(DefaultKey)) return *Key;
	return DefaultKey;
}

void AScalebornPlayerController::LoadGamepadSettings()
{
	if (!GConfig || !IsLocalController()) return;
	GConfig->GetFloat(SettingsSection, TEXT("DeadZone"), GamepadDeadZone, GGameUserSettingsIni);
	GConfig->GetFloat(SettingsSection, TEXT("LookSensitivity"), GamepadLookSensitivity, GGameUserSettingsIni);
	GConfig->GetBool(SettingsSection, TEXT("InvertLook"), bInvertGamepadLook, GGameUserSettingsIni);
	GConfig->GetBool(SettingsSection, TEXT("PlayStationPrompts"), bPlayStationPrompts, GGameUserSettingsIni);
	GConfig->GetBool(SettingsSection, TEXT("ToggleAim"), bToggleGamepadAim, GGameUserSettingsIni);
	GConfig->GetBool(SettingsSection, TEXT("ToggleSprint"), bToggleGamepadSprint, GGameUserSettingsIni);
	GamepadDeadZone = FMath::Clamp(GamepadDeadZone, .05f, .45f);
	GamepadLookSensitivity = FMath::Clamp(GamepadLookSensitivity, .35f, 2.25f);
	for (const FKey& Action : Buttons)
	{
		FString Saved;
		if (!GConfig->GetString(SettingsSection, *Action.GetFName().ToString(), Saved, GGameUserSettingsIni)) continue;
		const FKey Key(*Saved);
		if (MakeArrayView(Buttons).Contains(Key)) GamepadBindings.Add(Action, Key);
	}
}

void AScalebornPlayerController::SaveGamepadSettings()
{
	if (!GConfig || !IsLocalController()) return;
	GConfig->SetFloat(SettingsSection, TEXT("DeadZone"), GamepadDeadZone, GGameUserSettingsIni);
	GConfig->SetFloat(SettingsSection, TEXT("LookSensitivity"), GamepadLookSensitivity, GGameUserSettingsIni);
	GConfig->SetBool(SettingsSection, TEXT("InvertLook"), bInvertGamepadLook, GGameUserSettingsIni);
	GConfig->SetBool(SettingsSection, TEXT("PlayStationPrompts"), bPlayStationPrompts, GGameUserSettingsIni);
	GConfig->SetBool(SettingsSection, TEXT("ToggleAim"), bToggleGamepadAim, GGameUserSettingsIni);
	GConfig->SetBool(SettingsSection, TEXT("ToggleSprint"), bToggleGamepadSprint, GGameUserSettingsIni);
	for (const FKey& Action : Buttons)
		GConfig->SetString(SettingsSection, *Action.GetFName().ToString(), *GetBoundGamepadButton(Action).GetFName().ToString(), GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
	ApplyContexts(IsControllingDragon() ? DragonContexts : RiderContexts);
	ResetGamepadHolds();
}

void AScalebornPlayerController::RebindGamepadButton(FKey Action, FKey Key)
{
	const auto Known = MakeArrayView(Buttons);
	if (!Known.Contains(Action) || !Known.Contains(Key)) return;
	const FKey Previously = GetBoundGamepadButton(Action);
	if (Key == Previously) return;
	for (const FKey& Other : Known)
	{
		if (GetBoundGamepadButton(Other) != Key) continue;
		GamepadBindings.Add(Other, Previously);
		break;
	}
	GamepadBindings.Add(Action, Key);
	SaveGamepadSettings();
}

FString AScalebornPlayerController::GamepadButtonLabel(FKey DefaultKey) const
{
	const FKey Key = GetBoundGamepadButton(DefaultKey);
	if (Key == EKeys::Gamepad_FaceButton_Bottom) return bPlayStationPrompts ? TEXT("Cross") : TEXT("A");
	if (Key == EKeys::Gamepad_FaceButton_Right) return bPlayStationPrompts ? TEXT("Circle") : TEXT("B");
	if (Key == EKeys::Gamepad_FaceButton_Left) return bPlayStationPrompts ? TEXT("Square") : TEXT("X");
	if (Key == EKeys::Gamepad_FaceButton_Top) return bPlayStationPrompts ? TEXT("Triangle") : TEXT("Y");
	if (Key == EKeys::Gamepad_LeftShoulder) return bPlayStationPrompts ? TEXT("L1") : TEXT("LB");
	if (Key == EKeys::Gamepad_RightShoulder) return bPlayStationPrompts ? TEXT("R1") : TEXT("RB");
	if (Key == EKeys::Gamepad_LeftTrigger) return bPlayStationPrompts ? TEXT("L2") : TEXT("LT");
	if (Key == EKeys::Gamepad_RightTrigger) return bPlayStationPrompts ? TEXT("R2") : TEXT("RT");
	return Key.GetDisplayName(false).ToString();
}

bool AScalebornPlayerController::IsGamepadGameplayAvailable() const
{
	return !IsPaused() && !PauseMenu && !bSwitchingRide && !IsRiderAnimationBrowserOpen()
		&& !UScalebornWorldMapLibrary::IsWorldMapOpen(this) && !AScalebornHyperSite::IsPicking(*this)
		&& !(ResidentDialogue && ResidentDialogue->IsInViewport());
}

bool AScalebornPlayerController::IsGamepadActionDown(FKey DefaultKey, bool bAllowSaddle) const
{
	const FKey Key = GetBoundGamepadButton(DefaultKey);
	return IsGamepadGameplayAvailable() && !IsWeaponWheelOpen() && (bAllowSaddle || !IsSaddleCombatActive())
		&& !HeldThroughMenu.Contains(Key) && IsInputKeyDown(Key);
}

bool AScalebornPlayerController::WasGamepadActionPressed(FKey DefaultKey, bool bAllowSaddle) const
{
	return IsGamepadActionDown(DefaultKey, bAllowSaddle) && WasInputKeyJustPressed(GetBoundGamepadButton(DefaultKey));
}

void AScalebornPlayerController::ResetGamepadHolds()
{
	if (auto* Actions = GetRiderActions())
	{
		if (bGamepadGuardHeld) Actions->SetGuarding(false);
		if (bGamepadHeavyHeld) Actions->UseTechnique(EScalebornRiderTechnique::HeavyAttack, false);
		if (bGamepadSprinting) Actions->SetSprinting(false);
		if (bGamepadCrouching) Actions->SetSneaking(false);
	}
	if (bGamepadJumpHeld)
	{
		if (auto* ControlledCharacter = Cast<ACharacter>(GetPawn())) ControlledCharacter->StopJumping();
	}
	bGamepadJumpHeld = bGamepadGuardHeld = bGamepadHeavyHeld = bGamepadSprinting = bGamepadCrouching = false;
	bGamepadCrawlTriggered = false;
	bGamepadAimToggled = false;
	SwapPressed.Reset();
	TechniquePressed.Reset();
	RecallPressed.Reset();
	CrouchPressed.Reset();
	ReloadPressed.Reset();
}

void AScalebornPlayerController::RecenterGamepadCamera()
{
	if (const APawn* ControlledPawn = GetPawn())
	{
		const double Pitch = GetControlRotation().Pitch;
		SetControlRotation(FRotator(Pitch, ControlledPawn->GetActorRotation().Yaw, 0.0));
	}
}

UScalebornFabWeaponWheel* AScalebornPlayerController::EnsureGamepadWheel(APawn& ControlledPawn)
{
	if (auto* Existing = ControlledPawn.FindComponentByClass<UScalebornFabWeaponWheel>()) return Existing;
	auto* Wheel = NewObject<UScalebornFabWeaponWheel>(&ControlledPawn, TEXT("ScalebornWeaponWheel"));
	ControlledPawn.AddInstanceComponent(Wheel);
	Wheel->RegisterComponent();
	return Wheel;
}

void AScalebornPlayerController::TickGamepad(float DeltaTime)
{
	auto* ControlledCharacter = Cast<ACharacter>(GetPawn());
	if (!IsLocalController() || !ControlledCharacter) return;
	const bool bPicking = AScalebornHyperSite::IsPicking(*this);
	if (bPicking)
	{
		const FVector2D Stick(GetInputAnalogKeyState(EKeys::Gamepad_RightX), GetInputAnalogKeyState(EKeys::Gamepad_RightY));
		if (Stick.SizeSquared() > FMath::Square(GamepadDeadZone))
			SimulateMouseMotion(Stick * FMath::Min(double(DeltaTime), .05) * 150.0);
	}
	const bool bTurning = bPicking && (IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom) || IsInputKeyDown(EKeys::Gamepad_RightTrigger));
	if (bLockGamepadTurnHeld != bTurning)
	{
		bLockGamepadTurnHeld = bTurning;
		SimulateKey(EKeys::LeftMouseButton.GetFName(), bTurning);
	}
	if (!IsGamepadGameplayAvailable())
	{
		for (const FKey& Key : Buttons)
		{
			if (IsInputKeyDown(Key)) HeldThroughMenu.Add(Key);
		}
		if (auto* Wheel = ControlledCharacter->FindComponentByClass<UScalebornFabWeaponWheel>()) Wheel->CloseWheel(false);
		PendingDragonControls.Reset();
		ResetGamepadHolds();
		return;
	}
	for (auto It = HeldThroughMenu.CreateIterator(); It; ++It)
	{
		if (!IsInputKeyDown(*It)) It.RemoveCurrent();
	}
	const bool bDragon = IsControllingDragon();
	const auto Pressed = [this](FKey Key) { return WasGamepadActionPressed(Key, true); };
	const auto Down = [this](FKey Key) { return IsGamepadActionDown(Key, true); };
	const auto Released = [this](FKey Key) { return WasInputKeyJustReleased(GetBoundGamepadButton(Key)); };
	const double Now = GetWorld()->GetRealTimeSeconds();
	const auto OpenWheel = [this, ControlledCharacter](EWheel Mode)
	{
		auto* Wheel = EnsureGamepadWheel(*ControlledCharacter);
		Wheel->OpenMode(Mode);
		bGamepadWheelWasOpen = Wheel->IsWheelOpen();
	};
	if (auto* Wheel = ControlledCharacter->FindComponentByClass<UScalebornFabWeaponWheel>(); Wheel && Wheel->IsWheelOpen())
	{
		bGamepadWheelWasOpen = true;
		const FVector2D Stick(GetInputAnalogKeyState(EKeys::Gamepad_RightX), GetInputAnalogKeyState(EKeys::Gamepad_RightY));
		if (Stick.SizeSquared() > FMath::Square(.2)) Wheel->SetAim(Stick.GetClampedToMaxSize(1.0));
		if (WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right)) Wheel->CloseWheel(false);
		else if (WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom)
			|| (SwapPressed && Released(EKeys::Gamepad_LeftShoulder))
			|| (TechniquePressed && Released(EKeys::Gamepad_DPad_Up))
			|| (RecallPressed && Released(EKeys::Gamepad_DPad_Down)))
		{
			Wheel->CloseWheel(true);
		}
		if (!Wheel->IsWheelOpen()) ResetGamepadHolds();
		return;
	}
	if (bGamepadWheelWasOpen)
	{
		bGamepadWheelWasOpen = false;
		ResetGamepadHolds();
		return;
	}
	if (WasInputKeyJustPressed(EKeys::Gamepad_Special_Left) || WasInputKeyJustPressed(EKeys::Gamepad_Special_Right)) return;

	auto* Actions = GetRiderActions();
	auto* Movement = ControlledCharacter->GetCharacterMovement();
	if (Pressed(EKeys::Gamepad_FaceButton_Top))
	{
		if (!bDragon && Actions && !IsRiderAerialDismount()
			&& (Actions->GetFishingPhase() != EScalebornFishingPhase::Idle
				|| (Actions->GetWorldInteractionPrompt().IsEmpty() && !FindDragonNear(ControlledCharacter) && Actions->CanStartFishing())))
		{
			OnRiderFish();
		}
		else ToggleDragon();
		if (bSwitchingRide || !IsGamepadGameplayAvailable()) return;
	}
	if (Released(EKeys::Gamepad_FaceButton_Top)) CancelFabInteraction();
	if (Pressed(EKeys::Gamepad_RightThumbstick))
	{
		if (!bDragon && FabGameplay)
		{
			const bool bWasLocked = FabGameplay->GetLockedTarget() != nullptr;
			FabGameplay->ToggleLock();
			if (!bWasLocked && !FabGameplay->GetLockedTarget()) RecenterGamepadCamera();
		}
		else RecenterGamepadCamera();
	}
	if (Pressed(EKeys::Gamepad_FaceButton_Bottom))
	{
		if (bDragon)
		{
			if (!Movement->IsFlying()) TakeOff();
		}
		else if (!Movement->IsSwimming() && !(Actions && Actions->TryTraversalJump()) && !TryAerialFlip()
			&& !(Actions && Actions->TryTraversal()))
		{
			ControlledCharacter->Jump();
			bGamepadJumpHeld = true;
		}
	}
	if (bGamepadJumpHeld && !Down(EKeys::Gamepad_FaceButton_Bottom))
	{
		ControlledCharacter->StopJumping();
		bGamepadJumpHeld = false;
	}

	if (bDragon)
	{
		if (Pressed(EKeys::Gamepad_DPad_Right))
		{
			if (bSaddleCombat && Actions) Actions->SetGuarding(false);
			bGamepadGuardHeld = false;
			bSaddleCombat = !bSaddleCombat;
		}
		if (Pressed(EKeys::Gamepad_DPad_Up)) OpenWheel(EWheel::Aerobatics);
		if (Pressed(EKeys::Gamepad_DPad_Down)) OpenWheel(EWheel::DragonActions);
		if (Pressed(EKeys::Gamepad_DPad_Left))
		{
			if (Movement->IsFlying()) UseWheelAction(static_cast<uint8>(EWheel::Aerobatics), FavoriteAerobatic);
			else if (Movement->IsMovingOnGround()) bDragonStalking = !bDragonStalking;
		}
		if (!IsWeaponWheelOpen())
		{
			// The controller and the dragon component can tick in either order.
			const uint64 LastInputFrame = GFrameCounter + 1;
			if (Pressed(EKeys::Gamepad_LeftThumbstick)) PendingDragonControls.Add(EKeys::LeftShift, LastInputFrame);
			if (!bSaddleCombat)
			{
				const auto Queue = [&](FKey Button, FKey Command)
				{
					if (Pressed(Button)) PendingDragonControls.Add(Command, LastInputFrame);
				};
				if (Movement->IsSwimming())
				{
					Queue(EKeys::Gamepad_FaceButton_Left, EKeys::Z);
				}
				else
				{
					Queue(EKeys::Gamepad_RightTrigger, EKeys::Z);
					Queue(EKeys::Gamepad_RightShoulder, EKeys::G);
					Queue(EKeys::Gamepad_LeftTrigger, EKeys::I);
					Queue(EKeys::Gamepad_LeftShoulder, EKeys::O);
					if (Movement->IsFlying() && Pressed(EKeys::Gamepad_FaceButton_Left))
					{
						if (auto* Flight = ControlledCharacter->FindComponentByClass<UScalebornFlightAnimComponent>()) Flight->ToggleTalons();
					}
					else if (Movement->IsMovingOnGround()) Queue(EKeys::Gamepad_FaceButton_Left, EKeys::J);
				}
			}
		}
		if (IsWeaponWheelOpen() || !bSaddleCombat || !Actions) return;
		if (Pressed(EKeys::Gamepad_FaceButton_Left) && Actions->HasFirearm()) ReloadPressed = Now;
		if (ReloadPressed && (!Down(EKeys::Gamepad_FaceButton_Left) || Now - *ReloadPressed >= HoldTime))
		{
			if (Down(EKeys::Gamepad_FaceButton_Left)) Actions->ReloadFirearm();
			ReloadPressed.Reset();
		}
	}
	else if (Actions)
	{
		bool bHandledBuild = false;
		if (Actions->CanUseFabEquipment())
		{
			if (auto* Site = AScalebornHyperSite::FindNearby(*ControlledCharacter); Site && Site->IsBuildingSite())
			{
				if (Pressed(EKeys::Gamepad_DPad_Left)) bHandledBuild = Site->UseBuildingShortcut(true);
				if (Pressed(EKeys::Gamepad_DPad_Right)) bHandledBuild |= Site->UseBuildingShortcut(false);
			}
		}
		if (Movement->IsSwimming())
		{
			const int32 Vertical = int32(Down(EKeys::Gamepad_FaceButton_Bottom)) - int32(Down(EKeys::Gamepad_FaceButton_Right));
			if (Vertical != 0) ControlledCharacter->AddMovementInput(FVector::UpVector, Vertical);
		}
		else if (Pressed(EKeys::Gamepad_FaceButton_Right) && !Actions->StowCannabis() && !Actions->TryTraversalDrop())
		{
			OnRiderEvade();
		}
		const bool bSprint = bToggleGamepadSprint
			? bGamepadSprinting != Pressed(EKeys::Gamepad_LeftThumbstick) : Down(EKeys::Gamepad_LeftThumbstick);
		if (bGamepadSprinting != bSprint) Actions->SetSprinting(bGamepadSprinting = bSprint);
		if (!bHandledBuild && Pressed(EKeys::Gamepad_DPad_Left))
		{
			CrouchPressed = Now;
			bGamepadCrawlTriggered = false;
		}
		if (CrouchPressed && Down(EKeys::Gamepad_DPad_Left) && !bGamepadCrawlTriggered && Now - *CrouchPressed >= HoldTime)
		{
			bGamepadCrawlTriggered = true;
			bGamepadCrouching = false;
			Actions->SetSneaking(false);
			Actions->ToggleCrawl();
		}
		if (CrouchPressed && Released(EKeys::Gamepad_DPad_Left))
		{
			CrouchPressed.Reset();
			if (!bGamepadCrawlTriggered)
			{
				if (Actions->IsCrawling()) Actions->ToggleCrawl();
				else
				{
					bGamepadCrouching = !bGamepadCrouching;
					Actions->SetSneaking(bGamepadCrouching);
				}
			}
		}
		if (Pressed(EKeys::Gamepad_DPad_Up))
		{
			TechniquePressed = Now;
			OpenWheel(EWheel::Techniques);
		}
		if (Pressed(EKeys::Gamepad_DPad_Down)) RecallPressed = Now;
		if (RecallPressed && Down(EKeys::Gamepad_DPad_Down) && Now - *RecallPressed >= HoldTime) OpenWheel(EWheel::Commands);
		if (RecallPressed && Released(EKeys::Gamepad_DPad_Down))
		{
			RecallPressed.Reset();
			Actions->UseTechnique(EScalebornRiderTechnique::Recall, true);
		}
		if (!bHandledBuild && Pressed(EKeys::Gamepad_DPad_Right)) UseWheelAction(static_cast<uint8>(EWheel::Techniques), PinnedTechnique);
		if (Pressed(EKeys::Gamepad_FaceButton_Left))
		{
			if (Actions->HasFirearm()) ReloadPressed = Now;
			else OnRiderKick();
		}
		if (ReloadPressed && (!Down(EKeys::Gamepad_FaceButton_Left) || Now - *ReloadPressed >= HoldTime))
		{
			if (Down(EKeys::Gamepad_FaceButton_Left)) Actions->ReloadFirearm();
			else UseWheelAction(static_cast<uint8>(EWheel::Techniques), PinnedTechnique);
			ReloadPressed.Reset();
		}
	}
	if (!Actions || IsWeaponWheelOpen() || !IsGamepadGameplayAvailable()) return;

	if (Pressed(EKeys::Gamepad_LeftShoulder)) SwapPressed = Now;
	if (SwapPressed && Down(EKeys::Gamepad_LeftShoulder) && Now - *SwapPressed >= HoldTime) OpenWheel(EWheel::Weapons);
	if (SwapPressed && Released(EKeys::Gamepad_LeftShoulder))
	{
		SwapPressed.Reset();
		Actions->QuickSwapLoadout(GetQuickSwapSlot(0), GetQuickSwapSlot(1));
	}
	if (IsWeaponWheelOpen()) return;
	if (Pressed(EKeys::Gamepad_RightTrigger)) OnRiderAttack();
	if (bToggleGamepadAim && Pressed(EKeys::Gamepad_LeftTrigger)) bGamepadAimToggled = !bGamepadAimToggled;
	const bool bGuard = bToggleGamepadAim ? bGamepadAimToggled : Down(EKeys::Gamepad_LeftTrigger);
	if (bGamepadGuardHeld != bGuard) Actions->SetGuarding(bGamepadGuardHeld = bGuard);
	const bool bHeavy = !bDragon && Down(EKeys::Gamepad_RightShoulder);
	if (bGamepadHeavyHeld != bHeavy) Actions->UseTechnique(EScalebornRiderTechnique::HeavyAttack, bGamepadHeavyHeld = bHeavy);
}

bool AScalebornPlayerController::ConsumeDragonControl(FKey Key) const
{
	uint64 LastInputFrame;
	return PendingDragonControls.RemoveAndCopyValue(Key, LastInputFrame) && GFrameCounter <= LastInputFrame
		&& IsGamepadGameplayAvailable() && !IsWeaponWheelOpen();
}

bool AScalebornPlayerController::UseWheelAction(uint8 InMode, FName Action)
{
	const EWheel Mode = static_cast<EWheel>(InMode);
	if (Mode == EWheel::Aerobatics)
	{
		static const TMap<FName, EScalebornTrick> Tricks = {
			{TEXT("Loop"), EScalebornTrick::Loop}, {TEXT("AileronRoll"), EScalebornTrick::AileronRoll},
			{TEXT("BarrelRoll"), EScalebornTrick::BarrelRoll}, {TEXT("Immelmann"), EScalebornTrick::Immelmann},
			{TEXT("SplitS"), EScalebornTrick::SplitS}, {TEXT("Hammerhead"), EScalebornTrick::Hammerhead}
		};
		const auto* Trick = Tricks.Find(Action);
		APawn* ControlledPawn = GetPawn();
		auto* Flight = ControlledPawn ? ControlledPawn->FindComponentByClass<UScalebornFlightAnimComponent>() : nullptr;
		if (!Trick || !Flight || !Flight->TryTrick(*Trick)) return false;
		FavoriteAerobatic = Action;
		return true;
	}
	if (Mode == EWheel::DragonActions)
	{
		static const TMap<FName, FKey> Commands = {
			{TEXT("Roar"), EKeys::Y}, {TEXT("Fireball"), EKeys::N}, {TEXT("Stomp"), EKeys::LeftBracket},
			{TEXT("Tail"), EKeys::K}, {TEXT("Wing"), EKeys::RightBracket}, {TEXT("Pounce"), EKeys::P},
			{TEXT("Nuzzle"), EKeys::Period}, {TEXT("Sleep"), EKeys::M}
		};
		if (const auto* Key = Commands.Find(Action))
		{
			PendingDragonControls.Add(*Key, GFrameCounter + 1);
			return true;
		}
		return false;
	}
	auto* Actions = GetRiderActions();
	if (!Actions || IsControllingDragon()) return false;
	if (Action == TEXT("Rope"))
	{
		PinnedTechnique = Action;
		ToggleDynamicRope();
		return true;
	}
	using ETechnique = EScalebornRiderTechnique;
	static const TMap<FName, ETechnique> Techniques = {
		{TEXT("Grapple"), ETechnique::Grapple}, {TEXT("GroundCast"), ETechnique::GroundCast},
		{TEXT("HoverCast"), ETechnique::HoverCast}, {TEXT("SwordThrow"), ETechnique::SwordThrow},
		{TEXT("Portal"), ETechnique::Portal}, {TEXT("Shadowstrike"), ETechnique::Shadowstrike},
		{TEXT("Ward"), ETechnique::Ward}, {TEXT("Recall"), ETechnique::Recall},
		{TEXT("QuietSignal"), ETechnique::QuietSignal}, {TEXT("Wait"), ETechnique::Wait},
		{TEXT("Meditate"), ETechnique::Meditate}, {TEXT("Salute"), ETechnique::Salute},
		{TEXT("Celebrate"), ETechnique::Celebrate}, {TEXT("CrewGesture"), ETechnique::CrewGesture},
		{TEXT("Camp"), ETechnique::Camp}
	};
	const auto* Technique = Techniques.Find(Action);
	if (!Technique) return false;
	if (Mode == EWheel::Techniques) PinnedTechnique = Action;
	Actions->UseTechnique(*Technique, true);
	Actions->UseTechnique(*Technique, false);
	return true;
}
