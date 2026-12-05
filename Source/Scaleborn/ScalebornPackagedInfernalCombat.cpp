#include "CoreMinimal.h"

#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS

#include "Camera/PlayerCameraManager.h"
#include "ClothingAsset.h"
#include "ClothingSimulationInteractor.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProperties.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "ScalebornFabGameplay.h"
#include "ScalebornFabRegions.h"
#include "ScalebornInfernalCameraAB.h"
#include "ScalebornPlayerController.h"
#include "ScalebornRiderActionComponent.h"
#include "ScalebornWorldBoss.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UObject/StrongObjectPtr.h"

namespace ScalebornPackagedInfernalCombat
{
	static bool IsAllowedPackagedProfile(UWorld* World, FString& OutPlanDir)
	{
		FString Root, FixtureRoot, Slot;
		const TCHAR* Cmd = FCommandLine::Get();
		if (!World || World->WorldType != EWorldType::Game || !FPlatformProperties::RequiresCookedData()
			|| FParse::Param(Cmd, TEXT("nullrhi"))
			|| !FParse::Value(Cmd, TEXT("UserDir="), Root)
			|| !FParse::Value(Cmd, TEXT("ScalebornFixtureRoot="), FixtureRoot)
			|| !FParse::Value(Cmd, TEXT("ScalebornFixtureSlot="), Slot))
		{
			return false;
		}
		const FString Prefix(TEXT("PackagedInfernal"));
		if (!Slot.StartsWith(Prefix) || Slot.Len() != Prefix.Len() + 8) return false;
		for (TCHAR C : Slot.Right(8)) if (!FChar::IsHexDigit(C)) return false;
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
			|| FPaths::GetCleanFilename(Root) != (TEXT("ScalebornPackagedInfernalVerification-") + Slot.Right(8))
			|| !FPaths::IsSamePath(Saved, Root / TEXT("Saved")))
		{
			return false;
		}
		OutPlanDir = Saved / TEXT("PlanVerification");
		return true;
	}

	static TArray<TSharedPtr<FJsonValue>> VecJson(const FVector& V)
	{
		return {
			MakeShared<FJsonValueNumber>(V.X),
			MakeShared<FJsonValueNumber>(V.Y),
			MakeShared<FJsonValueNumber>(V.Z),
		};
	}

	static double WrapAngleDeg(double D)
	{
		double R = FMath::Fmod(D + 180.0, 360.0);
		if (R < 0.0) R += 360.0;
		return R - 180.0;
	}

	struct FInfernalPackagedDriver : public TSharedFromThis<FInfernalPackagedDriver>
	{
		enum class EState
		{
			WaitGameReady,
			StreamVolcano,
			StageNearBoss,
			EquipRifle,
			StartObserver,
			CleaveSetup,
			WaitClearToAct,
			ReloadPress,
			ReloadWait,
			RetreatTurn,
			RetreatMove,
			AimSettle,
			FirePress,
			FireWait,
			PhaseObserve,
			Finished
		};

		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<AScalebornPlayerController> PC;
		TWeakObjectPtr<ACharacter> Rider;
		TWeakObjectPtr<UScalebornRiderActionComponent> Actions;
		TWeakObjectPtr<AScalebornWorldBoss> Boss;
		TWeakObjectPtr<AScalebornFabRegions> Regions;
		TWeakObjectPtr<USkeletalMeshComponent> Cape;
		TWeakObjectPtr<UPhysicsAsset> CapeCollisionSource;
		TStrongObjectPtr<UPhysicsAsset> HipCollision;
		FString PlanDir;
		FString RenderedDir;
		EState State = EState::WaitGameReady;
		double StartedAt = 0.0;
		double StateStartedAt = 0.0;
		double CleaveSetupStarted = 0.0;
		int32 StateTicks = 0;

		bool bObserverStarted = false;
		bool bRequestedAttackSnap = false;
		bool bRequestedPhaseSnap = false;
		bool bPhaseSeen = false;
		bool bKeysHeldW = false;
		bool bKeysHeldShift = false;
		bool bFireHeld = false;
		float MaxBossHp = 0.f;
		float BeforeShotHp = 0.f;
		int32 BeforeShotAmmo = 0;
		int32 ReloadAttempts = 0;
		int32 RetreatCount = 0;
		FVector ArenaCenter = FVector::ZeroVector;
		FVector RetreatStart = FVector::ZeroVector;
		double RetreatStride = 0.0;
		FRotator RetreatHeading = FRotator::ZeroRotator;
		int32 ValidPhaseProbes = 0;
		float HpAtPhase = 0.f;
		FName PhaseClip;
		bool bHasBlockedHeading = false;
		FVector BlockedHeading = FVector::ZeroVector;
		bool bHasPrevCam = false;
		FRotator PrevCamRot = FRotator::ZeroRotator;

		TArray<TSharedPtr<FJsonValue>> AttemptsJson;
		TArray<TSharedPtr<FJsonValue>> FloorsJson;
		TArray<TSharedPtr<FJsonValue>> MouseSamplesJson;
		TArray<TSharedPtr<FJsonValue>> CamRingJson;
		TArray<TSharedPtr<FJsonValue>> AttackWindowJson;
		FString LivenessNdjson;
		ScalebornInfernalCameraAB::EMode CameraMode = ScalebornInfernalCameraAB::EMode::Off;
		TWeakObjectPtr<USpringArmComponent> CameraBoom;
		FVector OriginalSocketOffset = FVector::ZeroVector;
		FVector ExpectedSocketOffset = FVector::ZeroVector;
		TSharedRef<FJsonObject> CameraAB = MakeShared<FJsonObject>();

		bool PrepareCameraAB()
		{
			using namespace ScalebornInfernalCameraAB;
			if (CameraMode == EMode::Off) return true;
			CameraAB->SetStringField(TEXT("mode"), Name(CameraMode));
			UCameraComponent* Camera = FindCamera(*PC.Get(), *Rider.Get());
			auto* Boom = Camera ? Cast<USpringArmComponent>(Camera->GetAttachParent()) : nullptr;
			if (!Boom || !Boom->bDoCollisionTest || !Boom->bUsePawnControlRotation
				|| Boom->ProbeSize <= 0.f || Boom->TargetArmLength <= 0.f || Boom->SocketOffset.ContainsNaN()) return false;

			const double Offset = CameraMode == EMode::Shoulder75 ? ShoulderDeltaCm : 0.0;
			CameraBoom = Boom;
			OriginalSocketOffset = Boom->SocketOffset;
			ExpectedSocketOffset = OriginalSocketOffset + FVector(0.0, Offset, 0.0);
			const FRotator BeforeControl = PC->GetControlRotation();
			const FRotator BeforeView = PC->PlayerCameraManager->GetCameraRotation();
			const float BeforeFov = PC->PlayerCameraManager->GetFOVAngle();
			const float BeforeComponentFov = Camera->FieldOfView;
			const FVector BeforeVelocity = Rider->GetVelocity();
			const FVector BeforeMoveInput = Rider->GetCharacterMovement()->GetLastInputVector();
			const auto InputMask = [&]()
			{
				return (PC->IsInputKeyDown(EKeys::W) ? 1 : 0) | (PC->IsInputKeyDown(EKeys::LeftShift) ? 2 : 0)
					| (PC->IsInputKeyDown(EKeys::LeftMouseButton) ? 4 : 0) | (PC->IsInputKeyDown(EKeys::RightMouseButton) ? 8 : 0);
			};
			const int32 BeforeInputMask = InputMask();
			if (CameraMode == EMode::Shoulder75) Boom->SocketOffset.Y = ExpectedSocketOffset.Y;
			const bool bInputUnchanged = InputMask() == BeforeInputMask
				&& Rider->GetCharacterMovement()->GetLastInputVector().Equals(BeforeMoveInput, 0.0001);
			const bool bUnchanged = PC->GetControlRotation().Equals(BeforeControl, 0.0001)
				&& PC->PlayerCameraManager->GetCameraRotation().Equals(BeforeView, 0.0001)
				&& FMath::IsNearlyEqual(PC->PlayerCameraManager->GetFOVAngle(), BeforeFov, 0.0001f)
				&& FMath::IsNearlyEqual(Camera->FieldOfView, BeforeComponentFov, 0.0001f)
				&& Rider->GetVelocity().Equals(BeforeVelocity, 0.0001);
			CameraAB->SetNumberField(TEXT("setup_frame"), double(GFrameCounter));
			CameraAB->SetNumberField(TEXT("requested_y_delta_cm"), Offset);
			CameraAB->SetArrayField(TEXT("original_socket_offset_cm"), Vector(OriginalSocketOffset));
			CameraAB->SetArrayField(TEXT("configured_socket_offset_cm"), Vector(Boom->SocketOffset));
			CameraAB->SetArrayField(TEXT("setup_control_before_deg"), Rotation(BeforeControl));
			CameraAB->SetArrayField(TEXT("setup_control_after_deg"), Rotation(PC->GetControlRotation()));
			CameraAB->SetArrayField(TEXT("setup_camera_before_deg"), Rotation(BeforeView));
			CameraAB->SetArrayField(TEXT("setup_camera_after_deg"), Rotation(PC->PlayerCameraManager->GetCameraRotation()));
			CameraAB->SetNumberField(TEXT("setup_fov_before_deg"), BeforeFov);
			CameraAB->SetNumberField(TEXT("setup_fov_after_deg"), PC->PlayerCameraManager->GetFOVAngle());
			CameraAB->SetBoolField(TEXT("setup_control_view_fov_velocity_unchanged"), bUnchanged);
			CameraAB->SetBoolField(TEXT("setup_input_unchanged"), bInputUnchanged);
			return bUnchanged && bInputUnchanged && Boom->SocketOffset.Equals(ExpectedSocketOffset, 0.0001);
		}

		void FinishCameraAB()
		{
			using namespace ScalebornInfernalCameraAB;
			if (CameraMode == EMode::Off) return;
			const bool bHasBoom = CameraBoom.IsValid();
			if (bHasBoom)
			{
				CameraAB->SetArrayField(TEXT("last_socket_offset_cm"), Vector(CameraBoom->SocketOffset));
				if (CameraMode == EMode::Shoulder75
					&& FMath::IsNearlyEqual(CameraBoom->SocketOffset.Y, ExpectedSocketOffset.Y, 0.0001))
				{
					CameraBoom->SocketOffset.Y = OriginalSocketOffset.Y;
				}
				CameraAB->SetArrayField(TEXT("final_socket_offset_cm"), Vector(CameraBoom->SocketOffset));
			}
			CameraAB->SetBoolField(TEXT("restored_original_socket_offset"),
				bHasBoom && CameraBoom->SocketOffset.Equals(OriginalSocketOffset, 0.0001));
		}

		bool PrepareCapeCheck()
		{
			for (USkeletalMeshComponent* Mesh : TInlineComponentArray<USkeletalMeshComponent*>(Rider.Get()))
				if (Mesh->GetFName() == TEXT("ScarlettCape")) { Cape = Mesh; break; }
			if (!FParse::Param(FCommandLine::Get(), TEXT("ScalebornInfernalCapeAnimatedCollision"))) return true;
			USkeletalMeshComponent* Driver = Rider->GetMesh();
			UPhysicsAsset* Collision = Driver ? Driver->GetPhysicsAsset() : nullptr;
			if (FParse::Param(FCommandLine::Get(), TEXT("ScalebornInfernalCapeFittedCollision")))
				Collision = LoadObject<UPhysicsAsset>(nullptr, TEXT("/Game/Characters/Scarlett/Scarlett_CapePhysics.Scarlett_CapePhysics"));
			if (!Cape.IsValid() || !Driver || !Collision) return false;
			Cape->RemoveClothCollisionSources(Driver);
			if (FParse::Param(FCommandLine::Get(), TEXT("ScalebornInfernalCapeHipCollision")))
			{
				HipCollision.Reset(NewObject<UPhysicsAsset>());
				for (USkeletalBodySetup* Body : Collision->SkeletalBodySetups)
				{
					if (Body && (Body->BoneName == TEXT("pelvis") || Body->BoneName == TEXT("thigh_l") || Body->BoneName == TEXT("thigh_r")))
						HipCollision->SkeletalBodySetups.Add(Body);
				}
				if (HipCollision->SkeletalBodySetups.IsEmpty()) return false;
				HipCollision->UpdateBodySetupIndexMap();
				HipCollision->UpdateBoundsBodiesArray();
				Collision = HipCollision.Get();
			}
			Cape->AddClothCollisionSource(Driver, Collision);
			CapeCollisionSource = Collision;
			return !Cape->GetClothCollisionSources().IsEmpty();
		}

		void ReleaseHeldMoveKeys()
		{
			if (PC.IsValid())
			{
				if (bKeysHeldShift) { PC->SimulateKey(EKeys::LeftShift.GetFName(), false); bKeysHeldShift = false; }
				if (bKeysHeldW) { PC->SimulateKey(EKeys::W.GetFName(), false); bKeysHeldW = false; }
			}
		}

		bool Finish(bool bPassed, const FString& Message)
		{
			FinishCameraAB();
			ReleaseHeldMoveKeys();
			if (PC.IsValid() && bFireHeld) PC->SimulateKey(EKeys::LeftMouseButton.GetFName(), false);
			if (PC.IsValid() && bObserverStarted)
			{
				PC->ConsoleCommand(TEXT("scaleborn.TestInfernalRenderedStop"));
			}
			IFileManager::Get().MakeDirectory(*PlanDir, true);
			IFileManager::Get().MakeDirectory(*RenderedDir, true);
			FFileHelper::SaveStringToFile(LivenessNdjson, *(PlanDir / TEXT("infernal_liveness.ndjson")));

			auto WriteJsonObj = [](const FString& Path, const TSharedRef<FJsonObject>& Obj)
			{
				FString Out;
				const auto Writer = TJsonWriterFactory<>::Create(&Out);
				FJsonSerializer::Serialize(Obj, Writer);
				FFileHelper::SaveStringToFile(Out, *Path);
			};
			auto WriteJsonArr = [](const FString& Path, const TArray<TSharedPtr<FJsonValue>>& Arr)
			{
				FString Out;
				const auto Writer = TJsonWriterFactory<>::Create(&Out);
				FJsonSerializer::Serialize(Arr, Writer);
				FFileHelper::SaveStringToFile(Out, *Path);
			};

			WriteJsonArr(RenderedDir / TEXT("ordinary_mouse_input.json"), MouseSamplesJson);
			const IConsoleVariable* BlurCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("r.MotionBlurQuality"));
			const int32 BlurQuality = BlurCVar ? BlurCVar->GetInt() : -1;
			const auto TelemetryObj = MakeShared<FJsonObject>();
			TelemetryObj->SetNumberField(TEXT("motion_blur_quality"), BlurQuality);
			TelemetryObj->SetArrayField(TEXT("ticks"), AttackWindowJson);
			WriteJsonObj(RenderedDir / TEXT("cleave_camera_telemetry.json"), TelemetryObj);

			const auto InfernalObj = MakeShared<FJsonObject>();
			InfernalObj->SetBoolField(TEXT("passed"), bPassed);
			InfernalObj->SetStringField(TEXT("message"), Message);
			InfernalObj->SetNumberField(TEXT("motion_blur_quality"), BlurQuality);
			InfernalObj->SetNumberField(TEXT("cleave_telemetry_ticks"), AttackWindowJson.Num());
			InfernalObj->SetBoolField(TEXT("phase_entered"), bPhaseSeen);
			InfernalObj->SetStringField(TEXT("phase_clip"), PhaseClip.ToString());
			InfernalObj->SetNumberField(TEXT("maximum_hp"), MaxBossHp);
			InfernalObj->SetNumberField(TEXT("hp_at_phase"), HpAtPhase);
			InfernalObj->SetNumberField(TEXT("valid_phase_probes"), ValidPhaseProbes);
			InfernalObj->SetNumberField(TEXT("hp_at_end"), Boss.IsValid() ? Boss->GetHealth() : 0.f);
			const auto ClothReport = MakeShared<FJsonObject>();
			ClothReport->SetStringField(TEXT("animated_collision_source"), GetPathNameSafe(CapeCollisionSource.Get()));
			if (const UPhysicsAsset* Collision = CapeCollisionSource.Get())
			{
				TArray<TSharedPtr<FJsonValue>> Bodies;
				for (const USkeletalBodySetup* Body : Collision->SkeletalBodySetups)
					if (Body) Bodies.Add(MakeShared<FJsonValueString>(Body->BoneName.ToString()));
				ClothReport->SetArrayField(TEXT("animated_collision_bones"), Bodies);
			}
			if (Cape.IsValid())
			{
				ClothReport->SetStringField(TEXT("mesh"), GetPathNameSafe(Cape->GetSkeletalMeshAsset()));
				ClothReport->SetStringField(TEXT("socket"), Cape->GetAttachSocketName().ToString());
				ClothReport->SetBoolField(TEXT("visible"), Cape->IsVisible());
				ClothReport->SetNumberField(TEXT("external_collision_sources"), Cape->GetClothCollisionSources().Num());
				if (const UClothingSimulationInteractor* Simulation = Cape->GetClothingSimulationInteractor())
					ClothReport->SetNumberField(TEXT("dynamic_particles"), Simulation->GetNumDynamicParticles());
				if (const USkeletalMesh* Asset = Cape->GetSkeletalMeshAsset())
				{
					for (const UClothingAssetBase* Clothing : Asset->GetMeshClothingAssets())
						if (const auto* Common = Cast<UClothingAssetCommon>(Clothing))
						{
							ClothReport->SetStringField(TEXT("authored_collision_asset"), GetPathNameSafe(Common->PhysicsAsset.Get()));
							break;
						}
				}
			}
			InfernalObj->SetObjectField(TEXT("cape"), ClothReport);
			InfernalObj->SetArrayField(TEXT("actual_rifle_attempts"), AttemptsJson);
			InfernalObj->SetArrayField(TEXT("arena_floors"), FloorsJson);
			if (CameraMode != ScalebornInfernalCameraAB::EMode::Off)
				InfernalObj->SetObjectField(TEXT("camera_ab"), CameraAB);

			const auto ResultsObj = MakeShared<FJsonObject>();
			ResultsObj->SetObjectField(TEXT("Infernal"), InfernalObj);
			const auto RootObj = MakeShared<FJsonObject>();
			RootObj->SetStringField(TEXT("metric"), TEXT("packaged ordinary-mouse combat and live phase floor"));
			RootObj->SetObjectField(TEXT("results"), ResultsObj);
			WriteJsonObj(PlanDir / TEXT("world_boss_envelope_Infernal_phase_floor.json"), RootObj);

			State = EState::Finished;
			FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
			return false;
		}

		void SetState(EState Next, double Now)
		{
			State = Next;
			StateStartedAt = Now;
			StateTicks = 0;
		}

		double Distance2D() const
		{
			return FVector::Dist2D(Rider->GetActorLocation(), Boss->GetActorLocation());
		}

		bool BossInFront() const
		{
			const APlayerCameraManager* Cam = PC->PlayerCameraManager;
			const FVector Delta = (Boss->GetActorLocation() + FVector(0, 0, 100)) - Cam->GetCameraLocation();
			const FVector Fwd = Cam->GetCameraRotation().Vector();
			return FVector::DotProduct(Delta.GetSafeNormal(), Fwd) > 0.89;
		}

		bool RifleAligned() const
		{
			const APlayerCameraManager* Cam = PC->PlayerCameraManager;
			const FRotator View = Cam->GetCameraRotation();
			const FRotator Goal = (Boss->GetActorLocation() + FVector(0, 0, 100) - Cam->GetCameraLocation()).Rotation();
			return FMath::Abs(WrapAngleDeg(Goal.Yaw - View.Yaw)) < 2.5
				&& FMath::Abs(WrapAngleDeg(Goal.Pitch - View.Pitch)) < 2.5;
		}

		void MouseToward(const FRotator& Desired)
		{
			const FRotator Current = PC->GetControlRotation();
			const double YawErr = WrapAngleDeg(Desired.Yaw - Current.Yaw);
			const double PitchErr = WrapAngleDeg(Desired.Pitch - Current.Pitch);
			const double Dx = FMath::Clamp(YawErr / 0.175, -84.0, 84.0);
			const double Dy = FMath::Clamp(PitchErr / 0.175, -48.0, 48.0);
			PC->SimulateMouseMotion(FVector2D(Dx, Dy));

			const auto Row = MakeShared<FJsonObject>();
			Row->SetNumberField(TEXT("frame"), double(GFrameCounter));
			Row->SetNumberField(TEXT("yaw_before"), Current.Yaw);
			Row->SetNumberField(TEXT("pitch_before"), Current.Pitch);
			Row->SetNumberField(TEXT("dx"), Dx);
			Row->SetNumberField(TEXT("dy"), Dy);
			Row->SetNumberField(TEXT("yaw_error"), YawErr);
			Row->SetNumberField(TEXT("pitch_error"), PitchErr);
			MouseSamplesJson.Add(MakeShared<FJsonValueObject>(Row));
		}

		void AimBoss()
		{
			const FVector CamLoc = PC->PlayerCameraManager->GetCameraLocation();
			MouseToward((Boss->GetActorLocation() + FVector(0, 0, 100) - CamLoc).Rotation());
		}

		void RecordCameraTick(const TCHAR* Tag)
		{
			const APlayerCameraManager* Cam = PC->PlayerCameraManager;
			const FRotator Rot = Cam->GetCameraRotation();
			const FVector Loc = Cam->GetCameraLocation();
			const double Dt = FMath::Max(1e-5, double(World->GetDeltaSeconds()));
			double AngSpeed = 0.0;
			if (bHasPrevCam)
			{
				const double Dp = WrapAngleDeg(Rot.Pitch - PrevCamRot.Pitch);
				const double Dy = WrapAngleDeg(Rot.Yaw - PrevCamRot.Yaw);
				const double Dr = WrapAngleDeg(Rot.Roll - PrevCamRot.Roll);
				AngSpeed = FMath::Sqrt(Dp * Dp + Dy * Dy + Dr * Dr) / Dt;
			}
			PrevCamRot = Rot;
			bHasPrevCam = true;

			const IConsoleVariable* BlurCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("r.MotionBlurQuality"));
			const auto Row = MakeShared<FJsonObject>();
			Row->SetStringField(TEXT("tag"), Tag);
			Row->SetNumberField(TEXT("world_seconds"), World->GetTimeSeconds());
			Row->SetNumberField(TEXT("engine_frame"), double(GFrameCounter));
			Row->SetArrayField(TEXT("camera_cm"), VecJson(Loc));
			Row->SetArrayField(TEXT("camera_rot_deg"), {
				MakeShared<FJsonValueNumber>(Rot.Pitch),
				MakeShared<FJsonValueNumber>(Rot.Yaw),
				MakeShared<FJsonValueNumber>(Rot.Roll),
			});
			Row->SetNumberField(TEXT("camera_angular_speed_deg_s"), AngSpeed);
			Row->SetArrayField(TEXT("rider_cm"), VecJson(Rider->GetActorLocation()));
			Row->SetArrayField(TEXT("rider_vel_cm_s"), VecJson(Rider->GetVelocity()));
			Row->SetArrayField(TEXT("boss_cm"), VecJson(Boss->GetActorLocation()));
			Row->SetArrayField(TEXT("boss_vel_cm_s"), VecJson(Boss->GetVelocity()));
			Row->SetStringField(TEXT("boss_action"), StaticEnum<EScalebornBossAction>()->GetNameStringByValue(int64(Boss->GetBossAction())));
			Row->SetStringField(TEXT("boss_clip"), Boss->GetActiveBossClip().ToString());
			Row->SetNumberField(TEXT("motion_blur_quality"), BlurCVar ? BlurCVar->GetInt() : -1);
			const auto Val = MakeShared<FJsonValueObject>(Row);
			CamRingJson.Add(Val);
			if (CamRingJson.Num() > 16) CamRingJson.RemoveAt(0);
			if (bRequestedAttackSnap && AttackWindowJson.Num() < 24) AttackWindowJson.Add(Val);
		}

		void AppendLiveness(const TCHAR* Stage)
		{
			const auto Row = MakeShared<FJsonObject>();
			Row->SetNumberField(TEXT("seconds"), World->GetTimeSeconds());
			Row->SetStringField(TEXT("stage"), Stage);
			Row->SetNumberField(TEXT("rider_health"), PC->GetFabGameplay()->GetHealth());
			Row->SetArrayField(TEXT("rider_position_cm"), VecJson(Rider->GetActorLocation()));
			Row->SetNumberField(TEXT("boss_health"), Boss->GetHealth());
			Row->SetStringField(TEXT("boss_action"), StaticEnum<EScalebornBossAction>()->GetNameStringByValue(int64(Boss->GetBossAction())));
			Row->SetNumberField(TEXT("rifle_loaded"), Actions->GetLoadedRounds());
			FString Line;
			const auto Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Line);
			FJsonSerializer::Serialize(Row, Writer);
			LivenessNdjson += Line + TEXT("\n");
		}

		bool BeginRetreat(double Now)
		{
			if (++RetreatCount > 40) return false;
			const FVector Start = Rider->GetActorLocation();
			const FVector BossAt = Boss->GetActorLocation();
			const double AwayRad = FMath::Atan2(Start.Y - BossAt.Y, Start.X - BossAt.X);
			double BestScore = -1e18;
			double BestStride = 0.0;
			FVector BestTarget = Start;
			bool bFound = false;

			static const double DegOffsets[] = { 0, 30, -30, 65, -65, 100, -100, 150, -150, 180 };
			static const double StepAmounts[] = { 180, 360, 540, 720 };
			FCollisionQueryParams Query(SCENE_QUERY_STAT(InfernalRetreat), true, Rider.Get());
			Query.AddIgnoredActor(Boss.Get());

			for (double Deg : DegOffsets)
			{
				const double Rad = AwayRad + FMath::DegreesToRadians(Deg);
				const FVector Dir(FMath::Cos(Rad), FMath::Sin(Rad), 0.0);
				if (bHasBlockedHeading && FVector::DotProduct(Dir, BlockedHeading) > 0.76) continue;
				for (double Amount : StepAmounts)
				{
					const FVector Target = Start + Dir * Amount;
					const double Radial = FVector::Dist2D(Target, ArenaCenter);
					FHitResult PathHit, GroundHit;
					if (Radial > 1690.0 || World->LineTraceSingleByChannel(PathHit, Start, Target, ECC_Visibility, Query)) break;
					if (!World->LineTraceSingleByChannel(GroundHit, Target + FVector(0, 0, 120), Target - FVector(0, 0, 245), ECC_Visibility, Query)
						|| GroundHit.ImpactNormal.Z < 0.70) break;
					const double Gap = FVector::Dist(Target, BossAt);
					const double Score = FMath::Min(Gap, 1170.0) - 0.24 * Radial + 0.17 * Amount;
					if (!bFound || Score > BestScore)
					{
						bFound = true; BestScore = Score; BestStride = Amount; BestTarget = Target;
					}
				}
			}
			if (!bFound) return false;
			RetreatStart = Start;
			RetreatStride = BestStride;
			RetreatHeading = (BestTarget - Start).Rotation();
			SetState(EState::RetreatTurn, Now);
			return true;
		}

		void StartRetreatMovement(double Now)
		{
			RetreatStart = Rider->GetActorLocation();
			AppendLiveness(TEXT("retreat requested"));
			PC->SimulateKey(EKeys::W.GetFName(), true); bKeysHeldW = true;
			if (Distance2D() < 460.0)
			{
				PC->SimulateKey(EKeys::Q.GetFName(), true);
				PC->SimulateKey(EKeys::Q.GetFName(), false);
			}
			PC->SimulateKey(EKeys::LeftShift.GetFName(), true); bKeysHeldShift = true;
			SetState(EState::RetreatMove, Now);
		}

		bool HasCapture(const TCHAR* Name) const
		{
			const FString Base = RenderedDir / Name;
			FString Text, CaptureState;
			TSharedPtr<FJsonObject> Receipt;
			return IFileManager::Get().FileSize(*(Base + TEXT(".png"))) > 0
				&& FFileHelper::LoadFileToString(Text, *(Base + TEXT(".json")))
				&& FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Receipt)
				&& Receipt.IsValid() && Receipt->TryGetStringField(TEXT("state"), CaptureState)
				&& CaptureState == TEXT("complete");
		}

		bool ObserveCleave()
		{
			if (!bObserverStarted || !Boss.IsValid()) return false;
			RecordCameraTick(TEXT("combat"));
			if (bRequestedAttackSnap || Boss->GetBossAction() != EScalebornBossAction::Attack) return false;
			if (!BossInFront())
			{
				AimBoss();
				return true;
			}
			AttackWindowJson = CamRingJson;
			PC->ConsoleCommand(TEXT("scaleborn.TestInfernalRenderedSnap Attack attack_input"));
			bRequestedAttackSnap = true;
			return true;
		}

		void RecordRifleAttempt()
		{
			const auto Attempt = MakeShared<FJsonObject>();
			Attempt->SetNumberField(TEXT("health_before"), BeforeShotHp);
			Attempt->SetNumberField(TEXT("health_after"), Boss->GetHealth());
			Attempt->SetNumberField(TEXT("ammo_before"), BeforeShotAmmo);
			Attempt->SetNumberField(TEXT("ammo_after"), Actions->GetLoadedRounds());
			Attempt->SetNumberField(TEXT("rider_health"), PC->GetFabGameplay()->GetHealth());
			AttemptsJson.Add(MakeShared<FJsonValueObject>(Attempt));
		}

		bool Tick()
		{
			const double Now = FPlatformTime::Seconds();
			if (Now - StartedAt > 240.0) return Finish(false, TEXT("Packaged Infernal driver exceeded 240s bound"));
			if (!World.IsValid() && GEngine && GEngine->GameViewport) World = GEngine->GameViewport->GetWorld();
			if (!World.IsValid() || !World->HasBegunPlay()) return true;

			if (State == EState::WaitGameReady)
			{
				PC = Cast<AScalebornPlayerController>(World->GetFirstPlayerController());
				Rider = PC.IsValid() ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
				Actions = Rider.IsValid() ? Rider->FindComponentByClass<UScalebornRiderActionComponent>() : nullptr;
				for (TActorIterator<AScalebornFabRegions> It(World.Get()); It; ++It) { Regions = *It; break; }
				if (!PC.IsValid() || !Rider.IsValid() || !Actions.IsValid() || !Regions.IsValid() || !PC->CanLoadProgress() || World->GetTimeSeconds() < 3.f) return true;
				if (!PrepareCapeCheck()) return Finish(false, TEXT("Animated cape collision fixture could not bind the rider physics asset"));
				Rider->GetCharacterMovement()->StopMovementImmediately();
				Rider->GetCharacterMovement()->SetMovementMode(MOVE_None);
				Rider->SetActorLocation(AScalebornFabRegions::GetRegionCenter(TEXT("VolcanoLand")) + FVector(0, 0, 50000.0), false, nullptr, ETeleportType::TeleportPhysics);
				SetState(EState::StreamVolcano, Now);
				return true;
			}

			if (!PC.IsValid() || !Rider.IsValid() || PC->GetPawn() != Rider.Get() || !PC->GetFabGameplay() || !PC->PlayerCameraManager || !Regions.IsValid() || !Actions.IsValid())
			{
				return Finish(false, TEXT("Lost player/rider ownership"));
			}
			if (State >= EState::StageNearBoss && (PC->GetFabGameplay()->GetHealth() <= 0.f || !Regions->IsRegionVisible(TEXT("VolcanoLand"))))
			{
				return Finish(false, TEXT("Rider died or VolcanoLand unloaded"));
			}

			if (CameraBoom.IsValid() && !CameraBoom->SocketOffset.Equals(ExpectedSocketOffset, 0.0001))
				return Finish(false, TEXT("Infernal A/B fixture camera socket offset changed unexpectedly"));

			switch (State)
			{
			case EState::StreamVolcano:
			{
				if (!Regions->IsRegionVisible(TEXT("VolcanoLand"))) return true;
				for (TActorIterator<AScalebornWorldBoss> It(World.Get()); It; ++It)
				{
					if (It->GetBossKind() == EScalebornBoss::Infernal && It->GetHealth() > 0.f) { Boss = *It; break; }
				}
				if (!Boss.IsValid()) return true;
				MaxBossHp = Boss->GetMaximumHealth();
				ArenaCenter = Boss->GetActorLocation();
				FHitResult Hit;
				FCollisionQueryParams Query(SCENE_QUERY_STAT(InfernalStage), true, Rider.Get());
				Query.AddIgnoredActor(Boss.Get());
				const FVector Probe = ArenaCenter + FVector(750.0, 0.0, 0.0);
				if (!World->LineTraceSingleByChannel(Hit, Probe + FVector(0, 0, 1000), Probe - FVector(0, 0, 1500), ECC_Visibility, Query)
					|| !Hit.GetActor() || !Hit.GetActor()->ActorHasTag(TEXT("VolcanoLand")) || Hit.ImpactNormal.Z < 0.70)
				{
					return Finish(false, TEXT("No VolcanoLand arena floor near Infernal"));
				}
				if (!Rider->TeleportTo(Hit.ImpactPoint + FVector(0, 0, Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.0), (ArenaCenter - Probe).Rotation())) return Finish(false, TEXT("Could not stage on the arena floor"));
				Rider->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
				SetState(EState::StageNearBoss, Now);
				return true;
			}
			case EState::StageNearBoss:
				if (!Rider->GetCharacterMovement()->IsMovingOnGround()) return true;
				if (!PrepareCameraAB()) return Finish(false, TEXT("Infernal A/B could not bind the ordinary collision-enabled rider camera"));
				if (Actions->GetEquippedWeapon() != EScalebornRiderWeapon::Rifle)
				{
					PC->SimulateKey(EKeys::Period.GetFName(), true);
					PC->SimulateKey(EKeys::Period.GetFName(), false);
				}
				SetState(EState::EquipRifle, Now);
				return true;

			case EState::EquipRifle:
				if (Actions->GetEquippedWeapon() != EScalebornRiderWeapon::Rifle)
				{
					if (Now - StateStartedAt > 12.0) return Finish(false, TEXT("Rifle did not equip"));
					return true;
				}
				PC->ConsoleCommand(TEXT("scaleborn.TestInfernalRenderedStart"));
				SetState(EState::StartObserver, Now);
				return true;

			case EState::StartObserver:
			{
				FString StartText;
				if (!FFileHelper::LoadFileToString(StartText, *(RenderedDir / TEXT("start.json"))))
				{
					if (Now - StateStartedAt > 15.0) return Finish(false, TEXT("Observer start.json missing"));
					return true;
				}
				TSharedPtr<FJsonObject> StartReceipt;
				FString ObserverState;
				if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(StartText), StartReceipt)
					|| !StartReceipt.IsValid() || !StartReceipt->TryGetStringField(TEXT("state"), ObserverState)
					|| ObserverState != TEXT("ready")) return Finish(false, TEXT("Observer did not become ready"));
				bObserverStarted = true;
				CleaveSetupStarted = World->GetTimeSeconds();
				SetState(EState::CleaveSetup, Now);
				return true;
			}

			case EState::CleaveSetup:
				if (!Boss.IsValid()) return Finish(false, TEXT("Infernal disappeared before the cleave"));
				if (HasCapture(TEXT("attack_input")))
				{
				if (FParse::Param(FCommandLine::Get(), TEXT("ScalebornInfernalCapeCleaveOnly")))
					return Finish(true, TEXT("Cape diagnostic captured the live cleave viewport"));
					SetState(EState::WaitClearToAct, Now);
					return true;
				}
				if (World->GetTimeSeconds() - CleaveSetupStarted > 35.) return Finish(false, TEXT("No fresh cleave viewport capture before the rifle exchange"));
				if (!ObserveCleave()) AimBoss();
				return true;

			case EState::WaitClearToAct:
				if (!Boss.IsValid() || Boss->GetHealth() <= 0.f) return Finish(false, TEXT("Boss missing"));
				if (ObserveCleave()) return true;
				if (Boss->GetBossAction() == EScalebornBossAction::Phase) { bPhaseSeen = true; SetState(EState::PhaseObserve, Now); return true; }
				if (Distance2D() < 700.0) { if (!BeginRetreat(Now)) return Finish(false, TEXT("No retreat lane")); return true; }
				if (!PC->CanLoadProgress()) return true;
				if (Actions->GetLoadedRounds() == 0) { SetState(EState::ReloadPress, Now); return true; }
				SetState(EState::AimSettle, Now);
				return true;

			case EState::ReloadPress:
				if (++ReloadAttempts > 5) return Finish(false, TEXT("Reload failed after 5 attempts"));
				AppendLiveness(TEXT("reload requested"));
				PC->SimulateKey(EKeys::R.GetFName(), true);
				PC->SimulateKey(EKeys::R.GetFName(), false);
				SetState(EState::ReloadWait, Now);
				return true;

			case EState::ReloadWait:
				if (Actions->GetLoadedRounds() > 0 || Boss->GetBossAction() == EScalebornBossAction::Phase)
				{
					SetState(EState::WaitClearToAct, Now);
					return true;
				}
				if (Distance2D() < 360.0) { if (!BeginRetreat(Now)) return Finish(false, TEXT("No reload retreat lane")); return true; }
				if (++StateTicks >= 78) SetState(EState::WaitClearToAct, Now);
				return true;

			case EState::RetreatTurn:
				if (FMath::Abs(WrapAngleDeg(RetreatHeading.Yaw - PC->GetControlRotation().Yaw)) <= 5.0)
				{
					StartRetreatMovement(Now);
					return true;
				}
				if (++StateTicks > 40) return Finish(false, TEXT("Mouse turn did not reach the surveyed retreat heading"));
				MouseToward(RetreatHeading);
				return true;

			case EState::RetreatMove:
				if (++StateTicks >= 42 || FVector::Dist(Rider->GetActorLocation(), RetreatStart) > FMath::Max(150.0, RetreatStride - 80.0)
					|| Boss->GetBossAction() == EScalebornBossAction::Phase)
				{
					ReleaseHeldMoveKeys();
					const double Moved = FVector::Dist(Rider->GetActorLocation(), RetreatStart);
					bHasBlockedHeading = Moved < 85.0;
					if (bHasBlockedHeading) BlockedHeading = RetreatHeading.Vector().GetSafeNormal2D();
					SetState(EState::WaitClearToAct, Now);
				}
				return true;

			case EState::AimSettle:
				if (Boss->GetBossAction() == EScalebornBossAction::Phase) { bPhaseSeen = true; SetState(EState::PhaseObserve, Now); return true; }
				AimBoss();
				if (++StateTicks >= 8 && RifleAligned())
				{
					BeforeShotHp = Boss->GetHealth();
					BeforeShotAmmo = Actions->GetLoadedRounds();
					AppendLiveness(TEXT("shot requested"));
					PC->SimulateKey(EKeys::LeftMouseButton.GetFName(), true);
					bFireHeld = true;
					SetState(EState::FirePress, Now);
				}
				else if (StateTicks > 30 && Distance2D() < 480.0)
				{
					if (!BeginRetreat(Now)) return Finish(false, TEXT("No aiming retreat lane"));
				}
				return true;

			case EState::FirePress:
				AimBoss();
				if (++StateTicks >= 3)
				{
					PC->SimulateKey(EKeys::LeftMouseButton.GetFName(), false);
					bFireHeld = false;
					SetState(EState::FireWait, Now);
				}
				return true;

			case EState::FireWait:
				if (ObserveCleave()) return true;
				if (Boss->GetBossAction() == EScalebornBossAction::Phase)
				{
					RecordRifleAttempt();
					bPhaseSeen = true;
					SetState(EState::PhaseObserve, Now);
					return true;
				}
				AimBoss();
				if (++StateTicks >= 36)
				{
					RecordRifleAttempt();
					SetState(EState::WaitClearToAct, Now);
				}
				return true;

			case EState::PhaseObserve:
			{
				const FVector Root = Boss->GetActorLocation();
				const float HalfBoss = Boss->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
				FHitResult FloorHit;
				FCollisionQueryParams Query(SCENE_QUERY_STAT(InfernalPhaseFloor), true, Boss.Get());
				Query.AddIgnoredActor(Rider.Get());
				const bool bHit = World->LineTraceSingleByChannel(FloorHit, Root + FVector(0, 0, 35), Root - FVector(0, 0, HalfBoss + 185), ECC_Visibility, Query);
				const bool bArena = bHit && FloorHit.GetActor() && FloorHit.GetActor()->ActorHasTag(TEXT("VolcanoLand")) && FloorHit.ImpactNormal.Z > 0.69;
				const auto Row = MakeShared<FJsonObject>();
				Row->SetNumberField(TEXT("phase_update"), FloorsJson.Num() + 1);
				Row->SetBoolField(TEXT("grounded"), Boss->GetCharacterMovement()->IsMovingOnGround());
				Row->SetBoolField(TEXT("matching_arena_support"), bArena);
				Row->SetStringField(TEXT("component"), bHit && FloorHit.GetComponent() ? FloorHit.GetComponent()->GetPathName() : TEXT(""));
				if (bHit) Row->SetArrayField(TEXT("impact_cm"), VecJson(FloorHit.ImpactPoint));
				Row->SetNumberField(TEXT("capsule_base_cm"), Root.Z - HalfBoss);
				const int32 Update = FloorsJson.Num() + 1;
				if (Update == 1)
				{
					HpAtPhase = Boss->GetHealth();
					PhaseClip = Boss->GetActiveBossClip();
				}
				if ((Update == 4 || Update == 12 || Update == 18 || Update == 27 || Update == 39)
					&& bArena && Boss->GetCharacterMovement()->IsMovingOnGround()) ++ValidPhaseProbes;
				FloorsJson.Add(MakeShared<FJsonValueObject>(Row));

				AimBoss();
				if (FloorsJson.Num() == 14 && !bRequestedPhaseSnap)
				{
					PC->ConsoleCommand(TEXT("scaleborn.TestInfernalRenderedSnap Phase phase_input"));
					bRequestedPhaseSnap = true;
				}
				if (Boss->GetBossAction() != EScalebornBossAction::Phase || FloorsJson.Num() >= 60)
				{
					const bool bDamageObserved = AttemptsJson.ContainsByPredicate([](const TSharedPtr<FJsonValue>& Attempt)
					{
						const auto& Row = Attempt->AsObject();
						return Row->GetNumberField(TEXT("ammo_after")) < Row->GetNumberField(TEXT("ammo_before"))
							&& Row->GetNumberField(TEXT("health_after")) < Row->GetNumberField(TEXT("health_before"));
					});
					const bool bPassed = bDamageObserved && HpAtPhase > 0.f && HpAtPhase <= MaxBossHp * .46f
						&& ValidPhaseProbes == 5 && HasCapture(TEXT("attack_input")) && HasCapture(TEXT("phase_input"));
					return Finish(bPassed, bPassed ? TEXT("Ordinary input, attack and phase captures, and five phase floor probes passed")
						: TEXT("Incomplete combat, viewport, or phase floor evidence"));
				}
				return true;
			}

			case EState::Finished:
				return false;
			}
			return true;
		}
	};

	static void RunPackagedInfernalCombat(const TArray<FString>& Args, UWorld* World)
	{
		FString PlanDir;
		static bool bStarted = false;
		if (!Args.IsEmpty() || bStarted || !IsAllowedPackagedProfile(World, PlanDir)) return;
		using namespace ScalebornInfernalCameraAB;
		const EMode CameraMode = Mode();
		if (CameraMode == EMode::Invalid || (CameraMode != EMode::Off
			&& FParse::Param(FCommandLine::Get(), TEXT("ScalebornInfernalCapeCleaveOnly"))))
		{
			UE_LOG(LogTemp, Error, TEXT("Infernal camera A/B requires Stock or Shoulder75 and the full cleave/phase replay"));
			FPlatformMisc::RequestExitWithStatus(false, 1);
			return;
		}
		bStarted = true;
		const auto Driver = MakeShared<FInfernalPackagedDriver>();
		Driver->CameraMode = CameraMode;
		Driver->World = World;
		Driver->PlanDir = PlanDir;
		Driver->RenderedDir = PlanDir / TEXT("InfernalRendered");
		Driver->StartedAt = FPlatformTime::Seconds();
		FTSTicker::GetCoreTicker().AddTicker(TEXT("ScalebornPackagedInfernalCombat"), 0.f, [Driver](float)
		{
			return Driver->Tick();
		});
	}

	static FAutoConsoleCommandWithWorldAndArgs PackagedInfernalCombatCommand(
		TEXT("scaleborn.TestPackagedInfernalCombat"),
		TEXT("Run isolated packaged ordinary-mouse Infernal cleave & phase verification."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunPackagedInfernalCombat));
}

#endif
