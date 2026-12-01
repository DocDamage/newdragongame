#include "ScalebornPlayerController.h"

#include "Actors/VolumetricSuperStormActor.h"
#include "Assets/StormPresetDataAsset.h"
#include "CometforgeDialogueScript.h"
#include "CometforgeDialogueWidget.h"
#include "CometforgeFunctions.h"
#include "CompassBarIndicatorWidget.h"
#include "CompassIndicatorComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Gameplay/RopeWielderComponent.h"
#include "InteractionComponent.h"
#include "Materials/MaterialInterface.h"
#include "Preset/RopePreset.h"
#include "RopeComponent.h"
#include "ScalebornFabWeaponWheel.h"
#include "ScalebornInventory.h"
#include "ScalebornPopulationCharacter.h"
#include "ScalebornResidentDialogue.h"
#include "ScalebornRiderActionComponent.h"
#include "ScalebornWorldMap.h"
#include "ScreenSpaceIndicatorWidget.h"
#include "SolidCompassComponent.h"
#include "SolidCompassWidget.h"

void AScalebornPlayerController::InstallFabRiderSystems(APawn& Scarlett)
{
	auto* Wheel = Scarlett.FindComponentByClass<UScalebornFabWeaponWheel>();
	if (!Wheel)
	{
		Wheel = NewObject<UScalebornFabWeaponWheel>(&Scarlett, TEXT("ScalebornWeaponWheel"));
		Scarlett.AddInstanceComponent(Wheel);
		Wheel->RegisterComponent();
	}
	if (Scarlett.HasAuthority() && !Scarlett.FindComponentByClass<UScalebornInventoryComponent>())
	{
		auto* Inventory = NewObject<UScalebornInventoryComponent>(&Scarlett, TEXT("ScalebornInventory"));
		Scarlett.AddInstanceComponent(Inventory);
		Inventory->RegisterComponent();
	}

	if (!IsLocalController()) return;
	auto* Interaction = Scarlett.FindComponentByClass<UInteractionComponent>();
	if (!Interaction)
	{
		Interaction = NewObject<UInteractionComponent>(&Scarlett, TEXT("ScalebornInteraction"));
		Interaction->TraceOrigin = EInteractionTraceOrigin::PawnBaseGround;
		Interaction->TraceType = EInteractionTraceType::SphereTrace;
		Interaction->TraceDistance = 190.f;
		Interaction->TraceRadius = 52.f;
		Interaction->GroundHeightOffset = 68.f;
		Scarlett.AddInstanceComponent(Interaction);
		Interaction->RegisterComponent();
	}
	Interaction->ActivateInteractionLoop();

	if (!Compass)
	{
		UClass* CompassType = LoadClass<USolidCompassComponent>(nullptr,
			TEXT("/SolidCompassSystem/Blueprints/BP_SolidCompass.BP_SolidCompass_C"));
		if (CompassType)
		{
			Compass = NewObject<USolidCompassComponent>(this, CompassType, TEXT("ScalebornCompass"));
			AddInstanceComponent(Compass);
			Compass->RegisterComponent();
		}
	}
}

bool AScalebornPlayerController::IsWeaponWheelOpen() const
{
	const auto* Wheel = URWWheelComponent::FindWheelComponent(GetPawn());
	return Wheel && Wheel->IsWheelOpen();
}

UInteractionComponent* AScalebornPlayerController::GetRiderInteraction() const
{
	return IsValid(Rider) && GetPawn() == Rider.Get() ? Rider->FindComponentByClass<UInteractionComponent>() : nullptr;
}

void AScalebornPlayerController::CancelFabInteraction()
{
	if (auto* Interaction = GetRiderInteraction()) Interaction->CancelInteract();
}

void AScalebornPlayerController::ClearFabRiderInput()
{
	if (IsValid(Rider))
	{
		if (auto* Wheel = URWWheelComponent::FindWheelComponent(Rider.Get())) Wheel->CloseWheel(false);
		if (auto* Interaction = Rider->FindComponentByClass<UInteractionComponent>())
		{
			Interaction->CancelInteract();
			GetWorldTimerManager().ClearTimer(Interaction->TimerHandle_TraceLoop);
		}
		if (auto* Wielder = Rider->FindComponentByClass<URopeWielderComponent>())
		{
			auto* Rope = Wielder->GetRope();
			Wielder->DestroyComponent();
			if (Rope) Rope->DestroyComponent();
		}
	}
	if (ResidentDialogue && ResidentDialogue->IsInViewport()) UCometforgeFunctions::CloseDialogue(ResidentDialogue);
	ResidentDialogue = nullptr;
}

void AScalebornPlayerController::ToggleDynamicRope()
{
	auto* Scarlett = Cast<ACharacter>(GetPawn());
	const auto* Actions = GetRiderActions();
	if (!Scarlett || Scarlett != Rider.Get() || !Actions || !Actions->CanUseFabEquipment() || IsWeaponWheelOpen()
		|| IsRiderAnimationBrowserOpen() || (ResidentDialogue && ResidentDialogue->IsInViewport())) return;

	auto* Wielder = Scarlett->FindComponentByClass<URopeWielderComponent>();
	if (!Wielder)
	{
		const auto* Preset = LoadObject<URopePreset>(nullptr,
			TEXT("/DynamicRope/DynamicRope/Presets/DA_RopePreset_CaptureRope.DA_RopePreset_CaptureRope"));
		if (!Preset) return;
		auto* Rope = NewObject<URopeComponent>(Scarlett);
		Rope->SetupAttachment(Scarlett->GetMesh(), TEXT("hand_r"));
		Scarlett->AddInstanceComponent(Rope);
		Rope->RegisterComponent();
		Rope->ApplyPreset(Preset);
		Wielder = NewObject<URopeWielderComponent>(Scarlett);
		Wielder->Rope = Rope;
		Wielder->AttachMesh = Scarlett->GetMesh();
		Wielder->AimRayOriginMode = ERopeAimRayOriginMode::AttachSocketOrBone;
		Wielder->AimRayOriginSocketName = TEXT("spine_02");
		Scarlett->AddInstanceComponent(Wielder);
		Wielder->RegisterComponent();
	}
	const ERopePhase Phase = Wielder->Rope->GetPhase();
	if (Phase == ERopePhase::Flight)
	{
		auto* Rope = Wielder->GetRope();
		Wielder->DestroyComponent();
		Rope->DestroyComponent();
	}
	else if (Phase == ERopePhase::Free || Phase == ERopePhase::Loaded)
	{
		Wielder->ThrowInDirection(GetControlRotation().Vector());
	}
	else
	{
		Wielder->StopPull();
		Wielder->StopReel();
		Wielder->Release();
	}
}

void AScalebornPlayerController::SetDynamicRopePull(bool bPressed)
{
	if (!IsValid(Rider)) return;
	if (auto* Wielder = Rider->FindComponentByClass<URopeWielderComponent>())
	{
		if (bPressed && GetPawn() == Rider.Get() && !IsWeaponWheelOpen())
		{
			Wielder->StartPull();
			Wielder->StartReelIn();
		}
		else
		{
			Wielder->StopPull();
			Wielder->StopReel();
		}
	}
}

bool AScalebornPlayerController::OpenResidentDialogue(const AScalebornPopulationCharacter& Resident)
{
	const FString Greeting = Resident.GetResidentGreeting();
	if (Greeting.IsEmpty() || !IsLocalController() || GetPawn() != Rider.Get() || !GetWorld()->IsGameWorld()) return false;
	if (ResidentDialogue && ResidentDialogue->IsInViewport()) return true;
	ResidentDialogue = CreateWidget<UScalebornResidentDialogue>(this, UScalebornResidentDialogue::StaticClass());
	if (!ResidentDialogue) return false;
	const FString Region = Resident.GetPopulationRegion().ToString();
	ResidentDialogue->NpcId = Region + TEXT("/") + Resident.GetPopulationId().ToString();
	ResidentDialogue->NpcName = Resident.GetPopulationName();
	ResidentDialogue->Speaker = TEXT("Scarlett");
	ResidentDialogue->Persona = FString::Printf(
		TEXT("You are %s, a resident of %s in Scaleborn. Scarlett is the traveler speaking to you. ")
		TEXT("Speak briefly as this resident and stay within what a local would know. ")
		TEXT("Do not invent quest objectives, rewards, character relationships or changes to the world."),
		*ResidentDialogue->NpcName, *Region);
	auto* Script = NewObject<UCometforgeDialogueScript>(ResidentDialogue);
	FCometDialogueEntry& Opening = Script->Entries.AddDefaulted_GetRef();
	Opening.Id = TEXT("Greeting");
	Opening.Trigger = ECometTrigger::OnGreet;
	Opening.Lines.Add(Greeting);
	Opening.CanonFact = Greeting;
	ResidentDialogue->DialogueScript = Script;
	ResidentDialogue->SetIsFocusable(true);
	if (!ResidentDialogue->AddToPlayerScreen(100))
	{
		ResidentDialogue = nullptr;
		return false;
	}
	UWidget* Input = ResidentDialogue->GetWidgetFromName(TEXT("PlayerInput"));
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(Input ? Input->TakeWidget() : ResidentDialogue->TakeWidget());
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
	SetShowMouseCursor(true);
	return true;
}

void AScalebornPlayerController::SetCompassVisible(bool bVisible)
{
	if (Compass && Compass->CompassWidgetRef)
	{
		Compass->CompassWidgetRef->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void AScalebornPlayerController::SetNavigationWaypoint(TOptional<FVector> Point)
{
	if (!Compass) return;
	if (!Point.IsSet())
	{
		if (WaypointIndicator)
		{
			Compass->RemoveTrackedIndicator(WaypointIndicator);
			WaypointIndicator->DestroyComponent();
			WaypointIndicator = nullptr;
		}
		return;
	}
	if (!WaypointIndicator)
	{
		WaypointIndicator = NewObject<UCompassIndicatorComponent>(this);
		WaypointIndicator->SetAbsolute(true, true, true);
		WaypointIndicator->StyleData.Title = NSLOCTEXT("Scaleborn", "NavigationWaypoint", "Waypoint");
		WaypointIndicator->StyleData.Icon = LoadObject<UTexture2D>(nullptr,
			TEXT("/SolidCompassSystem/Texture/PingIcons/T_LetsMove.T_LetsMove"));
		WaypointIndicator->StyleData.CompassBarIndicatorWidgetClass = LoadClass<UCompassBarIndicatorWidget>(nullptr,
			TEXT("/SolidCompassSystem/Wdgets/WBP_BarIndicatorWidgetWidget.WBP_BarIndicatorWidgetWidget_C"));
		WaypointIndicator->StyleData.ScreenSpaceIndicatorWidgetClass = LoadClass<UScreenSpaceIndicatorWidget>(nullptr,
			TEXT("/SolidCompassSystem/Wdgets/WBP_ScreenSpaceIndicatorWidget.WBP_ScreenSpaceIndicatorWidget_C"));
		AddInstanceComponent(WaypointIndicator);
		WaypointIndicator->RegisterComponent();
		Compass->AddTrackedIndicator(WaypointIndicator);
	}
	WaypointIndicator->SetWorldLocation(Point.GetValue());
}

void AScalebornPlayerController::ScalebornStorm(bool bEnabled)
{
	UWorld* World = GetWorld();
	if (!World || !IsLocalController()) return;
	if (!bEnabled)
	{
		if (WeatherStorm) WeatherStorm->StartDissolutionAnimation();
		return;
	}
	if (WeatherStorm)
	{
		WeatherStorm->StartFormationAnimation();
		return;
	}

	auto* Material = LoadObject<UMaterialInterface>(nullptr,
		TEXT("/VolumetricSuperStorm/VolumetricSuperStorm/Materials/M_StormMinimalSetup.M_StormMinimalSetup"));
	auto* Preset = LoadObject<UStormPresetDataAsset>(nullptr,
		TEXT("/VolumetricSuperStorm/VolumetricSuperStorm/Preset/SP_Default.SP_Default"));
	if (!Material || !Preset) return;
	for (TActorIterator<AVolumetricCloud> Cloud(World); Cloud; ++Cloud)
	{
		if (Cloud->GetLevel() == World->PersistentLevel)
		{
			WeatherCloud = Cloud->FindComponentByClass<UVolumetricCloudComponent>();
			break;
		}
	}
	if (!WeatherCloud)
	{
		auto* Cloud = World->SpawnActor<AVolumetricCloud>();
		if (!Cloud) return;
		SpawnedWeatherCloud = Cloud;
		WeatherCloud = Cloud->FindComponentByClass<UVolumetricCloudComponent>();
	}
	if (!WeatherCloud)
	{
		ClearStorm();
		return;
	}
	ClearCloudMaterial = WeatherCloud->GetMaterial();
	WeatherCloud->SetMaterial(Material);
	const FVector Center = GetPawn() ? GetPawn()->GetActorLocation() : FVector::ZeroVector;
	WeatherStorm = World->SpawnActor<AVolumetricSuperStormActor>(Center, FRotator::ZeroRotator);
	if (!WeatherStorm)
	{
		ClearStorm();
		return;
	}
	WeatherStorm->OnStormDissolutionCompleted.AddDynamic(this, &AScalebornPlayerController::ClearStorm);
	WeatherStorm->ApplyPreset(Preset);
	WeatherStorm->HideStormImmediately();
	WeatherStorm->StartFormationAnimation();
}

void AScalebornPlayerController::ClearStorm()
{
	if (IsValid(WeatherStorm)) WeatherStorm->Destroy();
	if (IsValid(SpawnedWeatherCloud)) SpawnedWeatherCloud->Destroy();
	else if (IsValid(WeatherCloud)) WeatherCloud->SetMaterial(ClearCloudMaterial);
	WeatherStorm = nullptr;
	SpawnedWeatherCloud = nullptr;
	WeatherCloud = nullptr;
	ClearCloudMaterial = nullptr;
}
