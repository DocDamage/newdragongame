#include "CoreMinimal.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/CheckBox.h"
#include "Components/ComboBoxString.h"
#include "Components/Slider.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ScalebornFabGameplay.h"
#include "ScalebornInventory.h"
#include "ScalebornOathShard.h"
#include "ScalebornPauseMenu.h"
#include "ScalebornPlayerController.h"
#include "ScalebornPresentationSettings.h"
#include "ScalebornRiderActionComponent.h"
#include "UObject/UnrealType.h"
#include "Widgets/SWindow.h"

struct FScalebornStandaloneMenuTest
{
	static bool CaptureKey(UScalebornPauseMenu& Menu, FKey Key)
	{
		return Menu.HandleKeyboardBinding(Key);
	}
};

namespace
{
	const FName Ration(TEXT("TrailRation"));
	const FString StandaloneProgressSlot(TEXT("ScalebornShatteredOath"));
	const FName FixtureDiscovery(TEXT("QA.StandaloneSnapshot"));
	const FName Strength(TEXT("E_attributeType::NewEnumerator4"));

	bool Finish(const TCHAR* Message, bool bPassed = false, const TCHAR* Suite = TEXT("SAVE"))
	{
		UE_LOG(LogTemp, Display, TEXT("SCALEBORN_STANDALONE_%s %s %s"), Suite, bPassed ? TEXT("PASS") : TEXT("FAIL"), Message);
		FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
		return false;
	}

	bool IsIsolatedFixture(const TArray<FString>& Args)
	{
		FString Root;
		FParse::Value(FCommandLine::Get(), TEXT("ScalebornFixtureRoot="), Root);
		FString SavedDir = FPaths::ProjectSavedDir();
		FPaths::NormalizeDirectoryName(SavedDir);
		return Args.Num() == 1 && (Args[0] == TEXT("Write") || Args[0] == TEXT("Read"))
			&& FPaths::GetCleanFilename(Root).StartsWith(TEXT("ScalebornStandaloneVerification-"))
			&& FPaths::IsSamePath(SavedDir, FPaths::Combine(Root, TEXT("Saved")));
	}

	bool MenuAction(UScalebornPauseMenu& Menu, FName Name)
	{
		if (UFunction* Function = Menu.FindFunction(Name))
		{
			Menu.ProcessEvent(Function, nullptr);
			return true;
		}
		return false;
	}

	struct FSaveFixture
	{
		TWeakObjectPtr<UWorld> World;
		double Started = FPlatformTime::Seconds();
		bool bRestart = false;
		enum class EPhase { Initialize, Baseline, WaitForAutosave } Phase = EPhase::Initialize;

		bool Tick()
		{
			if (FPlatformTime::Seconds() - Started > 90.0) return Finish(TEXT("Timed out waiting for game state"));
			UWorld* Game = World.Get();
			if (!Game && GEngine)
				for (const FWorldContext& Context : GEngine->GetWorldContexts())
					if (Context.WorldType == EWorldType::Game && (Game = Context.World())) { World = Game; break; }
			if (!Game || !Game->HasBegunPlay()) return true;
			auto* PC = Cast<AScalebornPlayerController>(Game->GetFirstPlayerController());
			auto* Stats = PC ? PC->GetFabGameplay() : nullptr;
			auto* Inventory = PC && PC->GetPawn() ? PC->GetPawn()->FindComponentByClass<UScalebornInventoryComponent>() : nullptr;
			auto* Actions = PC && PC->GetPawn() ? PC->GetPawn()->FindComponentByClass<UScalebornRiderActionComponent>() : nullptr;
			if (!Stats || !Inventory || !Actions || !PC->CanLoadProgress() || Stats->GetAttributeCount() == 0) return true;

			const auto Check = [&](float Health, int32 Count)
			{
				return FMath::IsNearlyEqual(Stats->GetHealth(), Health, 0.1f) && Inventory->CountHomeSupply(Ration) == Count;
			};
			const auto CheckProgress = [&]
			{
				FScalebornPlayerSnapshot State;
				Stats->CapturePlayerStats(State);
				Actions->CaptureFirearms(State.Firearms);
				const auto& Ammo = State.Firearms;
				const float Damage = UScalebornFabGameplay::ScaleRiderDamage(PC, EScalebornRiderDamage::Melee, 100.f);
				const bool bDiscovered = PC->GetExpeditionDiscovery(FixtureDiscovery).IsSet();
				const int32 Steps = PC->GetExpeditionSteps(FixtureDiscovery);
				const bool bMatches = State.bHasLeveling && State.Level == 4.0 && State.UpgradeCurrency == 675.0
					&& State.BaseAttributes.FindRef(Strength) == 14.0
					&& Ammo.RightHand == 2 && Ammo.LeftHand == 4 && Ammo.Rifle == 3
					&& Ammo.PistolReserve == 17 && Ammo.RifleReserve == 11 && Ammo.bNextShotLeft
					&& bDiscovered && Steps == 3 && FMath::IsNearlyEqual(Damage, 108.f, .01f);
				if (!bMatches)
					UE_LOG(LogTemp, Display, TEXT("Standalone fixture state leveling=%d level=%.0f currency=%.0f strength=%.0f melee=%.4f rounds=%d/%d/%d reserves=%d/%d left=%d discovery=%d steps=%d"),
						State.bHasLeveling, State.Level, State.UpgradeCurrency, State.BaseAttributes.FindRef(Strength), Damage,
						Ammo.RightHand, Ammo.LeftHand, Ammo.Rifle, Ammo.PistolReserve, Ammo.RifleReserve, Ammo.bNextShotLeft, bDiscovered, Steps);
				return bMatches;
			};
			if (bRestart)
				return Check(145.f, 0) && CheckProgress()
					? Finish(TEXT("Cold startup retained health 145, zero rations, level 4, 675 currency, Strength 14, ammunition and expedition progress"), true)
					: Finish(TEXT("The standalone inventory, stats, ammunition or expedition snapshot failed after restart"));

			if (Phase == EPhase::Initialize)
			{
				if (Inventory->CountHomeSupply(Ration) != 0 || Stats->GetHealth() < 145.f)
					return Finish(TEXT("Expected a fresh isolated profile with at least 145 health"));
				FScalebornPlayerSnapshot State;
				Stats->CapturePlayerStats(State);
				State.Level = 4.0;
				State.UpgradeCurrency = 675.0;
				State.BaseAttributes.Add(Strength, 14.0);
				State.Firearms = {2, 4, 3, 17, 11, true};
				Stats->RestorePlayerStats(&State);
				Actions->RestoreFirearms(State.Firearms);
				PC->DiscoverExpeditionSite(FixtureDiscovery, PC->GetPawn()->GetActorLocation());
				PC->SetExpeditionSteps(FixtureDiscovery, 3);
				UGameplayStatics::ApplyDamage(PC->GetPawn(), Stats->GetHealth() - 100.f, nullptr, nullptr, nullptr);
				if (Inventory->AddHomeSupply(Ration, 1) != 1 || !Check(100.f, 1) || !CheckProgress())
					return Finish(TEXT("Could not stage the baseline"));
				Phase = EPhase::Baseline;
				return true;
			}
			if (Phase == EPhase::WaitForAutosave)
			{
				const auto* Save = Cast<UScalebornOathProgress>(UGameplayStatics::LoadGameFromSlot(StandaloneProgressSlot, 0));
				if (Save && FMath::IsNearlyEqual(Save->PlayerState.Health, 145.f, 0.1f))
					return Finish(TEXT("Paused load rewound both values. Resuming committed the second use."), true);
				return true;
			}

			if (!PC->ScalebornSave()) return Finish(TEXT("Could not save the baseline"));
			PC->TogglePauseMenu();
			TArray<UUserWidget*> Found;
			UWidgetBlueprintLibrary::GetAllWidgetsOfClass(Game, Found, UScalebornPauseMenu::StaticClass(), true);
			auto* Menu = Found.Num() == 1 ? Cast<UScalebornPauseMenu>(Found[0]) : nullptr;
			if (!Menu || !Game->IsPaused()) return Finish(TEXT("Could not open the gameplay pause menu"));
			if (!MenuAction(*Menu, TEXT("EatTrailRation")) || !Check(145.f, 0) || !MenuAction(*Menu, TEXT("LoadGame"))
				|| !Check(100.f, 1) || !CheckProgress())
				return Finish(TEXT("The paused save/load transaction restored only part of the state"));
			if (!MenuAction(*Menu, TEXT("EatTrailRation")) || !Check(145.f, 0) || !MenuAction(*Menu, TEXT("ResumeGame")))
				return Finish(TEXT("Could not consume a second ration and resume"));
			Phase = EPhase::WaitForAutosave;
			return true;
		}
	};

	void VerifyStandaloneSave(const TArray<FString>& Args, UWorld* World)
	{
		if (!IsIsolatedFixture(Args))
		{
			UE_LOG(LogTemp, Warning, TEXT("SCALEBORN_STANDALONE_SAVE refused to run with Saved directory %s"), *FPaths::ProjectSavedDir());
			return;
		}
		const auto Fixture = MakeShared<FSaveFixture>();
		Fixture->World = World && World->WorldType == EWorldType::Game ? World : nullptr;
		Fixture->bRestart = Args[0] == TEXT("Read");
		FTSTicker::GetCoreTicker().AddTicker(TEXT("ScalebornStandaloneSave"), .05f, [Fixture](float) { return Fixture->Tick(); });
	}

	FAutoConsoleCommandWithWorldAndArgs StandaloneSaveVerification(TEXT("scaleborn.TestStandaloneSave"),
		TEXT("Run the isolated standalone Write or Read stage with a matching fixture -UserDir."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&VerifyStandaloneSave));

	void VerifyStandaloneSettings(const TArray<FString>& Args, UWorld* World)
	{
		if (!IsIsolatedFixture(Args) || !World || World->WorldType != EWorldType::Game) return;
		const TWeakObjectPtr<UWorld> GameWorld(World);
		const double Started = FPlatformTime::Seconds();
		FTSTicker::GetCoreTicker().AddTicker(TEXT("ScalebornStandaloneSettings"), .05f,
			[GameWorld, Started, bRead = Args[0] == TEXT("Read"), bWaitingForCrawl = false](float) mutable
			{
				const auto End = [](const TCHAR* Message, bool bPassed = false)
				{
					return Finish(Message, bPassed, TEXT("SETTINGS"));
				};
				if (FPlatformTime::Seconds() - Started > 120.0) return End(TEXT("Timed out waiting for grounded Scarlett"));
				UWorld* Game = GameWorld.Get();
				auto* PC = Game ? Cast<AScalebornPlayerController>(Game->GetFirstPlayerController()) : nullptr;
				auto* Rider = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
				auto* Actions = Rider ? Rider->FindComponentByClass<UScalebornRiderActionComponent>() : nullptr;
				if (!Actions || Game->GetTimeSeconds() < 1.5 || !Rider->GetCharacterMovement()->IsMovingOnGround()) return true;
				auto* Settings = GEngine->GetGameUserSettings();
				if (!Settings) return End(TEXT("Settings object is missing"));
				const auto SavedBinding = []
				{
					FString Binding;
					GConfig->GetString(TEXT("Scaleborn.Keyboard"), TEXT("X"), Binding, GGameUserSettingsIni);
					return FName(*Binding);
				};
				const auto Check = [&]
				{
					return SavedBinding() == EKeys::NumPadSeven.GetFName() && Settings->IsVSyncEnabled()
						&& Settings->GetOverallScalabilityLevel() == 1
						&& FMath::IsNearlyEqual(ScalebornPresentationSettings::ReadVolume(), .42f);
				};
				if (bWaitingForCrawl)
				{
					PC->SimulateKey(EKeys::NumPadSeven.GetFName(), false);
					if (!Actions->IsCrawling() || !Check()) return End(TEXT("The new binding or applied settings did not take effect"));
					return End(bRead ? TEXT("Cold startup retained crawl binding, Medium quality, vertical sync and 42% volume")
						: TEXT("Gameplay dispatched the new key and the menu persisted audio and video"), true);
				}
				if (bRead)
				{
					if (!Check()) return End(TEXT("One or more settings did not survive a cold process"));
					PC->SimulateKey(EKeys::NumPadSeven.GetFName(), true);
					bWaitingForCrawl = true;
					return true;
				}
				PC->TogglePauseMenu();
				TArray<UUserWidget*> Found;
				UWidgetBlueprintLibrary::GetAllWidgetsOfClass(Game, Found, UScalebornPauseMenu::StaticClass(), true);
				auto* Menu = Found.Num() == 1 ? Cast<UScalebornPauseMenu>(Found[0]) : nullptr;
				if (!Menu || !Game->IsPaused() || !MenuAction(*Menu, TEXT("OpenControls"))
					|| !MenuAction(*Menu, TEXT("BeginKeyboardBinding")))
					return End(TEXT("Keyboard binding could not open from the pause menu"));
				if (!FScalebornStandaloneMenuTest::CaptureKey(*Menu, EKeys::F10) || !SavedBinding().IsNone()
					|| !FScalebornStandaloneMenuTest::CaptureKey(*Menu, EKeys::NumPadSeven)
					|| SavedBinding() != EKeys::NumPadSeven.GetFName())
					return End(TEXT("Keyboard binding did not reject a used key or accept a free key"));
				if (!MenuAction(*Menu, TEXT("CloseDetailPage")) || !MenuAction(*Menu, TEXT("OpenAudioVideo")))
					return End(TEXT("Audio and Video could not open from the pause menu"));
				const auto Control = [Menu](FName Name) -> UObject*
				{
					const auto* Property = FindFProperty<FObjectPropertyBase>(Menu->GetClass(), Name);
					return Property ? Property->GetObjectPropertyValue_InContainer(Menu) : nullptr;
				};
				auto* Volume = Cast<USlider>(Control(TEXT("MasterVolumeSlider")));
				auto* Quality = Cast<UComboBoxString>(Control(TEXT("QualitySelection")));
				auto* VSync = Cast<UCheckBox>(Control(TEXT("VSyncCheckBox")));
				if (!Volume || !Quality || !VSync) return End(TEXT("The audio and video controls were not present"));
				Volume->SetValue(.42f);
				Quality->SetSelectedIndex(1);
				VSync->SetIsChecked(true);
				if (!MenuAction(*Menu, TEXT("ApplyAudioVideo")) || !MenuAction(*Menu, TEXT("ResumeGame")) || Game->IsPaused())
					return End(TEXT("The menu failed to apply settings and resume gameplay"));
				PC->SimulateKey(EKeys::NumPadSeven.GetFName(), true);
				bWaitingForCrawl = true;
				return true;
			});
	}

	void VerifyStandaloneDisplay(const TArray<FString>& Args, UWorld* World)
	{
		if (!IsIsolatedFixture(Args) || !World || World->WorldType != EWorldType::Game) return;
		enum class EPhase { Open, Cancel, Reopen, WaitForRevert, Keep };
		const TWeakObjectPtr<UWorld> GameWorld(World);
		const bool bRequireWindow = FParse::Param(FCommandLine::Get(), TEXT("ScalebornFixtureRequireWindow"));
		FTSTicker::GetCoreTicker().AddTicker(TEXT("ScalebornStandaloneDisplay"), .05f,
			[GameWorld, bRequireWindow, Started = FPlatformTime::Seconds(), bRead = Args[0] == TEXT("Read"), Phase = EPhase::Open](float) mutable
			{
				const auto End = [](const TCHAR* Message, bool bPassed = false)
				{
					return Finish(Message, bPassed, TEXT("DISPLAY"));
				};
				if (FPlatformTime::Seconds() - Started > 140.0) return End(TEXT("Timed out in the display fixture"));
				UWorld* Game = GameWorld.Get();
				auto* PC = Game ? Cast<AScalebornPlayerController>(Game->GetFirstPlayerController()) : nullptr;
				auto* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
				if (!PC || !PC->GetPawn() || Game->GetTimeSeconds() < 1.5) return true;
				if (!Settings || !FSlateApplication::IsInitialized()) return End(TEXT("Display settings or Slate are unavailable"));
				const auto ConfirmWindow = [Game, bRequireWindow](EWindowMode::Type Mode, const TCHAR* Checkpoint)
				{
					if (!bRequireWindow) return true;
					const UGameViewportClient* Viewport = Game->GetGameViewport();
					const TSharedPtr<SWindow> Window = Viewport ? Viewport->GetWindow() : nullptr;
					if (!Window || !Window->GetNativeWindow() || Window->GetWindowMode() != Mode) return false;
					const FVector2D Size = Window->GetSizeInScreen();
					UE_LOG(LogTemp, Display, TEXT("SCALEBORN_STANDALONE_DISPLAY WINDOW checkpoint=%s mode=%d size=%.0fx%.0f"),
						Checkpoint, static_cast<int32>(Mode), Size.X, Size.Y);
					return true;
				};

				if (bRead)
				{
					if (Settings->GetLastConfirmedFullscreenMode() != EWindowMode::WindowedFullscreen)
						return End(TEXT("The confirmed display mode did not survive a cold restart"));
					if (!ConfirmWindow(EWindowMode::WindowedFullscreen, TEXT("cold_start"))) return true;
					return End(TEXT("Cold startup retained the confirmed borderless mode"), true);
				}
				if (Phase == EPhase::Open)
				{
					// Initialize only the isolated fixture's VideoMode values.
					Settings->SetFullscreenMode(EWindowMode::Windowed);
					Settings->ConfirmVideoMode();
					Settings->ApplyResolutionSettings(false);
					PC->TogglePauseMenu();
				}
				TArray<UUserWidget*> Found;
				UWidgetBlueprintLibrary::GetAllWidgetsOfClass(Game, Found, UScalebornPauseMenu::StaticClass(), true);
				auto* Menu = Found.Num() == 1 ? Cast<UScalebornPauseMenu>(Found[0]) : nullptr;
				if (!Menu || !Game->IsPaused()) return End(TEXT("The real pause menu was unavailable"));
				const auto Preview = [&]
				{
					if (!MenuAction(*Menu, TEXT("OpenAudioVideo"))) return false;
					const auto* Property = FindFProperty<FObjectPropertyBase>(Menu->GetClass(), TEXT("DisplayModeSelection"));
					auto* Selector = Property ? Cast<UComboBoxString>(Property->GetObjectPropertyValue_InContainer(Menu)) : nullptr;
					if (!Selector) return false;
					Selector->SetSelectedIndex(1);
					return MenuAction(*Menu, TEXT("ApplyAudioVideo"))
						&& Settings->GetFullscreenMode() == EWindowMode::WindowedFullscreen
						&& Settings->GetLastConfirmedFullscreenMode() == EWindowMode::Windowed;
				};
				const auto SendBack = []
				{
					auto& Slate = FSlateApplication::Get();
					const FKeyEvent Event(EKeys::Gamepad_FaceButton_Right, FModifierKeysState(), uint32(0), false, 0, 0);
					const bool bHandled = Slate.ProcessKeyDownEvent(Event);
					Slate.ProcessKeyUpEvent(Event);
					return bHandled;
				};
				switch (Phase)
				{
				case EPhase::Open:
					if (!Preview()) return End(TEXT("The display preview failed to stage an unconfirmed mode"));
					Phase = EPhase::Cancel;
					return true;
				case EPhase::Cancel:
					if (!ConfirmWindow(EWindowMode::WindowedFullscreen, TEXT("preview"))) return true;
					if (!SendBack() || !Game->IsPaused() || Settings->GetFullscreenMode() != EWindowMode::Windowed)
						return End(TEXT("The focused controller cancel did not restore the prior mode"));
					Phase = EPhase::Reopen;
					return true;
				case EPhase::Reopen:
					if (!ConfirmWindow(EWindowMode::Windowed, TEXT("controller_revert"))) return true;
					if (!Preview()) return End(TEXT("The display preview could not be reopened after cancellation"));
					Phase = EPhase::WaitForRevert;
					return true;
				case EPhase::WaitForRevert:
					if (Settings->GetFullscreenMode() == EWindowMode::WindowedFullscreen) return true;
					if (!ConfirmWindow(EWindowMode::Windowed, TEXT("timer_revert"))) return true;
					if (Settings->GetFullscreenMode() != EWindowMode::Windowed || !Preview())
						return End(TEXT("The unconfirmed display mode did not revert cleanly"));
					Phase = EPhase::Keep;
					return true;
				case EPhase::Keep:
					if (!ConfirmWindow(EWindowMode::WindowedFullscreen, TEXT("keep"))) return true;
					if (!MenuAction(*Menu, TEXT("KeepDisplayMode"))
						|| Settings->GetLastConfirmedFullscreenMode() != EWindowMode::WindowedFullscreen
						|| !SendBack() || Game->IsPaused() || PC->ShouldShowMouseCursor())
						return End(TEXT("Confirming the mode or returning to game input failed"));
					return End(TEXT("Controller cancellation and timer restored the prior mode, and confirmation saved the selected mode"), true);
				}
				return End(TEXT("Unexpected display fixture phase"));
			});
	}

	FAutoConsoleCommandWithWorldAndArgs StandaloneDisplayVerification(TEXT("scaleborn.TestStandaloneDisplay"),
		TEXT("Verify display preview cancel, timeout, confirm and restart inside an isolated fixture profile."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&VerifyStandaloneDisplay));

	FAutoConsoleCommandWithWorldAndArgs StandaloneSettingsVerification(TEXT("scaleborn.TestStandaloneSettings"),
		TEXT("Run the isolated settings Write or Read stage with a matching fixture -UserDir."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&VerifyStandaloneSettings));

	void VerifyStandaloneFocus(const TArray<FString>& Args, UWorld* World)
	{
		if (!IsIsolatedFixture(Args) || Args[0] != TEXT("Write") || !World || World->WorldType != EWorldType::Game) return;
		enum class EPhase { Prepare, Grab, ConfirmFlush, Regrab, ConfirmRelease };
		FTSTicker::GetCoreTicker().AddTicker(TEXT("ScalebornStandaloneFocus"), .05f,
			[GameWorld = TWeakObjectPtr<UWorld>(World), Started = FPlatformTime::Seconds(),
				Phase = EPhase::Prepare, Prop = TWeakObjectPtr<UStaticMeshComponent>()](float) mutable
			{
				const auto End = [](const TCHAR* Message, bool bPassed = false) { return Finish(Message, bPassed, TEXT("FOCUS")); };
				if (FPlatformTime::Seconds() - Started > 100.) return End(TEXT("Timed out waiting for the viewport focus fixture"));
				UWorld* Game = GameWorld.Get();
				auto* PC = Game ? Cast<AScalebornPlayerController>(Game->GetFirstPlayerController()) : nullptr;
				auto* Viewport = Game ? Game->GetGameViewport() : nullptr;
				const auto* Rider = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
				const auto* Gameplay = PC ? PC->GetFabGameplay() : nullptr;
				if (!Viewport || !Viewport->Viewport || !Rider || !Gameplay || Game->GetTimeSeconds() < 2.
					|| !Rider->GetCharacterMovement()->IsMovingOnGround()) return true;
				const FKey Key = EKeys::M;
				switch (Phase)
				{
				case EPhase::Prepare:
				{
					FVector Eye;
					FRotator Facing;
					PC->GetPlayerViewPoint(Eye, Facing);
					const FVector At = Eye + Facing.Vector() * 245.;
					FActorSpawnParameters Spawn;
					Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
					auto* Actor = Cube ? Game->SpawnActor<AStaticMeshActor>(At, FRotator::ZeroRotator, Spawn) : nullptr;
					if (!Actor) return End(TEXT("The controlled physics prop could not be created"));
					Prop = Actor->GetStaticMeshComponent();
					Prop->SetMobility(EComponentMobility::Movable);
					Actor->SetActorScale3D(FVector(.32));
					Prop->SetStaticMesh(Cube);
					Prop->SetCollisionProfileName(TEXT("PhysicsActor"));
					Prop->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
					Prop->SetEnableGravity(false);
					Prop->SetSimulatePhysics(true);
					FHitResult Target;
					const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornFocusFixture), false, Rider);
					if (!Game->SweepSingleByChannel(Target, Eye, At, FQuat::Identity, ECC_Visibility,
						FCollisionShape::MakeSphere(13.), Query) || Target.GetComponent() != Prop.Get())
						return End(TEXT("The controlled prop does not own the live psychokinesis trace"));
					PC->SimulateKey(Key.GetFName(), true);
					Phase = EPhase::Grab;
					return true;
				}
				case EPhase::Grab:
					if (!Prop.IsValid() || !Gameplay->HasForceProp() || !PC->IsInputKeyDown(Key)) return true;
					Prop->SetPhysicsLinearVelocity(FVector::ZeroVector);
					Viewport->LostFocus(Viewport->Viewport);
					if (Gameplay->HasForceProp()) return End(TEXT("Viewport focus loss left the force handle active"));
					Phase = EPhase::ConfirmFlush;
					return true;
				case EPhase::ConfirmFlush:
					if (PC->IsInputKeyDown(Key) || Gameplay->HasForceProp()) return true;
					if (!Prop.IsValid() || Prop->GetPhysicsLinearVelocity().Size() > 50.)
						return End(TEXT("Focus loss applied a throw to the released prop"));
					Viewport->ReceivedFocus(Viewport->Viewport);
					PC->SimulateKey(Key.GetFName(), true);
					Phase = EPhase::Regrab;
					return true;
				case EPhase::Regrab:
					if (!Gameplay->HasForceProp() || !PC->IsInputKeyDown(Key)) return true;
					PC->SimulateKey(Key.GetFName(), false);
					Phase = EPhase::ConfirmRelease;
					return true;
				case EPhase::ConfirmRelease:
					if (PC->IsInputKeyDown(Key) || Gameplay->HasForceProp()) return true;
					return End(TEXT("Viewport focus loss cleared the held key and force prop without throwing, and a new press and release worked"), true);
				}
				return End(TEXT("Unexpected focus fixture phase"));
			});
	}

	FAutoConsoleCommandWithWorldAndArgs StandaloneFocusVerification(TEXT("scaleborn.TestStandaloneFocus"),
		TEXT("Verify held psychokinesis through native viewport focus loss in an isolated fixture profile."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&VerifyStandaloneFocus));
}
#endif
