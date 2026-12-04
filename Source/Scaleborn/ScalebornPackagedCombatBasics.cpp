#include "CoreMinimal.h"

#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS

#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProperties.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ScalebornArrow.h"
#include "ScalebornPlayerController.h"
#include "ScalebornPracticeTarget.h"
#include "ScalebornRiderActionComponent.h"
#include "ScalebornRiderAnimationComponent.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace ScalebornPackagedCombatBasics
{
	static bool IsAllowedPackagedProfile(UWorld* World, FString& OutPlanDir, FString& OutSlot)
	{
		FString Root, FixtureRoot;
		const TCHAR* Cmd = FCommandLine::Get();
		if (!World || World->WorldType != EWorldType::Game || !FPlatformProperties::RequiresCookedData()
			|| FParse::Param(Cmd, TEXT("nullrhi"))
			|| !FParse::Value(Cmd, TEXT("UserDir="), Root)
			|| !FParse::Value(Cmd, TEXT("ScalebornFixtureRoot="), FixtureRoot)
			|| !FParse::Value(Cmd, TEXT("ScalebornFixtureSlot="), OutSlot))
		{
			return false;
		}
		const FString Prefix(TEXT("PackagedCombat"));
		if (!OutSlot.StartsWith(Prefix) || OutSlot.Len() != Prefix.Len() + 8) return false;
		for (TCHAR C : OutSlot.Right(8)) if (!FChar::IsHexDigit(C)) return false;
		if (Root.Len() < 3 || !FChar::IsAlpha(Root[0]) || Root[1] != TEXT(':') || (Root[2] != TEXT('/') && Root[2] != TEXT('\\')))
		{
			return false;
		}
		Root = FPaths::ConvertRelativePathToFull(Root);
		FixtureRoot = FPaths::ConvertRelativePathToFull(FixtureRoot);
		FString Saved = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
		FPaths::NormalizeDirectoryName(Root);
		FPaths::NormalizeDirectoryName(FixtureRoot);
		FPaths::NormalizeDirectoryName(Saved);
		if (!FPaths::IsSamePath(Root, FixtureRoot)
			|| !FPaths::IsSamePath(FPaths::GetPath(Root), TEXT("F:/ScalebornWork/Temp"))
			|| FPaths::GetCleanFilename(Root) != (TEXT("ScalebornPackagedCombatVerification-") + OutSlot.Right(8))
			|| !FPaths::IsSamePath(Saved, Root / TEXT("Saved")))
		{
			return false;
		}
		OutPlanDir = Saved / TEXT("PlanVerification");
		return true;
	}

	static double WrapAngleDeg(double D)
	{
		double R = FMath::Fmod(D + 180.0, 360.0);
		if (R < 0.0) R += 360.0;
		return R - 180.0;
	}

	struct FPackagedCombatBasicsDriver : public TSharedFromThis<FPackagedCombatBasicsDriver>
	{
		enum class EState
		{
			WaitReady,
			StageRider,
			MeleeEquip,
			MeleeSwing,
			MeleeWaitHit,
			MeleeStow,
			MountDragon,
			MountWait,
			BowEquip,
			BowAimHold,
			BowFire,
			BowWaitHit,
			BowStow,
			PistolSwap,
			PistolEquip,
			PistolAim,
			PistolFire,
			PistolWaitHit,
			PistolStow,
			DismountWait,
			Finished
		};

		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<AScalebornPlayerController> PC;
		TWeakObjectPtr<ACharacter> Rider;
		TWeakObjectPtr<ACharacter> Dragon;
		TWeakObjectPtr<UScalebornRiderActionComponent> Actions;
		TWeakObjectPtr<UScalebornRiderAnimationComponent> Anim;
		TWeakObjectPtr<AStaticMeshActor> Deck;
		TWeakObjectPtr<AScalebornPracticeTarget> Target;
		TSet<TWeakObjectPtr<AScalebornArrow>> BeforeArrows;

		FString PlanDir;
		FString Slot;
		FVector DeckOrigin = FVector(4500.0, 0.0, 6300.0);
		EState State = EState::WaitReady;
		double StartedAt = 0.0;
		double StateStartedAt = 0.0;
		int32 StateTicks = 0;

		bool bHeldRmb = false;
		bool bHeldLmb = false;
		FKey HeldTap;
		int32 TapFrames = 0;
		float HealthBefore = 100.f;
		int32 PistolRoundsBefore = 0;
		int32 PistolRoundsAfter = 0;
		FString MeleeClip;
		FString PistolClip;
		FString BowDrawClip;
		FString BowReleaseClip;

		TSharedPtr<FJsonObject> MeleeJson;
		TSharedPtr<FJsonObject> BowJson;
		TSharedPtr<FJsonObject> PistolJson;
		TSharedPtr<FJsonObject> DismountJson;

		void ReleaseHeldKeys()
		{
			if (!PC.IsValid()) return;
			if (TapFrames > 0) PC->SimulateKey(HeldTap.GetFName(), false);
			TapFrames = 0;
			if (bHeldLmb) { PC->SimulateKey(EKeys::LeftMouseButton.GetFName(), false); bHeldLmb = false; }
			if (bHeldRmb) { PC->SimulateKey(EKeys::RightMouseButton.GetFName(), false); bHeldRmb = false; }
		}

		void DestroyTarget()
		{
			if (Target.IsValid())
			{
				Target->Destroy();
				Target.Reset();
			}
		}

		void SetState(EState Next, double Now)
		{
			State = Next;
			StateStartedAt = Now;
			StateTicks = 0;
		}

		void TapKey(const FKey& Key)
		{
			HeldTap = Key;
			TapFrames = Key.IsGamepadKey() ? 5 : 2;
			PC->SimulateKey(Key.GetFName(), true);
		}

		void MouseAimAt(const AActor* AimTarget)
		{
			if (!PC.IsValid() || !PC->PlayerCameraManager || !AimTarget) return;
			const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
			const FVector GoalPos = AimTarget->GetComponentsBoundingBox(true).GetCenter();
			const FRotator Goal = (GoalPos - Eye).Rotation();
			const FRotator Cur = PC->GetControlRotation();
			const double YawErr = WrapAngleDeg(Goal.Yaw - Cur.Yaw);
			const double PitchErr = WrapAngleDeg(Goal.Pitch - Cur.Pitch);
			const double Dx = FMath::Clamp(YawErr / 0.175, -84.0, 84.0);
			const double Dy = FMath::Clamp(PitchErr / 0.175, -48.0, 48.0);
			PC->SimulateMouseMotion(FVector2D(Dx, Dy));
		}

		AScalebornPracticeTarget* SpawnTarget(const FVector& Loc)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			return World->SpawnActor<AScalebornPracticeTarget>(AScalebornPracticeTarget::StaticClass(), Loc, FRotator::ZeroRotator, Params);
		}

		bool Finish(bool bPassed, const FString& Message)
		{
			ReleaseHeldKeys();
			DestroyTarget();
			if (Deck.IsValid()) { Deck->Destroy(); Deck.Reset(); }

			IFileManager::Get().MakeDirectory(*PlanDir, true);
			const auto Cases = MakeShared<FJsonObject>();
			if (MeleeJson.IsValid()) Cases->SetObjectField(TEXT("on_foot_melee"), MeleeJson.ToSharedRef());
			if (BowJson.IsValid()) Cases->SetObjectField(TEXT("mounted_bow_release"), BowJson.ToSharedRef());
			if (PistolJson.IsValid()) Cases->SetObjectField(TEXT("saddle_pistol"), PistolJson.ToSharedRef());

			const auto Root = MakeShared<FJsonObject>();
			Root->SetStringField(TEXT("slot"), Slot);
			Root->SetBoolField(TEXT("passed"), bPassed);
			Root->SetStringField(TEXT("message"), Message);
			Root->SetObjectField(TEXT("cases"), Cases);
			if (DismountJson.IsValid()) Root->SetObjectField(TEXT("dismount"), DismountJson.ToSharedRef());

			FString Out;
			const auto Writer = TJsonWriterFactory<>::Create(&Out);
			FJsonSerializer::Serialize(Root, Writer);
			FFileHelper::SaveStringToFile(Out, *(PlanDir / TEXT("packaged_combat_basics.json")));

			State = EState::Finished;
			FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
			return false;
		}

		bool Tick()
		{
			const double Now = FPlatformTime::Seconds();
			if (Now - StartedAt > 120.0) return Finish(false, TEXT("Timed out after 120s"));
			if (!World.IsValid() && GEngine && GEngine->GameViewport) World = GEngine->GameViewport->GetWorld();
			if (!World.IsValid() || !World->HasBegunPlay()) return true;

			if (State == EState::WaitReady)
			{
				PC = Cast<AScalebornPlayerController>(World->GetFirstPlayerController());
				Rider = PC.IsValid() ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
				Actions = Rider.IsValid() ? Rider->FindComponentByClass<UScalebornRiderActionComponent>() : nullptr;
				Anim = Rider.IsValid() ? Rider->FindComponentByClass<UScalebornRiderAnimationComponent>() : nullptr;
				for (TActorIterator<ACharacter> It(World.Get()); It; ++It)
				{
					if (It->ActorHasTag(TEXT("ScalebornDragon"))) { Dragon = *It; break; }
				}
				if (!PC.IsValid() || !Rider.IsValid() || !Dragon.IsValid() || !Actions.IsValid() || !Anim.IsValid() || !PC->CanLoadProgress() || World->GetTimeSeconds() < 3.0)
				{
					return true;
				}
				UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
				FActorSpawnParameters Params;
				Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				Deck = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FVector(4500.0, 0.0, 6200.0), FRotator::ZeroRotator, Params);
				if (!Deck.IsValid() || !Cube) return Finish(false, TEXT("Failed to spawn staging deck"));
				Deck->SetMobility(EComponentMobility::Movable);
				Deck->GetStaticMeshComponent()->SetStaticMesh(Cube);
				Deck->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
				Deck->SetActorScale3D(FVector(48.0, 48.0, 1.0));
				Deck->SetMobility(EComponentMobility::Static);

				Rider->GetCharacterMovement()->StopMovementImmediately();
				Rider->SetActorLocationAndRotation(DeckOrigin, FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
				PC->SetControlRotation(FRotator::ZeroRotator);
				Rider->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
				SetState(EState::StageRider, Now);
				return true;
			}

			if (!PC.IsValid() || !Rider.IsValid() || !Actions.IsValid() || !Anim.IsValid() || !Dragon.IsValid())
				return Finish(false, TEXT("Combat fixture lost a gameplay actor"));
			if (TapFrames > 0 && --TapFrames == 0) PC->SimulateKey(HeldTap.GetFName(), false);

			switch (State)
			{
			case EState::StageRider:
				if (!Rider->GetCharacterMovement()->IsMovingOnGround()) return true;
				if (++StateTicks < 20) return true;
				Target = SpawnTarget(Rider->GetActorLocation() + FVector(130.0, 0.0, -87.0));
				if (!Target.IsValid()) return Finish(false, TEXT("Failed to spawn melee target"));
				HealthBefore = Target->Health;
				TapKey(EKeys::Equals);
				SetState(EState::MeleeEquip, Now);
				return true;

			case EState::MeleeEquip:
				if (Actions->GetEquippedWeapon() != EScalebornRiderWeapon::GreatSword)
				{
					if (Now - StateStartedAt > 8.0) return Finish(false, TEXT("GreatSword did not equip"));
					return true;
				}
				if (++StateTicks < 60) return true;
				TapKey(EKeys::LeftMouseButton);
				SetState(EState::MeleeSwing, Now);
				return true;

			case EState::MeleeSwing:
				SetState(EState::MeleeWaitHit, Now);
				return true;

			case EState::MeleeWaitHit:
				if (Anim->GetActiveRiderAnimation().ToString().Contains(TEXT("Great_Sword_Attack"))) MeleeClip = Anim->GetActiveRiderAnimation().ToString();
				if (Target->Hits < 1)
				{
					if (Now - StateStartedAt > 6.0) return Finish(false, TEXT("Melee did not hit target"));
					return true;
				}
				if (++StateTicks < 40) return true;
				if (Target->Hits != 1 || Target->Health >= HealthBefore || MeleeClip.IsEmpty()
					|| Target->LastDamageInstigator.Get() != PC.Get() || Target->LastDamageCauser.Get() != Rider.Get())
					return Finish(false, TEXT("Unexpected melee clip, damage, or attribution"));
				MeleeJson = MakeShared<FJsonObject>();
				MeleeJson->SetStringField(TEXT("attack_clip"), MeleeClip);
				MeleeJson->SetBoolField(TEXT("instigator_is_pc"), true);
				MeleeJson->SetBoolField(TEXT("causer_is_rider"), true);
				MeleeJson->SetNumberField(TEXT("target_hits"), Target->Hits);
				MeleeJson->SetNumberField(TEXT("health_before"), HealthBefore);
				MeleeJson->SetNumberField(TEXT("health_after"), Target->Health);
				MeleeJson->SetNumberField(TEXT("health_delta"), HealthBefore - Target->Health);
				DestroyTarget();
				TapKey(EKeys::Equals);
				SetState(EState::MeleeStow, Now);
				return true;

			case EState::MeleeStow:
				if (Actions->GetEquippedWeapon() != EScalebornRiderWeapon::None)
				{
					if (Now - StateStartedAt > 8.0) return Finish(false, TEXT("GreatSword did not stow"));
					return true;
				}
				if (++StateTicks < 30) return true;
				{
					const float DHalf = Dragon->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
					Dragon->GetCharacterMovement()->StopMovementImmediately();
					Dragon->SetActorLocationAndRotation(DeckOrigin + FVector(0.0, 0.0, DHalf - 76.0), FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
					Dragon->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
					const FVector MountFrom = DeckOrigin + FVector(60., 420., 0.);
					const FRotator TowardDragon = (Dragon->GetActorLocation() - MountFrom).GetSafeNormal2D().Rotation();
					Rider->GetCharacterMovement()->StopMovementImmediately();
					Rider->SetActorLocationAndRotation(MountFrom, TowardDragon, false, nullptr, ETeleportType::TeleportPhysics);
					Rider->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
				}
				SetState(EState::MountDragon, Now);
				return true;

			case EState::MountDragon:
				if (!Dragon->GetCharacterMovement()->IsMovingOnGround() || !Rider->GetCharacterMovement()->IsMovingOnGround()) return true;
				TapKey(EKeys::E);
				SetState(EState::MountWait, Now);
				return true;

			case EState::MountWait:
				if (!PC->IsControllingDragon() || !Anim->IsSeated() || Anim->IsRideTransitionActive())
				{
					if (Now - StateStartedAt > 15.0) return Finish(false, TEXT("Mount did not settle"));
					return true;
				}
				if (++StateTicks < 25) return true;
				Target = SpawnTarget(FVector(Dragon->GetActorLocation().X + 420.0, Dragon->GetActorLocation().Y, Rider->GetActorLocation().Z - 40.0));
				if (!Target.IsValid()) return Finish(false, TEXT("Failed to spawn bow target"));
				HealthBefore = Target->Health;
				TapKey(EKeys::Three);
				SetState(EState::BowEquip, Now);
				return true;

			case EState::BowEquip:
				if (Actions->GetEquippedWeapon() != EScalebornRiderWeapon::Bow || Anim->GetActiveRiderAnimation() != TEXT("Fab/MountedBow/Held"))
				{
					if (Now - StateStartedAt > 10.0) return Finish(false, TEXT("Mounted bow did not reach Held"));
					return true;
				}
				PC->SimulateKey(EKeys::RightMouseButton.GetFName(), true); bHeldRmb = true;
				SetState(EState::BowAimHold, Now);
				return true;

			case EState::BowAimHold:
				if (!PC->IsRiderAimingBow())
				{
					if (Now - StateStartedAt > 8.0) return Finish(false, TEXT("Mounted bow aim did not engage"));
					return true;
				}
				MouseAimAt(Target.Get());
				if (++StateTicks < 20) return true;
				BeforeArrows.Reset();
				for (TActorIterator<AScalebornArrow> It(World.Get()); It; ++It) BeforeArrows.Add(*It);
				BowDrawClip = Anim->GetActiveRiderAnimation().ToString();
				PC->SimulateKey(EKeys::LeftMouseButton.GetFName(), true); bHeldLmb = true;
				SetState(EState::BowFire, Now);
				return true;

			case EState::BowFire:
				if (++StateTicks < 2) return true;
				PC->SimulateKey(EKeys::LeftMouseButton.GetFName(), false); bHeldLmb = false;
				SetState(EState::BowWaitHit, Now);
				return true;

			case EState::BowWaitHit:
			{
				const FString ClipNow = Anim->GetActiveRiderAnimation().ToString();
				if (BowReleaseClip.IsEmpty() && ClipNow.Contains(TEXT("Fab/MountedBow/Release"))) BowReleaseClip = ClipNow;
				if (Target->Hits < 1 || BowReleaseClip.IsEmpty())
				{
					if (Now - StateStartedAt > 8.0) return Finish(false, TEXT("Mounted bow release/hit timed out"));
					return true;
				}
				if (++StateTicks < 20) return true;
				TArray<AScalebornArrow*> NewArrows;
				for (TActorIterator<AScalebornArrow> It(World.Get()); It; ++It)
				{
					if (!BeforeArrows.Contains(*It)) NewArrows.Add(*It);
				}
				if (NewArrows.Num() != 1 || Target->Hits != 1 || Target->Health >= HealthBefore
					|| Target->LastDamageCauser.Get() != NewArrows[0] || Target->LastDamageInstigator.Get() != PC.Get()
					|| !PC->IsControllingDragon() || Rider->GetAttachParentActor() != Dragon.Get())
				{
					return Finish(false, TEXT("Mounted bow arrow/damage/saddle assertion failed"));
				}
				BowJson = MakeShared<FJsonObject>();
				BowJson->SetStringField(TEXT("draw_clip"), BowDrawClip);
				BowJson->SetStringField(TEXT("release_clip"), BowReleaseClip);
				BowJson->SetStringField(TEXT("causer_name"), NewArrows[0]->GetName());
				BowJson->SetBoolField(TEXT("causer_is_exact_spawned_arrow"), true);
				BowJson->SetBoolField(TEXT("instigator_is_pc"), true);
				BowJson->SetNumberField(TEXT("target_hits"), Target->Hits);
				BowJson->SetNumberField(TEXT("health_before"), HealthBefore);
				BowJson->SetNumberField(TEXT("health_after"), Target->Health);
				BowJson->SetNumberField(TEXT("health_delta"), HealthBefore - Target->Health);
				BowJson->SetBoolField(TEXT("saddle_possessed"), true);
				ReleaseHeldKeys();
				DestroyTarget();
				TapKey(EKeys::Three);
				SetState(EState::BowStow, Now);
				return true;
			}

			case EState::BowStow:
				if (Actions->GetEquippedWeapon() != EScalebornRiderWeapon::None)
				{
					if (Now - StateStartedAt > 10.0) return Finish(false, TEXT("Mounted bow did not stow"));
					return true;
				}
				if (++StateTicks < 25) return true;
				Target = SpawnTarget(FVector(Dragon->GetActorLocation().X + 420.0, Dragon->GetActorLocation().Y, Rider->GetActorLocation().Z - 40.0));
				if (!Target.IsValid()) return Finish(false, TEXT("Failed to spawn pistol target"));
				HealthBefore = Target->Health;
				if (!PC->SetQuickSwapSlot(1, NAME_None) || !PC->SetQuickSwapSlot(0, TEXT("Pistol")))
				{
					return Finish(false, TEXT("SetQuickSwapSlot(Pistol) failed"));
				}
				TapKey(EKeys::Gamepad_DPad_Right);
				SetState(EState::PistolSwap, Now);
				return true;

			case EState::PistolSwap:
				if (TapFrames > 0) return true;
				TapKey(EKeys::Gamepad_LeftShoulder);
				SetState(EState::PistolEquip, Now);
				return true;

			case EState::PistolEquip:
				if (Actions->GetCurrentLoadout() != TEXT("Pistol"))
				{
					if (Now - StateStartedAt > 10.0) return Finish(false, TEXT("Saddle quick-swap did not equip Pistol"));
					return true;
				}
				if (++StateTicks < 20) return true;
				SetState(EState::PistolAim, Now);
				return true;

			case EState::PistolAim:
				MouseAimAt(Target.Get());
				if (++StateTicks < 10) return true;
				PistolRoundsBefore = Actions->GetLoadedRounds();
				TapKey(EKeys::Gamepad_RightTrigger);
				SetState(EState::PistolWaitHit, Now);
				return true;

			case EState::PistolWaitHit:
				if (Anim->GetActiveRiderAnimation().ToString().Contains(TEXT("MM_Pistol_Fire")))
					PistolClip = Anim->GetActiveRiderAnimation().ToString();
				PistolRoundsAfter = Actions->GetLoadedRounds();
				if (PistolRoundsAfter != PistolRoundsBefore - 1 || Target->Hits < 1)
				{
					if (Now - StateStartedAt > 10.0) return Finish(false, TEXT("Saddle pistol RT did not spend 1 round and hit"));
					return true;
				}
				if (++StateTicks < 20) return true;
				if (Target->Hits != 1 || Target->Health >= HealthBefore || PistolClip.IsEmpty() || Target->LastDamageInstigator.Get() != PC.Get()
					|| Target->LastDamageCauser.Get() != Rider.Get()
					|| !PC->IsControllingDragon() || Rider->GetAttachParentActor() != Dragon.Get())
				{
					return Finish(false, TEXT("Saddle pistol hit/round/saddle assertion failed"));
				}
				PistolJson = MakeShared<FJsonObject>();
				PistolJson->SetStringField(TEXT("shot_clip"), PistolClip);
				PistolJson->SetBoolField(TEXT("instigator_is_pc"), true);
				PistolJson->SetBoolField(TEXT("causer_is_rider"), true);
				PistolJson->SetNumberField(TEXT("rounds_before"), PistolRoundsBefore);
				PistolJson->SetNumberField(TEXT("rounds_after"), PistolRoundsAfter);
				PistolJson->SetNumberField(TEXT("rounds_spent"), PistolRoundsBefore - PistolRoundsAfter);
				PistolJson->SetNumberField(TEXT("target_hits"), Target->Hits);
				PistolJson->SetNumberField(TEXT("health_before"), HealthBefore);
				PistolJson->SetNumberField(TEXT("health_after"), Target->Health);
				PistolJson->SetNumberField(TEXT("health_delta"), HealthBefore - Target->Health);
				PistolJson->SetBoolField(TEXT("saddle_possessed"), true);
				DestroyTarget();
				TapKey(EKeys::Gamepad_DPad_Right);
				SetState(EState::PistolStow, Now);
				return true;

			case EState::PistolStow:
				if (++StateTicks < 20) return true;
				TapKey(EKeys::E);
				SetState(EState::DismountWait, Now);
				return true;

			case EState::DismountWait:
				if (PC->GetPawn() != Rider.Get() || Rider->GetAttachParentActor() == Dragon.Get()
					|| PC->IsControllingDragon() || !Rider->GetCharacterMovement()->IsMovingOnGround())
				{
					if (Now - StateStartedAt > 15.0) return Finish(false, TEXT("Ordinary E dismount did not restore grounded rider"));
					return true;
				}
				DismountJson = MakeShared<FJsonObject>();
				DismountJson->SetBoolField(TEXT("rider_possessed"), true);
				DismountJson->SetBoolField(TEXT("dragon_detached"), true);
				DismountJson->SetBoolField(TEXT("grounded"), true);
				return Finish(true, TEXT("Packaged combat basics (melee, mounted bow, saddle pistol, E dismount) passed"));

			case EState::Finished:
				return false;
			}
			return true;
		}
	};

	static void RunPackagedCombatBasics(const TArray<FString>& Args, UWorld* World)
	{
		FString PlanDir, Slot;
		static bool bStarted = false;
		if (!Args.IsEmpty() || bStarted || !IsAllowedPackagedProfile(World, PlanDir, Slot)) return;
		bStarted = true;
		const auto Driver = MakeShared<FPackagedCombatBasicsDriver>();
		Driver->World = World;
		Driver->PlanDir = PlanDir;
		Driver->Slot = Slot;
		Driver->StartedAt = FPlatformTime::Seconds();
		FTSTicker::GetCoreTicker().AddTicker(TEXT("ScalebornPackagedCombatBasics"), 0.f, [Driver](float)
		{
			return Driver->Tick();
		});
	}

	static FAutoConsoleCommandWithWorldAndArgs PackagedCombatBasicsCommand(
		TEXT("scaleborn.TestPackagedCombatBasics"),
		TEXT("Run isolated packaged on-foot melee, mounted bow, saddle pistol, and E dismount checks."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunPackagedCombatBasics));
}

#endif
