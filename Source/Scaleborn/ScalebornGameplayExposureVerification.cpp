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
#include "ScalebornFabLocationDoor.h"
#include "ScalebornPlayerController.h"
#include "ScalebornWarCamp.h"
#include "SceneView.h"
#include "SceneViewExtension.h"
#include "Serialization/JsonSerializer.h"
#include "UnrealClient.h"

namespace
{
	const FName HomeEntrance(TEXT("ScalebornHomeEntrance"));
	const FName HomeArrival(TEXT("ScalebornLocationArrival"));
	const FName InteractKey(TEXT("E"));
	constexpr double PorchToDoorPlane = 103.0; // local home arrival X=404, jamb X=301 from setup_fab_locations.py

	TArray<TSharedPtr<FJsonValue>> VectorJson(const FVector& Vector)
	{
		return {MakeShared<FJsonValueNumber>(Vector.X), MakeShared<FJsonValueNumber>(Vector.Y), MakeShared<FJsonValueNumber>(Vector.Z)};
	}

	bool IsRoofAsset(const UStaticMesh& Asset)
	{
		return Asset.GetName().Contains(TEXT("Roof")) || Asset.GetName().Contains(TEXT("Ceiling"));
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
				Family.EngineShowFlags.EyeAdaptation != 0, View.bCameraCut};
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
		TSharedPtr<FGameplayExposureView, ESPMode::ThreadSafe> Observer;
		TSharedRef<FJsonObject> Evidence = MakeShared<FJsonObject>();
		TSharedRef<FJsonObject> Shots = MakeShared<FJsonObject>();
		TArray<TSharedPtr<FJsonValue>> Samples;
		EStage Stage = EStage::Spawn;
		FVector Porch = FVector::ZeroVector;
		int32 GroundedCrossingTicks = 0;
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

		bool TraceRoomOverhead(const FVector& Point, FHitResult& Roof) const
		{
			if (!HomeLevel.IsValid() || InsideDoorway(Point) < 40.) return false;
			const FCollisionQueryParams Query(SCENE_QUERY_STAT(HomeExposureRoof), true, Rider.Get());
			if (!World->LineTraceSingleByObjectType(Roof, Point, Point + FVector(0, 0, 650), FCollisionObjectQueryParams(ECC_WorldStatic), Query)
				|| Roof.bStartPenetrating || !Roof.GetActor() || Roof.GetActor()->GetLevel() != HomeLevel.Get() || Roof.GetActor()->IsHidden())
				return false;
			const auto* Mesh = Cast<UStaticMeshComponent>(Roof.GetComponent());
			return Mesh && Mesh->IsVisible() && Mesh->GetStaticMesh() && IsRoofAsset(*Mesh->GetStaticMesh());
		}

		bool HasRoomOverhead(const FGameplayView& View, FJsonObject* Report = nullptr) const
		{
			const FVector Head = Rider->GetActorLocation() + FVector(0, 0, 65.);
			FHitResult RiderHit, CameraHit;
			const bool bRiderRoof = TraceRoomOverhead(Head, RiderHit);
			const bool bCameraRoof = TraceRoomOverhead(View.Location, CameraHit);
			if (Report)
			{
				const auto WriteHit = [&](const TCHAR* Key, const FHitResult& Hit, const FVector& At, bool bRoof)
				{
					const auto Row = MakeShared<FJsonObject>();
					Row->SetBoolField(TEXT("positive_roof_witness"), bRoof);
					Row->SetArrayField(TEXT("start_cm"), VectorJson(At));
					if (const UPrimitiveComponent* Component = Hit.GetComponent())
					{
						Row->SetStringField(TEXT("component"), Component->GetPathName());
						Row->SetNumberField(TEXT("collision"), int32(Component->GetCollisionEnabled()));
						Row->SetArrayField(TEXT("hit_cm"), VectorJson(Hit.ImpactPoint));
						if (const auto* Mesh = Cast<UStaticMeshComponent>(Component); Mesh && Mesh->GetStaticMesh())
							Row->SetStringField(TEXT("asset"), Mesh->GetStaticMesh()->GetPathName());
					}
					Report->SetObjectField(Key, Row);
				};
				WriteHit(TEXT("rider_overhead"), RiderHit, Head, bRiderRoof);
				WriteHit(TEXT("camera_overhead"), CameraHit, View.Location, bCameraRoof);
			}
			return bRiderRoof && bCameraRoof;
		}

		void RecordRoomRoofCandidates(const FVector& Eye)
		{
			TArray<TSharedPtr<FJsonValue>> Candidates;
			for (TActorIterator<AActor> It(World.Get()); It; ++It)
			{
				if (It->GetLevel() != HomeLevel.Get()) continue;
				for (const UStaticMeshComponent* Mesh : TInlineComponentArray<UStaticMeshComponent*>(*It))
				{
					const UStaticMesh* Asset = Mesh->GetStaticMesh();
					if (!Asset || !IsRoofAsset(*Asset)) continue;
					const FBox Bounds = Mesh->Bounds.GetBox();
					const auto Row = MakeShared<FJsonObject>();
					Row->SetStringField(TEXT("asset"), Asset->GetPathName());
					Row->SetStringField(TEXT("component"), Mesh->GetPathName());
					Row->SetBoolField(TEXT("covers_camera_xy_bounds"), Bounds.IsInsideOrOnXY(Eye));
					Row->SetBoolField(TEXT("covers_rider_xy_bounds"), Bounds.IsInsideOrOnXY(Rider->GetActorLocation()));
					Row->SetBoolField(TEXT("is_visible"), Mesh->IsVisible() && !It->IsHidden());
					Row->SetNumberField(TEXT("collision_mode"), int32(Mesh->GetCollisionEnabled()));
					Row->SetArrayField(TEXT("bounds_min_cm"), VectorJson(Bounds.Min));
					Row->SetArrayField(TEXT("bounds_max_cm"), VectorJson(Bounds.Max));
					Candidates.Add(MakeShared<FJsonValueObject>(Row));
				}
			}
			Evidence->SetArrayField(TEXT("room_roof_candidates"), Candidates);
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
					EnterStage(EStage::LeavingRoom);
					return true;
				case EStage::LeavingRoom:
					if (Age > 12.) return Finish(false, TEXT("Walk back through the front door did not reach the return prompt"));
					if (bGround && At.X > Porch.X - PorchToDoorPlane + 45. && Player->GetTraversalPrompt().Contains(TEXT("Return to Pirate Beach")))
					{
						Rider->GetCharacterMovement()->StopMovementImmediately();
						EnterStage(EStage::Returning);
						PressE();
						return true;
					}
					Rider->AddMovementInput(FVector(1, 0, 0), .38f);
					return true;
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
}
#endif
