#include "CoreMinimal.h"
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS && !WITH_EDITOR
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/LevelStreaming.h"
#include "Engine/LevelStreamingDynamic.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PhysicsVolume.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProperties.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "CometforgeFunctions.h"
#include "ScalebornAttributedRecallTurn.h"
#include "ScalebornBeachSentry.h"
#include "ScalebornBurnedWoodlandRouteData.h"
#include "ScalebornExpedition.h"
#include "ScalebornGroundSurface.h"
#include "ScalebornOathShard.h"
#include "ScalebornPopulationCharacter.h"
#include "ScalebornDragonActionComponent.h"
#include "ScalebornFabGameplay.h"
#include "ScalebornFabLocationDoor.h"
#include "ScalebornFabRegions.h"
#include "ScalebornFlightAnimComponent.h"
#include "ScalebornPlayerController.h"
#include "ScalebornRiderActionComponent.h"
#include "ScalebornRiderAnimationComponent.h"
#include "Serialization/JsonSerializer.h"
#include "UnrealClient.h"

namespace ScalebornPackagedLocomotionVerification
{
constexpr const TCHAR* LateralLPath = TEXT("/Game/Scaleborn/Dragon/Actions/AS_SB_Dragon_Strafe_L_Lateral.AS_SB_Dragon_Strafe_L_Lateral");
constexpr const TCHAR* LateralRPath = TEXT("/Game/Scaleborn/Dragon/Actions/AS_SB_Dragon_Strafe_R_Lateral.AS_SB_Dragon_Strafe_R_Lateral");
const FVector StrafeDeckCenter(4500.0, 0.0, 16200.0);
const FVector NortheastDepartureDeck(4500.0, 0.0, 6000.0);
const FName NortheastRegion(TEXT("NortheastReach"));
const FName PawBones[] = {TEXT("DEF-hand_L"), TEXT("DEF-hand_R"), TEXT("DEF-foot_L"), TEXT("DEF-foot_R")};

bool TryGetFixtureRoot(FString& OutRoot)
{
	FString UserDir;
	const TCHAR* Cmd = FCommandLine::Get();
	if (!FPlatformProperties::RequiresCookedData()
		|| !FParse::Value(Cmd, TEXT("ScalebornFixtureRoot="), OutRoot)
		|| !FParse::Value(Cmd, TEXT("UserDir="), UserDir))
	{
		return false;
	}
	FString Saved = FPaths::ProjectSavedDir();
	FPaths::NormalizeDirectoryName(OutRoot);
	FPaths::NormalizeDirectoryName(UserDir);
	FPaths::NormalizeDirectoryName(Saved);
	return FPaths::IsUnderDirectory(OutRoot, TEXT("F:/ScalebornWork/Temp"))
		&& FPaths::GetCleanFilename(OutRoot).StartsWith(TEXT("ScalebornPackagedLocomotionVerification-"))
		&& FPaths::IsSamePath(OutRoot, UserDir)
		&& FPaths::IsSamePath(Saved, OutRoot / TEXT("Saved"));
}

bool CheckPilotDefaultsOff(TSharedRef<FJsonObject> OutDefaults)
{
	static const TCHAR* const PilotCVars[] = {
		TEXT("scaleborn.Locomotion.DragonRate"),
		TEXT("scaleborn.Locomotion.DragonCalibratedSpeed"),
		TEXT("scaleborn.Locomotion.DragonFootLock"),
		TEXT("scaleborn.Locomotion.DragonStride"),
		TEXT("scaleborn.Locomotion.DragonStalkEntry"),
		TEXT("scaleborn.Locomotion.FootTerrain"),
		TEXT("scaleborn.Locomotion.BodySupport"),
		TEXT("scaleborn.Locomotion.RiderRate"),
		TEXT("scaleborn.Locomotion.RiderFootLock"),
		TEXT("scaleborn.Locomotion.RiderStride"),
		TEXT("scaleborn.Locomotion.RifleWalkStop"),
		TEXT("scaleborn.Locomotion.TemplateBlend"),
	};
	bool bAllOff = true;
	for (const TCHAR* Name : PilotCVars)
	{
		const IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(Name);
		const int32 Val = CVar ? CVar->GetInt() : -1;
		OutDefaults->SetNumberField(Name, Val);
		bAllOff &= (Val == 0);
	}
	return bAllOff;
}

TArray<TSharedPtr<FJsonValue>> VecJson(const FVector& V)
{
	return { MakeShared<FJsonValueNumber>(V.X), MakeShared<FJsonValueNumber>(V.Y), MakeShared<FJsonValueNumber>(V.Z) };
}

const UAnimSequenceBase* ActiveSequence(const USkeletalMeshComponent* Mesh, float& Position)
{
	const UAnimInstance* Anim = Mesh ? Mesh->GetAnimInstance() : nullptr;
	const FAnimMontageInstance* Instance = Anim ? Anim->GetActiveMontageInstance() : nullptr;
	if (!Instance || !Instance->IsPlaying() || !Instance->Montage) return nullptr;
	Position = Instance->GetPosition();
	for (const FSlotAnimationTrack& Slot : Instance->Montage->SlotAnimTracks)
	{
		if (const FAnimSegment* Segment = Slot.AnimTrack.GetSegmentAtTime(Position))
		{
			return Segment->GetAnimReference();
		}
	}
	return nullptr;
}

struct FProbe : TSharedFromThis<FProbe>
{
	enum class EStage : uint8
	{
		WaitWorld,
		StageStrafeDeck,
		StageMount,
		EquipBow,
		SettleAim,
		StrafeLeft,
		StrafeRight,
		ShoreQuiet,
		ShoreCadence,
		ShoreStream,
		ShoreWater,
		ShoreDrive,
		ShoreRest,
		DryDismount,
		BurnedWoodland,
		NortheastMountSettle,
		NortheastTakeoff,
		NortheastCrossing,
		NortheastBrake,
		NortheastLanding,
		NortheastLandingSettle,
		NortheastDismount,
		NortheastRoad,
		DungeonApproach,
		DungeonEnter,
		DungeonRifleEquip,
		DungeonRifleAim,
		DungeonRifleShot,
		DungeonSwordEquip,
		DungeonChase,
		DungeonMeleeReady,
		DungeonSwing,
		DungeonGate,
		DungeonHearthWalk,
		DungeonHearthRest,
		DungeonExitWalk,
		DungeonExit,
		GroundActions
	};

	EStage Stage = EStage::WaitWorld;
	FString Root;
	TWeakObjectPtr<UWorld> World;
	TWeakObjectPtr<AScalebornPlayerController> PC;
	TWeakObjectPtr<ACharacter> Rider;
	TWeakObjectPtr<ACharacter> Dragon;
	TWeakObjectPtr<UPrimitiveComponent> StrafeFloor;
	double WallStarted = FPlatformTime::Seconds();
	double StageWorldStart = 0.0;
	uint64 PrevFrame = 0;
	bool bInputHeld = false;
	bool bSavedDragonPhysics = false;
	bool bOriginalDragonPhysics = false;
	bool bMountTransitionSeen = false;
	int32 MountPresses = 0;
	int32 GroundedSetupTicks = 0;
	bool bShore = false;
	bool bNortheast = false;
	bool bNortheastDungeons = false;
	bool bGroundActions = false;
	enum class EGroundPhase : uint8 { Settle, TurnPlayback, MoveStart, MoveRelease, MoveStop };
	EGroundPhase GroundPhase = EGroundPhase::Settle;
	int32 GroundLeg = 0;
	int32 GroundIdleFrames = 0;
	float GroundExpectedTurn = 0.0f;
	float GroundTurnStartYaw = 0.0f;
	double GroundPeakSpeed = 0.0;
	double GroundBaseSpeed = 0.0;
	FVector GroundMoveStart = FVector::ZeroVector;
	uint64 GroundActionFrame = 0;
	float GroundActionPosition = 0.0f;
	bool bGroundPlaybackVerified = false;
	TArray<TSharedPtr<FJsonValue>> GroundPlayback;
	TSharedRef<FJsonObject> GroundReport = MakeShared<FJsonObject>();
	TArray<TSharedPtr<FJsonValue>> GroundLegs;
	TSharedPtr<FJsonObject> GroundLegReport;
	int32 StrafeHz = 60;
	bool bArrivalAdjusted = false;
	bool bApproachPace = false;
	TWeakObjectPtr<AScalebornFabRegions> NortheastRegions;
	FVector NortheastDeparture = FVector::ZeroVector;
	FVector NortheastTarget = FVector::ZeroVector;
	FVector RoadPrevious = FVector::ZeroVector;
	TArray<FVector> RoadWaypoints;
	TArray<FVector> OutboundRoadSamples;
	int32 RoadWaypoint = 0;
	int32 RoadFrames = 0;
	int32 RoadGrounded = 0;
	int32 RoadConsecutiveAir = 0;
	int32 RoadLongestAir = 0;
	double RoadDistance = 0.0;
	int32 RoadLeg = 0;
	int32 DungeonIndex = 0;
	int32 Shots = 0;
	int32 Swings = 0;
	int32 RoundsBeforeShot = 0;
	int32 RifleDamageWindows = 0;
	int32 MeleeDamageWindows = 0;
	int32 MeleeReadyFrames = 0;
	bool bDungeonKeyReleased = false;
	bool bDungeonChasing = false;
	bool bDungeonRestLockSeen = false;
	FKey DungeonAttackKey;
	FVector DungeonExterior = FVector::ZeroVector;
	TWeakObjectPtr<AScalebornFabLocationDoor> DungeonDoor;
	TWeakObjectPtr<AActor> DungeonGate;
	TWeakObjectPtr<AScalebornBeachSentry> DungeonTarget;
	TArray<TWeakObjectPtr<AScalebornBeachSentry>> DungeonGuards;
	TArray<float> LastGuardHealth;
	TArray<TSharedPtr<FJsonValue>> DungeonDamageWindows;
	TSharedPtr<FJsonObject> DungeonReport;
	bool bShoreWaypoint = true;
	bool bWaterLandSeen = false;
	bool bIncrementalSeen = false;
	bool bNativeWadeSeen = false;
	int32 StableTicks = 0;
	int32 MovingWetTicks = 0;
	int32 RiseSamples = 0;
	uint64 CadenceFrame = 0;
	uint64 WadeFrame = 0;
	uint64 ObliqueRiseFrame = 0;
	bool bObliqueAdvance = false;
	uint64 RiderRestoredFrame = 0;
	double PreviousWorldTime = 0.0;
	FString StreamingState;
	FString RiseImage;
	FString WadeImage;
	FString DryImage;
	FString RiderImage;
	FKey HeldStrafeKey;
	TArray<double> SteadySpeeds;
	TArray<double> SignedRightSpeeds;
	TArray<TSharedPtr<FJsonValue>> PoseSamples;
	FString StrafeImage;
	TArray<TSharedPtr<FJsonValue>> StrafeReports;
	TSharedRef<FJsonObject> Report = MakeShared<FJsonObject>();
	TSharedRef<FJsonObject> StagedSetup = MakeShared<FJsonObject>();
	TSharedRef<FJsonObject> ShoreReport = MakeShared<FJsonObject>();
	TSharedRef<FJsonObject> NortheastReport = MakeShared<FJsonObject>();
	TArray<TSharedPtr<FJsonValue>> ShoreFrames;

	void Key(FKey Input, bool bPressed) const
	{
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(Input, bPressed ? IE_Pressed : IE_Released, bPressed ? 1.0 : 0.0));
	}

	void GroundWalkAxis(float Value) const
	{
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Gamepad_LeftY, IE_Axis, Value, 1));
	}

	bool ObserveGroundAction(FName Expected, FName Observed)
	{
		if (bGroundPlaybackVerified) return true;
		const FString Asset = FString(TEXT("AS_Dragon_")) + Expected.ToString();
		const FString ExpectedPath = FString::Printf(TEXT("/Game/Dragon/Animations/%s.%s"), *Asset, *Asset);
		float Position = 0.0f;
		const UAnimSequenceBase* Sequence = ActiveSequence(Dragon->GetMesh(), Position);
		if (Observed != Expected || !Sequence || Sequence->GetPathName() != ExpectedPath)
		{
			GroundPlayback.Reset();
			GroundActionFrame = 0;
			return false;
		}
		if (GroundActionFrame && (GFrameCounter != GroundActionFrame + 1 || Position <= GroundActionPosition))
		{
			GroundPlayback.Reset();
		}
		GroundActionFrame = GFrameCounter;
		GroundActionPosition = Position;
		const auto Sample = MakeShared<FJsonObject>();
		Sample->SetNumberField(TEXT("frame"), GFrameCounter);
		Sample->SetStringField(TEXT("action"), Observed.ToString());
		Sample->SetStringField(TEXT("sequence"), Sequence->GetPathName());
		Sample->SetNumberField(TEXT("montage_seconds"), Position);
		Sample->SetNumberField(TEXT("body_yaw_deg"), Dragon->GetActorRotation().Yaw);
		Sample->SetNumberField(TEXT("speed_cm_s"), Dragon->GetVelocity().Size2D());
		GroundPlayback.Add(MakeShared<FJsonValueObject>(Sample));
		bGroundPlaybackVerified = GroundPlayback.Num() >= 3;
		return bGroundPlaybackVerified;
	}

	void ResetGroundPlayback()
	{
		GroundPlayback.Reset();
		GroundActionFrame = 0;
		bGroundPlaybackVerified = false;
	}

	bool TickGroundActions(UWorld& W, double Now)
	{
		const auto* Move = Dragon->GetCharacterMovement();
		const auto* Flight = Dragon->FindComponentByClass<UScalebornFlightAnimComponent>();
		const auto* Ride = Rider->FindComponentByClass<UScalebornRiderAnimationComponent>();
		const auto* Actions = Dragon->FindComponentByClass<UScalebornDragonActionComponent>();
		if (!Move || !Flight || !Ride || !Actions || !Dragon->GetMesh()
			|| PC->GetPawn() != Dragon.Get() || PC->GetViewTarget() != Dragon.Get()
			|| !PC->IsControllingDragon() || Rider->GetAttachParentActor() != Dragon.Get())
		{
			return Finish(false, TEXT("GroundActions lost the mounted dragon, rider, or gameplay camera"));
		}
		if (!Move->IsMovingOnGround() || Move->CurrentFloor.HitResult.GetComponent() != StrafeFloor.Get()
			|| !Move->GetPhysicsVolume() || Move->GetPhysicsVolume()->bWaterVolume || Flight->IsTraversalAnimationPlaying())
		{
			return Finish(false, TEXT("GroundActions dragon left dry fixture support"));
		}
		if (Now - StageWorldStart > 12.0)
		{
			return Finish(false, TEXT("GroundActions timed out waiting for a native grounded action"));
		}

		const FName Action = Actions->GetCurrentAction();
		const double Speed = Move->Velocity.Size2D();
		const bool bTurn = GroundLeg < 2;
		const bool bRun = GroundLeg == 3;
		const FName TurnName(GroundLeg == 0 ? TEXT("Turn_L90") : TEXT("Turn_R90"));
		const FName StartName(bRun ? TEXT("Run_Start") : TEXT("Walk_Start"));
		const FName StopName(bRun ? TEXT("Run_Stop") : TEXT("Walk_Stop"));

		if (GroundPhase == EGroundPhase::Settle)
		{
			const FRotator Body = Dragon->GetActorRotation();
			PC->SetControlRotation(FRotator(0.0, Body.Yaw, 0.0));
			if (!Ride->IsSeated() || PC->IsMoveInputIgnored() || !Action.IsNone() || Speed > 5.0 || !ObserveStreaming(W))
			{
				GroundIdleFrames = 0;
				return true;
			}
			if (++GroundIdleFrames < 12) return true;
			if (GroundLeg == 4)
			{
				GroundReport->SetNumberField(TEXT("dismount_input_frame"), GFrameCounter);
				Key(EKeys::E, true);
				Stage = EStage::DryDismount;
				StageWorldStart = Now;
				return true;
			}
			if (bRun && GroundIdleFrames <= 16)
			{
				// Establish the modifier while still idle so its press cannot trigger the moving Charge action.
				if (GroundIdleFrames == 12) Key(EKeys::LeftShift, true);
				return true;
			}
			GroundLegReport = MakeShared<FJsonObject>();
			GroundLegReport->SetStringField(TEXT("scenario"), bTurn ? TurnName.ToString() : (bRun ? TEXT("Run") : TEXT("Walk")));
			GroundLegReport->SetNumberField(TEXT("input_frame"), GFrameCounter);
			ResetGroundPlayback();
			StageWorldStart = Now;
			if (bTurn)
			{
				GroundTurnStartYaw = Body.Yaw;
				GroundExpectedTurn = GroundLeg == 0 ? -90.0f : 90.0f;
				PC->SetControlRotation(FRotator(0.0, FRotator::NormalizeAxis(Body.Yaw + GroundExpectedTurn * (100.0 / 90.0)), 0.0));
				GroundPhase = EGroundPhase::TurnPlayback;
			}
			else
			{
				GroundMoveStart = Dragon->GetActorLocation();
				GroundPeakSpeed = 0.0;
				GroundBaseSpeed = Move->MaxWalkSpeed;
				if (GroundBaseSpeed * 0.65 <= 355.0)
					return Finish(false, TEXT("GroundActions lacks a usable native walk-stop speed band"));
				GroundLegReport->SetNumberField(TEXT("base_ground_speed_cm_s"), GroundBaseSpeed);
				if (bRun) Key(EKeys::W, true);
				else GroundWalkAxis(0.64f);
				GroundPhase = EGroundPhase::MoveStart;
			}
			return true;
		}

		if (GroundPhase == EGroundPhase::TurnPlayback)
		{
			if (Speed > 20.0) return Finish(false, TEXT("GroundActions quarter turn translated at walking speed"));
			if (!ObserveGroundAction(TurnName, Action) || !Action.IsNone()) return true;
			const double DeltaYaw = FMath::FindDeltaAngleDegrees(GroundTurnStartYaw, Dragon->GetActorRotation().Yaw);
			GroundLegReport->SetNumberField(TEXT("body_yaw_delta_deg"), DeltaYaw);
			GroundLegReport->SetArrayField(TEXT("turn_samples"), GroundPlayback);
			if (FMath::Abs(DeltaYaw - GroundExpectedTurn) > 10.0)
				return Finish(false, TEXT("GroundActions turn montage did not produce the commanded signed quarter turn"));
		}
		else if (GroundPhase == EGroundPhase::MoveStart || GroundPhase == EGroundPhase::MoveRelease)
		{
			GroundPeakSpeed = FMath::Max(GroundPeakSpeed, Speed);
			if (GroundPhase == EGroundPhase::MoveStart)
			{
				if (!bRun) GroundWalkAxis(0.64f);
				if (ObserveGroundAction(StartName, Action))
				{
					GroundLegReport->SetArrayField(TEXT("start_samples"), GroundPlayback);
					GroundPhase = EGroundPhase::MoveRelease;
					StageWorldStart = Now;
				}
				return true;
			}
			const double StopSplit = GroundBaseSpeed * 0.65;
			const bool bReleaseBand = bRun ? Speed > StopSplit + 25.0 : Speed > 330.0 && Speed < StopSplit - 25.0;
			const double Distance = FVector::Dist2D(GroundMoveStart, Dragon->GetActorLocation());
			if (!Action.IsNone() || !bReleaseBand || Distance < 75.0)
			{
				if (!bRun) GroundWalkAxis(0.64f);
				return true;
			}
			GroundLegReport->SetNumberField(TEXT("release_frame"), GFrameCounter);
			GroundLegReport->SetNumberField(TEXT("release_speed_cm_s"), Speed);
			GroundLegReport->SetNumberField(TEXT("run_stop_cutoff_cm_s"), StopSplit);
			GroundLegReport->SetNumberField(TEXT("movement_before_release_cm"), Distance);
			if (bRun) Key(EKeys::W, false);
			else GroundWalkAxis(0.0f);
			ResetGroundPlayback();
			GroundPhase = EGroundPhase::MoveStop;
			StageWorldStart = Now;
			return true;
		}
		else if (GroundPhase == EGroundPhase::MoveStop)
		{
			if (!bRun) GroundWalkAxis(0.0f);
			const FName OtherStop(bRun ? TEXT("Walk_Stop") : TEXT("Run_Stop"));
			if (Action == OtherStop)
			{
				GroundLegReport->SetNumberField(TEXT("other_stop_frame"), GFrameCounter);
				GroundLegReport->SetStringField(TEXT("other_stop_action"), Action.ToString());
				GroundLegReport->SetNumberField(TEXT("other_stop_speed_cm_s"), Speed);
				return Finish(false, TEXT("GroundActions native stop class did not match its playback scenario"));
			}
			if (!ObserveGroundAction(StopName, Action) || !Action.IsNone() || Speed > 5.0) return true;
			GroundLegReport->SetArrayField(TEXT("stop_samples"), GroundPlayback);
			GroundLegReport->SetNumberField(TEXT("peak_speed_cm_s"), GroundPeakSpeed);
			GroundLegReport->SetNumberField(TEXT("rest_speed_cm_s"), Speed);
			if (bRun) Key(EKeys::LeftShift, false);
		}

		GroundLegReport->SetNumberField(TEXT("completed_frame"), GFrameCounter);
		GroundLegs.Add(MakeShared<FJsonValueObject>(GroundLegReport.ToSharedRef()));
		GroundLegReport.Reset();
		++GroundLeg;
		GroundIdleFrames = 0;
		GroundPhase = EGroundPhase::Settle;
		StageWorldStart = Now;
		return true;
	}

#include "ScalebornPackagedBurnedWoodland.inl"

	void Capture(const FString& Filename) const
	{
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
		FScreenshotRequest::RequestScreenshot(Filename, false, false, false, FIntRect(), true);
	}

	bool CaptureOblique(UWorld& W, const TCHAR* Name)
	{
		const auto* Mesh = Dragon->GetMesh();
		const FVector Aim = (Mesh->GetSocketLocation(PawBones[0]) + Mesh->GetSocketLocation(PawBones[1])) * .5;
		const FVector Forward = Dragon->GetActorForwardVector().GetSafeNormal2D();
		const FVector Side(-Forward.Y, Forward.X, 0);
		const FVector Eye = Aim + Forward * 260.0 + Side * 520.0 + FVector(0, 0, 420);
		const FRotator Rotation = (Aim - Eye).Rotation();
		const FVector Center = Dragon->GetActorLocation();
		const uint64 Frame = GFrameCounter;
		FActorSpawnParameters Params;
		Params.ObjectFlags |= RF_Transient;
		auto* Actor = W.SpawnActor<ASceneCapture2D>(Eye, Rotation, Params);
		if (!Actor) return false;
		auto* Camera = Actor->GetCaptureComponent2D();
		Camera->bCaptureEveryFrame = false;
		Camera->bCaptureOnMovement = false;
		Camera->CaptureSource = SCS_FinalColorLDR;
		Camera->FOVAngle = 55.f;
		Camera->TextureTarget = UKismetRenderingLibrary::CreateRenderTarget2D(&W, 960, 540, RTF_RGBA8_SRGB);
		if (!Camera->TextureTarget)
		{
			Actor->Destroy();
			return false;
		}
		Camera->CaptureScene();
		const FColor Texel = UKismetRenderingLibrary::ReadRenderTargetPixel(&W, Camera->TextureTarget, 480, 270);
		const FString Directory = Root / TEXT("Saved/PlanVerification");
		IFileManager::Get().MakeDirectory(*Directory, true);
		UKismetRenderingLibrary::ExportRenderTarget(&W, Camera->TextureTarget, Directory, Name);
		Actor->Destroy();
		auto Evidence = MakeShared<FJsonObject>();
		Evidence->SetNumberField(TEXT("frame"), Frame);
		Evidence->SetNumberField(TEXT("fov"), 55);
		Evidence->SetArrayField(TEXT("eye"), VecJson(Eye));
		Evidence->SetArrayField(TEXT("aim"), VecJson(Aim));
		Evidence->SetStringField(TEXT("center_pixel"), Texel.ToHex());
		ShoreReport->SetObjectField(Name, Evidence);
		return GFrameCounter == Frame && Center.Equals(Dragon->GetActorLocation(), .01)
			&& IFileManager::Get().FileSize(*(Directory / Name)) > 0;
	}

	bool Finish(bool bPassed, const TCHAR* Message)
	{
		if (Dragon.IsValid() && bSavedDragonPhysics)
		{
			Dragon->GetCharacterMovement()->bRunPhysicsWithNoController = bOriginalDragonPhysics;
		}
		if (PC.IsValid())
		{
			if (bInputHeld)
			{
				Key(HeldStrafeKey, false);
				Key(EKeys::RightMouseButton, false);
			}
			Key(EKeys::W, false);
			if (bGroundActions)
			{
				GroundWalkAxis(0.0f);
				Key(EKeys::LeftShift, false);
				Key(EKeys::E, false);
			}
			if (bNortheast)
			{
				for (const FKey& Input : {EKeys::SpaceBar, EKeys::LeftShift, EKeys::Tab, EKeys::LeftControl, EKeys::E})
				{
					Key(Input, false);
				}
				if (bNortheastDungeons)
				{
					for (const FKey& Input : {EKeys::Period, EKeys::Equals, EKeys::LeftMouseButton, EKeys::RightMouseButton, EKeys::LeftAlt})
					{
						Key(Input, false);
					}
				}
			}
		}
		if (bBurnedWoodland)
		{
			if (PC.IsValid())
			{
				WoodlandReleaseFlight();
				Key(EKeys::E, false);
			}
			WoodlandReport->SetArrayField(TEXT("flights"), WoodlandFlights);
			WoodlandReport->SetArrayField(TEXT("walks"), WoodlandWalks);
			WoodlandReport->SetNumberField(TEXT("incomplete_walk_waypoint"), WoodlandWaypoint);
			WoodlandReport->SetArrayField(TEXT("incomplete_walk"), WoodlandSamples);
			Report->SetObjectField(TEXT("burned_woodland"), WoodlandReport);
		}
		Report->SetBoolField(TEXT("passed"), bPassed);
		Report->SetBoolField(TEXT("cooked"), FPlatformProperties::RequiresCookedData());
		Report->SetStringField(TEXT("message"), Message);
		Report->SetObjectField(TEXT("staged_setup"), StagedSetup);
		Report->SetArrayField(TEXT("aimed_strafe"), StrafeReports);
		Report->SetArrayField(TEXT("partial_pose_samples"), PoseSamples);
		if (bShore)
		{
			ShoreReport->SetArrayField(TEXT("route_frames"), MoveTemp(ShoreFrames));
			ShoreReport->SetNumberField(TEXT("moving_wet_ticks"), MovingWetTicks);
			ShoreReport->SetNumberField(TEXT("rise_samples"), RiseSamples);
			ShoreReport->SetBoolField(TEXT("water_land_seen"), bWaterLandSeen);
			ShoreReport->SetBoolField(TEXT("incremental_seen"), bIncrementalSeen);
			ShoreReport->SetBoolField(TEXT("native_wade_seen"), bNativeWadeSeen);
			Report->SetObjectField(TEXT("shore"), ShoreReport);
		}
		if (bNortheast)
		{
			NortheastReport->SetNumberField(TEXT("road_observed_frames"), RoadFrames);
			NortheastReport->SetNumberField(TEXT("road_grounded_frames"), RoadGrounded);
			NortheastReport->SetNumberField(TEXT("road_longest_air_frames"), RoadLongestAir);
			NortheastReport->SetNumberField(TEXT("road_distance_cm"), RoadDistance);
			NortheastReport->SetNumberField(TEXT("road_waypoints_reached"), RoadWaypoint);
			Report->SetObjectField(TEXT("northeast"), NortheastReport);
		}
		if (bGroundActions)
		{
			GroundReport->SetArrayField(TEXT("completed_legs"), GroundLegs);
			GroundReport->SetNumberField(TEXT("leg_index"), GroundLeg);
			GroundReport->SetNumberField(TEXT("phase"), static_cast<int32>(GroundPhase));
			if (GroundLegReport.IsValid())
			{
				GroundLegReport->SetArrayField(TEXT("last_pending_samples"), GroundPlayback);
				if (Dragon.IsValid())
				{
					GroundLegReport->SetNumberField(TEXT("last_speed_cm_s"), Dragon->GetVelocity().Size2D());
					if (const auto* Move = Dragon->GetCharacterMovement())
						GroundLegReport->SetArrayField(TEXT("last_move_input"), VecJson(Move->GetLastInputVector()));
					const auto* Actions = Dragon->FindComponentByClass<UScalebornDragonActionComponent>();
					if (Actions) GroundLegReport->SetStringField(TEXT("last_native_action"), Actions->GetCurrentAction().ToString());
				}
				GroundReport->SetObjectField(TEXT("pending_leg"), GroundLegReport);
			}
			Report->SetObjectField(TEXT("ground_actions"), GroundReport);
		}
		Report->SetNumberField(TEXT("mount_presses"), MountPresses);
		Report->SetBoolField(TEXT("mount_transition_seen"), bMountTransitionSeen);
		if (PC.IsValid())
		{
			Report->SetStringField(TEXT("final_pawn"), GetNameSafe(PC->GetPawn()));
			Report->SetStringField(TEXT("final_view_target"), GetNameSafe(PC->GetViewTarget()));
		}
		if (Rider.IsValid()) Report->SetArrayField(TEXT("final_rider_cm"), VecJson(Rider->GetActorLocation()));
		if (Dragon.IsValid()) Report->SetArrayField(TEXT("final_dragon_cm"), VecJson(Dragon->GetActorLocation()));

		FString JsonText;
		const auto Writer = TJsonWriterFactory<>::Create(&JsonText);
		FJsonSerializer::Serialize(Report, Writer);
		const FString OutPath = Root / TEXT("Saved/PlanVerification/packaged_locomotion_acceptance.json");
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(OutPath), true);
		const bool bSaved = FFileHelper::SaveStringToFile(JsonText, *OutPath);
		UE_LOG(LogTemp, Display, TEXT("SCALEBORN_PACKAGED_LOCOMOTION %s %s"), (bPassed && bSaved) ? TEXT("PASS") : TEXT("FAIL"), Message);
		FPlatformMisc::RequestExitWithStatus(false, (bPassed && bSaved) ? 0 : 1);
		return false;
	}

	bool ObserveStreaming(const UWorld& W)
	{
		FString Current;
		bool bPending = false;
		for (const ULevelStreaming* Level : W.GetStreamingLevels())
		{
			if (!Level) continue;
			bPending |= Level->IsStreamingStatePending();
			Current += FString::Printf(TEXT("%s=%d;"), *Level->GetWorldAssetPackageName(), int32(Level->GetLevelStreamingState()));
		}
		const bool bStable = !bPending && !Current.IsEmpty() && Current == StreamingState;
		StreamingState = MoveTemp(Current);
		return bStable;
	}

	bool TickShore(UWorld& W, double Now, float Delta)
	{
		const bool bContiguous = GFrameCounter == PrevFrame + 1;
		const double Elapsed = Now - PreviousWorldTime;
		PrevFrame = GFrameCounter;
		PreviousWorldTime = Now;
		auto* Move = Dragon->GetCharacterMovement();
		const auto* Animation = Rider->FindComponentByClass<UScalebornRiderAnimationComponent>();
		auto* Flight = Dragon->FindComponentByClass<UScalebornFlightAnimComponent>();
		if (!Flight || !Animation || !Animation->IsSeated() || !PC->IsControllingDragon()
			|| PC->GetViewTarget() != Dragon.Get() || Rider->GetAttachParentActor() != Dragon.Get())
		{
			return Finish(false, TEXT("Shore replay lost the mounted gameplay camera or a required component"));
		}
		if (Stage == EStage::ShoreQuiet)
		{
			const bool bStreamSettled = ObserveStreaming(W);
			const bool bSettled = bContiguous && FMath::IsNearlyEqual(Elapsed, 1.0 / 30.0, .0001)
				&& FMath::IsNearlyEqual(Delta, 1.f / 30.f, .0001f) && bStreamSettled
				&& !Animation->IsRideTransitionActive() && Dragon->GetVelocity().Size2D() <= 5.0;
			StableTicks = bSettled ? StableTicks + 1 : 0;
			if (StableTicks < 60) return Now - StageWorldStart < 90.0 || Finish(false, TEXT("Mounted 30 Hz streaming did not settle"));
			CadenceFrame = GFrameCounter;
			ShoreReport->SetNumberField(TEXT("quiet_first_frame"), CadenceFrame - StableTicks + 1);
			ShoreReport->SetNumberField(TEXT("quiet_last_frame"), CadenceFrame);
			ShoreReport->SetStringField(TEXT("settled_streaming_levels"), StreamingState);
			FApp::SetFixedDeltaTime(1.0 / 60.0);
			Stage = EStage::ShoreCadence;
			return true;
		}
		if (!bContiguous || !FMath::IsNearlyEqual(Elapsed, 1.0 / 60.0, .0001)
			|| !FMath::IsNearlyEqual(Delta, 1.f / 60.f, .0001f))
		{
			return Finish(false, TEXT("Shore world time or frame sequence broke after the 60 Hz handoff"));
		}
		const FVector Entry(-10250, 3100, 178 + Dragon->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		if (Stage == EStage::ShoreCadence)
		{
			if (GFrameCounter == CadenceFrame + 1) ShoreReport->SetNumberField(TEXT("first_60hz_frame"), GFrameCounter);
			if (GFrameCounter < CadenceFrame + 3) return true;
			Dragon->SetActorLocationAndRotation(Entry + FVector(0, 0, 1300), FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
			PC->SetControlRotation(FRotator::ZeroRotator);
			Move->SetMovementMode(MOVE_Flying);
			Move->StopMovementImmediately();
			StableTicks = 0;
			Stage = EStage::ShoreStream;
			StageWorldStart = Now;
			return true;
		}
		if (Stage == EStage::ShoreStream)
		{
			StableTicks = ObserveStreaming(W) ? StableTicks + 1 : 0;
			if (StableTicks < 60) return Now - StageWorldStart < 45.0 || Finish(false, TEXT("Bay collision streaming did not settle"));
			ShoreReport->SetArrayField(TEXT("air_entry_cm"), VecJson(Entry));
			Dragon->SetActorLocationAndRotation(Entry, FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
			Move->SetMovementMode(MOVE_Flying);
			Move->Velocity = FVector(0, 0, -160);
			Stage = EStage::ShoreWater;
			StageWorldStart = Now;
			return true;
		}
		const APhysicsVolume* Volume = Move->GetPhysicsVolume();
		const bool bWet = Volume && Volume->bWaterVolume;
		const FName Clip = Flight->GetActiveTraversalAnimation();
		if (Stage == EStage::ShoreWater)
		{
			bWaterLandSeen |= Flight->IsTakingOff();
			if (!bWaterLandSeen || Flight->IsTakingOff() || !Move->IsSwimming() || !bWet)
				return Now - StageWorldStart < 15.0 || Finish(false, TEXT("Dragon failed to enter swimming from the bay approach"));
			Stage = EStage::ShoreDrive;
			StageWorldStart = Now;
		}
		const FVector At = Dragon->GetActorLocation();
		const bool bGround = Move->IsMovingOnGround();
		if (Stage == EStage::ShoreDrive)
		{
			const auto Floor = Move->CurrentFloor.HitResult.GetComponent();
			float Progress = 0.f;
			const uint32 Rise = Flight->GetIncrementalShoreRiseProgress(Progress);
			bIncrementalSeen |= Rise != 0;
			RiseSamples += Rise != 0 ? 1 : 0;
			bNativeWadeSeen |= bIncrementalSeen && bGround && Clip == FName(TEXT("Swim_ToWade"));
			if (bNativeWadeSeen && !WadeFrame) WadeFrame = GFrameCounter;
			if (Move->IsSwimming() && bWet && Dragon->GetVelocity().Size2D() > 10.0) ++MovingWetTicks;
			auto Frame = MakeShared<FJsonObject>();
			Frame->SetNumberField(TEXT("frame"), GFrameCounter);
			Frame->SetNumberField(TEXT("dt"), Delta);
			Frame->SetArrayField(TEXT("dragon_cm"), VecJson(At));
			Frame->SetStringField(TEXT("clip"), Clip.ToString());
			Frame->SetNumberField(TEXT("rise_generation"), Rise);
			Frame->SetNumberField(TEXT("rise_progress"), Progress);
			Frame->SetBoolField(TEXT("grounded"), bGround);
			Frame->SetBoolField(TEXT("water"), bWet);
			if (bGround && Floor) Frame->SetStringField(TEXT("floor"), Floor->GetPathName());
			if (Rise != 0 || (bIncrementalSeen && bGround))
			{
				auto Paws = MakeShared<FJsonObject>();
				auto Support = MakeShared<FJsonObject>();
				const auto* Mesh = Dragon->GetMesh();
				FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornPackagedShorePaw), true, Dragon.Get());
				Query.AddIgnoredActor(Rider.Get());
				for (const FName Bone : PawBones)
				{
					const FVector Paw = Mesh->GetSocketLocation(Bone);
					Paws->SetArrayField(Bone.ToString(), VecJson(Paw));
					FHitResult Hit;
					if (W.LineTraceSingleByChannel(Hit, Paw + FVector(0, 0, 140), Paw - FVector(0, 0, 160), ECC_Visibility, Query)
						&& Hit.GetComponent())
					{
						auto Probe = MakeShared<FJsonObject>();
						Probe->SetStringField(TEXT("component"), Hit.GetComponent()->GetPathName());
						Probe->SetNumberField(TEXT("bone_clearance_cm"), Paw.Z - Hit.ImpactPoint.Z);
						Support->SetObjectField(Bone.ToString(), Probe);
					}
				}
				Frame->SetObjectField(TEXT("paws_cm"), Paws);
				Frame->SetObjectField(TEXT("paw_support"), Support);
			}
			if (Rise != 0 && Progress >= .42f && RiseImage.IsEmpty())
			{
				RiseImage = Root / TEXT("Saved/PlanVerification/shore_rise.png");
				Capture(RiseImage);
				ShoreReport->SetNumberField(TEXT("rise_capture_request_frame"), GFrameCounter);
			}
			if (RiseSamples == 7 && !ObliqueRiseFrame)
			{
				if (!CaptureOblique(W, TEXT("shore_oblique_rise.png")))
					return Finish(false, TEXT("Oblique shore rise did not render in the sampled frame"));
				ObliqueRiseFrame = GFrameCounter;
			}
			if (ObliqueRiseFrame && GFrameCounter == ObliqueRiseFrame + 12)
			{
				bObliqueAdvance = CaptureOblique(W, TEXT("shore_oblique_advance.png"));
				if (!bObliqueAdvance) return Finish(false, TEXT("Oblique shore advance did not render in the sampled frame"));
			}
			if (WadeFrame && GFrameCounter == WadeFrame + 8)
			{
				WadeImage = Root / TEXT("Saved/PlanVerification/shore_wade.png");
				Capture(WadeImage);
				ShoreReport->SetNumberField(TEXT("wade_capture_request_frame"), GFrameCounter);
			}
			ShoreFrames.Add(MakeShared<FJsonValueObject>(Frame));
			const FVector Endpoint(-9280, 4100, 0);
			const FVector Waypoint(-10550, 4100, 0);
			if (FVector::Dist2D(At, Waypoint) < 120) bShoreWaypoint = false;
			if (FVector::Dist2D(At, Endpoint) < 120.0 && bGround && !bWet)
			{
				if (!bIncrementalSeen || !bNativeWadeSeen || MovingWetTicks < 10)
					return Finish(false, TEXT("Dry endpoint was reached without the verified incremental wade"));
				StableTicks = 0;
				Stage = EStage::ShoreRest;
				StageWorldStart = Now;
			}
			else
			{
				Dragon->AddMovementInput(((bShoreWaypoint ? Waypoint : Endpoint) - At).GetSafeNormal2D(), .65f, false);
				return Now - StageWorldStart < 14.0 || Finish(false, TEXT("Mounted dragon did not reach the dry shore endpoint"));
			}
		}
		StableTicks = bGround && !bWet && Dragon->GetVelocity().Size() < 10.0 ? StableTicks + 1 : 0;
		if (StableTicks < 8) return Now - StageWorldStart < 15.0 || Finish(false, TEXT("Dragon did not rest on dry ground"));
		DryImage = Root / TEXT("Saved/PlanVerification/shore_before_e.png");
		Capture(DryImage);
		Key(EKeys::E, true);
		ShoreReport->SetNumberField(TEXT("ordinary_e_pressed_frame"), GFrameCounter);
		Stage = EStage::DryDismount;
		StageWorldStart = Now;
		return true;
	}

	void SetNortheastStage(EStage Next, double Now)
	{
		Stage = Next;
		StageWorldStart = Now;
	}

	void FaceNortheastDirection(const FVector& Direction)
	{
		PC->SetControlRotation(FRotator(0.0, Direction.Rotation().Yaw, 0.0));
	}

	void StartNortheastRoad(TConstArrayView<FVector> Targets, double Now)
	{
		RoadWaypoints.Reset();
		RoadWaypoint = RoadFrames = RoadGrounded = RoadConsecutiveAir = RoadLongestAir = 0;
		RoadDistance = 0.0;
		RoadPrevious = Rider->GetActorLocation();
		FVector Previous = RoadPrevious;
		for (const FVector& Target : Targets)
		{
			const int32 Segments = FMath::Max(1, FMath::CeilToInt(FVector::Dist2D(Previous, Target) / 550.0));
			for (int32 Segment = 1; Segment <= Segments; ++Segment)
			{
				RoadWaypoints.Add(FMath::Lerp(Previous, Target, static_cast<double>(Segment) / Segments));
			}
			Previous = Target;
		}
		Key(EKeys::W, true);
		Key(EKeys::LeftShift, true);
		SetNortheastStage(EStage::NortheastRoad, Now);
	}

	void StartDungeonState(EStage Next, const FKey& Input, double Now)
	{
		bDungeonKeyReleased = false;
		Key(Input, true);
		SetNortheastStage(Next, Now);
	}

	void ReleaseDungeonKey(const FKey& Input, double Elapsed)
	{
		if (!bDungeonKeyReleased && Elapsed >= .1)
		{
			Key(Input, false);
			bDungeonKeyReleased = true;
		}
	}

	FName DungeonActorTag(const TCHAR* Suffix) const
	{
		return FName(*(FString(TEXT("ScalebornNortheast")) + (DungeonIndex == 0 ? TEXT("Tomb") : TEXT("Crypt")) + Suffix));
	}

	AActor* FindDungeonActor(FName Tag) const
	{
		for (TActorIterator<AActor> It(World.Get()); It; ++It)
		{
			if (It->ActorHasTag(Tag)) return *It;
		}
		return nullptr;
	}

	bool WalkDungeonTarget(const FVector& Target, double Tolerance)
	{
		const FVector Delta = Target - Rider->GetActorLocation();
		if (Delta.Size2D() > Tolerance)
		{
			FaceNortheastDirection(Delta);
			return false;
		}
		Key(EKeys::W, false);
		Key(EKeys::LeftShift, false);
		Rider->GetCharacterMovement()->StopMovementImmediately();
		return true;
	}

	bool DungeonAttackReady(const UScalebornRiderAnimationComponent& Animation) const
	{
		if (!Rider->GetCharacterMovement()->IsMovingOnGround()) return false;
		const FString Clip = Animation.GetActiveRiderAnimation().ToString();
		for (const TCHAR* Token : {TEXT("attack"), TEXT("swordsweep"), TEXT("guard"), TEXT("blocking"), TEXT("hit_"),
			TEXT("hitleft"), TEXT("hitright"), TEXT("impact"), TEXT("wobbling"), TEXT("fall"), TEXT("recover"),
			TEXT("grounddown"), TEXT("counter"), TEXT("parry")})
		{
			if (Clip.Contains(Token)) return false;
		}
		return true;
	}

	AScalebornBeachSentry* ChooseDungeonTarget(bool bRifle) const
	{
		AScalebornBeachSentry* Chosen = nullptr;
		double Best = TNumericLimits<double>::Max();
		const FVector At = Rider->GetActorLocation();
		const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(NortheastDungeonAim), false, Rider.Get());
		for (const auto& Guard : DungeonGuards)
		{
			if (!Guard.IsValid() || Guard->GetHealth() <= 0.0f) continue;
			const auto Role = Guard->GetBeachRole();
			const double Distance = FVector::Dist2D(At, Guard->GetActorLocation());
			const double Priority = Role == EScalebornBeachRole::Archer ? 0.0 : (Role == EScalebornBeachRole::Shield ? 1.0 : 2.0);
			if (bRifle)
			{
				FHitResult Hit;
				if (Role == EScalebornBeachRole::Shield
					|| !World->LineTraceSingleByChannel(Hit, Eye, Guard->GetActorLocation(), ECC_Visibility, Query)
					|| Hit.GetActor() != Guard.Get()) continue;
			}
			const double Score = Distance + (bRifle || Distance <= 260.0 ? Priority * 10000.0 : 100000.0);
			if (Score < Best)
			{
				Chosen = Guard.Get();
				Best = Score;
			}
		}
		return Chosen;
	}

	void SampleDungeonDamage(bool bRifle, int32 RoundsSpent, FName Clip)
	{
		for (int32 Index = 0; Index < DungeonGuards.Num(); ++Index)
		{
			const auto& Guard = DungeonGuards[Index];
			if (!Guard.IsValid()) continue;
			const float Health = Guard->GetHealth();
			if (Health < LastGuardHealth[Index])
			{
				const auto Evidence = MakeShared<FJsonObject>();
				Evidence->SetBoolField(TEXT("rifle_window"), bRifle);
				Evidence->SetStringField(TEXT("guard"), Guard->GetName());
				Evidence->SetNumberField(TEXT("hp_before"), LastGuardHealth[Index]);
				Evidence->SetNumberField(TEXT("hp_after"), Health);
				Evidence->SetNumberField(TEXT("rounds_spent"), RoundsSpent);
				Evidence->SetStringField(TEXT("rider_clip"), Clip.ToString());
				DungeonDamageWindows.Add(MakeShared<FJsonValueObject>(Evidence));
				if (bRifle && RoundsSpent > 0) ++RifleDamageWindows;
				if (!bRifle) ++MeleeDamageWindows;
			}
			LastGuardHealth[Index] = Health;
		}
		DungeonReport->SetArrayField(TEXT("damage_windows"), DungeonDamageWindows);
	}

	bool StartDungeonApproach(double Now)
	{
		DungeonIndex = RoadLeg - 1;
		const FName Tag = DungeonIndex == 0 ? TEXT("ScalebornHiddenTombEntrance") : TEXT("ScalebornCryptForgeEntrance");
		DungeonDoor.Reset();
		for (TActorIterator<AScalebornFabLocationDoor> It(World.Get()); It; ++It)
		{
			if (!It->ActorHasTag(Tag)) continue;
			DungeonDoor = *It;
			break;
		}
		if (!DungeonDoor.IsValid()) return Finish(false, TEXT("Northeast destination has no streamed exterior door"));
		DungeonExterior = DungeonDoor->GetActorLocation();
		DungeonReport = MakeShared<FJsonObject>();
		NortheastReport->SetObjectField(DungeonIndex == 0 ? TEXT("hidden_tomb") : TEXT("cryptforge"), DungeonReport);
		DungeonReport->SetArrayField(TEXT("exterior_door_cm"), VecJson(DungeonExterior));
		DungeonTarget.Reset();
		DungeonDamageWindows.Reset();
		Shots = Swings = RifleDamageWindows = MeleeDamageWindows = MeleeReadyFrames = 0;
		bDungeonChasing = false;
		bDungeonRestLockSeen = false;
		FaceNortheastDirection(DungeonExterior + DungeonDoor->GetActorForwardVector() * 145.0 - Rider->GetActorLocation());
		Key(EKeys::W, true);
		SetNortheastStage(EStage::DungeonApproach, Now);
		return true;
	}

	void StartCryptRoad(double Now)
	{
		static const FVector Junction(381240, 480695, 0);
		static const FVector CryptBranch(373530, 477570, 0);
		auto ClosestOutboundSample = [this](const FVector& Anchor)
		{
			int32 Closest = INDEX_NONE;
			double Best = TNumericLimits<double>::Max();
			for (int32 Index = 0; Index < OutboundRoadSamples.Num(); ++Index)
			{
				const double Distance = FVector::DistSquared2D(Anchor, OutboundRoadSamples[Index]);
				if (Distance < Best)
				{
					Closest = Index;
					Best = Distance;
				}
			}
			return Closest;
		};
		TArray<FVector> Targets{FVector(385605, 474002, 0), FVector(383866, 477063, 0), FVector(381251, 480648, 0)};
		const int32 First = ClosestOutboundSample(Junction);
		const int32 Last = ClosestOutboundSample(CryptBranch);
		for (int32 Index = First; Index >= Last && OutboundRoadSamples.IsValidIndex(Index); --Index)
		{
			Targets.Add(OutboundRoadSamples[Index]);
		}
		Targets.Add(CryptBranch);
		Targets.Emplace(374290, 478140, 0);
		RoadLeg = 2;
		StartNortheastRoad(Targets, Now);
	}

	bool TickDungeon(double Now)
	{
		const double Elapsed = Now - StageWorldStart;
		const FVector At = Rider->GetActorLocation();
		auto* const Movement = Rider->GetCharacterMovement();
		const auto* const Actions = Rider->FindComponentByClass<UScalebornRiderActionComponent>();
		const auto* const Animation = Rider->FindComponentByClass<UScalebornRiderAnimationComponent>();
		const auto* const Stats = PC->GetFabGameplay();
		const TCHAR* Title = DungeonIndex == 0 ? TEXT("Hidden Tomb") : TEXT("CryptForge");
		if (!Actions || !Animation || !Stats || Stats->GetHealth() <= 0.0f || PC->GetPawn() != Rider.Get())
			return Finish(false, TEXT("Scarlett fell or lost possession during the Northeast dungeon replay"));
		DungeonReport->SetStringField(TEXT("state"), FString::FromInt(static_cast<int32>(Stage)));
		DungeonReport->SetNumberField(TEXT("rider_health"), Stats->GetHealth());
		DungeonReport->SetNumberField(TEXT("rifle_shots"), Shots);
		DungeonReport->SetNumberField(TEXT("melee_attempts"), Swings);
		switch (Stage)
		{
		case EStage::DungeonApproach:
			if (!DungeonDoor.IsValid()) return Finish(false, TEXT("No authored exterior dungeon door"));
			if (!WalkDungeonTarget(DungeonExterior + DungeonDoor->GetActorForwardVector() * 145.0, 85.0))
				return Elapsed < 25.0 || Finish(false, TEXT("Rider stalled on the physical dungeon approach"));
			FaceNortheastDirection(-DungeonDoor->GetActorForwardVector());
			if (!Movement->IsMovingOnGround() || !PC->GetTraversalPrompt().Contains(Title))
				return Elapsed < 25.0 || Finish(false, TEXT("Dungeon entrance prompt was unavailable"));
			StartDungeonState(EStage::DungeonEnter, EKeys::E, Now);
			return true;
		case EStage::DungeonEnter:
		{
			ReleaseDungeonKey(EKeys::E, Elapsed);
			if (FMath::Abs(At.Z - DungeonExterior.Z) <= 15000.0 || !Movement->IsMovingOnGround())
				return Elapsed < 95.0 || Finish(false, TEXT("Ordinary E did not place Scarlett on the interior floor"));
			DungeonGate = FindDungeonActor(DungeonActorTag(TEXT("Gate")));
			if (!DungeonGate.IsValid() || !FindDungeonActor(DungeonActorTag(TEXT("Floor"))))
				return Finish(false, TEXT("Dungeon floor or encounter gate was unavailable"));
			FVector GateCenter, GateExtent;
			DungeonGate->GetActorBounds(false, GateCenter, GateExtent);
			GateCenter.Z = At.Z;
			FHitResult GateHit;
			const FCollisionQueryParams Query(SCENE_QUERY_STAT(NortheastDungeonGate), false, Rider.Get());
			if (!World->LineTraceSingleByChannel(GateHit, GateCenter - FVector(150, 0, 0), GateCenter + FVector(150, 0, 0), ECC_Visibility, Query)
				|| GateHit.GetActor() != DungeonGate.Get()) return Finish(false, TEXT("The dungeon gate did not block entry before combat"));
			DungeonReport->SetBoolField(TEXT("entered_grounded_and_gate_blocked"), true);
			DungeonGuards.Reset();
			LastGuardHealth.Reset();
			const FName GuardTag = DungeonActorTag(TEXT("Guard"));
			for (TActorIterator<AScalebornBeachSentry> It(World.Get()); It; ++It)
			{
				if (!It->ActorHasTag(GuardTag)) continue;
				DungeonGuards.Add(*It);
				LastGuardHealth.Add(It->GetHealth());
			}
			TArray<float> InitialHealth = LastGuardHealth;
			InitialHealth.Sort();
			if (InitialHealth != TArray<float>{90.0f, 145.0f, 160.0f})
				return Finish(false, TEXT("Dungeon did not spawn its three full-health guards"));
			DungeonReport->SetNumberField(TEXT("starting_rider_health"), Stats->GetHealth());
			StartDungeonState(EStage::DungeonRifleEquip, EKeys::Period, Now);
			return true;
		}
		case EStage::DungeonRifleEquip:
			ReleaseDungeonKey(EKeys::Period, Elapsed);
			if (!bDungeonKeyReleased || Actions->GetEquippedWeapon() != EScalebornRiderWeapon::Rifle)
				return Elapsed < 8.0 || Finish(false, TEXT("Dungeon rifle equip did not complete"));
			Key(EKeys::RightMouseButton, true);
			SetNortheastStage(EStage::DungeonRifleAim, Now);
			return true;
		case EStage::DungeonRifleAim:
			if (!DungeonTarget.IsValid() || DungeonTarget->GetHealth() <= 0.0f) DungeonTarget = ChooseDungeonTarget(true);
			if (!DungeonTarget.IsValid() || Actions->GetLoadedRounds() == 0 || Shots >= 14)
			{
				if (Elapsed < .5) return true;
				if (RifleDamageWindows == 0) return Finish(false, TEXT("Dungeon rifle did not damage a live guard"));
				Key(EKeys::RightMouseButton, false);
				StartDungeonState(EStage::DungeonSwordEquip, EKeys::Equals, Now);
				return true;
			}
			PC->SetControlRotation((DungeonTarget->GetActorLocation() - PC->PlayerCameraManager->GetCameraLocation()).Rotation());
			if (Elapsed < .27 || !DungeonAttackReady(*Animation))
				return Elapsed < 8.0 || Finish(false, TEXT("Dungeon rifle did not find a grounded attack window"));
			RoundsBeforeShot = Actions->GetLoadedRounds();
			StartDungeonState(EStage::DungeonRifleShot, EKeys::LeftMouseButton, Now);
			return true;
		case EStage::DungeonRifleShot:
			if (DungeonTarget.IsValid() && DungeonTarget->GetHealth() > 0.0f)
				PC->SetControlRotation((DungeonTarget->GetActorLocation() - PC->PlayerCameraManager->GetCameraLocation()).Rotation());
			SampleDungeonDamage(true, RoundsBeforeShot - Actions->GetLoadedRounds(), Animation->GetActiveRiderAnimation());
			if (Elapsed < 1.2) return true;
			Key(EKeys::LeftMouseButton, false);
			++Shots;
			DungeonTarget.Reset();
			SetNortheastStage(EStage::DungeonRifleAim, Now);
			return true;
		case EStage::DungeonSwordEquip:
			ReleaseDungeonKey(EKeys::Equals, Elapsed);
			if (Elapsed < 1.0 || Actions->GetEquippedWeapon() != EScalebornRiderWeapon::GreatSword)
				return Elapsed < 8.0 || Finish(false, TEXT("Dungeon greatsword equip did not complete"));
			DungeonTarget.Reset();
			SetNortheastStage(EStage::DungeonChase, Now);
			return true;
		case EStage::DungeonChase:
		{
			if (!DungeonTarget.IsValid() || DungeonTarget->GetHealth() <= 0.0f) DungeonTarget = ChooseDungeonTarget(false);
			if (!DungeonTarget.IsValid())
			{
				if (MeleeDamageWindows == 0 || LastGuardHealth.ContainsByPredicate([](float Health) { return Health > 0.0f; }))
					return Finish(false, TEXT("Missing melee damage evidence or a live dungeon guard"));
				Key(EKeys::W, false);
				Key(EKeys::RightMouseButton, false);
				SetNortheastStage(EStage::DungeonGate, Now);
				return true;
			}
			if (!bDungeonChasing) Key(EKeys::RightMouseButton, false);
			const FVector Delta = DungeonTarget->GetActorLocation() - At;
			FaceNortheastDirection(Delta);
			const FVector Step = At + Delta.GetSafeNormal2D() * 75.0;
			const double ProbeLength = Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 95.0;
			FHitResult Floor;
			FCollisionQueryParams Query(SCENE_QUERY_STAT(NortheastMeleeFloor), false, Rider.Get());
			Query.AddIgnoredActor(DungeonTarget.Get());
			if (Delta.Size2D() > 155.0 && Elapsed < 1.2
				&& World->LineTraceSingleByChannel(Floor, Step, Step - FVector(0, 0, ProbeLength), ECC_Visibility, Query))
			{
				if (!bDungeonChasing) Key(EKeys::W, true);
				bDungeonChasing = true;
				return true;
			}
			Key(EKeys::W, false);
			bDungeonChasing = false;
			Movement->StopMovementImmediately();
			SetNortheastStage(EStage::DungeonMeleeReady, Now);
			return true;
		}
		case EStage::DungeonMeleeReady:
			if (++MeleeReadyFrames >= 3600 || Swings >= 100) return Finish(false, TEXT("Dungeon greatsword did not finish the live encounter"));
			if (DungeonTarget.IsValid() && DungeonTarget->GetHealth() > 0.0f)
			{
				const FVector Delta = DungeonTarget->GetActorLocation() - At;
				FaceNortheastDirection(Delta);
				if (Delta.Size2D() <= 220.0 && DungeonAttackReady(*Animation))
				{
					DungeonAttackKey = DungeonTarget->GetBeachRole() == EScalebornBeachRole::Shield || Swings % 3 == 2 ? EKeys::LeftAlt : EKeys::LeftMouseButton;
					++Swings;
					StartDungeonState(EStage::DungeonSwing, DungeonAttackKey, Now);
					return true;
				}
				if (Elapsed < .6) return true;
			}
			DungeonTarget.Reset();
			SetNortheastStage(EStage::DungeonChase, Now);
			return true;
		case EStage::DungeonSwing:
			ReleaseDungeonKey(DungeonAttackKey, Elapsed);
			if (Elapsed >= .2 && Elapsed < .24) Key(EKeys::RightMouseButton, true);
			SampleDungeonDamage(false, 0, Animation->GetActiveRiderAnimation());
			if (Elapsed < 1.27) return true;
			DungeonTarget.Reset();
			SetNortheastStage(EStage::DungeonChase, Now);
			return true;
		case EStage::DungeonGate:
			if (DungeonGate.IsValid() && DungeonGate->GetActorEnableCollision())
				return Elapsed < 30.0 || Finish(false, TEXT("Dungeon gate did not open after weapon combat"));
			DungeonReport->SetBoolField(TEXT("gate_open"), true);
			DungeonReport->SetNumberField(TEXT("rifle_damage_windows"), RifleDamageWindows);
			DungeonReport->SetNumberField(TEXT("melee_damage_windows"), MeleeDamageWindows);
			DungeonReport->SetNumberField(TEXT("health_before_hearth"), Stats->GetHealth());
			Key(EKeys::W, true);
			Key(EKeys::LeftShift, true);
			SetNortheastStage(EStage::DungeonHearthWalk, Now);
			return true;
		case EStage::DungeonHearthWalk:
		{
			const AActor* Hearth = FindDungeonActor(DungeonActorTag(TEXT("Hearth")));
			if (!Hearth || !WalkDungeonTarget(Hearth->GetActorLocation(), 105.0))
				return Elapsed < 30.0 || Finish(false, TEXT("Dungeon hearth could not be reached on foot"));
			FaceNortheastDirection(Hearth->GetActorLocation() - At);
			if (!PC->GetTraversalPrompt().Contains(TEXT("Rest by the hearth")) || Stats->GetHealth() >= Stats->GetMaxHealth())
				return Elapsed < 30.0 || Finish(false, TEXT("Dungeon hearth was not available to the wounded rider"));
			StartDungeonState(EStage::DungeonHearthRest, EKeys::E, Now);
			return true;
		}
		case EStage::DungeonHearthRest:
			ReleaseDungeonKey(EKeys::E, Elapsed);
			bDungeonRestLockSeen |= PC->IsMoveInputIgnored() && Animation->GetActiveRiderAnimation() == TEXT("Fab/Camp/RestByFire");
			if (!bDungeonKeyReleased || !bDungeonRestLockSeen || PC->IsMoveInputIgnored() || Stats->GetHealth() < Stats->GetMaxHealth())
				return Elapsed < 30.0 || Finish(false, TEXT("Ordinary E did not complete the dungeon hearth rest and restore movement"));
			DungeonReport->SetNumberField(TEXT("health_after_hearth"), Stats->GetHealth());
			DungeonReport->SetNumberField(TEXT("rest_seconds"), Elapsed);
			Key(EKeys::W, true);
			Key(EKeys::LeftShift, true);
			SetNortheastStage(EStage::DungeonExitWalk, Now);
			return true;
		case EStage::DungeonExitWalk:
		{
			const AActor* Exit = nullptr;
			for (TActorIterator<AActor> It(World.Get()); It; ++It)
			{
				if (It->ActorHasTag(TEXT("ScalebornLocationExit")) && FMath::Abs(It->GetActorLocation().Z - At.Z) < 400.0)
				{
					Exit = *It;
					break;
				}
			}
			if (Exit) DungeonReport->SetArrayField(TEXT("exit_marker_cm"), VecJson(Exit->GetActorLocation()));
			DungeonReport->SetStringField(TEXT("exit_prompt"), PC->GetTraversalPrompt());
			if (!Exit || !WalkDungeonTarget(Exit->GetActorLocation(), 115.0) || !PC->GetTraversalPrompt().Contains(TEXT("Return to Northeast Reach")))
				return Elapsed < 30.0 || Finish(false, TEXT("Dungeon exit was not reachable through the open gate"));
			StartDungeonState(EStage::DungeonExit, EKeys::E, Now);
			return true;
		}
		case EStage::DungeonExit:
			ReleaseDungeonKey(EKeys::E, Elapsed);
			if (!bDungeonKeyReleased || FVector::Dist(At, DungeonExterior) >= 330.0 || !Movement->IsMovingOnGround())
				return Elapsed < 45.0 || Finish(false, TEXT("Ordinary E did not return Scarlett to the grounded exterior"));
			DungeonReport->SetArrayField(TEXT("grounded_return_cm"), VecJson(At));
			DungeonReport->SetBoolField(TEXT("passed"), true);
			if (DungeonIndex == 1) return Finish(true, TEXT("Connected Northeast flight, ground routes, and both live dungeon encounters passed"));
			StartCryptRoad(Now);
			return true;
		default:
			return Finish(false, TEXT("Unexpected Northeast dungeon state"));
		}
	}

	bool TickNortheast(double Now)
	{
		const double Elapsed = Now - StageWorldStart;
		const FVector DragonAt = Dragon->GetActorLocation();
		const auto* DMove = Dragon->GetCharacterMovement();
		const auto* RMove = Rider->GetCharacterMovement();
		const FVector Center = AScalebornFabRegions::GetRegionCenter(NortheastRegion);
		if (!NortheastRegions.IsValid()) return Finish(false, TEXT("Northeast region controller was lost"));
		const bool bRegionVisible = NortheastRegions->IsRegionVisible(NortheastRegion);
		switch (Stage)
		{
		case EStage::NortheastMountSettle:
			if (Elapsed < 2.5) return true;
			NortheastDeparture = DragonAt;
			NortheastTarget = Center + FVector(-17500.0, -8600.0, 4750.0);
			NortheastReport->SetArrayField(TEXT("departure_cm"), VecJson(DragonAt));
			FaceNortheastDirection(NortheastTarget - DragonAt);
			Key(EKeys::SpaceBar, true);
			SetNortheastStage(EStage::NortheastTakeoff, Now);
			return true;
		case EStage::NortheastTakeoff:
			if (!DMove->IsFlying() || DragonAt.Z < NortheastTarget.Z)
				return Elapsed < 60.0 || Finish(false, TEXT("Pirate Beach takeoff did not reach crossing altitude"));
			Key(EKeys::SpaceBar, false);
			Key(EKeys::W, true);
			Key(EKeys::LeftShift, true);
			SetNortheastStage(EStage::NortheastCrossing, Now);
			return true;
		case EStage::NortheastCrossing:
		{
			const FVector Delta = NortheastTarget - DragonAt;
			const double Distance = Delta.Size2D();
			if (!DMove->IsFlying() || Elapsed >= 420.0)
				return Finish(false, TEXT("Dragon failed to reach the Northeast landing approach under flight input"));
			if (!bArrivalAdjusted && Distance < 20000.0)
			{
				// Head toward the surveyed meadow near the authored landing instead of descending above the shoreline.
				NortheastTarget -= FVector(3123.42, 3477.90, 0.0);
				bArrivalAdjusted = true;
				return true;
			}
			if (Distance < 350.0)
			{
				Key(EKeys::LeftShift, false);
				Key(EKeys::W, false);
				if (!bApproachPace) Key(EKeys::Tab, true);
				SetNortheastStage(EStage::NortheastBrake, Now);
				return true;
			}
			if (!bApproachPace && Distance < 11500.0)
			{
				Key(EKeys::LeftShift, false);
				Key(EKeys::Tab, true);
				bApproachPace = true;
			}
			FaceNortheastDirection(Delta);
			return true;
		}
		case EStage::NortheastBrake:
			if (!bRegionVisible || Dragon->GetVelocity().Size() >= 125.0)
				return Elapsed < 60.0 || Finish(false, TEXT("Northeast streaming or landing slowdown did not complete in flight"));
			NortheastReport->SetBoolField(TEXT("visible_in_flight"), DMove->IsFlying());
			PC->SetControlRotation(FRotator(-10.0, 45.0, 0.0));
			Key(EKeys::LeftControl, true);
			SetNortheastStage(EStage::NortheastLanding, Now);
			return true;
		case EStage::NortheastLanding:
		{
			if (!DMove->IsMovingOnGround())
				return Elapsed < 60.0 || Finish(false, TEXT("Dragon did not touch down in the Northeast meadow"));
			Key(EKeys::LeftControl, false);
			Key(EKeys::Tab, false);
			const auto* Support = Cast<UStaticMeshComponent>(DMove->CurrentFloor.HitResult.GetComponent());
			const UStaticMesh* SupportMesh = Support ? Support->GetStaticMesh().Get() : nullptr;
			const double CrossingDistance = FVector::Dist2D(NortheastDeparture, DragonAt);
			NortheastReport->SetArrayField(TEXT("touchdown_cm"), VecJson(DragonAt));
			NortheastReport->SetNumberField(TEXT("crossing_distance_cm"), CrossingDistance);
			NortheastReport->SetStringField(TEXT("touchdown_mesh"), GetNameSafe(SupportMesh));
			if (!bRegionVisible || GetNameSafe(SupportMesh) != TEXT("SM_NortheastReach") || CrossingDistance < 580000.0)
				return Finish(false, TEXT("Touchdown did not reach the verified Northeast terrain from Pirate Beach"));
			SetNortheastStage(EStage::NortheastLandingSettle, Now);
			return true;
		}
		case EStage::NortheastLandingSettle:
			if (Elapsed < 2.0) return true;
			Key(EKeys::E, true);
			SetNortheastStage(EStage::NortheastDismount, Now);
			return true;
		case EStage::NortheastDismount:
		{
			if (Elapsed < 0.1) return true;
			Key(EKeys::E, false);
			if (PC->GetPawn() != Rider.Get() || Rider->GetAttachParentActor() || !RMove->IsMovingOnGround())
				return Elapsed < 80.0 || Finish(false, TEXT("Ordinary E did not return possession to the grounded rider"));
			RoadPrevious = Rider->GetActorLocation();
			NortheastReport->SetArrayField(TEXT("grounded_dismount_cm"), VecJson(RoadPrevious));
			static const FVector SurveyedRoad[] = {
				FVector(362148, 471251, 0), FVector(363774, 472064, 0), FVector(366265, 473535, 0),
				FVector(370050, 475009, 0), FVector(373441, 477536, 0), FVector(376873, 480157, 0),
				FVector(381129, 480685, 0), FVector(386161, 482025, 0), FVector(389056, 482045, 0),
			};
			StartNortheastRoad(SurveyedRoad, Now);
			return true;
		}
		case EStage::NortheastRoad:
		{
			if (!bRegionVisible || PC->GetPawn() != Rider.Get())
				return Finish(false, TEXT("Grounded rider or streamed Northeast region was lost on an exterior road"));
			const FVector At = Rider->GetActorLocation();
			++RoadFrames;
			RoadDistance += FVector::Dist2D(At, RoadPrevious);
			RoadPrevious = At;
			if (RMove->IsMovingOnGround()) ++RoadGrounded;
			RoadConsecutiveAir = RMove->IsMovingOnGround() ? 0 : RoadConsecutiveAir + 1;
			RoadLongestAir = FMath::Max(RoadLongestAir, RoadConsecutiveAir);
			if (bNortheastDungeons && RoadLeg == 0 && RoadFrames % 15 == 0) OutboundRoadSamples.Add(At);
			const double Tolerance = RoadLeg == 2 ? 65.0 : 90.0;
			while (RoadWaypoints.IsValidIndex(RoadWaypoint) && FVector::Dist2D(RoadWaypoints[RoadWaypoint], At) <= Tolerance)
			{
				++RoadWaypoint;
				StageWorldStart = Now;
			}
			if (!RoadWaypoints.IsValidIndex(RoadWaypoint))
			{
				const bool bGrounded = RMove->IsMovingOnGround() && RoadGrounded >= RoadFrames * .98 && RoadLongestAir <= 6;
				const auto Leg = MakeShared<FJsonObject>();
				Leg->SetArrayField(TEXT("end_cm"), VecJson(At));
				Leg->SetNumberField(TEXT("distance_cm"), RoadDistance);
				Leg->SetNumberField(TEXT("grounded_frames"), RoadGrounded);
				Leg->SetNumberField(TEXT("observed_frames"), RoadFrames);
				Leg->SetNumberField(TEXT("longest_air_frames"), RoadLongestAir);
				NortheastReport->SetObjectField(RoadLeg == 0 ? TEXT("dismount_to_keep") : RoadLeg == 1 ? TEXT("keep_to_tomb") : TEXT("tomb_to_cryptforge"), Leg);
				if (RoadLeg == 0) NortheastReport->SetArrayField(TEXT("keep_cm"), VecJson(At));
				if (!bGrounded || RoadDistance < (RoadLeg == 0 ? 27500.0 : 16000.0))
					return Finish(false, TEXT("Exterior Northeast route failed its distance or grounding checks"));
				if (!bNortheastDungeons) return Finish(true, TEXT("Northeast crossing, dismount, and Keep road passed"));
				Key(EKeys::W, false);
				Key(EKeys::LeftShift, false);
				Rider->GetCharacterMovement()->StopMovementImmediately();
				if (RoadLeg > 0) return StartDungeonApproach(Now);
				static const FVector TombRoute[] = {
					FVector(386323, 482045, 0), FVector(381309, 480720, 0), FVector(383791, 477181, 0),
					FVector(385541, 474125, 0), FVector(386502, 472068, 0),
				};
				RoadLeg = 1;
				StartNortheastRoad(TombRoute, Now);
				return true;
			}
			NortheastReport->SetArrayField(TEXT("next_road_waypoint_cm"), VecJson(RoadWaypoints[RoadWaypoint]));
			if (Now - StageWorldStart >= 12.0) return Finish(false, TEXT("Rider stalled on a surveyed Northeast road waypoint"));
			FaceNortheastDirection(RoadWaypoints[RoadWaypoint] - At);
			return true;
		}
		default:
			return Finish(false, TEXT("Unexpected Northeast replay state"));
		}
	}

	bool Tick(float /*DeltaTime*/)
	{
		if (FPlatformTime::Seconds() - WallStarted > (bBurnedWoodland ? 1080.0 : bNortheast ? 660.0 : 240.0))
		{
			return Finish(false, TEXT("Packaged locomotion acceptance timed out"));
		}
		UWorld* W = World.Get();
		if (!W)
		{
			return Finish(false, TEXT("World became invalid"));
		}
		const double WorldNow = W->GetTimeSeconds();
		const float SimDelta = W->GetDeltaSeconds();

		if (Stage == EStage::WaitWorld)
		{
			PC = Cast<AScalebornPlayerController>(UGameplayStatics::GetPlayerController(W, 0));
			Rider = PC.IsValid() ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
			if (!PC.IsValid() || !Rider.IsValid() || WorldNow < 1.5)
			{
				return true;
			}
			for (TActorIterator<ACharacter> It(W); It; ++It)
			{
				if (It->ActorHasTag(TEXT("ScalebornDragon")))
				{
					Dragon = *It;
					break;
				}
			}
			if (!Dragon.IsValid())
			{
				return Finish(false, TEXT("ScalebornDragon not found"));
			}
			const auto Defaults = MakeShared<FJsonObject>();
			const bool bDefaultsOff = CheckPilotDefaultsOff(Defaults);
			Report->SetObjectField(TEXT("pilot_defaults"), Defaults);
			if (!bDefaultsOff)
			{
				return Finish(false, TEXT("One or more locomotion pilots were not off by default"));
			}

			const FVector DeckCenter = bNortheast || bBurnedWoodland ? NortheastDepartureDeck : StrafeDeckCenter;
			AStaticMeshActor* Deck = W->SpawnActor<AStaticMeshActor>(DeckCenter, FRotator::ZeroRotator);
			UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
			if (!Deck || !Cube)
			{
				return Finish(false, TEXT("Failed to spawn strafe deck"));
			}
			UStaticMeshComponent* MeshComp = Deck->GetStaticMeshComponent();
			MeshComp->SetMobility(EComponentMobility::Movable);
			MeshComp->SetStaticMesh(Cube);
			MeshComp->SetCollisionProfileName(TEXT("BlockAll"));
			const double DeckWidth = bNortheast || bBurnedWoodland ? 48.0 : 130.0;
			Deck->SetActorScale3D(FVector(DeckWidth, DeckWidth, 1.0));
			MeshComp->SetMobility(EComponentMobility::Static);
			StrafeFloor = MeshComp;

			const FVector DragonStage = DeckCenter + FVector(0.0, 0.0, 150.0 + Dragon->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 25.0);
			const FVector RiderStage = DeckCenter + FVector(60.0, 420.0, 150.0 + Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 10.0);
			Dragon->SetActorLocationAndRotation(DragonStage, FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
			const FRotator FaceDragon(0.f, (DragonStage - RiderStage).Rotation().Yaw, 0.f);
			Rider->SetActorLocationAndRotation(RiderStage, FaceDragon, false, nullptr, ETeleportType::TeleportPhysics);
			auto* DragonMovement = Dragon->GetCharacterMovement();
			bOriginalDragonPhysics = DragonMovement->bRunPhysicsWithNoController;
			bSavedDragonPhysics = true;
			DragonMovement->bRunPhysicsWithNoController = true;
			Dragon->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
			Rider->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
			StagedSetup->SetArrayField(TEXT("strafe_deck_center_cm"), VecJson(DeckCenter));
			StagedSetup->SetArrayField(TEXT("dragon_strafe_stage_cm"), VecJson(DragonStage));
			StagedSetup->SetArrayField(TEXT("rider_strafe_stage_cm"), VecJson(RiderStage));
			Stage = EStage::StageStrafeDeck;
			StageWorldStart = WorldNow;
			return true;
		}
		if (Stage == EStage::StageStrafeDeck)
		{
			UCharacterMovementComponent* DMove = Dragon->GetCharacterMovement();
			UCharacterMovementComponent* RMove = Rider->GetCharacterMovement();
			if (DMove && RMove && DMove->IsMovingOnGround() && RMove->IsMovingOnGround()
				&& DMove->CurrentFloor.HitResult.GetComponent() == StrafeFloor.Get()
				&& RMove->CurrentFloor.HitResult.GetComponent() == StrafeFloor.Get())
			{
				if (++GroundedSetupTicks < 40) return true;
				StagedSetup->SetArrayField(TEXT("rider_mount_cm"), VecJson(Rider->GetActorLocation()));
				StagedSetup->SetArrayField(TEXT("dragon_mount_cm"), VecJson(Dragon->GetActorLocation()));
				Key(EKeys::E, true);
				MountPresses = 1;
				Stage = EStage::StageMount;
				StageWorldStart = WorldNow;
				return true;
			}
			GroundedSetupTicks = 0;
			return (WorldNow - StageWorldStart < 15.0) ? true : Finish(false, TEXT("Dragon/rider did not settle on exact strafe deck"));
		}
		if (Stage == EStage::StageMount)
		{
			Key(EKeys::E, false);
			const auto* Animation = Rider->FindComponentByClass<UScalebornRiderAnimationComponent>();
			const bool bTransition = Animation && Animation->IsRideTransitionActive();
			bMountTransitionSeen |= bTransition;
			if (!PC->IsControllingDragon() || Rider->GetAttachParentActor() != Dragon.Get() || PC->GetViewTarget() != Dragon.Get())
			{
				if (!bTransition && !PC->IsControllingDragon() && MountPresses < 3
					&& WorldNow - StageWorldStart >= 4.0 * MountPresses)
				{
					Key(EKeys::E, true);
					++MountPresses;
				}
				return (WorldNow - StageWorldStart < 15.0) ? true : Finish(false, TEXT("Mount or camera view target did not complete"));
			}
			Dragon->GetCharacterMovement()->bRunPhysicsWithNoController = bOriginalDragonPhysics;
			if (bBurnedWoodland)
			{
				for (TActorIterator<AScalebornFabRegions> It(W); It; ++It)
				{
					if (WoodlandRegions.IsValid()) return Finish(false, TEXT("Duplicate Woodland region owner"));
					WoodlandRegions = *It;
				}
				if (!WoodlandRegions.IsValid()) return Finish(false, TEXT("Woodland region controller unavailable"));
				Stage = EStage::BurnedWoodland;
				WoodlandAdvance(EWoodlandPhase::MountSettle, WorldNow, TEXT("ordinary E mounted at Pirate Beach"));
				return true;
			}
			if (bNortheast)
			{
				for (TActorIterator<AScalebornFabRegions> It(W); It; ++It)
				{
					NortheastRegions = *It;
					break;
				}
				if (!NortheastRegions.IsValid()) return Finish(false, TEXT("Northeast region controller was unavailable"));
				SetNortheastStage(EStage::NortheastMountSettle, WorldNow);
				return true;
			}
			if (bShore)
			{
				auto Defaults = MakeShared<FJsonObject>();
				for (const TCHAR* Name : {TEXT("scaleborn.Dragon.ShoreClearance"), TEXT("scaleborn.Dragon.ShoreIncremental"),
					TEXT("scaleborn.Dragon.ShoreEarlyCenter"), TEXT("scaleborn.Dragon.ShoreWadeLead")})
				{
					IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name);
					if (!Variable || Variable->GetInt() != 0) return Finish(false, TEXT("A shore pilot was already enabled or not registered"));
					Defaults->SetNumberField(Name, 0);
					Variable->Set(1, ECVF_SetByCode);
				}
				ShoreReport->SetObjectField(TEXT("defaults_before_fixture_opt_in"), Defaults);
				Stage = EStage::ShoreQuiet;
				StageWorldStart = PreviousWorldTime = WorldNow;
				PrevFrame = GFrameCounter;
				return true;
			}
			if (bGroundActions)
			{
				if (!bMountTransitionSeen) return Finish(false, TEXT("GroundActions did not witness the ordinary mount transition"));
				GroundReport->SetNumberField(TEXT("fixed_step_seconds"), FApp::GetFixedDeltaTime());
				GroundReport->SetNumberField(TEXT("mounted_frame"), GFrameCounter);
				Stage = EStage::GroundActions;
				StageWorldStart = WorldNow;
				return true;
			}
			FApp::SetFixedDeltaTime(1.0 / StrafeHz);
			Report->SetNumberField(TEXT("strafe_hz"), StrafeHz);
			PC->SetControlRotation(FRotator::ZeroRotator);
			HeldStrafeKey = EKeys::A;
			const auto* Actions = Rider->FindComponentByClass<UScalebornRiderActionComponent>();
			if (!Actions) return Finish(false, TEXT("Mounted rider actions unavailable"));
			if (Actions->GetEquippedWeapon() != EScalebornRiderWeapon::Bow) Key(EKeys::Three, true);
			Stage = EStage::EquipBow;
			StageWorldStart = WorldNow;
			return true;
		}
		if (Stage == EStage::GroundActions)
		{
			if (!FMath::IsNearlyEqual(SimDelta, 1.0f / 60.0f, 0.0001f))
				return Finish(false, TEXT("GroundActions did not tick at the requested 60 Hz"));
			return TickGroundActions(*W, WorldNow);
		}
		if (bBurnedWoodland) return TickWoodland(WorldNow);
		if (bNortheast) return Stage >= EStage::DungeonApproach ? TickDungeon(WorldNow) : TickNortheast(WorldNow);
		if (Stage == EStage::EquipBow)
		{
			if (WorldNow - StageWorldStart > .1) Key(EKeys::Three, false);
			const auto* Actions = Rider->FindComponentByClass<UScalebornRiderActionComponent>();
			const auto* Animation = Rider->FindComponentByClass<UScalebornRiderAnimationComponent>();
			if (!Actions || !Animation || Actions->GetEquippedWeapon() != EScalebornRiderWeapon::Bow
				|| Animation->GetActiveRiderAnimation() != FName(TEXT("Fab/MountedBow/Held")))
			{
				return WorldNow - StageWorldStart < 12.0 || Finish(false, TEXT("Mounted bow did not reach its held pose"));
			}
			Key(EKeys::RightMouseButton, true);
			Stage = EStage::SettleAim;
			StageWorldStart = WorldNow;
			return true;
		}
		if (Stage == EStage::SettleAim)
		{
			if (WorldNow - StageWorldStart < .25) return true;
			if (!PC->IsRiderAimingBow()) return WorldNow - StageWorldStart < 8.0 || Finish(false, TEXT("Mounted aim did not engage"));
			PrevFrame = GFrameCounter;
			Key(HeldStrafeKey, true);
			bInputHeld = true;
			SteadySpeeds.Reset();
			SignedRightSpeeds.Reset();
			PoseSamples.Reset();
			StrafeImage = Root / (HeldStrafeKey == EKeys::A ? TEXT("Saved/PlanVerification/aim_left.png") : TEXT("Saved/PlanVerification/aim_right.png"));
			Stage = HeldStrafeKey == EKeys::A ? EStage::StrafeLeft : EStage::StrafeRight;
			StageWorldStart = WorldNow;
			return true;
		}
		if (Stage == EStage::StrafeLeft || Stage == EStage::StrafeRight)
		{
			if (GFrameCounter != PrevFrame + 1 || !FMath::IsNearlyEqual(SimDelta, 1.f / StrafeHz, .0001f))
			{
				return Finish(false, TEXT("Frame continuity gap during aimed strafe"));
			}
			PrevFrame = GFrameCounter;
			const double Elapsed = WorldNow - StageWorldStart;
			const USkeletalMeshComponent* Mesh = Dragon->GetMesh();
			float Position = 0.f;
			const UAnimSequenceBase* Sequence = ActiveSequence(Mesh, Position);
			const FString ActiveSeq = Sequence ? Sequence->GetPathName() : FString();
			const FString ExpectedSeq = (Stage == EStage::StrafeLeft) ? LateralLPath : LateralRPath;
			if (Elapsed >= 1.25 && Elapsed < 2.95)
			{
				const FVector Vel = Dragon->GetVelocity();
				SteadySpeeds.Add(Vel.Size2D());
				SignedRightSpeeds.Add(FVector::DotProduct(Vel, Dragon->GetActorRightVector()));
				const APlayerCameraManager* Camera = PC->PlayerCameraManager;
				if (!PC->IsRiderAimingBow() || PC->GetViewTarget() != Dragon.Get() || !Camera
					|| !Dragon->GetCharacterMovement()->IsMovingOnGround()
					|| Dragon->GetCharacterMovement()->CurrentFloor.HitResult.GetComponent() != StrafeFloor.Get()
					|| ActiveSeq != ExpectedSeq)
				{
					Report->SetStringField(TEXT("unexpected_sequence"), ActiveSeq);
					return Finish(false, TEXT("Mounted aim, camera, deck support or lateral sequence changed during steady strafe"));
				}
				auto Sample = MakeShared<FJsonObject>();
				Sample->SetNumberField(TEXT("frame"), GFrameCounter);
				Sample->SetNumberField(TEXT("delta_seconds"), SimDelta);
				Sample->SetNumberField(TEXT("montage_seconds"), Position);
				Sample->SetNumberField(TEXT("sequence_seconds"), Sequence->GetPlayLength());
				Sample->SetArrayField(TEXT("dragon_cm"), VecJson(Dragon->GetActorLocation()));
				Sample->SetArrayField(TEXT("camera_cm"), VecJson(Camera->GetCameraLocation()));
				Sample->SetArrayField(TEXT("camera_forward"), VecJson(Camera->GetCameraRotation().Vector()));
				Sample->SetNumberField(TEXT("camera_fov_deg"), Camera->GetFOVAngle());
				auto Paws = MakeShared<FJsonObject>();
				for (const FName Bone : PawBones)
				{
					if (Mesh->GetBoneIndex(Bone) == INDEX_NONE) return Finish(false, TEXT("A mounted paw bone is missing"));
					Paws->SetArrayField(Bone.ToString(), VecJson(Mesh->GetSocketLocation(Bone)));
				}
				Sample->SetObjectField(TEXT("paws_cm"), Paws);
				if (PoseSamples.IsEmpty())
				{
					IFileManager::Get().MakeDirectory(*FPaths::GetPath(StrafeImage), true);
					FScreenshotRequest::RequestScreenshot(StrafeImage, false, false, false, FIntRect(), true);
					Sample->SetBoolField(TEXT("requested_gameplay_capture"), true);
				}
				PoseSamples.Add(MakeShared<FJsonValueObject>(Sample));
			}
			if (Elapsed >= 3.05)
			{
				Key(HeldStrafeKey, false);
				Key(EKeys::RightMouseButton, false);
				bInputHeld = false;
				const int32 MinSteadySamples = FMath::FloorToInt((2.95 - 1.25) * StrafeHz) - 1;
				if (SteadySpeeds.Num() < MinSteadySamples)
				{
					return Finish(false, TEXT("Insufficient steady aimed-strafe samples"));
				}
				SteadySpeeds.Sort();
				SignedRightSpeeds.Sort();
				const double MedianSpeed = SteadySpeeds[SteadySpeeds.Num() / 2];
				const double MedianSignedRight = SignedRightSpeeds[SignedRightSpeeds.Num() / 2];
				const bool bSignedOk = (Stage == EStage::StrafeLeft) ? (MedianSignedRight < -750.0) : (MedianSignedRight > 750.0);
				const auto Entry = MakeShared<FJsonObject>();
				Entry->SetStringField(TEXT("route"), Stage == EStage::StrafeLeft ? TEXT("aim_left") : TEXT("aim_right"));
				Entry->SetStringField(TEXT("active_sequence"), ActiveSeq);
				Entry->SetNumberField(TEXT("steady_speed_cm_s"), MedianSpeed);
				Entry->SetNumberField(TEXT("signed_right_cm_s"), MedianSignedRight);
				Entry->SetArrayField(TEXT("pose_samples"), MoveTemp(PoseSamples));
				Entry->SetStringField(TEXT("gameplay_image"), StrafeImage);
				if (const APlayerCameraManager* Cam = PC->PlayerCameraManager)
				{
					Entry->SetArrayField(TEXT("camera_cm"), VecJson(Cam->GetCameraLocation()));
					Entry->SetNumberField(TEXT("camera_fov_deg"), Cam->GetFOVAngle());
				}
				StrafeReports.Add(MakeShared<FJsonValueObject>(Entry));
				if (FMath::Abs(MedianSpeed - 840.0) > 5.0 || !bSignedOk || ActiveSeq != ExpectedSeq
					|| IFileManager::Get().FileSize(*StrafeImage) <= 0)
				{
					return Finish(false, TEXT("Aimed-strafe speed, signed direction, or active lateral sequence failed"));
				}
				if (Stage == EStage::StrafeLeft)
				{
					HeldStrafeKey = EKeys::D;
					Key(EKeys::RightMouseButton, true);
					Stage = EStage::SettleAim;
					StageWorldStart = WorldNow;
					return true;
				}
				Key(EKeys::E, true);
				Stage = EStage::DryDismount;
				StageWorldStart = WorldNow;
			}
			return true;
		}
		if (Stage >= EStage::ShoreQuiet && Stage <= EStage::ShoreRest)
		{
			return TickShore(*W, WorldNow, SimDelta);
		}
		if (Stage == EStage::DryDismount)
		{
			Key(EKeys::E, false);
			const UCharacterMovementComponent* RMove = Rider->GetCharacterMovement();
			const APhysicsVolume* RVol = RMove ? RMove->GetPhysicsVolume() : nullptr;
			if (PC->GetPawn() == Rider.Get() && PC->GetViewTarget() == Rider.Get()
				&& Rider->GetAttachParentActor() == nullptr && RMove && RMove->IsMovingOnGround() && RVol && !RVol->bWaterVolume)
			{
				if (bGroundActions && RMove->CurrentFloor.HitResult.GetComponent() != StrafeFloor.Get())
					return Finish(false, TEXT("GroundActions rider dismounted off the dry fixture surface"));
				const auto DismountObj = MakeShared<FJsonObject>();
				DismountObj->SetBoolField(TEXT("rider_possessed"), true);
				DismountObj->SetBoolField(TEXT("grounded_dry"), true);
				DismountObj->SetArrayField(TEXT("rider_cm"), VecJson(Rider->GetActorLocation()));
				Report->SetObjectField(TEXT("dry_dismount"), DismountObj);
				if (bShore)
				{
					if (!RiderRestoredFrame)
					{
						RiderRestoredFrame = GFrameCounter;
						ShoreReport->SetNumberField(TEXT("rider_restored_frame"), RiderRestoredFrame);
					}
					if (RiderImage.IsEmpty())
					{
						if (GFrameCounter - RiderRestoredFrame < 45) return true;
						RiderImage = Root / TEXT("Saved/PlanVerification/shore_after_e.png");
						Capture(RiderImage);
						return true;
					}
					auto& Files = IFileManager::Get();
					if (Files.FileSize(*RiderImage) <= 0 && WorldNow - StageWorldStart < 15.0) return true;
					const bool bImages = ObliqueRiseFrame && bObliqueAdvance
						&& Files.FileSize(*RiseImage) > 0 && Files.FileSize(*WadeImage) > 0 && Files.FileSize(*DryImage) > 0
						&& Files.FileSize(*RiderImage) > 0;
					return Finish(bImages, bImages ? TEXT("Packaged settled 60 Hz shore handoff and dry E dismount passed")
						: TEXT("Shore gameplay screenshots were incomplete"));
				}
				if (bGroundActions)
				{
					GroundReport->SetNumberField(TEXT("dismount_grounded_frame"), GFrameCounter);
					return Finish(GroundLegs.Num() == 4, TEXT("GroundActions completed native turns, starts, stops, and ordinary dry dismount"));
				}
				return Finish(true, TEXT("Both mounted aimed-strafe routes and grounded dismount passed"));
			}
			if (WorldNow - StageWorldStart > 15.0)
			{
				return Finish(false, TEXT("Dry grounded E dismount did not settle"));
			}
		}
		return true;
	}
};

void Run(const TArray<FString>& Args, UWorld* World)
{
	FString Root;
	const FString Mode = Args.Num() == 1 ? Args[0] : FString();
	const bool bWoodland = Mode.Equals(TEXT("BurnedWoodland"), ESearchCase::IgnoreCase);
	const bool bShore = Mode.Equals(TEXT("Shore"), ESearchCase::IgnoreCase);
	const bool bNortheastDungeons = Mode.Equals(TEXT("NortheastDungeons"), ESearchCase::IgnoreCase);
	const bool bNortheast = bNortheastDungeons || Mode.Equals(TEXT("Northeast"), ESearchCase::IgnoreCase);
	const bool bStrafe30 = Mode.Equals(TEXT("Strafe30"), ESearchCase::IgnoreCase);
	const bool bStrafe120 = Mode.Equals(TEXT("Strafe120"), ESearchCase::IgnoreCase);
	const bool bGroundActions = Mode.Equals(TEXT("GroundActions"), ESearchCase::IgnoreCase);
	if ((!Args.IsEmpty() && !bWoodland && !bShore && !bNortheast && !bStrafe30 && !bStrafe120 && !bGroundActions)
		|| (bGroundActions && !FMath::IsNearlyEqual(FApp::GetFixedDeltaTime(), 1.0 / 60.0, 0.0001))
		|| !World || World->WorldType != EWorldType::Game
		|| !FApp::UseFixedTimeStep() || !TryGetFixtureRoot(Root))
	{
		UE_LOG(LogTemp, Error, TEXT("Packaged locomotion refused: isolated cooked F: fixture required"));
		return;
	}
	if (bWoodland)
	{
		FString Token = FPaths::GetCleanFilename(Root);
		if (!FPaths::IsSamePath(FPaths::GetPath(Root), TEXT("F:/ScalebornWork/Temp")) ||
			!Token.RemoveFromStart(TEXT("ScalebornPackagedLocomotionVerification-")) || Token.Len() != 8 ||
			!FParse::Param(FCommandLine::Get(), TEXT("ScalebornAttributedRecall")) ||
			UGameplayStatics::DoesSaveGameExist(FProbe::WoodlandSlot, 0))
		{
			UE_LOG(LogTemp, Error, TEXT("Burned Woodland replay needs attributed recall and an unused isolated native slot"));
			return;
		}
		for (TCHAR Character : Token) if (!FChar::IsHexDigit(Character)) return;
	}
	const FString OutPath = Root / TEXT("Saved/PlanVerification/packaged_locomotion_acceptance.json");
	if (IFileManager::Get().FileExists(*OutPath))
	{
		UE_LOG(LogTemp, Error, TEXT("Packaged locomotion refused: output already exists"));
		return;
	}
	const auto Probe = MakeShared<FProbe>();
	Probe->Root = Root;
	Probe->World = World;
	Probe->bBurnedWoodland = bWoodland;
	Probe->bShore = bShore;
	Probe->bNortheast = bNortheast;
	Probe->bNortheastDungeons = bNortheastDungeons;
	Probe->bGroundActions = bGroundActions;
	Probe->StrafeHz = bStrafe30 ? 30 : bStrafe120 ? 120 : 60;
	FTSTicker::GetCoreTicker().AddTicker(TEXT("ScalebornPackagedLocomotionVerification"), 0.f,
		[Probe](float Delta) { return Probe->Tick(Delta); });
}

FAutoConsoleCommandWithWorldAndArgs Command(
	TEXT("scaleborn.TestPackagedLocomotion"),
	TEXT("Verify packaged mounted aimed-strafe at 60 Hz, Strafe30, Strafe120, Shore, Northeast, NortheastDungeons, GroundActions at 60 Hz, or BurnedWoodland."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Run));
} // namespace ScalebornPackagedLocomotionVerification
#endif
