#include "CoreMinimal.h"

#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/LightComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProperties.h"
#include "ImageUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/ScopeLock.h"
#include "ScalebornExpedition.h"
#include "ScalebornFabLocationDoor.h"
#include "ScalebornFabRegions.h"
#include "ScalebornInfernalCameraAB.h"
#include "ScalebornPlayerController.h"
#include "ScalebornWarCamp.h"
#include "ScalebornWorldBoss.h"
#include "SceneView.h"
#include "SceneViewExtension.h"
#include "Serialization/JsonSerializer.h"
#include "UnrealClient.h"
#include "UObject/UnrealType.h"

namespace
{
	const FName HomeEntrance(TEXT("ScalebornHomeEntrance"));
	const FName HomeArrival(TEXT("ScalebornLocationArrival"));
	const FName HomeThreshold(TEXT("ScalebornHomeThreshold"));
	const FName InteractKey(TEXT("E"));
	constexpr double PorchToDoorPlane = 103.0; // local home arrival X=404, jamb X=301 from setup_fab_locations.py

	TArray<TSharedPtr<FJsonValue>> VectorJson(const FVector& Vector)
	{
		return {MakeShared<FJsonValueNumber>(Vector.X), MakeShared<FJsonValueNumber>(Vector.Y), MakeShared<FJsonValueNumber>(Vector.Z)};
	}

	bool IsRoofAsset(const UStaticMesh& Asset)
	{
		const FString Path = Asset.GetPathName();
		return Path == TEXT("/Game/Alchemy_Hut/Meshes/SM_Roof_Wooden_01.SM_Roof_Wooden_01")
			|| Path == TEXT("/Game/Alchemy_Hut/Meshes/SM_CeilingBeams_Wooden_01.SM_CeilingBeams_Wooden_01");
	}

	struct FGameplayView
	{
		FVector Location = FVector::ZeroVector;
		double RealSeconds = 0.;
		float Exposure = 0.f, Luminance = 0.f, Minimum = 0.f, Maximum = 0.f, Bias = 0.f;
		uint32 Sample = 0, History = 0;
		EAutoExposureMethod Method = AEM_MAX;
		bool bEyeAdaptationShowFlag = false;
		bool bCameraCut = false;
		FVector Direction = FVector::ZeroVector;
		float HighlightContrast = 0.f, FilmGrain = 0.f, Bloom = 0.f;

		bool HasNormalExposure() const
		{
			return History != 0 && bEyeAdaptationShowFlag && (Method == AEM_Histogram || Method == AEM_Basic)
				&& Maximum > Minimum && FMath::IsFinite(Exposure) && Exposure > 0.f && FMath::IsFinite(Luminance);
		}
	};

	class FGameplayExposureView final : public FSceneViewExtensionBase
	{
	public:
		FGameplayExposureView(const FAutoRegister& Register, const FRenderTarget* InTarget)
			: FSceneViewExtensionBase(Register), Target(InTarget) {}

		FGameplayView Snapshot()
		{
			FScopeLock Lock(&Mutex);
			return Latest;
		}

		void PostRenderViewFamily_RenderThread(FRDGBuilder&, FSceneViewFamily& Family) override
		{
			if (Family.RenderTarget != Target || Family.Views.Num() != 1 || Family.Views[0]->bIsSceneCapture) return;
			const FSceneView& View = *Family.Views[0];
			const auto& Settings = View.FinalPostProcessSettings;
			FScopeLock Lock(&Mutex);
			if (View.State && View.State != LastState) ++History;
			LastState = View.State;
			Latest = {View.ViewLocation, Family.Time.GetRealTimeSeconds(), View.GetLastEyeAdaptationExposure(),
				View.GetLastAverageSceneLuminance(), Settings.AutoExposureMinBrightness, Settings.AutoExposureMaxBrightness,
				Settings.AutoExposureBias, Latest.Sample + 1, LastState ? History : 0, Settings.AutoExposureMethod,
				Family.EngineShowFlags.EyeAdaptation != 0, View.bCameraCut, View.GetViewDirection(),
				float(Settings.ColorContrastHighlights.X), Settings.FilmGrainIntensity, Settings.BloomIntensity};
		}

	private:
		const FRenderTarget* Target;
		const FSceneViewStateInterface* LastState = nullptr;
		FCriticalSection Mutex;
		FGameplayView Latest;
		uint32 History = 0;
	};

	bool IsDedicatedProfile(int32& Hour, const TArray<FString>& Args)
	{
		FString Root, UserDir;
		const TCHAR* Command = FCommandLine::Get();
		if (Args.Num() != 1 || !LexTryParseString(Hour, *Args[0]) || (Hour != 12 && Hour != 22)
			|| !FParse::Value(Command, TEXT("ScalebornFixtureRoot="), Root)
			|| !FParse::Value(Command, TEXT("UserDir="), UserDir)) return false;
		FString Saved = FPaths::ProjectSavedDir();
		FPaths::NormalizeDirectoryName(Root);
		FPaths::NormalizeDirectoryName(UserDir);
		FPaths::NormalizeDirectoryName(Saved);
		return FPaths::GetCleanFilename(Root).StartsWith(TEXT("ScalebornPackagedExposureVerification-"))
			&& FPaths::IsSamePath(Root, UserDir) && FPaths::IsSamePath(Saved, Root / TEXT("Saved"));
	}

	struct FExposureRoute
	{
		enum class EStage : uint8 { Spawn, Beach, Arriving, Porch, Entering, RoomTurn, Room, LeavingRoom, Returning, Returned };
		FExposureRoute(int32 InHour, UWorld* InWorld) : Hour(InHour), World(InWorld) {}

		int32 Hour;
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<ACharacter> Rider;
		TWeakObjectPtr<AScalebornPlayerController> Player;
		TWeakObjectPtr<AScalebornFabLocationDoor> Exterior;
		TWeakObjectPtr<ULevel> HomeLevel;
		TArray<TWeakObjectPtr<UStaticMeshComponent>> RoomRoofComponents;
		TSharedPtr<FGameplayExposureView, ESPMode::ThreadSafe> Observer;
		TSharedRef<FJsonObject> Evidence = MakeShared<FJsonObject>();
		TSharedRef<FJsonObject> Shots = MakeShared<FJsonObject>();
		TArray<TSharedPtr<FJsonValue>> Samples;
		EStage Stage = EStage::Spawn;
		FVector Porch = FVector::ZeroVector;
		double PorchFacingYaw = 0.;
		int32 GroundedCrossingTicks = 0, GroundedReturnTicks = 0;
		int32 EntryThresholdTicks = 0, ReturnThresholdTicks = 0;
		bool bReachedReturnPorch = false;
		FDelegateHandle ScreenshotHandle;
		FString ScreenshotName, ScreenshotError;
		double Started = FPlatformTime::Seconds(), StageStart = 0., LastSampleSeconds = -1.;
		uint64 ReleaseKeyFrame = 0;
		uint32 LastView = 0, BeforeScreenshot = 0;
		uint32 RoomCaptureFrame = 0;
		FVector RoomCaptureCamera = FVector::ZeroVector;
		int32 ScreenshotRequests = 0, ScreenshotCallbacks = 0, RoomSamplesAfterCapture = 0;

		const TCHAR* StageName() const
		{
			switch (Stage)
			{
				case EStage::Beach: return TEXT("beach_exterior");
				case EStage::Arriving: return TEXT("portal_arrival");
				case EStage::Porch: return TEXT("house_porch");
				case EStage::Entering: return TEXT("front_door_walk");
				case EStage::RoomTurn: return TEXT("room_camera_turn");
				case EStage::Room: return TEXT("house_room");
				case EStage::LeavingRoom: return TEXT("front_door_return");
				case EStage::Returning: return TEXT("portal_return");
				case EStage::Returned: return TEXT("beach_return");
				default: return TEXT("spawn");
			}
		}

		FString Folder() const { return FPaths::ProjectSavedDir() / TEXT("PlanVerification/HomeGameplayExposure"); }
		double InsideDoorway(const FVector& Point) const
		{
			return Porch.X - PorchToDoorPlane - Point.X;
		}

		bool HasInteriorFloor() const
		{
			const auto& Floor = Rider->GetCharacterMovement()->CurrentFloor;
			const UPrimitiveComponent* Component = Floor.HitResult.GetComponent();
			return Floor.IsWalkableFloor() && Floor.HitResult.bBlockingHit && Component && Component->GetOwner()
				&& Component->GetOwner()->GetLevel() == HomeLevel.Get()
				&& Component->GetCollisionResponseToChannel(Rider->GetCapsuleComponent()->GetCollisionObjectType()) == ECR_Block;
		}

		void RecordThresholdSupport(const TCHAR* Key, int32& Count)
		{
			if (!HasInteriorFloor()) return;
			const FHitResult& Floor = Rider->GetCharacterMovement()->CurrentFloor.HitResult;
			const UPrimitiveComponent* Support = Floor.GetComponent();
			if (!Support->GetOwner()->ActorHasTag(HomeThreshold) || ++Count != 1) return;
			const auto Row = MakeShared<FJsonObject>();
			Row->SetStringField(TEXT("component"), Support->GetPathName());
			Row->SetArrayField(TEXT("support_cm"), VectorJson(Floor.ImpactPoint));
			Row->SetArrayField(TEXT("support_normal"), VectorJson(Floor.ImpactNormal));
			Row->SetArrayField(TEXT("rider_cm"), VectorJson(Rider->GetActorLocation()));
			Evidence->SetObjectField(Key, Row);
		}

		bool Write(bool bPassed, const TCHAR* Message)
		{
			Evidence->SetBoolField(TEXT("passed"), bPassed);
			Evidence->SetBoolField(TEXT("cooked"), FPlatformProperties::RequiresCookedData());
			Evidence->SetStringField(TEXT("stage"), StageName());
			Evidence->SetStringField(TEXT("message"), Message);
			Evidence->SetNumberField(TEXT("hour"), Hour);
			Evidence->SetNumberField(TEXT("screenshot_requests"), ScreenshotRequests);
			Evidence->SetNumberField(TEXT("screenshot_callbacks"), ScreenshotCallbacks);
			Evidence->SetNumberField(TEXT("room_samples_after_capture"), RoomSamplesAfterCapture);
			Evidence->SetNumberField(TEXT("return_grounded_crossing_ticks"), GroundedReturnTicks);
			Evidence->SetNumberField(TEXT("entry_threshold_support_ticks"), EntryThresholdTicks);
			Evidence->SetNumberField(TEXT("return_threshold_support_ticks"), ReturnThresholdTicks);
			Evidence->SetStringField(TEXT("screenshot_pending"), ScreenshotName);
			Evidence->SetObjectField(TEXT("screenshots"), Shots);
			Evidence->SetArrayField(TEXT("exposure_samples"), Samples);
			FString Output;
			FJsonSerializer::Serialize(Evidence, TJsonWriterFactory<>::Create(&Output));
			IFileManager::Get().MakeDirectory(*Folder(), true);
			return FFileHelper::SaveStringToFile(Output, *(Folder() / TEXT("walk.json")));
		}

		bool Finish(bool bPassed, const TCHAR* Message)
		{
			if (ScreenshotHandle.IsValid()) UGameViewportClient::OnScreenshotCaptured().Remove(ScreenshotHandle);
			if (ReleaseKeyFrame && Player.IsValid()) Player->SimulateKey(InteractKey, false);
			if (Rider.IsValid()) Rider->GetCharacterMovement()->StopMovementImmediately();
			Observer.Reset();
			bPassed = Write(bPassed, Message) && bPassed;
			UE_LOG(LogTemp, Display, TEXT("SCALEBORN_HOME_EXPOSURE %s %s"), bPassed ? TEXT("PASS") : TEXT("FAIL"), Message);
			FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
			return false;
		}

		void EnterStage(EStage NewStage)
		{
			Stage = NewStage;
			StageStart = World->GetTimeSeconds();
			Write(false, TEXT("running"));
		}

		void PressE()
		{
			Player->SimulateKey(InteractKey, true);
			ReleaseKeyFrame = GFrameCounter + 3;
		}

		TSharedRef<FJsonObject> ViewJson(const FGameplayView& View) const
		{
			const auto Row = MakeShared<FJsonObject>();
			Row->SetNumberField(TEXT("render_sample"), View.Sample);
			Row->SetNumberField(TEXT("view_history"), View.History);
			Row->SetNumberField(TEXT("render_real_seconds"), View.RealSeconds);
			Row->SetNumberField(TEXT("world_seconds"), World->GetTimeSeconds());
			Row->SetStringField(TEXT("stage"), StageName());
			Row->SetArrayField(TEXT("player_view_cm"), VectorJson(View.Location));
			Row->SetArrayField(TEXT("rider_cm"), VectorJson(Rider->GetActorLocation()));
			const auto& Move = *Rider->GetCharacterMovement();
			const UPrimitiveComponent* Floor = Move.CurrentFloor.HitResult.GetComponent();
			Row->SetBoolField(TEXT("grounded"), Move.IsMovingOnGround());
			Row->SetStringField(TEXT("floor_component"), Floor ? Floor->GetPathName() : FString());
			if (const auto* Mesh = Cast<UStaticMeshComponent>(Floor); Mesh && Mesh->GetStaticMesh())
				Row->SetStringField(TEXT("floor_asset"), Mesh->GetStaticMesh()->GetPathName());
			Row->SetBoolField(TEXT("same_streamed_blocking_floor"), HasInteriorFloor());
			if (HomeLevel.IsValid() && FMath::Abs(Rider->GetActorLocation().Z - Porch.Z) < 1500.)
			{
				Row->SetNumberField(TEXT("rider_inside_doorway_cm"), InsideDoorway(Rider->GetActorLocation()));
				Row->SetNumberField(TEXT("camera_inside_doorway_cm"), InsideDoorway(View.Location));
			}
			Row->SetNumberField(TEXT("floor_normal_z"), Move.CurrentFloor.HitResult.ImpactNormal.Z);
			Row->SetNumberField(TEXT("player_control_yaw"), Player->GetControlRotation().Yaw);
			Row->SetBoolField(TEXT("camera_cut"), View.bCameraCut);
			Row->SetBoolField(TEXT("auto_exposure"), View.HasNormalExposure());
			Row->SetNumberField(TEXT("method"), int32(View.Method));
			Row->SetNumberField(TEXT("limit_min"), View.Minimum);
			Row->SetNumberField(TEXT("limit_max"), View.Maximum);
			Row->SetNumberField(TEXT("exposure_bias"), View.Bias);
			Row->SetNumberField(TEXT("eye_exposure"), View.Exposure);
			Row->SetNumberField(TEXT("average_scene_luminance"), View.Luminance);
			if (Stage == EStage::RoomTurn || Stage == EStage::Room)
			{
				Row->SetBoolField(TEXT("both_room_overheads"), HasRoomOverhead(View, &Row.Get()));
				Row->SetBoolField(TEXT("view_near_rider"),
					FVector::DistSquared(View.Location, Rider->GetActorLocation()) < FMath::Square(900.));
				Row->SetNumberField(TEXT("screenshot_requests"), ScreenshotRequests);
				Row->SetNumberField(TEXT("screenshot_callbacks"), ScreenshotCallbacks);
				Row->SetStringField(TEXT("screenshot_pending"), ScreenshotName);
			}
			return Row;
		}

		void FindRoomRoofComponents()
		{
			RoomRoofComponents.Reset();
			for (TActorIterator<AActor> It(World.Get()); It; ++It)
			{
				if (It->GetLevel() != HomeLevel.Get()) continue;
				for (UStaticMeshComponent* Mesh : TInlineComponentArray<UStaticMeshComponent*>(*It))
					if (const UStaticMesh* Asset = Mesh->GetStaticMesh(); Asset && IsRoofAsset(*Asset))
						RoomRoofComponents.Add(Mesh);
			}
		}

		bool TraceRoomOverhead(const FVector& Point, FHitResult& Roof, FHitResult& Ordinary) const
		{
			if (!HomeLevel.IsValid() || InsideDoorway(Point) < 40.) return false;
			const FVector End = Point + FVector(0, 0, 650);
			const FCollisionQueryParams Query(SCENE_QUERY_STAT(HomeExposureRoof), true, Rider.Get());
			World->LineTraceSingleByObjectType(Ordinary, Point, End, FCollisionObjectQueryParams(ECC_WorldStatic), Query);
			// Interior trim can be the first world hit on its way to the roof.
			bool bFoundRoof = false;
			for (const auto& WeakMesh : RoomRoofComponents)
			{
				UStaticMeshComponent* Mesh = WeakMesh.Get();
				const AActor* Owner = Mesh ? Mesh->GetOwner() : nullptr;
				const UStaticMesh* Asset = Mesh ? Mesh->GetStaticMesh() : nullptr;
				if (!Owner || Owner->IsHidden() || Owner->GetLevel() != HomeLevel.Get() || !Mesh->IsRegistered()
					|| !Mesh->IsVisible() || !Mesh->IsQueryCollisionEnabled() || Mesh->GetCollisionObjectType() != ECC_WorldStatic
					|| !Asset || !IsRoofAsset(*Asset)) continue;
				FHitResult Candidate;
				if (Mesh->LineTraceComponent(Candidate, Point, End, Query) && Candidate.GetComponent() == Mesh
					&& !Candidate.bStartPenetrating && Candidate.Distance > UE_KINDA_SMALL_NUMBER
					&& (!bFoundRoof || Candidate.Distance < Roof.Distance))
				{
					Roof = Candidate;
					bFoundRoof = true;
				}
			}
			return bFoundRoof;
		}

		bool HasRoomOverhead(const FGameplayView& View, FJsonObject* Report = nullptr) const
		{
			const FVector Head = Rider->GetActorLocation() + FVector(0, 0, 65.);
			FHitResult RiderHit, CameraHit, RiderOrdinary, CameraOrdinary;
			const bool bRiderRoof = TraceRoomOverhead(Head, RiderHit, RiderOrdinary);
			const bool bCameraRoof = TraceRoomOverhead(View.Location, CameraHit, CameraOrdinary);
			if (Report)
			{
				const auto WriteGeometry = [](FJsonObject& Row, const FHitResult& Hit)
				{
					if (const UPrimitiveComponent* Component = Hit.GetComponent())
					{
						Row.SetStringField(TEXT("component"), Component->GetPathName());
						Row.SetNumberField(TEXT("collision"), int32(Component->GetCollisionEnabled()));
						Row.SetArrayField(TEXT("hit_cm"), VectorJson(Hit.ImpactPoint));
						if (const auto* Mesh = Cast<UStaticMeshComponent>(Component); Mesh && Mesh->GetStaticMesh())
							Row.SetStringField(TEXT("asset"), Mesh->GetStaticMesh()->GetPathName());
					}
				};
				const auto WriteHit = [&](const TCHAR* Key, const FHitResult& Roof, const FHitResult& Ordinary,
					const FVector& At, bool bRoof)
				{
					const auto Row = MakeShared<FJsonObject>();
					Row->SetBoolField(TEXT("positive_roof_witness"), bRoof);
					Row->SetStringField(TEXT("roof_witness_source"), TEXT("registered_component_collision"));
					Row->SetArrayField(TEXT("start_cm"), VectorJson(At));
					WriteGeometry(*Row, Roof);
					const auto FirstHit = MakeShared<FJsonObject>();
					FirstHit->SetBoolField(TEXT("blocking_hit"), Ordinary.bBlockingHit);
					FirstHit->SetBoolField(TEXT("start_penetrating"), Ordinary.bStartPenetrating);
					WriteGeometry(*FirstHit, Ordinary);
					Row->SetObjectField(TEXT("ordinary_first_hit"), FirstHit);
					Report->SetObjectField(Key, Row);
				};
				WriteHit(TEXT("rider_overhead"), RiderHit, RiderOrdinary, Head, bRiderRoof);
				WriteHit(TEXT("camera_overhead"), CameraHit, CameraOrdinary, View.Location, bCameraRoof);
			}
			return bRiderRoof && bCameraRoof;
		}

		void RecordRoomRoofCandidates(const FVector& Eye)
		{
			TArray<TSharedPtr<FJsonValue>> Candidates;
			for (const auto& WeakMesh : RoomRoofComponents)
			{
				const UStaticMeshComponent* Mesh = WeakMesh.Get();
				const AActor* Owner = Mesh ? Mesh->GetOwner() : nullptr;
				const UStaticMesh* Asset = Mesh ? Mesh->GetStaticMesh() : nullptr;
				if (!Asset || !Owner || Owner->GetLevel() != HomeLevel.Get()) continue;
				const FBox Bounds = Mesh->Bounds.GetBox();
				const auto Row = MakeShared<FJsonObject>();
				Row->SetStringField(TEXT("asset"), Asset->GetPathName());
				Row->SetStringField(TEXT("component"), Mesh->GetPathName());
				Row->SetBoolField(TEXT("covers_camera_xy_bounds"), Bounds.IsInsideOrOnXY(Eye));
				Row->SetBoolField(TEXT("covers_rider_xy_bounds"), Bounds.IsInsideOrOnXY(Rider->GetActorLocation()));
				Row->SetBoolField(TEXT("is_registered"), Mesh->IsRegistered());
				Row->SetBoolField(TEXT("is_visible"), Mesh->IsVisible() && !Owner->IsHidden());
				Row->SetBoolField(TEXT("query_collision_enabled"), Mesh->IsQueryCollisionEnabled());
				Row->SetNumberField(TEXT("collision_mode"), int32(Mesh->GetCollisionEnabled()));
				Row->SetArrayField(TEXT("bounds_min_cm"), VectorJson(Bounds.Min));
				Row->SetArrayField(TEXT("bounds_max_cm"), VectorJson(Bounds.Max));
				Candidates.Add(MakeShared<FJsonValueObject>(Row));
			}
			Evidence->SetArrayField(TEXT("room_roof_candidates"), Candidates);
		}

		void RecordReturnThresholdSurvey()
		{
			const auto* Movement = Rider->GetCharacterMovement();
			const auto* Capsule = Rider->GetCapsuleComponent();
			const FVector StandingAt = Capsule->GetComponentLocation();
			const double Step = Movement->MaxStepHeight;
			const double Radius = Capsule->GetScaledCapsuleRadius();
			const double DoorX = Porch.X - PorchToDoorPlane;
			const double BackX = FMath::Min(StandingAt.X, DoorX - Radius) - 55.;
			const double ExitX = DoorX + 60.;
			FCollisionQueryParams Query(SCENE_QUERY_STAT(HomeExposureReturn), false, Rider.Get());
			FCollisionResponseParams Responses;
			Capsule->InitSweepCollisionParams(Query, Responses);
			const FCollisionShape Shape = Capsule->GetCollisionShape();
			const auto HitJson = [&](const FHitResult& Hit)
			{
				const auto Row = MakeShared<FJsonObject>();
				Row->SetBoolField(TEXT("blocking"), Hit.bBlockingHit);
				Row->SetBoolField(TEXT("start_penetrating"), Hit.bStartPenetrating);
				if (const UPrimitiveComponent* Part = Hit.GetComponent())
				{
					Row->SetStringField(TEXT("component"), Part->GetPathName());
					if (const auto* Mesh = Cast<UStaticMeshComponent>(Part); Mesh && Mesh->GetStaticMesh())
						Row->SetStringField(TEXT("asset"), Mesh->GetStaticMesh()->GetPathName());
					Row->SetBoolField(TEXT("same_home_epoch"), Part->GetOwner() && Part->GetOwner()->GetLevel() == HomeLevel.Get());
					Row->SetArrayField(TEXT("impact_cm"), VectorJson(Hit.ImpactPoint));
					Row->SetArrayField(TEXT("impact_normal"), VectorJson(Hit.ImpactNormal));
					Row->SetBoolField(TEXT("movement_can_step_on_hit"), Movement->CanStepUp(Hit));
					Row->SetBoolField(TEXT("movement_walkable_hit"), Movement->IsWalkable(Hit));
				}
				return Row;
			};
			const auto Sweep = [&](const FVector& From, const FVector& Toward, FHitResult& Hit)
			{
				return World->SweepSingleByChannel(Hit, From, Toward, Capsule->GetComponentQuat(),
					Capsule->GetCollisionObjectType(), Shape, Query, Responses);
			};
			const auto Survey = MakeShared<FJsonObject>();
			Survey->SetArrayField(TEXT("standing_cm"), VectorJson(StandingAt));
			Survey->SetNumberField(TEXT("door_plane_x_cm"), DoorX);
			Survey->SetNumberField(TEXT("max_step_height_cm"), Step);
			Survey->SetNumberField(TEXT("capsule_radius_cm"), Radius);
			Survey->SetNumberField(TEXT("capsule_half_height_cm"), Capsule->GetScaledCapsuleHalfHeight());
			Survey->SetBoolField(TEXT("trace_complex_on_move"), Query.bTraceComplex);
			Survey->SetArrayField(TEXT("grounded_velocity_cm_s"), VectorJson(Movement->Velocity));
			Survey->SetArrayField(TEXT("acceleration_cm_s2"), VectorJson(Movement->GetCurrentAcceleration()));
			Survey->SetArrayField(TEXT("last_movement_input"), VectorJson(Rider->GetLastMovementInputVector()));
			Survey->SetObjectField(TEXT("actual_current_floor"), HitJson(Movement->CurrentFloor.HitResult));
			Survey->SetStringField(TEXT("actual_traversal_prompt"), Player->GetTraversalPrompt());
			if (const auto* Exit = AScalebornFabLocationDoor::FindNearby(*Rider); Exit && Exit->GetLevel() == HomeLevel.Get())
			{
				Survey->SetStringField(TEXT("nearby_same_epoch_location_door"), Exit->GetPathName());
				Survey->SetStringField(TEXT("nearby_location_door_prompt"), Exit->GetUsePrompt());
				Survey->SetNumberField(TEXT("nearby_location_door_distance_cm"), FVector::Dist(StandingAt, Exit->GetActorLocation()));
			}
			FHitResult Retreat;
			const FVector RetreatAt(BackX, StandingAt.Y, StandingAt.Z);
			const bool bRetreatBlocked = Sweep(StandingAt, RetreatAt, Retreat);
			Survey->SetObjectField(TEXT("straight_retreat"), HitJson(Retreat));
			TArray<TSharedPtr<FJsonValue>> Lanes;
			// The two authored jambs leave local Y [-425,-229]. Sample from the
			// existing approach (-288), toward the return marker (-334), then to either side.
			for (const double Offset : {0., -46., -86., 18.})
			{
				const double Y = Porch.Y + Offset;
				if (Y - Radius < Porch.Y - 137. || Y + Radius > Porch.Y + 59.) continue;
				const auto Lane = MakeShared<FJsonObject>();
				Lane->SetNumberField(TEXT("local_y_cm"), -288. + Offset);
				const FVector LaneStart(BackX, Y, StandingAt.Z);
				FHitResult Side, Approach;
				const bool bSideBlocked = !LaneStart.Equals(RetreatAt) && Sweep(RetreatAt, LaneStart, Side);
				const bool bApproachBlocked = Sweep(LaneStart, FVector(StandingAt.X, Y, StandingAt.Z), Approach);
				Lane->SetObjectField(TEXT("ground_height_lateral"), HitJson(Side));
				Lane->SetObjectField(TEXT("ground_height_approach"), HitJson(Approach));
				TArray<TSharedPtr<FJsonValue>> Sweeps;
				bool bStandingCrossingClear = false;
				for (const double Height : {0., 12., 27., Step, Step + 6.})
				{
					const FVector From(StandingAt.X, Y, StandingAt.Z + Height), To(ExitX, Y, From.Z);
					FHitResult Cross;
					const bool bBlocked = Sweep(From, To, Cross);
					const auto Sample = HitJson(Cross);
					Sample->SetNumberField(TEXT("height_above_stall_cm"), Height);
					Sample->SetArrayField(TEXT("start_cm"), VectorJson(From));
					Sample->SetArrayField(TEXT("end_cm"), VectorJson(To));
					Sweeps.Add(MakeShared<FJsonValueObject>(Sample));
					if (Height == 0.) bStandingCrossingClear = !bBlocked;
				}
				Lane->SetArrayField(TEXT("forward_capsule_sweeps"), Sweeps);
				TArray<TSharedPtr<FJsonValue>> Floors;
				bool bWalkableSupports = true;
				for (const double X : {BackX, StandingAt.X, DoorX + 20., ExitX})
				{
					FFindFloorResult Floor;
					Movement->FindFloor(FVector(X, Y, StandingAt.Z + FMath::Max(0., Step - 3.)), Floor, false);
					const auto Sample = HitJson(Floor.HitResult);
					Sample->SetNumberField(TEXT("probe_x_cm"), X);
					Sample->SetNumberField(TEXT("floor_distance_cm"), Floor.GetDistanceToFloor());
					Sample->SetBoolField(TEXT("walkable_floor"), Floor.IsWalkableFloor());
					Floors.Add(MakeShared<FJsonValueObject>(Sample));
					bWalkableSupports &= Floor.IsWalkableFloor() && Sample->HasField(TEXT("same_home_epoch"))
						&& Sample->GetBoolField(TEXT("same_home_epoch"));
				}
				Lane->SetArrayField(TEXT("native_floor_probes"), Floors);
				Lane->SetBoolField(TEXT("standing_route_candidate"),
					!bRetreatBlocked && !bSideBlocked && !bApproachBlocked && bStandingCrossingClear && bWalkableSupports);
				Lanes.Add(MakeShared<FJsonValueObject>(Lane));
			}
			Survey->SetArrayField(TEXT("lanes"), Lanes);
			Evidence->SetObjectField(TEXT("home_return_threshold_survey"), Survey);
			Write(false, TEXT("Grounded return threshold survey saved"));
		}

		bool RecordLights(const FGameplayView& View, const TSharedRef<FJsonObject>& Shot) const
		{
			int32 Directional = 0, Sky = 0, Near = 0;
			double SunZ = 0.;
			for (TActorIterator<ADirectionalLight> It(World.Get()); It; ++It)
			{
				if (It->IsHidden() || !It->GetLightComponent()->IsVisible() || It->GetLightComponent()->Intensity <= 0.f) continue;
				++Directional;
				SunZ = It->GetActorForwardVector().Z;
			}
			for (TActorIterator<ASkyLight> It(World.Get()); It; ++It)
				Sky += !It->IsHidden() && It->GetLightComponent()->IsVisible() && It->GetLightComponent()->Intensity > 0.f;
			for (TActorIterator<AActor> It(World.Get()); It; ++It)
			{
				if (It->IsHidden()) continue;
				for (const ULocalLightComponent* Light : TInlineComponentArray<ULocalLightComponent*>(*It))
					Near += Light->IsVisible() && Light->Intensity > 0.f
						&& FVector::DistSquared(View.Location, Light->GetComponentLocation()) < FMath::Square(Light->AttenuationRadius);
			}
			const double ExpectedSunZ = -FMath::Sin(FMath::DegreesToRadians((Hour - 6) * 15.));
			Shot->SetNumberField(TEXT("directional_lights"), Directional);
			Shot->SetNumberField(TEXT("skylights"), Sky);
			Shot->SetNumberField(TEXT("near_active_local_lights"), Near);
			Shot->SetNumberField(TEXT("actual_sun_z"), SunZ);
			Shot->SetNumberField(TEXT("expected_sun_z"), ExpectedSunZ);
			return Directional == 1 && Sky == 1 && FMath::Abs(SunZ - ExpectedSunZ) <= .02;
		}

		void CaptureCompleted(int32 Width, int32 Height, const TArray<FColor>& Pixels)
		{
			if (ScreenshotName.IsEmpty()) return;
			++ScreenshotCallbacks;
			const FGameplayView View = Observer->Snapshot();
			if (Width < 320 || Height < 180 || Pixels.Num() != Width * Height)
			{
				ScreenshotError = TEXT("Player screenshot had invalid dimensions");
				return;
			}
			const auto Shot = ViewJson(View);
			TArray64<uint8> Png;
			FImageUtils::PNGCompressImageArray(Width, Height, TArrayView64<const FColor>(Pixels.GetData(), Pixels.Num()), Png);
			if (Png.IsEmpty() || !FFileHelper::SaveArrayToFile(Png, *(Folder() / ScreenshotName)))
			{
				ScreenshotError = TEXT("Player screenshot could not be saved");
				return;
			}
			Shot->SetNumberField(TEXT("width"), Width);
			Shot->SetNumberField(TEXT("height"), Height);
			Shot->SetStringField(TEXT("file"), ScreenshotName);
			const bool bLightsMatch = RecordLights(View, Shot);
			Shot->SetBoolField(TEXT("expected_global_lights"), bLightsMatch);
			const bool bRoom = Stage == EStage::Room;
			const bool bRoomView = bRoom && Shot->GetBoolField(TEXT("both_room_overheads"))
				&& Shot->GetBoolField(TEXT("view_near_rider"));
			Shot->SetNumberField(TEXT("request_render_sample"), BeforeScreenshot);
			Shots->SetObjectField(StageName(), Shot);
			ScreenshotName.Reset();
			if (View.Sample <= BeforeScreenshot || !View.HasNormalExposure() || World->IsPaused())
				ScreenshotError = TEXT("Saved screenshot lacked a new adaptive gameplay view");
			else if (!bLightsMatch) ScreenshotError = TEXT("Global light counts or sun angle differ from the selected hour");
			else if (bRoom && (!bRoomView || !Shot->GetBoolField(TEXT("grounded")) || !HasInteriorFloor()))
				ScreenshotError = TEXT("Saved room lost the supported floor, nearby view or overhead witness");
			else if (bRoom)
			{
				RoomCaptureFrame = View.Sample;
				RoomCaptureCamera = View.Location;
			}
			if (bRoom) Write(false, ScreenshotError.IsEmpty() ? TEXT("Room frame accepted") : *ScreenshotError);
		}

		bool ShotReady(const FGameplayView& View)
		{
			if (Shots->HasField(StageName())) return true;
			if (ScreenshotName.IsEmpty())
			{
				BeforeScreenshot = View.Sample;
				ScreenshotName = FString::Printf(TEXT("hour%d_%s.png"), Hour, StageName());
				++ScreenshotRequests;
				FScreenshotRequest::RequestScreenshot(Folder() / ScreenshotName, false, false, false, FIntRect(), true);
			}
			return false;
		}

		bool Spawn()
		{
			const auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
			if (!Viewport || !Viewport->Viewport) return true;
			if (!World.IsValid()) World = Viewport->GetWorld();
			if (!World.IsValid() || World->GetTimeSeconds() < 2. || Viewport->GetWorld() != World.Get()) return true;
			if (World->GetMapName() != TEXT("LV_PirateBeach")) return Finish(false, TEXT("Expected Pirate Beach"));
			Player = Cast<AScalebornPlayerController>(World->GetFirstPlayerController());
			Rider = Player.IsValid() ? Cast<ACharacter>(Player->GetPawn()) : nullptr;
			if (!Rider.IsValid() || !Rider->GetCharacterMovement()->IsMovingOnGround()) return true;
			for (TActorIterator<AScalebornFabLocationDoor> It(World.Get()); It; ++It)
				if (It->ActorHasTag(HomeEntrance)) { Exterior = *It; break; }
			if (!Exterior.IsValid()) return true;
			IConsoleVariable* Clock = IConsoleManager::Get().FindConsoleVariable(TEXT("scaleborn.WorldHour"));
			const IConsoleVariable* Quality = IConsoleManager::Get().FindConsoleVariable(TEXT("r.EyeAdaptationQuality"));
			if (!Clock || !Quality || Quality->GetInt() <= 0) return Finish(false, TEXT("Normal eye adaptation or world clock unavailable"));
			Evidence->SetNumberField(TEXT("eye_adaptation_quality"), Quality->GetInt());
			Evidence->SetStringField(TEXT("map"), World->GetMapName());
			Evidence->SetStringField(TEXT("entry_door"), Exterior->GetPathName());
			Clock->Set(float(Hour), ECVF_SetByConsole);
			Observer = FSceneViewExtensions::NewExtension<FGameplayExposureView>(Viewport->Viewport);
			ScreenshotHandle = UGameViewportClient::OnScreenshotCaptured().AddRaw(this, &FExposureRoute::CaptureCompleted);
			Rider->SetCanBeDamaged(false);
			const FVector Outward = Exterior->GetActorForwardVector();
			const FVector Foot = Exterior->GetActorLocation() + Outward * 145.;
			const FRotator Facing = (-Outward).GetSafeNormal2D().Rotation();
			FHitResult Hit;
			const FCollisionQueryParams Query(SCENE_QUERY_STAT(HomeExposureStaging), false, Rider.Get());
			if (!World->LineTraceSingleByObjectType(Hit, Foot + FVector(0, 0, 120), Foot - FVector(0, 0, 220),
				FCollisionObjectQueryParams(ECC_WorldStatic), Query) || Hit.ImpactNormal.Z < .72
				|| !Rider->TeleportTo(Hit.ImpactPoint + FVector(0, 0, Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 9.), Facing))
				return Finish(false, TEXT("Recorded exterior staging has no grounded floor"));
			Player->SetControlRotation(Facing);
			Rider->GetCharacterMovement()->StopMovementImmediately();
			Rider->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
			EnterStage(EStage::Beach);
			return true;
		}

		bool Tick()
		{
			if (FPlatformTime::Seconds() - Started > 230.) return Finish(false, TEXT("Home lighting walk timed out"));
			if (Stage == EStage::Spawn) return Spawn();
			if (!ScreenshotError.IsEmpty()) return Finish(false, *ScreenshotError);
			if (!World.IsValid() || !Player.IsValid() || !Rider.IsValid() || Player->GetPawn() != Rider.Get() || World->IsPaused()
				|| !Exterior.IsValid())
				return Finish(false, TEXT("Live route lost the world, possession, or exterior door"));
			if (ReleaseKeyFrame && GFrameCounter >= ReleaseKeyFrame)
			{
				Player->SimulateKey(InteractKey, false);
				ReleaseKeyFrame = 0;
			}
			const double Now = World->GetTimeSeconds();
			const double Age = Now - StageStart;
			const auto View = Observer->Snapshot();
			if (View.Sample != LastView && Now - LastSampleSeconds >= .125)
			{
				const auto Sample = ViewJson(View);
				if (Stage == EStage::Room && RoomCaptureFrame && View.Sample > RoomCaptureFrame)
				{
					const bool bNormalRoomSample = View.HasNormalExposure() && HasInteriorFloor()
						&& Sample->GetBoolField(TEXT("grounded"))
						&& FVector::DistSquared(View.Location, RoomCaptureCamera) < FMath::Square(10.);
					Sample->SetBoolField(TEXT("same_room_exposure_after_capture"), bNormalRoomSample);
					if (bNormalRoomSample) ++RoomSamplesAfterCapture;
				}
				Samples.Add(MakeShared<FJsonValueObject>(Sample));
				LastView = View.Sample;
				LastSampleSeconds = Now;
			}
			const bool bGround = Rider->GetCharacterMovement()->IsMovingOnGround();
			const FVector At = Rider->GetActorLocation();
			const bool bUsableView = View.HasNormalExposure() && bGround && FVector::DistSquared(View.Location, At) < FMath::Square(900.);
			switch (Stage)
			{
				case EStage::Beach:
					if (Age > 30.) return Finish(false, TEXT("Exterior clock, prompt or gameplay exposure did not settle"));
					if (!bUsableView || Age < 4. || ScalebornCamps::DayHour(*World) != Hour
						|| !Player->GetTraversalPrompt().Contains(TEXT("Scarlett's home"))) return true;
					if (!ShotReady(View)) return true;
					EnterStage(EStage::Arriving);
					PressE();
					return true;
				case EStage::Arriving:
					if (Age > 65.) return Finish(false, TEXT("Home streaming door never opened"));
					if (!bGround || FMath::Abs(At.Z - Exterior->GetActorLocation().Z) < 4000.) return true;
					for (TActorIterator<AActor> It(World.Get()); It; ++It)
						if (It->ActorHasTag(HomeArrival) && It->GetLevel()->GetOutermost()->GetName().Contains(TEXT("LV_ScarlettHome")))
						{ HomeLevel = It->GetLevel(); Porch = It->GetActorLocation(); break; }
					if (!HomeLevel.IsValid() || FVector::DistSquared2D(At, Porch) > FMath::Square(130.)) return true;
					Evidence->SetStringField(TEXT("home_streamed_level"), HomeLevel->GetOutermost()->GetName());
					PorchFacingYaw = Player->GetControlRotation().Yaw;
					FindRoomRoofComponents();
					EnterStage(EStage::Porch);
					return true;
				case EStage::Porch:
					if (Age > 12.) return Finish(false, TEXT("Porch viewport did not settle"));
					if (!bUsableView || Age < 1. || !ShotReady(View)) return true;
					if (InsideDoorway(At) >= 0.) return Finish(false, TEXT("Doorway crossing did not start on the porch side"));
					Evidence->SetNumberField(TEXT("front_door_plane_x_cm"), Porch.X - PorchToDoorPlane);
					Evidence->SetNumberField(TEXT("crossing_start_inside_cm"), InsideDoorway(At));
					EnterStage(EStage::Entering);
					return true;
				case EStage::Entering:
				{
					if (Age > 12. || At.X < Porch.X - 570.) return Finish(false, TEXT("Rider did not reach the surveyed indoor crossing"));
					if (!bGround) return Finish(false, TEXT("Rider lost grounded movement during the doorway crossing"));
					Evidence->SetNumberField(TEXT("grounded_crossing_ticks"), ++GroundedCrossingTicks);
					RecordThresholdSupport(TEXT("entry_threshold_first_support"), EntryThresholdTicks);
					if (InsideDoorway(At) >= 230. && HasInteriorFloor())
					{
						Rider->GetCharacterMovement()->StopMovementImmediately();
						Evidence->SetNumberField(TEXT("crossing_end_inside_cm"), InsideDoorway(At));
						EnterStage(EStage::RoomTurn);
						return true;
					}
					Rider->AddMovementInput(FVector(-1, 0, 0), .38f);
					return true;
				}
				case EStage::RoomTurn:
				{
					if (Age > 9.) return Finish(false, TEXT("The ordinary room turn did not establish both overhead witnesses"));
					const double YawRemaining = FMath::FindDeltaAngleDegrees(Player->GetControlRotation().Yaw, 260.);
					if (FMath::Abs(YawRemaining) > 1.)
						Player->AddYawInput(static_cast<float>(FMath::Clamp(YawRemaining * .25, -3., 3.)));
					else if (bUsableView && HasInteriorFloor() && HasRoomOverhead(View)
						&& ScreenshotName.IsEmpty() && !Shots->HasField(StageName()))
					{
						if (!Evidence->HasField(TEXT("room_roof_candidates"))) RecordRoomRoofCandidates(View.Location);
						Evidence->SetObjectField(TEXT("qualifying_room_entry"), ViewJson(View));
						EnterStage(EStage::Room);
						ShotReady(View);
						Write(false, TEXT("Qualifying room viewport screenshot requested"));
						return true;
					}
					if (Age >= 5. && bUsableView)
					{
						if (!Evidence->HasField(TEXT("room_roof_candidates"))) RecordRoomRoofCandidates(View.Location);
						if (ShotReady(View)) return Finish(false, TEXT("The room rider or camera lacked a same-level roof or beam hit"));
					}
					return true;
				}
				case EStage::Room:
					if (Age > 12.) return Finish(false, RoomCaptureFrame
						? TEXT("Too few subsequent normal renderer samples at the captured room view")
						: TEXT("Native viewport did not return the requested room screenshot"));
					if (!RoomCaptureFrame || RoomSamplesAfterCapture < 3) return true;
					Evidence->SetNumberField(TEXT("return_crossing_start_inside_cm"), InsideDoorway(At));
					EnterStage(EStage::LeavingRoom);
					return true;
				case EStage::LeavingRoom:
				{
					if (Age > 12.) return Finish(false, bReachedReturnPorch
						? TEXT("Grounded porch approach did not reach the native return prompt")
						: TEXT("Walk back did not cross the front doorway"));
					if (!bGround) return Finish(false, TEXT("Rider lost grounded movement returning through the doorway"));
					if (Age > 1.25 && InsideDoorway(At) > 0. && InsideDoorway(At) < 50.
						&& Rider->GetVelocity().SizeSquared2D() < FMath::Square(10.)
						&& !Evidence->HasField(TEXT("home_return_threshold_survey"))) RecordReturnThresholdSurvey();
					if (!bReachedReturnPorch)
					{
						++GroundedReturnTicks;
						RecordThresholdSupport(TEXT("return_threshold_first_support"), ReturnThresholdTicks);
						if (InsideDoorway(At) >= -45.)
						{
							Rider->AddMovementInput(FVector(1, 0, 0), .38f);
							return true;
						}
						if (!HasInteriorFloor() || !EntryThresholdTicks || !ReturnThresholdTicks)
							return Finish(false, TEXT("Both grounded walks must prove the same Home threshold support"));
						Rider->GetCharacterMovement()->StopMovementImmediately();
						bReachedReturnPorch = true;
						Evidence->SetNumberField(TEXT("return_crossing_end_inside_cm"), InsideDoorway(At));
					}
					const double YawRemaining = FMath::FindDeltaAngleDegrees(Player->GetControlRotation().Yaw, PorchFacingYaw);
					if (FMath::Abs(YawRemaining) > 1.)
					{
						Player->AddYawInput(static_cast<float>(FMath::Clamp(YawRemaining * .25, -3., 3.)));
						return true;
					}
					const FString Prompt = Player->GetTraversalPrompt();
					Evidence->SetStringField(TEXT("actual_return_prompt"), Prompt);
					Evidence->SetNumberField(TEXT("actual_return_yaw"), Player->GetControlRotation().Yaw);
					const auto* Exit = AScalebornFabLocationDoor::FindNearby(*Rider);
					if (Exit && Exit->GetLevel() == HomeLevel.Get() && Exit->GetUsePrompt() == TEXT("E - Return to Pirate Beach")
						&& Prompt.Contains(TEXT("Return to Pirate Beach")))
					{
						Evidence->SetStringField(TEXT("same_epoch_return_door"), Exit->GetPathName());
						EnterStage(EStage::Returning);
						PressE();
					}
					return true;
				}
				case EStage::Returning:
					if (Age > 15.) return Finish(false, TEXT("Home exit did not return to the beach"));
					if (bGround && FVector::DistSquared(At, Exterior->GetActorLocation()) < FMath::Square(320.))
						EnterStage(EStage::Returned);
					return true;
				case EStage::Returned:
					if (Age > 12.) return Finish(false, TEXT("Returning exterior viewport did not settle"));
					if (bUsableView && Age >= 2. && ShotReady(View) && Shots->Values.Num() == 4)
						return Finish(true, TEXT("Actual player viewport, entry, indoor walk and return recorded"));
					return true;
				default: return Finish(false, TEXT("Unexpected exposure walk stage"));
			}
		}
	};

	void StartExposureRoute(const TArray<FString>& Args, UWorld* World)
	{
		int32 Hour = -1;
		if (!IsDedicatedProfile(Hour, Args) || !FPlatformProperties::RequiresCookedData()
			|| FParse::Param(FCommandLine::Get(), TEXT("nullrhi")))
		{
			UE_LOG(LogTemp, Warning, TEXT("SCALEBORN_HOME_EXPOSURE rejected unsupported or non-isolated invocation"));
			return;
		}
		const auto Probe = MakeShared<FExposureRoute>(Hour, World);
		FTSTicker::GetCoreTicker().AddTicker(TEXT("ScalebornHomeExposure"), 0.f, [Probe](float) { return Probe->Tick(); });
	}

	FAutoConsoleCommandWithWorldAndArgs HomeExposureCommand(TEXT("scaleborn.TestPackagedHomeExposure"),
		TEXT("Observe the actual adaptive player viewport through Scarlett's home at hour 12 or 22."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&StartExposureRoute));

	struct FKeepExposureRoute
	{
		enum class EStage : uint8 { Spawn, Region, Approach, Walk, Forge };
		FKeepExposureRoute(int32 InHour, UWorld* Game) : Hour(InHour), World(Game) {}

		const FName RegionName{TEXT("MedievalKingdom")};
		const FVector ApproachPoint{-279881.33, 215287.59, 3776.75};
		// The proven Keep forge mesh approach uses a 240 cm service standoff.
		static constexpr double ForgeStandoffCm = 240.;
		// Cold streaming is bounded separately from the live observation route.
		static constexpr double StartupLimitSeconds = 600.;
		static constexpr double ObservationLimitSeconds = 180.;
		FVector Destination = FVector::ZeroVector;
		const int32 Hour;
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<ACharacter> Rider;
		TWeakObjectPtr<AScalebornFabRegions> Regions;
		TWeakObjectPtr<AScalebornExpeditionSite> ForgeSite;
		TWeakObjectPtr<UPrimitiveComponent> SurveyFloor;
		TSharedPtr<FGameplayExposureView, ESPMode::ThreadSafe> Observer;
		TSharedRef<FJsonObject> Report = MakeShared<FJsonObject>();
		TSharedRef<FJsonObject> Captures = MakeShared<FJsonObject>();
		TArray<TSharedPtr<FJsonValue>> WalkSamples;
		FDelegateHandle CaptureHandle;
		EStage Stage = EStage::Spawn;
		double Started = FPlatformTime::Seconds(), ReadyAt = 0., StageStarted = 0., LastCaptureTime = 0., LastWalkSample = 0.;
		uint32 StageFirstView = 0, RequestedView = 0;
		int32 StationShots = 0, GroundedWalkTicks = 0;
		FGameplayView StationView;
		FString PendingFile, Error;

		FString Folder() const { return FPaths::ProjectSavedDir() / TEXT("PlanVerification/KeepAdaptiveExposure"); }
		const TCHAR* Station() const { return Stage == EStage::Approach ? TEXT("approach") : TEXT("forge"); }

		bool Write(bool bPassed, const TCHAR* Message) const
		{
			Report->SetBoolField(TEXT("passed"), bPassed);
			Report->SetBoolField(TEXT("cooked"), FPlatformProperties::RequiresCookedData());
			Report->SetNumberField(TEXT("hour"), Hour);
			Report->SetStringField(TEXT("message"), Message);
			Report->SetNumberField(TEXT("grounded_walk_ticks"), GroundedWalkTicks);
			const double Now = FPlatformTime::Seconds();
			Report->SetStringField(TEXT("phase"), ReadyAt > 0. ? TEXT("observation") : (Stage == EStage::Spawn ? TEXT("spawn") : TEXT("region")));
			Report->SetNumberField(TEXT("elapsed_real_seconds"), Now - Started);
			Report->SetNumberField(TEXT("startup_limit_seconds"), StartupLimitSeconds);
			Report->SetNumberField(TEXT("observation_limit_seconds"), ObservationLimitSeconds);
			if (ReadyAt > 0.)
			{
				Report->SetNumberField(TEXT("startup_real_seconds"), ReadyAt - Started);
				Report->SetNumberField(TEXT("observation_real_seconds"), Now - ReadyAt);
			}
			Report->SetObjectField(TEXT("screenshots"), Captures);
			Report->SetArrayField(TEXT("walk"), WalkSamples);
			FString Output;
			FJsonSerializer::Serialize(Report, TJsonWriterFactory<>::Create(&Output));
			IFileManager::Get().MakeDirectory(*Folder(), true);
			return FFileHelper::SaveStringToFile(Output, *(Folder() / TEXT("walk.json")));
		}

		bool Finish(bool bPassed, const TCHAR* Message)
		{
			if (CaptureHandle.IsValid()) UGameViewportClient::OnScreenshotCaptured().Remove(CaptureHandle);
			if (Rider.IsValid()) Rider->GetCharacterMovement()->StopMovementImmediately();
			Observer.Reset();
			bPassed = Write(bPassed, Message) && bPassed;
			UE_LOG(LogTemp, Display, TEXT("SCALEBORN_KEEP_ADAPTIVE_EXPOSURE %s %s"), bPassed ? TEXT("PASS") : TEXT("FAIL"), Message);
			FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
			return false;
		}

		void Enter(EStage Next)
		{
			Stage = Next;
			StageStarted = World->GetTimeSeconds();
			StageFirstView = Observer->Snapshot().Sample;
			StationShots = 0;
			Write(false, TEXT("running"));
		}

		bool Spawn()
		{
			const auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
			if (!Viewport || !Viewport->Viewport) return true;
			if (!World.IsValid()) World = Viewport->GetWorld();
			if (!World.IsValid() || Viewport->GetWorld() != World.Get() || World->GetTimeSeconds() < 2.) return true;
			if (World->GetMapName() != TEXT("LV_PirateBeach")) return Finish(false, TEXT("Expected Pirate Beach"));
			APlayerController* Player = World->GetFirstPlayerController();
			Rider = Player ? Cast<ACharacter>(Player->GetPawn()) : nullptr;
			if (!Rider.IsValid() || !Rider->GetCharacterMovement()->IsMovingOnGround()) return true;
			for (TActorIterator<AScalebornFabRegions> It(World.Get()); It; ++It) { Regions = *It; break; }
			if (!Regions.IsValid()) return true;
			IConsoleVariable* Clock = IConsoleManager::Get().FindConsoleVariable(TEXT("scaleborn.WorldHour"));
			const IConsoleVariable* Quality = IConsoleManager::Get().FindConsoleVariable(TEXT("r.EyeAdaptationQuality"));
			if (!Clock || !Quality || Quality->GetInt() <= 0) return Finish(false, TEXT("Normal eye adaptation or world clock unavailable"));
			Clock->Set(float(Hour), ECVF_SetByConsole);
			Report->SetNumberField(TEXT("eye_adaptation_quality"), Quality->GetInt());
			Report->SetStringField(TEXT("map"), World->GetMapName());
			Observer = FSceneViewExtensions::NewExtension<FGameplayExposureView>(Viewport->Viewport);
			CaptureHandle = UGameViewportClient::OnScreenshotCaptured().AddRaw(this, &FKeepExposureRoute::CaptureCompleted);
			Rider->SetCanBeDamaged(false);
			Rider->GetCharacterMovement()->StopMovementImmediately();
			Rider->GetCharacterMovement()->SetMovementMode(MOVE_None);
			FVector Staging = AScalebornFabRegions::GetRegionCenter(RegionName);
			Staging.Z = FMath::Max(28000., Staging.Z + 13000.);
			if (!Rider->SetActorLocation(Staging, false, nullptr, ETeleportType::TeleportPhysics))
				return Finish(false, TEXT("Could not stage the Keep stream"));
			Enter(EStage::Region);
			return true;
		}

		bool WaitRegion(APlayerController& Player)
		{
			if (!Regions->IsRegionVisible(RegionName)) return true;
			const UStaticMeshComponent* Forge = nullptr;
			for (TActorIterator<AActor> It(World.Get()); It; ++It)
			{
				if (!It->ActorHasTag(TEXT("KeepMarket"))) continue;
				for (const UStaticMeshComponent* Part : TInlineComponentArray<UStaticMeshComponent*>(*It))
				{
					if (Part->IsVisible() && Part->GetStaticMesh() && Part->GetStaticMesh()->GetFName() == TEXT("SM_Blacksmith_Forge"))
					{
						if (Forge) return Finish(false, TEXT("Multiple visible Keep forge landmarks"));
						Forge = Part;
					}
				}
			}
			if (!Forge) return true;
			ForgeSite = Cast<AScalebornExpeditionSite>(Forge->GetOwner());
			if (!ForgeSite.IsValid() || !ForgeSite->GetUsePrompt().Contains(TEXT("Resupply at the forge")))
				return Finish(false, TEXT("The visible Keep forge is missing its native service"));
			Destination = ForgeSite->GetActorLocation();
			FHitResult Floor;
			FCollisionQueryParams Query(SCENE_QUERY_STAT(KeepAdaptiveFloor), false, Rider.Get());
			Query.AddIgnoredActor(Forge->GetOwner());
			if (!World->LineTraceSingleByObjectType(Floor, ApproachPoint + FVector(0, 0, 800), ApproachPoint - FVector(0, 0, 950),
				FCollisionObjectQueryParams(ECC_WorldStatic), Query) || !Floor.GetComponent() || Floor.ImpactNormal.Z < .72)
				return Finish(false, TEXT("Archived Keep approach has no walkable collision"));
			SurveyFloor = Floor.GetComponent();
			const FRotator Facing = (Destination - ApproachPoint).GetSafeNormal2D().Rotation();
			if (!Rider->TeleportTo(Floor.ImpactPoint + FVector(0, 0, Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.2), Facing))
				return Finish(false, TEXT("Could not stage the grounded Keep approach"));
			Rider->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
			Player.SetControlRotation(FRotator(-8., Facing.Yaw, 0.));
			Report->SetStringField(TEXT("forge_component"), Forge->GetPathName());
			Report->SetStringField(TEXT("forge_service"), ForgeSite->GetPathName());
			Report->SetNumberField(TEXT("walk_target_limit_cm"), ForgeStandoffCm);
			Report->SetStringField(TEXT("regional_stream"), Regions->GetStreamingStatus(RegionName));
			Report->SetArrayField(TEXT("approach_floor_cm"), VectorJson(Floor.ImpactPoint));
			Report->SetArrayField(TEXT("destination_cm"), VectorJson(Destination));
			ReadyAt = FPlatformTime::Seconds();
			if (ReadyAt - Started > StartupLimitSeconds)
			{
				ReadyAt = 0.;
				return Finish(false, TEXT("Keep region readiness timed out"));
			}
			Enter(EStage::Approach);
			return true;
		}

		bool ReportWalkFailure(bool bGrounded)
		{
			const UCapsuleComponent* Capsule = Rider->GetCapsuleComponent();
			const UCharacterMovementComponent* Move = Rider->GetCharacterMovement();
			const FVector From = Capsule->GetComponentLocation();
			const FVector Delta = Destination - From;
			const FVector To = From + Delta.GetSafeNormal2D() * FMath::Min(150., Delta.Size2D());
			FCollisionQueryParams Query(SCENE_QUERY_STAT(KeepAdaptiveWalkStop), false, Rider.Get());
			FCollisionResponseParams Response;
			Capsule->InitSweepCollisionParams(Query, Response);
			FHitResult Hit;
			World->SweepSingleByChannel(Hit, From, To, Capsule->GetComponentQuat(), Capsule->GetCollisionObjectType(),
				Capsule->GetCollisionShape(), Query, Response);
			const auto Stop = MakeShared<FJsonObject>();
			Stop->SetBoolField(TEXT("grounded"), bGrounded);
			Stop->SetNumberField(TEXT("remaining_cm"), Delta.Size2D());
			Stop->SetArrayField(TEXT("rider_cm"), VectorJson(From));
			Stop->SetArrayField(TEXT("velocity_cm_s"), VectorJson(Move->Velocity));
			Stop->SetArrayField(TEXT("acceleration_cm_s2"), VectorJson(Move->GetCurrentAcceleration()));
			Stop->SetBoolField(TEXT("blocking"), Hit.bBlockingHit);
			Stop->SetBoolField(TEXT("penetrating"), Hit.bStartPenetrating);
			if (const UPrimitiveComponent* Part = Hit.GetComponent())
			{
				Stop->SetStringField(TEXT("blocker"), Part->GetPathName());
				Stop->SetArrayField(TEXT("impact_cm"), VectorJson(Hit.ImpactPoint));
				Stop->SetArrayField(TEXT("impact_normal"), VectorJson(Hit.ImpactNormal));
				if (const auto* Mesh = Cast<UStaticMeshComponent>(Part); Mesh && Mesh->GetStaticMesh())
					Stop->SetStringField(TEXT("blocker_asset"), Mesh->GetStaticMesh()->GetPathName());
			}
			if (const auto* Focus = AScalebornExpeditionSite::FindNearby(*Rider))
				Stop->SetStringField(TEXT("native_focused_service"), Focus->GetPathName());
			Report->SetObjectField(TEXT("walk_stop"), Stop);
			return Finish(false, bGrounded ? TEXT("Native walk did not reach the Keep forge service") : TEXT("Native Keep walk lost ground"));
		}

		bool RecordLighting(const FGameplayView& View, const TSharedRef<FJsonObject>& Shot) const
		{
			int32 Directions = 0, Skies = 0, Near = 0;
			double SunZ = 0.;
			for (TActorIterator<ADirectionalLight> It(World.Get()); It; ++It)
				if (!It->IsHidden() && It->GetLightComponent()->IsVisible() && It->GetLightComponent()->Intensity > 0.f)
				{
					++Directions;
					SunZ = It->GetActorForwardVector().Z;
				}
			for (TActorIterator<ASkyLight> It(World.Get()); It; ++It)
				Skies += !It->IsHidden() && It->GetLightComponent()->IsVisible() && It->GetLightComponent()->Intensity > 0.f;
			if (StationShots == 0)
			{
				TArray<TSharedPtr<FJsonValue>> Effects;
				const UClass* Cascade = FindObject<UClass>(nullptr, TEXT("/Script/CascadeRuntime.ParticleSystemComponent"));
				const UClass* Niagara = FindObject<UClass>(nullptr, TEXT("/Script/Niagara.NiagaraComponent"));
				for (TActorIterator<AActor> It(World.Get()); It; ++It)
				{
					if (It->IsHidden()) continue;
					for (const ULocalLightComponent* Light : TInlineComponentArray<ULocalLightComponent*>(*It))
						Near += Light->IsVisible() && Light->Intensity > 0.f
							&& FVector::DistSquared(View.Location, Light->GetComponentLocation()) < FMath::Square(Light->AttenuationRadius);
					for (const UPrimitiveComponent* Part : TInlineComponentArray<UPrimitiveComponent*>(*It))
					{
						if (!Part->IsActive() || !Part->IsRegistered() || !Part->IsVisible()
							|| Part->Bounds.GetBox().ComputeSquaredDistanceToPoint(View.Location) > FMath::Square(3000.)) continue;
						const bool bCascade = Cascade && Part->IsA(Cascade);
						if (!bCascade && (!Niagara || !Part->IsA(Niagara))) continue;
						const auto Row = MakeShared<FJsonObject>();
						Row->SetStringField(TEXT("component"), Part->GetPathName());
						if (const auto* AssetProperty = FindFProperty<FObjectPropertyBase>(Part->GetClass(), bCascade ? TEXT("Template") : TEXT("Asset")))
							if (const UObject* Asset = AssetProperty->GetObjectPropertyValue_InContainer(Part))
								Row->SetStringField(TEXT("asset"), Asset->GetPathName());
						Row->SetArrayField(TEXT("bounds_center_cm"), VectorJson(Part->Bounds.Origin));
						Row->SetBoolField(TEXT("recently_rendered"), Part->WasRecentlyRendered(.25f));
						Effects.Add(MakeShared<FJsonValueObject>(Row));
					}
				}
				Shot->SetNumberField(TEXT("near_active_local_lights"), Near);
				Shot->SetArrayField(TEXT("nearby_active_fx"), Effects);
			}
			const double Expected = -FMath::Sin(FMath::DegreesToRadians((Hour - 6) * 15.));
			Shot->SetNumberField(TEXT("directional_lights"), Directions);
			Shot->SetNumberField(TEXT("skylights"), Skies);
			Shot->SetNumberField(TEXT("actual_sun_z"), SunZ);
			return Directions == 1 && Skies == 1 && FMath::Abs(SunZ - Expected) <= .02;
		}

		void CaptureCompleted(int32 Width, int32 Height, const TArray<FColor>& Pixels)
		{
			if (PendingFile.IsEmpty()) return;
			const auto View = Observer->Snapshot();
			if (StationShots == 0) StationView = View;
			const auto Shot = MakeShared<FJsonObject>();
			Shot->SetStringField(TEXT("file"), PendingFile);
			Shot->SetArrayField(TEXT("camera_cm"), VectorJson(View.Location));
			Shot->SetArrayField(TEXT("camera_direction"), VectorJson(View.Direction));
			Shot->SetNumberField(TEXT("render_sample"), View.Sample);
			Shot->SetNumberField(TEXT("request_render_sample"), RequestedView);
			Shot->SetNumberField(TEXT("world_seconds"), World->GetTimeSeconds());
			Shot->SetNumberField(TEXT("eye_exposure"), View.Exposure);
			Shot->SetNumberField(TEXT("scene_luminance"), View.Luminance);
			Shot->SetNumberField(TEXT("exposure_method"), static_cast<int32>(View.Method));
			Shot->SetNumberField(TEXT("exposure_min"), View.Minimum);
			Shot->SetNumberField(TEXT("exposure_max"), View.Maximum);
			Shot->SetNumberField(TEXT("effective_highlight_contrast_r"), View.HighlightContrast);
			Shot->SetNumberField(TEXT("effective_film_grain"), View.FilmGrain);
			Shot->SetNumberField(TEXT("effective_bloom"), View.Bloom);
			const bool bLightsMatch = RecordLighting(View, Shot);
			TArray64<uint8> Png;
			if (Width == 960 && Height == 540 && Pixels.Num() == Width * Height)
				FImageUtils::PNGCompressImageArray(Width, Height, TArrayView64<const FColor>(Pixels.GetData(), Pixels.Num()), Png);
			if (Png.IsEmpty() || !FFileHelper::SaveArrayToFile(Png, *(Folder() / PendingFile)))
				Error = TEXT("Could not save a native 960 x 540 frame");
			else if (!View.HasNormalExposure() || View.Sample <= RequestedView || View.bCameraCut || !bLightsMatch || World->IsPaused()
				|| !Rider->GetCharacterMovement()->IsMovingOnGround() || FVector::DistSquared(View.Location, StationView.Location) > 4.
				|| FVector::DotProduct(View.Direction, StationView.Direction) < .99999)
				Error = TEXT("The saved viewport lost the adaptive view, lighting, or stationary pose");
			Captures->SetObjectField(PendingFile, Shot);
			PendingFile.Reset();
			LastCaptureTime = World->GetTimeSeconds();
			++StationShots;
			Write(false, Error.IsEmpty() ? TEXT("station frame recorded") : *Error);
		}

		bool Tick()
		{
			const double NowReal = FPlatformTime::Seconds();
			if (ReadyAt <= 0. && NowReal - Started > StartupLimitSeconds)
				return Finish(false, Stage == EStage::Spawn ? TEXT("Keep cold spawn timed out") : TEXT("Keep region readiness timed out"));
			if (ReadyAt > 0. && NowReal - ReadyAt > ObservationLimitSeconds)
				return Finish(false, TEXT("Keep post-ready observation timed out"));
			if (Stage == EStage::Spawn) return Spawn();
			if (!Error.IsEmpty()) return Finish(false, *Error);
			APlayerController* Player = World.IsValid() ? World->GetFirstPlayerController() : nullptr;
			if (!Player || !Rider.IsValid() || Player->GetPawn() != Rider.Get() || World->IsPaused() || !Regions.IsValid())
				return Finish(false, TEXT("Live Keep world or rider was lost"));
			if (Stage == EStage::Region) return WaitRegion(*Player);
			if (!Regions->IsRegionVisible(RegionName) || !ForgeSite.IsValid()) return Finish(false, TEXT("Live Keep stream or forge was lost"));
			const double Now = World->GetTimeSeconds();
			const auto View = Observer->Snapshot();
			const auto& Move = *Rider->GetCharacterMovement();
			if (Stage == EStage::Walk)
			{
				if (!Move.IsMovingOnGround() || Now - StageStarted > 15.) return ReportWalkFailure(Move.IsMovingOnGround());
				++GroundedWalkTicks;
				const FVector Delta = Destination - Rider->GetActorLocation();
				if (Now - LastWalkSample >= .2)
				{
					const auto Row = MakeShared<FJsonObject>();
					Row->SetNumberField(TEXT("world_seconds"), Now);
					Row->SetNumberField(TEXT("remaining_cm"), Delta.Size2D());
					Row->SetNumberField(TEXT("render_sample"), View.Sample);
					Row->SetNumberField(TEXT("eye_exposure"), View.Exposure);
					Row->SetBoolField(TEXT("adaptive_main_view"), View.HasNormalExposure());
					Row->SetArrayField(TEXT("rider_cm"), VectorJson(Rider->GetActorLocation()));
					if (const UPrimitiveComponent* Floor = Move.CurrentFloor.HitResult.GetComponent())
						Row->SetStringField(TEXT("floor_component"), Floor->GetPathName());
					WalkSamples.Add(MakeShared<FJsonValueObject>(Row));
					LastWalkSample = Now;
				}
				if (Delta.Size2D() <= ForgeStandoffCm && AScalebornExpeditionSite::FindNearby(*Rider) == ForgeSite.Get())
				{
					Rider->GetCharacterMovement()->StopMovementImmediately();
					Report->SetNumberField(TEXT("final_distance_cm"), Delta.Size2D());
					Report->SetStringField(TEXT("native_focused_service"), ForgeSite->GetPathName());
					Report->SetStringField(TEXT("native_service_prompt"), ForgeSite->GetUsePrompt());
					if (const auto* Controller = Cast<AScalebornPlayerController>(Player))
						Report->SetStringField(TEXT("player_hud_prompt"), Controller->GetTraversalPrompt());
					Enter(EStage::Forge);
				}
				else Rider->AddMovementInput(Delta.GetSafeNormal2D(), .6f);
				return true;
			}
			if (StationShots == 4)
			{
				if (Stage == EStage::Forge) return Finish(true, TEXT("Native Keep walk and unaveraged adaptive viewport stations recorded"));
				Enter(EStage::Walk);
				return true;
			}
			if (Now - StageStarted > 30.) return Finish(false, TEXT("Keep adaptive station did not settle or capture"));
			if (!Move.IsMovingOnGround() || !View.HasNormalExposure() || View.bCameraCut || ScalebornCamps::DayHour(*World) != Hour
				|| Now - StageStarted < 4. || View.Sample - StageFirstView < 72 || Now - LastCaptureTime < .5
				|| !PendingFile.IsEmpty() || FVector::DistSquared(View.Location, Rider->GetActorLocation()) > FMath::Square(900.)) return true;
			if (Stage == EStage::Approach && (!SurveyFloor.IsValid() || Move.CurrentFloor.HitResult.GetComponent() != SurveyFloor.Get()))
				return Finish(false, TEXT("Native approach floor did not match the surveyed collision"));
			RequestedView = View.Sample;
			PendingFile = FString::Printf(TEXT("hour%d_%s_%d.png"), Hour, Station(), StationShots + 1);
			FScreenshotRequest::RequestScreenshot(Folder() / PendingFile, false, false, false, FIntRect(), true);
			return true;
		}
	};

	void StartKeepExposureRoute(const TArray<FString>& Args, UWorld* World)
	{
		int32 Hour = -1;
		if (!IsDedicatedProfile(Hour, Args) || !FPlatformProperties::RequiresCookedData()
			|| FParse::Param(FCommandLine::Get(), TEXT("nullrhi")))
		{
			UE_LOG(LogTemp, Warning, TEXT("SCALEBORN_KEEP_ADAPTIVE_EXPOSURE rejected unsupported or non-isolated invocation"));
			return;
		}
		const auto Probe = MakeShared<FKeepExposureRoute>(Hour, World);
		FTSTicker::GetCoreTicker().AddTicker(TEXT("ScalebornKeepAdaptiveExposure"), 0.f, [Probe](float) { return Probe->Tick(); });
	}

	FAutoConsoleCommandWithWorldAndArgs KeepExposureCommand(TEXT("scaleborn.TestPackagedKeepAdaptiveExposure"),
		TEXT("Observe the adaptive main player viewport along the grounded Keep approach at hour 12 or 22."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&StartKeepExposureRoute));
}
namespace ScalebornInfernalViewDraft
{
	bool IsSoleGameplayViewport(UWorld* World)
	{
		if (!GEngine || !World || !World->GetGameViewport() || !World->GetGameViewport()->Viewport) return false;
		int32 Count = 0;
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (Context.WorldType == World->WorldType && Context.GameViewport && Context.GameViewport->Viewport)
			{
				if (Context.World() != World || Context.GameViewport != World->GetGameViewport()) return false;
				++Count;
			}
		}
		return Count == 1;
	}
	struct FObserver
	{
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<ACharacter> Rider;
		TWeakObjectPtr<AScalebornWorldBoss> Boss;
		TWeakObjectPtr<APlayerController> Player;
		TSharedPtr<FGameplayExposureView, ESPMode::ThreadSafe> View;
		FDelegateHandle CaptureHandle;
		FString Output, Label, ExpectedAction;
		uint32 RequestedSample = 0;
		double RequestedAt = 0., ObserverStarted = FPlatformTime::Seconds();
		bool bFailed = false;

		void WriteStatus(const TCHAR* State, const FString& Message, const TSharedPtr<FJsonObject>& Shot = nullptr)
		{
			const auto Json = MakeShared<FJsonObject>();
			Json->SetStringField(TEXT("state"), State); Json->SetStringField(TEXT("message"), Message);
			Json->SetStringField(TEXT("label"), Label); Json->SetStringField(TEXT("expected_action"), ExpectedAction);
			if (Shot) Json->SetObjectField(TEXT("shot"), Shot);
			FString Text; FJsonSerializer::Serialize(Json, TJsonWriterFactory<>::Create(&Text));
			IFileManager::Get().MakeDirectory(*Output, true);
			FFileHelper::SaveStringToFile(Text, *(Output / (Label + TEXT(".json"))));
		}

		bool IsCurrent() const
		{
			return World.IsValid() && Player.IsValid() && Rider.IsValid() && Boss.IsValid()
				&& Player->GetPawn() == Rider.Get() && !World->IsPaused()
				&& Boss->GetBossKind() == EScalebornBoss::Infernal && Boss->GetHealth() > 0.f
				&& StaticEnum<EScalebornBossAction>()->GetNameStringByValue(int64(Boss->GetBossAction())).Equals(ExpectedAction, ESearchCase::IgnoreCase);
		}

		void CaptureCompleted(int32 Width, int32 Height, const TArray<FColor>& Pixels)
		{
			if (Label.IsEmpty()) return;
			const FGameplayView Current = View->Snapshot();
			const auto Shot = MakeShared<FJsonObject>();
			const UGameViewportClient* Viewport = World.IsValid() ? World->GetGameViewport() : nullptr;
			const FIntPoint ViewportSize = Viewport && Viewport->Viewport ? Viewport->Viewport->GetSizeXY() : FIntPoint::ZeroValue;
			const FString ImagePath = Output / (Label + TEXT(".png"));
			const bool bMatchesRequest = FScreenshotRequest::IsScreenshotRequested()
				&& FPaths::IsSamePath(FScreenshotRequest::GetFilename(), ImagePath);
			const bool bViewportPixels = Width > 0 && Height > 0 && FIntPoint(Width, Height) == ViewportSize
				&& Pixels.Num() == int64(Width) * Height;
			bool Valid = IsCurrent() && IsSoleGameplayViewport(World.Get()) && bMatchesRequest && bViewportPixels
				&& Current.Sample > RequestedSample && Current.HasNormalExposure() && !Current.bCameraCut;
			const APlayerCameraManager* Camera = Player.IsValid() ? Player->PlayerCameraManager : nullptr;
			if (!Camera) Valid = false;
			else Valid &= FVector::DistSquared(Current.Location, Camera->GetCameraLocation()) <= FMath::Square(10.)
				&& FVector::DotProduct(Current.Direction, Camera->GetCameraRotation().Vector()) >= .999;
			if (World.IsValid() && Rider.IsValid() && Boss.IsValid())
			{
				const auto Floor = [&](const ACharacter* Actor, const TCHAR* Key)
				{
					FHitResult Hit;
					FCollisionQueryParams Query(SCENE_QUERY_STAT(InfernalRenderedFloor), false, Actor);
					const FVector At = Actor->GetActorLocation();
					const bool Found = World->LineTraceSingleByObjectType(Hit, At + FVector(0,0,30),
						At - FVector(0,0,Actor->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+150), FCollisionObjectQueryParams(ECC_WorldStatic), Query);
					const auto Row = MakeShared<FJsonObject>(); Row->SetBoolField(TEXT("found"), Found);
					Row->SetBoolField(TEXT("grounded"), Actor->GetCharacterMovement()->IsMovingOnGround());
					if (Found) { Row->SetStringField(TEXT("component"), GetPathNameSafe(Hit.GetComponent())); Row->SetStringField(TEXT("actor"), GetPathNameSafe(Hit.GetActor()));
						Row->SetBoolField(TEXT("volcano_tag"), Hit.GetActor() && Hit.GetActor()->ActorHasTag(TEXT("VolcanoLand")));
						Row->SetArrayField(TEXT("impact_cm"), VectorJson(Hit.ImpactPoint)); Row->SetArrayField(TEXT("normal"), VectorJson(Hit.ImpactNormal)); }
					Shot->SetObjectField(Key, Row);
				};
				Floor(Rider.Get(), TEXT("rider_floor")); Floor(Boss.Get(), TEXT("boss_floor"));
				Shot->SetArrayField(TEXT("rider_cm"), VectorJson(Rider->GetActorLocation()));
				Shot->SetArrayField(TEXT("boss_cm"), VectorJson(Boss->GetActorLocation()));
				Shot->SetStringField(TEXT("boss_clip"), Boss->GetActiveBossClip().ToString());
				for (const UStaticMeshComponent* Part : TInlineComponentArray<UStaticMeshComponent*>(Boss.Get()))
					if (Part->GetName() == TEXT("BossStrikeMarker")) Shot->SetBoolField(TEXT("strike_marker_visible"), Part->IsVisible());
				Shot->SetStringField(TEXT("encounter"), Boss->GetEncounterId().ToString());
				Shot->SetNumberField(TEXT("world_seconds"), World->GetTimeSeconds());
				FHitResult Wall; FCollisionQueryParams Query(SCENE_QUERY_STAT(InfernalRenderedWall), false, Rider.Get()); Query.AddIgnoredActor(Boss.Get());
				const bool FoundWall = World->LineTraceSingleByObjectType(Wall, Current.Location, Current.Location + Current.Direction * 5000., FCollisionObjectQueryParams(ECC_WorldStatic), Query);
				Shot->SetBoolField(TEXT("camera_ray_static_hit"), FoundWall);
				if (FoundWall) { Shot->SetStringField(TEXT("camera_ray_component"), GetPathNameSafe(Wall.GetComponent()));
					Shot->SetArrayField(TEXT("camera_ray_impact_cm"), VectorJson(Wall.ImpactPoint));
					if (const auto* Part=Cast<UStaticMeshComponent>(Wall.GetComponent()); Part && Part->GetStaticMesh())
						Shot->SetStringField(TEXT("camera_ray_mesh"), Part->GetStaticMesh()->GetPathName()); }
				TArray<TSharedPtr<FJsonValue>> BossSightlines;
				int32 ClearSightlines = 0;
				const double BossHalfHeight = Boss->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
				for (const double HeightFraction : {0.15, 0.60, 0.90})
				{
					const FVector Target = Boss->GetActorLocation() + FVector(0., 0., HeightFraction * BossHalfHeight);
					const auto Row = MakeShared<FJsonObject>();
					Row->SetArrayField(TEXT("target_cm"), VectorJson(Target));
					FHitResult StaticHit;
					const bool bStaticBlocked = World->LineTraceSingleByObjectType(StaticHit, Current.Location, Target,
						FCollisionObjectQueryParams(ECC_WorldStatic), Query);
					Row->SetBoolField(TEXT("static_blocked"), bStaticBlocked);
					if (bStaticBlocked) Row->SetStringField(TEXT("static_component"), GetPathNameSafe(StaticHit.GetComponent()));
					FHitResult PawnHit;
					FCollisionQueryParams PawnQuery(SCENE_QUERY_STAT(InfernalRenderedPawnSightline), false, Boss.Get());
					const bool bPawnBlocked = World->LineTraceSingleByObjectType(PawnHit, Current.Location, Target,
						FCollisionObjectQueryParams(ECC_Pawn), PawnQuery);
					ClearSightlines += !bStaticBlocked && !bPawnBlocked ? 1 : 0;
					Row->SetBoolField(TEXT("pawn_collision_blocked"), bPawnBlocked);
					if (bPawnBlocked) Row->SetStringField(TEXT("pawn_collision_actor"), GetPathNameSafe(PawnHit.GetActor()));
					BossSightlines.Add(MakeShared<FJsonValueObject>(Row));
				}
				Shot->SetArrayField(TEXT("boss_sightlines"), BossSightlines);
				using namespace ScalebornInfernalCameraAB;
				const EMode CameraMode = Mode();
				if (FPlatformProperties::RequiresCookedData() && (CameraMode == EMode::Stock || CameraMode == EMode::Shoulder75))
				{
					UCameraComponent* Follow = Player.IsValid() ? FindCamera(*Player.Get(), *Rider.Get()) : nullptr;
					Valid &= Follow != nullptr;
					if (Follow)
					{
						const auto Evidence = Observe(*Player.Get(), *Rider.Get(), *Follow);
						Evidence->SetStringField(TEXT("mode"), Name(CameraMode));
						Evidence->SetNumberField(TEXT("clear_boss_sightlines"), ClearSightlines);
						Shot->SetObjectField(TEXT("camera_ab"), Evidence);
					}
				}
			}
			Shot->SetArrayField(TEXT("camera_cm"), VectorJson(Current.Location)); Shot->SetArrayField(TEXT("camera_direction"), VectorJson(Current.Direction));
			Shot->SetNumberField(TEXT("camera_fov"), Camera ? Camera->GetFOVAngle() : 0.);
			Shot->SetNumberField(TEXT("render_sample"), Current.Sample); Shot->SetNumberField(TEXT("request_render_sample"), RequestedSample);
			Shot->SetNumberField(TEXT("view_history"), Current.History); Shot->SetNumberField(TEXT("eye_exposure"), Current.Exposure);
			Shot->SetBoolField(TEXT("eye_adaptation_show_flag"), Current.bEyeAdaptationShowFlag); Shot->SetBoolField(TEXT("camera_cut"), Current.bCameraCut);
			Shot->SetNumberField(TEXT("render_real_seconds"), Current.RealSeconds);
			const IConsoleVariable* Quality=IConsoleManager::Get().FindConsoleVariable(TEXT("r.EyeAdaptationQuality"));
			if (!Quality || Quality->GetInt() <= 0) Valid=false;
			else Shot->SetNumberField(TEXT("eye_adaptation_quality"), Quality->GetInt());
			Shot->SetNumberField(TEXT("scene_luminance"), Current.Luminance); Shot->SetNumberField(TEXT("exposure_method"), int32(Current.Method));
			Shot->SetNumberField(TEXT("exposure_min"), Current.Minimum); Shot->SetNumberField(TEXT("exposure_max"), Current.Maximum);
			Shot->SetNumberField(TEXT("width"), Width); Shot->SetNumberField(TEXT("height"), Height);
			Shot->SetNumberField(TEXT("viewport_width"), ViewportSize.X);
			Shot->SetNumberField(TEXT("viewport_height"), ViewportSize.Y);
			Shot->SetBoolField(TEXT("screenshot_request_matches"), bMatchesRequest);
			Shot->SetStringField(TEXT("png"), Label + TEXT(".png"));
			TArray64<uint8> Png;
			if (bViewportPixels)
				FImageUtils::PNGCompressImageArray(Width, Height, TArrayView64<const FColor>(Pixels.GetData(), Pixels.Num()), Png);
			if (Png.IsEmpty() || !FFileHelper::SaveArrayToFile(Png, *ImagePath)) Valid = false;
			bFailed = !Valid; WriteStatus(Valid ? TEXT("complete") : TEXT("failed"), Valid ? TEXT("fresh adaptive main viewport") : TEXT("stale, mismatched, or unavailable viewport/action"), Shot);
			Label.Reset();
		}

		bool Tick()
		{
			if (!bFailed && FPlatformTime::Seconds() - ObserverStarted > 180.)
			{
				bFailed = true;
				if (Label.IsEmpty()) Label=TEXT("observer_timeout");
				WriteStatus(TEXT("failed"), TEXT("post-ready observer timed out")); Label.Reset();
			}
			if (!Label.IsEmpty() && FPlatformTime::Seconds() - RequestedAt > 8.)
			{
				bFailed = true; WriteStatus(TEXT("failed"), TEXT("screenshot callback timed out")); Label.Reset();
			}
			return true;
		}
	};

	TSharedPtr<FObserver> Active;

	bool IsAllowedProfile(UWorld* World, FString& Output)
	{
		FString Root, Slot;
		const TCHAR* Cmd = FCommandLine::Get();
		if (!World || FParse::Param(Cmd,TEXT("nullrhi"))
			|| !FParse::Value(Cmd,TEXT("UserDir="),Root) || !FParse::Value(Cmd,TEXT("ScalebornFixtureSlot="),Slot)) return false;
		const bool bPackaged = FPlatformProperties::RequiresCookedData();
		if (World->WorldType != (bPackaged ? EWorldType::Game : EWorldType::PIE)) return false;
		const FString Prefix = bPackaged ? TEXT("PackagedInfernal") : TEXT("InfernalRendered");
		if (!Slot.StartsWith(Prefix) || Slot.Len()!=Prefix.Len()+8) return false;
		for (TCHAR C : Slot.Right(8)) if (!FChar::IsHexDigit(C)) return false;
		if (Root.Len()<3 || !FChar::IsAlpha(Root[0]) || Root[1]!=TEXT(':') || (Root[2]!=TEXT('/') && Root[2]!=TEXT('\\'))) return false;
		Root = FPaths::ConvertRelativePathToFull(Root);
		FString Saved = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
		FPaths::NormalizeDirectoryName(Root);
		FPaths::NormalizeDirectoryName(Saved);
		const FString ProfilePrefix = bPackaged ? TEXT("ScalebornPackagedInfernalVerification-") : TEXT("ScalebornInfernalRendered-");
		const FString SavedFolder = bPackaged ? TEXT("Saved") : TEXT("Saved_") + Slot;
		if (!FPaths::IsSamePath(FPaths::GetPath(Root), TEXT("F:/ScalebornWork/Temp"))
			|| FPaths::GetCleanFilename(Root) != ProfilePrefix + Slot.Right(8)
			|| !FPaths::IsSamePath(Saved, Root / SavedFolder)) return false;
		if (bPackaged)
		{
			FString FixtureRoot;
			if (!FParse::Value(Cmd, TEXT("ScalebornFixtureRoot="), FixtureRoot) || !FPaths::IsSamePath(FixtureRoot, Root)) return false;
		}
		Output=Saved / TEXT("PlanVerification/InfernalRendered"); return true;
	}

	void Start(const TArray<FString>& Args, UWorld* World)
	{
		FString Output;
		static bool bStarted = false;
		if (!Args.IsEmpty() || Active || bStarted || !IsAllowedProfile(World,Output)) return;
		auto* Viewport=World->GetGameViewport(); APlayerController* Player=World->GetFirstPlayerController();
		auto* Rider=Player ? Cast<ACharacter>(Player->GetPawn()) : nullptr;
		if (!Viewport || !Viewport->Viewport || Viewport->GetWorld()!=World || !IsSoleGameplayViewport(World) || !Rider || !Player->PlayerCameraManager) return;
		AScalebornWorldBoss* Boss=nullptr;
		for (TActorIterator<AScalebornWorldBoss> It(World); It; ++It)
			if (It->GetBossKind()==EScalebornBoss::Infernal && It->GetHealth()>0.f) { if (Boss) return; Boss=*It; }
		if (!Boss) return;
		bStarted=true;
		Active=MakeShared<FObserver>(); Active->World=World; Active->Rider=Rider; Active->Player=Player; Active->Boss=Boss; Active->Output=Output;
		Active->View=FSceneViewExtensions::NewExtension<FGameplayExposureView>(Viewport->Viewport);
		Active->CaptureHandle=UGameViewportClient::OnScreenshotCaptured().AddRaw(Active.Get(),&FObserver::CaptureCompleted);
		Active->Label=TEXT("start"); Active->WriteStatus(TEXT("ready"),TEXT("observer installed")); Active->Label.Reset();
		FTSTicker::GetCoreTicker().AddTicker(TEXT("ScalebornInfernalRendered"),0.f,[](float)
		{
			if (!Active.IsValid()) return false;
			if (!Active->World.IsValid() || Active->World->bIsTearingDown)
			{
				UGameViewportClient::OnScreenshotCaptured().Remove(Active->CaptureHandle);
				Active->View.Reset(); Active.Reset(); return false;
			}
			return Active->Tick();
		});
	}
	void Snap(const TArray<FString>& Args, UWorld* World)
	{
		if (!Active || Active->World.Get()!=World || Args.Num()!=2 || !Active->Label.IsEmpty() || Active->bFailed) return;
		if (!IsSoleGameplayViewport(World) || FScreenshotRequest::IsScreenshotRequested()) { Active->bFailed=true; return; }
		for (TCHAR C:Args[1]) if (!FChar::IsAlnum(C) && C!=TEXT('_')) return;
		if (Args[1].IsEmpty() || Args[1].Len()>40 || FPaths::FileExists(Active->Output / (Args[1]+TEXT(".json"))) || FPaths::FileExists(Active->Output / (Args[1]+TEXT(".png")))) return;
		Active->ExpectedAction=Args[0]; Active->Label=Args[1];
		if (!Active->IsCurrent()) { Active->bFailed=true; Active->WriteStatus(TEXT("failed"),TEXT("action or player mismatch")); Active->Label.Reset(); return; }
		Active->RequestedSample=Active->View->Snapshot().Sample; Active->RequestedAt=FPlatformTime::Seconds();
		Active->WriteStatus(TEXT("pending"),TEXT("awaiting main viewport callback"));
		FScreenshotRequest::RequestScreenshot(Active->Output / (Active->Label+TEXT(".png")),false,false,false,FIntRect(),true);
	}
	void Stop(const TArray<FString>& Args, UWorld* World)
	{
		if (!Active || Active->World.Get()!=World || !Args.IsEmpty()) return;
		if (!Active->Label.IsEmpty()) { Active->bFailed=true; Active->WriteStatus(TEXT("failed"),TEXT("stopped while capture pending")); }
		UGameViewportClient::OnScreenshotCaptured().Remove(Active->CaptureHandle); Active->View.Reset(); Active.Reset();
	}
	FAutoConsoleCommandWithWorldAndArgs StartCommand(TEXT("scaleborn.TestInfernalRenderedStart"),TEXT("Start the isolated gameplay viewport observer"),FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Start));
	FAutoConsoleCommandWithWorldAndArgs SnapCommand(TEXT("scaleborn.TestInfernalRenderedSnap"),TEXT("Capture one live Infernal action: <action> <label>"),FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Snap));
	FAutoConsoleCommandWithWorldAndArgs StopCommand(TEXT("scaleborn.TestInfernalRenderedStop"),TEXT("Stop the isolated gameplay viewport observer"),FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Stop));
}

#endif
