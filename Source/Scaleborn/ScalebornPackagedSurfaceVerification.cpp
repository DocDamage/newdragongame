#include "CoreMinimal.h"

#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "ContentStreaming.h"
#include "RenderTimer.h"
#include "DynamicRHI.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "ScalebornFabRegions.h"
#include "UObject/UObjectGlobals.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Texture.h"
#if WITH_EDITOR
#include "Engine/Texture2D.h"
#include "RenderingThread.h"
#endif
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProperties.h"
#include "LandscapeProxy.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "ScalebornGroundSurface.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/UObjectIterator.h"

#if WITH_SCALEBORN_FOOTSTEP_LITE
#include "FSLFootstepComponent.h"
#include "FSLSoundSet.h"
#include "GameFramework/Pawn.h"
#include "Sound/SoundBase.h"
#endif

namespace
{
	bool HasSurfaceFixtureProfile(const TArray<FString>& Args)
	{
		FString Root, UserDir;
		const TCHAR* CommandLine = FCommandLine::Get();
		if (!Args.IsEmpty() || !FParse::Value(CommandLine, TEXT("ScalebornFixtureRoot="), Root)
			|| !FParse::Value(CommandLine, TEXT("UserDir="), UserDir)) return false;
		FString Saved = FPaths::ProjectSavedDir();
		FPaths::NormalizeDirectoryName(Root);
		FPaths::NormalizeDirectoryName(UserDir);
		FPaths::NormalizeDirectoryName(Saved);
		return FPaths::GetCleanFilename(Root).StartsWith(TEXT("ScalebornPackagedSurfaceVerification-"))
			&& FPaths::IsSamePath(Root, UserDir) && FPaths::IsSamePath(Saved, Root / TEXT("Saved"));
	}

	struct FPackagedSurfaceProbe
	{
		TWeakObjectPtr<UWorld> World;
		double Started = FPlatformTime::Seconds();
		TSharedRef<FJsonObject> Evidence = MakeShared<FJsonObject>();

		bool Finish(bool bPassed, const TCHAR* Message)
		{
			Evidence->SetBoolField(TEXT("passed"), bPassed);
			Evidence->SetBoolField(TEXT("cooked"), FPlatformProperties::RequiresCookedData());
			Evidence->SetStringField(TEXT("message"), Message);
			FString Output;
			const auto Writer = TJsonWriterFactory<>::Create(&Output);
			FJsonSerializer::Serialize(Evidence, Writer);
			const FString Filename = FPaths::ProjectSavedDir() / TEXT("packaged_surface_smoke.json");
			IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
			bPassed &= FFileHelper::SaveStringToFile(Output, *Filename);
			UE_LOG(LogTemp, Display, TEXT("SCALEBORN_PACKAGED_SURFACE %s %s"), bPassed ? TEXT("PASS") : TEXT("FAIL"), Message);
			FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
			return false;
		}

		void Capture(const TCHAR* Label, const FHitResult& Hit, const UStaticMesh& Mesh)
		{
			const auto Sample = MakeShared<FJsonObject>();
			Sample->SetStringField(TEXT("mesh"), Mesh.GetPathName());
			Sample->SetStringField(TEXT("physical_material"), Hit.PhysMaterial->GetPathName());
			Sample->SetNumberField(TEXT("x_cm"), Hit.ImpactPoint.X);
			Sample->SetNumberField(TEXT("y_cm"), Hit.ImpactPoint.Y);
			Sample->SetNumberField(TEXT("z_cm"), Hit.ImpactPoint.Z);
			Evidence->SetObjectField(Label, Sample);
		}

		bool Tick()
		{
			if (FPlatformTime::Seconds() - Started > 75.0) return Finish(false, TEXT("Beach terrain loading timed out"));
			UWorld* Game = World.Get();
			if (!Game && GEngine)
			{
				for (const FWorldContext& Context : GEngine->GetWorldContexts())
				{
					if (Context.WorldType == EWorldType::Game && (Game = Context.World()))
					{
						World = Game;
						break;
					}
				}
			}
			if (!Game || !Game->HasBegunPlay()) return true;
#if WITH_SCALEBORN_FOOTSTEP_LITE
			if (!Evidence->HasField(TEXT("footstep_cues")))
			{
				const APlayerController* Player = Game->GetFirstPlayerController();
				const APawn* Rider = Player ? Player->GetPawn() : nullptr;
				if (!Rider) return true;
				const TInlineComponentArray<UFSLFootstepComponent*> Components(Rider);
				if (Components.IsEmpty()) return true;
				if (Components.Num() != 1) return Finish(false, TEXT("Scarlett has more than one footstep component"));
				const UFSLSoundSet* Sounds = Components[0]->GetSoundSet();
				if (!Sounds) return Finish(false, TEXT("Scarlett has no footstep sound set"));
				const auto Cues = MakeShared<FJsonObject>();
				for (const auto& Sample : {
					TPair<EFSLSurface, const TCHAR*>(EFSLSurface::Sand, TEXT("Sand")),
					TPair<EFSLSurface, const TCHAR*>(EFSLSurface::Mud, TEXT("WetSand"))})
				{
					for (const auto& Motion : {
						TPair<EFSLAction, const TCHAR*>(EFSLAction::Walk, TEXT("Walk")),
						TPair<EFSLAction, const TCHAR*>(EFSLAction::Run, TEXT("Run"))})
					{
						const USoundBase* Cue = Sounds->GetSound(Sample.Key, Motion.Key);
						const FString Name = FString::Printf(TEXT("SC_SB_Boot_%s_%s"), Sample.Value, Motion.Value);
						const FString Path = FString::Printf(TEXT("/Game/Scaleborn/Audio/SurfaceFootsteps/Cues/%s.%s"), *Name, *Name);
						if (!Cue || Cue->GetPathName() != Path) return Finish(false, *FString::Printf(TEXT("Missing active cue %s"), *Name));
						Cues->SetStringField(FString(Sample.Value) + Motion.Value, Path);
					}
				}
				Evidence->SetObjectField(TEXT("footstep_cues"), Cues);
			}
#endif
			for (TActorIterator<AStaticMeshActor> It(Game); It; ++It)
			{
				const AStaticMeshActor* Terrain = *It;
				if (!Terrain->ActorHasTag(TEXT("ScalebornReferenceTerrain")) || !Terrain->ActorHasTag(TEXT("PirateBeach"))) continue;
				const UStaticMesh* Mesh = Terrain->GetStaticMeshComponent()->GetStaticMesh();
				if (!Mesh || !Mesh->GetPathName().Contains(TEXT("/ReferenceCoast/SurfacePilot/SM_PirateBeach")))
					return Finish(false, TEXT("The installed floor is missing the coast pilot mesh"));
				FVector Center, Extent;
				Terrain->GetActorBounds(true, Center, Extent);
				constexpr int32 SamplesPerAxis = 42;
				for (int32 X = 0; X < SamplesPerAxis; ++X)
				{
					for (int32 Y = 0; Y < SamplesPerAxis; ++Y)
					{
						const FVector Point = Center + FVector(Extent.X * (2. * (X + .5) / SamplesPerAxis - 1.),
							Extent.Y * (2. * (Y + .5) / SamplesPerAxis - 1.), 0.);
						const FVector Sweep(0, 0, Extent.Z + 150.0);
						FHitResult Hit;
						if (!ScalebornGroundSurface::Trace(*Game, Point + Sweep, Point - Sweep, nullptr, Hit)
							|| Hit.GetActor() != Terrain || !Hit.PhysMaterial.IsValid()) continue;
						const auto Surface = UScalebornGroundSurfaceLibrary::ClassifyGroundHit(Game, Hit);
						if (Surface == EScalebornGroundSurface::WetSand && !Evidence->HasField(TEXT("wet"))) Capture(TEXT("wet"), Hit, *Mesh);
						if (Surface == EScalebornGroundSurface::DrySand && !Evidence->HasField(TEXT("dry"))) Capture(TEXT("dry"), Hit, *Mesh);
						if (Evidence->HasField(TEXT("wet")) && Evidence->HasField(TEXT("dry")))
						{
							return Finish(true, TEXT("The installed beach returned distinct dry and wet ground contacts"));
						}
					}
				}
				return Finish(false, TEXT("The installed beach did not return both expected material sections"));
			}
			return true;
		}
	};

	void RunPackagedSurfaceProbe(const TArray<FString>& Args, UWorld* World)
	{
		if (!HasSurfaceFixtureProfile(Args))
		{
			UE_LOG(LogTemp, Warning, TEXT("SCALEBORN_PACKAGED_SURFACE refused non-isolated Saved directory %s"), *FPaths::ProjectSavedDir());
			return;
		}
		const auto Probe = MakeShared<FPackagedSurfaceProbe>();
		Probe->World = World && World->WorldType == EWorldType::Game ? World : nullptr;
		if (!FPlatformProperties::RequiresCookedData() && !FParse::Param(FCommandLine::Get(), TEXT("ScalebornFixtureAllowEditor")))
		{
			Probe->Finish(false, TEXT("Use a packaged executable or explicitly opt into the editor control"));
			return;
		}
		FTSTicker::GetCoreTicker().AddTicker(TEXT("ScalebornPackagedSurface"), 0.f, [Probe](float) { return Probe->Tick(); });
	}

	FAutoConsoleCommandWithWorldAndArgs PackagedSurfaceVerification(TEXT("scaleborn.TestPackagedSurface"),
		TEXT("Verify dry and wet contact on the installed coast with an isolated fixture profile."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunPackagedSurfaceProbe));
}
namespace
{
	// These are the latest published unit-stat counters, not synchronized route-frame measurements.
	void RecordSurfacePerformanceUnits(const TSharedRef<FJsonObject>& Row)
	{
		const auto RecordCycles = [&Row](const TCHAR* Key, uint32 Cycles)
		{
			if (Cycles > 0) Row->SetNumberField(Key, FPlatformTime::ToMilliseconds(Cycles));
		};
		RecordCycles(TEXT("game_thread_unit_ms"), GGameThreadTime);
		RecordCycles(TEXT("render_thread_unit_ms"), GRenderThreadTime);
		RecordCycles(TEXT("rhi_thread_unit_ms"), GRHIThreadTime);
		RecordCycles(TEXT("gpu0_unit_ms"), RHIGetGPUFrameCycles(0));
	}

	// Packaged, isolated, same-route surface benchmark. No gameplay or content settings persist.
	struct FSurfacePerformanceRoute
	{
		FString Route;
		FName Region;
		FVector Hint, Direction, Destination;
		int32 ExpectedSwitch;
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<ACharacter> Rider;
		TWeakObjectPtr<AScalebornFabRegions> Regions;
		TWeakObjectPtr<UPrimitiveComponent> Floor;
		TSharedRef<FJsonObject> Report = MakeShared<FJsonObject>();
		TArray<TSharedPtr<FJsonValue>> Samples;
		TArray<TSharedPtr<FJsonValue>> ArrivalSamples;
		TSharedRef<FJsonObject> ArrivalMilestones = MakeShared<FJsonObject>();
		double LastArrivalSample = -1., PreviousArrivalTick = 0.;
		bool bObservedBeginPlay = false, bObservedRequest = false, bObservedVisible = false;
		bool bObservedAsyncPending = false, bObservedTexturePending = false;
		bool bTextureBudgetAudit = false;
		bool bAuditLegacyVolcanoLandscape = false;
		bool bAuditLegacyVolcanoLandscapeStarted = false;
		double Started = FPlatformTime::Seconds(), ReadyAt = 0., Last = 0., WalkStart = 0.;
		int32 Stage = 0;
		FVector Start;

		bool AuditLegacyVolcanoLandscape()
		{
			TArray<ALandscapeProxy*> ReplacedLandscapes;
			for (TActorIterator<ALandscapeProxy> It(World.Get()); It; ++It)
			{
				if (!It->GetPathName().StartsWith(TEXT("/Game/VolcanoLand/Levels/VolcanoLand_LevelInstance_"))) continue;
				if (!It->IsHidden() || It->GetActorEnableCollision()) return false;
				ReplacedLandscapes.Add(*It);
			}
			if (ReplacedLandscapes.IsEmpty() || !SaveTextureBudgetSnapshot(TEXT("before_landscape_removal"))) return false;
			TArray<TSharedPtr<FJsonValue>> Removed;
			for (ALandscapeProxy* Landscape : ReplacedLandscapes)
			{
				const FString Path = Landscape->GetPathName();
				if (!Landscape->Destroy()) return false;
				Removed.Add(MakeShared<FJsonValueString>(Path));
			}
			Report->SetArrayField(TEXT("removed_hidden_landscape_actors"), MoveTemp(Removed));
			GEngine->ForceGarbageCollection(true);
			return true;
		}

		bool SaveTextureBudgetSnapshot(const TCHAR* Label) const
		{
			const auto Snapshot = MakeShared<FJsonObject>();
			Snapshot->SetStringField(TEXT("phase"), Label);
			Snapshot->SetStringField(TEXT("route"), Route);
			Snapshot->SetNumberField(TEXT("frame"), static_cast<double>(GFrameCounter));
			if (const IConsoleVariable* Pool = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Streaming.PoolSize")))
				Snapshot->SetNumberField(TEXT("pool_size_cvar"), Pool->GetInt());
			const auto& Streaming = IStreamingManager::Get();
			if (Streaming.IsTextureStreamingEnabled())
			{
				const auto& Textures = Streaming.GetTextureStreamingManager();
				Snapshot->SetNumberField(TEXT("texture_over_budget_bytes"), static_cast<double>(Textures.GetMemoryOverBudget()));
				Snapshot->SetNumberField(TEXT("wanted_resources"), Textures.GetNumWantingResources());
			}
			TArray<TSharedPtr<FJsonValue>> Rows;
			for (TObjectIterator<UTexture> It; It; ++It)
			{
				const UTexture& Texture = **It;
				if (Texture.IsTemplate() || !Texture.GetResource()) continue;
				const auto Row = MakeShared<FJsonObject>();
				Row->SetStringField(TEXT("asset"), Texture.GetPathName());
				Row->SetStringField(TEXT("class"), Texture.GetClass()->GetName());
				Row->SetNumberField(TEXT("resident_mip_bytes"), static_cast<double>(Texture.CalcTextureMemorySizeEnum(TMC_ResidentMips)));
				Row->SetNumberField(TEXT("allowed_mip_bytes"), static_cast<double>(Texture.CalcTextureMemorySizeEnum(TMC_AllMipsBiased)));
				Row->SetNumberField(TEXT("lod_group"), static_cast<int32>(Texture.LODGroup));
				Row->SetBoolField(TEXT("streaming_registered"), Texture.GetStreamingIndex() != INDEX_NONE);
				Row->SetBoolField(TEXT("virtual_texture"), Texture.IsCurrentlyVirtualTextured());
				Rows.Add(MakeShared<FJsonValueObject>(Row));
			}
			Snapshot->SetArrayField(TEXT("textures"), Rows);
			FString Json;
			if (!FJsonSerializer::Serialize(Snapshot, TJsonWriterFactory<>::Create(&Json))) return false;
			const FString Directory = FPaths::ProjectSavedDir() / TEXT("PlanVerification/SurfacePerformance");
			IFileManager::Get().MakeDirectory(*Directory, true);
			return FFileHelper::SaveStringToFile(Json, *(Directory / FString::Printf(TEXT("textures_%s.json"), Label)));
		}

		bool Finish(bool Passed, const TCHAR* Message)
		{
			if (Rider.IsValid()) Rider->GetCharacterMovement()->StopMovementImmediately();
			Report->SetBoolField(TEXT("passed"), Passed);
			Report->SetBoolField(TEXT("cooked"), FPlatformProperties::RequiresCookedData());
			Report->SetStringField(TEXT("message"), Message);
			Report->SetStringField(TEXT("route"), Route);
			Report->SetNumberField(TEXT("requested_surface_pilot"), ExpectedSwitch);
			Report->SetBoolField(TEXT("texture_budget_audit"), bTextureBudgetAudit);
			Report->SetNumberField(TEXT("elapsed_real_seconds"), FPlatformTime::Seconds() - Started);
			Report->SetArrayField(TEXT("samples"), Samples);
			Report->SetObjectField(TEXT("arrival_milestones"), ArrivalMilestones);
			Report->SetArrayField(TEXT("arrival_samples"), ArrivalSamples);
			Report->SetStringField(TEXT("arrival_scope"), TEXT("From fixture command registration; observation timestamps are first seen on game ticker, not event times. Global async package count is not region-specific. No samples during game-thread stalls. Pirate Beach is persistent; its initial world/coast arrival precedes this observation."));
			Report->SetStringField(TEXT("metric_limitations"), TEXT("Unit counters report most recently published values; render and GPU results may lag and are not synchronized to the current ticker frame. Zero cycles are omitted. Asset-arrival window, effects and instance counts unavailable."));
			Report->SetStringField(TEXT("unit_time_source"), TEXT("FPlatformTime::ToMilliseconds of GGameThreadTime, GRenderThreadTime, GRHIThreadTime, RHIGetGPUFrameCycles(0)"));
			FString Json;
			FJsonSerializer::Serialize(Report, TJsonWriterFactory<>::Create(&Json));
			const FString Path = FPaths::ProjectSavedDir() / TEXT("PlanVerification/SurfacePerformance/route.json");
			IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
			Passed = FFileHelper::SaveStringToFile(Json, *Path) && Passed;
			UE_LOG(LogTemp, Display, TEXT("SCALEBORN_SURFACE_PERFORMANCE %s %s"), Passed ? TEXT("PASS") : TEXT("FAIL"), Message);
			FPlatformMisc::RequestExitWithStatus(false, Passed ? 0 : 1);
			return false;
		}

		bool Trace(const FVector& Point, FHitResult& Hit) const
		{
			FCollisionQueryParams Query(SCENE_QUERY_STAT(SurfacePerfFloor), true, Rider.Get());
			Query.bReturnPhysicalMaterial = true;
			return World->LineTraceSingleByChannel(Hit, Point + FVector(0,0,1000), Point - FVector(0,0,1500), ECC_Visibility, Query)
				&& Hit.GetActor() && Hit.GetActor()->ActorHasTag(TEXT("ScalebornReferenceTerrain"))
				&& Hit.GetActor()->ActorHasTag(Region) && Hit.ImpactNormal.Z >= .9;
		}

		void ArrivalMark(const TCHAR* Name, double Now)
		{
			ArrivalMilestones->SetNumberField(Name, Now - Started);
		}

		void ObserveArrival(double Now)
		{
			if (Stage >= 2) return;
			if (LastArrivalSample >= 0. && Now - LastArrivalSample < .25) return;
			const auto Row = MakeShared<FJsonObject>();
			Row->SetNumberField(TEXT("elapsed_seconds"), Now - Started);
			Row->SetNumberField(TEXT("ticker_frame_counter"), double(GFrameCounter));
			if (PreviousArrivalTick > 0.) Row->SetNumberField(TEXT("since_previous_arrival_sample_ms"), (Now - PreviousArrivalTick) * 1000.);
			const int32 AsyncPackages = GetNumAsyncPackages();
			Row->SetNumberField(TEXT("global_async_packages"), AsyncPackages);
			if (AsyncPackages > 0 && !bObservedAsyncPending) { ArrivalMark(TEXT("global_async_pending_first_observed_s"), Now); bObservedAsyncPending = true; }
			if (Regions.IsValid()) Row->SetStringField(TEXT("regional_stream"), Regions->GetStreamingStatus(Region));
			const auto& Manager = IStreamingManager::Get();
			if (Manager.IsTextureStreamingEnabled())
			{
				const auto& Textures = Manager.GetTextureStreamingManager();
				const int32 Wanted = Textures.GetNumWantingResources();
				Row->SetNumberField(TEXT("wanted_textures"), Wanted);
				if (Wanted > 0 && !bObservedTexturePending) { ArrivalMark(TEXT("global_texture_pending_first_observed_s"), Now); bObservedTexturePending = true; }
				Row->SetNumberField(TEXT("texture_over_budget_bytes"), double(Textures.GetMemoryOverBudget()));
			}
			RecordSurfacePerformanceUnits(Row);
			ArrivalSamples.Add(MakeShared<FJsonValueObject>(Row));
			if (LastArrivalSample < 0.) ArrivalMark(TEXT("first_arrival_sample_observed_s"), Now);
			PreviousArrivalTick = LastArrivalSample = Now;
		}

		bool Tick()
		{
			const double Now = FPlatformTime::Seconds();
			ObserveArrival(Now);
			if ((!ReadyAt && Now - Started > 600.) || (ReadyAt && Now - ReadyAt > 180.)) return Finish(false, TEXT("Bounded startup or route timeout"));
			if (!World.IsValid() && GEngine && GEngine->GameViewport) World = GEngine->GameViewport->GetWorld();
			if (!World.IsValid() || !World->HasBegunPlay()) return true;
			if (!bObservedBeginPlay) { ArrivalMark(TEXT("world_begun_first_observed_s"), Now); bObservedBeginPlay = true; }
			APlayerController* Player = World->GetFirstPlayerController();
			if (!Player) return true;
			if (!Rider.IsValid()) Rider = Cast<ACharacter>(Player->GetPawn());
			if (!Rider.IsValid()) return true;
			if (Stage == 0)
			{
				if (!Rider->GetCharacterMovement()->IsMovingOnGround()) return true;
				for (TActorIterator<AScalebornFabRegions> It(World.Get()); It; ++It) { Regions = *It; break; }
				if (!Regions.IsValid()) return true;
				const IConsoleVariable* Switch = IConsoleManager::Get().FindConsoleVariable(TEXT("scaleborn.ReferenceCoast.SurfacePilot"));
				if (!Switch || Switch->GetInt() != ExpectedSwitch) return Finish(false, TEXT("Startup switch not applied"));
				Report->SetNumberField(TEXT("effective_surface_pilot"), Switch->GetInt());
				const IConsoleVariable* Quality = IConsoleManager::Get().FindConsoleVariable(TEXT("r.EyeAdaptationQuality"));
				IConsoleVariable* Clock = IConsoleManager::Get().FindConsoleVariable(TEXT("scaleborn.WorldHour"));
				if (!Quality || Quality->GetInt() <= 0 || !Clock) return Finish(false, TEXT("Normal exposure or clock unavailable"));
				Clock->Set(12.f, ECVF_SetByConsole);
				Report->SetNumberField(TEXT("eye_adaptation_quality"), Quality->GetInt());
				Report->SetNumberField(TEXT("world_hour_override"), Clock->GetFloat());
				if (Player->PlayerCameraManager) Report->SetNumberField(TEXT("camera_fov"), Player->PlayerCameraManager->GetFOVAngle());
				int32 SizeX=0, SizeY=0; Player->GetViewportSize(SizeX, SizeY);
				Report->SetNumberField(TEXT("viewport_width"), SizeX); Report->SetNumberField(TEXT("viewport_height"), SizeY);
				if (bTextureBudgetAudit && !SaveTextureBudgetSnapshot(TEXT("before_stream")))
					return Finish(false, TEXT("Unable to save pre-stream texture budget snapshot"));
				Rider->SetCanBeDamaged(false);
				Rider->GetCharacterMovement()->StopMovementImmediately();
				Rider->GetCharacterMovement()->SetMovementMode(MOVE_None);
				FVector Staging = AScalebornFabRegions::GetRegionCenter(Region); Staging.Z = 60000.;
				if (!Rider->SetActorLocation(Staging, false, nullptr, ETeleportType::TeleportPhysics)) return Finish(false, TEXT("Could not stage region stream"));
				ArrivalMark(TEXT("stream_staging_teleport_s"), FPlatformTime::Seconds());
				Stage = 1; return true;
			}
			if (!Regions.IsValid() || Player->GetPawn() != Rider.Get() || World->IsPaused()) return Finish(false, TEXT("Live rider or world lost"));
			if (Stage == 1)
			{
				const FString StreamStatus = Regions->GetStreamingStatus(Region);
				if (!bObservedRequest && StreamStatus.StartsWith(TEXT("requested")))
				{
					ArrivalMark(TEXT("region_requested_first_observed_s"), Now); bObservedRequest = true;
				}
				if (!Regions->IsRegionVisible(Region)) return true;
				if (!bObservedVisible) { ArrivalMark(TEXT("region_visible_first_observed_s"), Now); bObservedVisible = true; }
				FHitResult Hits[5];
				for (int32 I=0; I<5; ++I)
				{
					if (!Trace(Hint + Direction * (100. * I), Hits[I])) return Finish(false, TEXT("Reference route floor missing or steep"));
					if (I && (Hits[I].GetComponent() != Hits[0].GetComponent() || FMath::Abs(Hits[I].ImpactPoint.Z - Hits[I-1].ImpactPoint.Z) > Rider->GetCharacterMovement()->MaxStepHeight))
						return Finish(false, TEXT("Reference route has differing floor or excessive step"));
				}
				const auto* Mesh = Cast<UStaticMeshComponent>(Hits[0].GetComponent());
				const FString Path = Mesh && Mesh->GetStaticMesh() ? Mesh->GetStaticMesh()->GetPathName() : FString();
				const FString Expected = FString::Printf(TEXT("/Game/Scaleborn/World/ReferenceCoast/%sSM_%s.SM_%s"), ExpectedSwitch ? TEXT("SurfacePilot/") : TEXT(""), *Region.ToString(), *Region.ToString());
				if (Path != Expected) return Finish(false, TEXT("Installed terrain does not witness requested branch"));
				Floor = Hits[0].GetComponent(); Start = Hits[0].ImpactPoint; Destination = Hits[4].ImpactPoint;
				ArrivalMark(TEXT("owner_floor_branch_first_verified_s"), FPlatformTime::Seconds());
				Report->SetStringField(TEXT("terrain_mesh"), Path);
				Report->SetStringField(TEXT("terrain_actor"), Hits[0].GetActor()->GetPathName());
				Report->SetStringField(TEXT("terrain_component"), Floor->GetPathName());
				Report->SetStringField(TEXT("physical_material"), Hits[0].PhysMaterial.IsValid() ? Hits[0].PhysMaterial->GetPathName() : FString());
				Report->SetStringField(TEXT("regional_stream"), Regions->GetStreamingStatus(Region));
				Report->SetArrayField(TEXT("start_cm"), {MakeShared<FJsonValueNumber>(Start.X), MakeShared<FJsonValueNumber>(Start.Y), MakeShared<FJsonValueNumber>(Start.Z)});
				Report->SetArrayField(TEXT("end_cm"), {MakeShared<FJsonValueNumber>(Destination.X), MakeShared<FJsonValueNumber>(Destination.Y), MakeShared<FJsonValueNumber>(Destination.Z)});
				const FRotator Facing = Direction.Rotation();
				if (!Rider->TeleportTo(Start + FVector(0,0,Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2.2), Facing)) return Finish(false, TEXT("Start capsule blocked"));
				Rider->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
				Player->SetControlRotation(FRotator(-8., Facing.Yaw, 0.));
				ReadyAt = FPlatformTime::Seconds();
				if (ReadyAt - Started > 600.) return Finish(false, TEXT("Region readiness timed out"));
				Stage = 2; return true;
			}
			if (!Regions->IsRegionVisible(Region)) return Finish(false, TEXT("Region unloaded"));
			if (Stage == 2)
			{
				if (!Rider->GetCharacterMovement()->IsMovingOnGround()) return true;
				if (Rider->GetCharacterMovement()->CurrentFloor.HitResult.GetComponent() != Floor.Get()) return Finish(false, TEXT("Start floor differs"));
				if (Now - ReadyAt < 4.) return true;
				if (bAuditLegacyVolcanoLandscape && !bAuditLegacyVolcanoLandscapeStarted)
				{
					if (!AuditLegacyVolcanoLandscape()) return Finish(false, TEXT("Could not audit removal of the hidden Volcano landscape"));
					bAuditLegacyVolcanoLandscapeStarted = true;
					ReadyAt = FPlatformTime::Seconds();
					return true;
				}
				if (bTextureBudgetAudit)
				{
					if (!SaveTextureBudgetSnapshot(TEXT("settled"))) return Finish(false, TEXT("Unable to save settled texture budget snapshot"));
					const double CapturedAt = FPlatformTime::Seconds();
					ArrivalMark(TEXT("settled_texture_snapshot_s"), CapturedAt);
					Stage = 3;
					WalkStart = Last = CapturedAt;
					ArrivalMark(TEXT("settled_walk_first_sample_s"), WalkStart);
					return true;
				}
				WalkStart = Last = Now; Stage = 3; ArrivalMark(TEXT("settled_walk_first_sample_s"), Now);
			}
			if (!Rider->GetCharacterMovement()->IsMovingOnGround() || Rider->GetCharacterMovement()->CurrentFloor.HitResult.GetComponent() != Floor.Get()) return Finish(false, TEXT("Walk lost surveyed ground"));
			if (Now - WalkStart > 20.) return Finish(false, TEXT("Walk timed out"));
			const FVector Delta = Destination - Rider->GetActorLocation();
			const auto Row = MakeShared<FJsonObject>();
			Row->SetNumberField(TEXT("elapsed_seconds"), Now - WalkStart);
			Row->SetNumberField(TEXT("tick_interval_ms"), (Now - Last) * 1000.);
			Row->SetNumberField(TEXT("ticker_frame_counter"), double(GFrameCounter));
			RecordSurfacePerformanceUnits(Row);
			Row->SetNumberField(TEXT("remaining_cm"), Delta.Size2D());
			Row->SetBoolField(TEXT("grounded"), true);
			const auto& Streaming = IStreamingManager::Get();
			if (Streaming.IsTextureStreamingEnabled())
			{
				const auto& Textures = Streaming.GetTextureStreamingManager();
				Row->SetNumberField(TEXT("wanted_textures"), Textures.GetNumWantingResources());
				Row->SetNumberField(TEXT("texture_over_budget_bytes"), double(Textures.GetMemoryOverBudget()));
			}
			Samples.Add(MakeShared<FJsonValueObject>(Row)); Last = Now;
			if (Delta.Size2D() <= 55.) return Finish(true, TEXT("Grounded native reference route completed"));
			Rider->AddMovementInput(Delta.GetSafeNormal2D(), .6f);
			return true;
		}
	};

	void RunSurfacePerformance(const TArray<FString>& Args, UWorld* World)
	{
		FString Root, UserDir;
		const TCHAR* Cmd = FCommandLine::Get();
		if (Args.Num() != 2 || (Args[0] != TEXT("Beach") && Args[0] != TEXT("Volcano")) || (Args[1] != TEXT("0") && Args[1] != TEXT("1"))
			|| !FParse::Value(Cmd, TEXT("ScalebornFixtureRoot="), Root) || !FParse::Value(Cmd, TEXT("UserDir="), UserDir)
			|| !FPlatformProperties::RequiresCookedData() || FParse::Param(Cmd, TEXT("nullrhi"))) return;
		// Windows drive-relative paths such as F:foo pass FPaths::IsRelative, so require a drive root.
		const auto IsDriveAbsolute = [](const FString& Path)
		{
			return Path.Len() >= 3 && FChar::IsAlpha(Path[0]) && Path[1] == TEXT(':')
				&& (Path[2] == TEXT('/') || Path[2] == TEXT('\\'));
		};
		if (!IsDriveAbsolute(Root) || !IsDriveAbsolute(UserDir)) return;
		Root = FPaths::ConvertRelativePathToFull(Root);
		UserDir = FPaths::ConvertRelativePathToFull(UserDir);
		FString Saved = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
		FPaths::NormalizeDirectoryName(Root); FPaths::NormalizeDirectoryName(UserDir); FPaths::NormalizeDirectoryName(Saved);
		if (!IsDriveAbsolute(Saved) || !FPaths::GetCleanFilename(Root).StartsWith(TEXT("ScalebornSurfacePerformance-"))
			|| !FPaths::IsSamePath(Root, UserDir) || !FPaths::IsSamePath(Saved, Root / TEXT("Saved"))) return;
		// A duplicate console invocation must not install competing tickers or share output.
		static bool bSurfacePerformanceStarted = false;
		if (bSurfacePerformanceStarted) return;
		bSurfacePerformanceStarted = true;
		const auto Probe = MakeShared<FSurfacePerformanceRoute>();
		Probe->Route=Args[0]; Probe->ExpectedSwitch=Args[1] == TEXT("1") ? 1 : 0; Probe->World=World;
		Probe->bTextureBudgetAudit = FParse::Param(Cmd, TEXT("ScalebornTextureBudgetAudit"));
		Probe->bAuditLegacyVolcanoLandscape = Probe->bTextureBudgetAudit && Args[0] == TEXT("Volcano")
			&& FParse::Param(Cmd, TEXT("ScalebornAuditRemoveReplacedLandscape"));
		const bool Beach = Args[0] == TEXT("Beach");
		Probe->Region=Beach ? FName(TEXT("PirateBeach")) : FName(TEXT("VolcanoLand"));
		Probe->Hint=Beach ? FVector(26518.25,-10006.38,249.91) : FVector(240606.48,256119.87,6450.);
		Probe->Direction=Beach ? FVector(0,-1,0) : FVector(-1,0,0);
		FTSTicker::GetCoreTicker().AddTicker(TEXT("ScalebornSurfacePerformance"), 0.f, [Probe](float) { return Probe->Tick(); });
	}
	FAutoConsoleCommandWithWorldAndArgs SurfacePerformanceCommand(TEXT("scaleborn.TestPackagedSurfacePerformance"),
		TEXT("Observe a bounded reference-terrain route with startup SurfacePilot 0 or 1."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunSurfacePerformance));

#if WITH_EDITOR
	const TCHAR* const VolcanoComparisonTextures[] = {
		TEXT("/Game/VolcanoLand/Textures/Particles/T_LavaDebris01.T_LavaDebris01"),
		TEXT("/Game/VolcanoLand/Textures/Lava/T_LavaCrust01_ORDA.T_LavaCrust01_ORDA"),
		TEXT("/Game/VolcanoLand/Textures/Particles/T_LavaDebrisSplashes01.T_LavaDebrisSplashes01")
	};

	void RunVolcanoTextureCompression()
	{
		FString Root, UserDir;
		const TCHAR* Cmd = FCommandLine::Get();
		if (!FParse::Value(Cmd, TEXT("ScalebornFixtureRoot="), Root) || !FParse::Value(Cmd, TEXT("UserDir="), UserDir)) return;
		FPaths::NormalizeDirectoryName(Root);
		FPaths::NormalizeDirectoryName(UserDir);
		if (!FPaths::IsSamePath(FPaths::GetPath(Root), TEXT("F:/ScalebornWork/Temp"))
			|| !FPaths::GetCleanFilename(Root).StartsWith(TEXT("ScalebornVolcanoCompression-"))
			|| !FPaths::IsSamePath(Root, UserDir) || IFileManager::Get().FileExists(*(Root / TEXT("compression.json")))) return;
		const auto Report = MakeShared<FJsonObject>();
		const bool bTestBC3 = FParse::Param(Cmd, TEXT("ScalebornCompressionBC3"));
		const TCHAR* CandidateLabel = bTestBC3 ? TEXT("bc3") : TEXT("bc7");
		TArray<TSharedPtr<FJsonValue>> Results;
		bool bPassed = true;
		for (const TCHAR* Path : VolcanoComparisonTextures)
		{
			UTexture2D* Original = LoadObject<UTexture2D>(nullptr, Path);
			if (!Original || Original->CompressionSettings != TC_VectorDisplacementmap || Original->CompressionNoAlpha)
			{
				bPassed = false;
				break;
			}
			Original->FinishCachePlatformData();
			UTexture2D* Candidate = DuplicateObject<UTexture2D>(Original, GetTransientPackage());
			FTextureFormatSettings FormatSettings;
			Candidate->GetLayerFormatSettings(0, FormatSettings);
			FormatSettings.CompressionSettings = bTestBC3 ? TC_Default : TC_BC7;
			FormatSettings.CompressionNone = false;
			FormatSettings.CompressionNoAlpha = false;
			FormatSettings.CompressionForceAlpha = true;
			Candidate->SetLayerFormatSettings(0, FormatSettings);
			Candidate->GetLayerFormatSettings(0, FormatSettings);
			Candidate->ForceRebuildPlatformData();
			Candidate->FinishCachePlatformData();
			const auto Row = MakeShared<FJsonObject>();
			Row->SetStringField(TEXT("source"), Path);
			Row->SetBoolField(TEXT("srgb"), Original->SRGB);
			Row->SetStringField(TEXT("candidate_label"), CandidateLabel);
			Row->SetBoolField(TEXT("force_alpha"), FormatSettings.CompressionForceAlpha);
			Row->SetBoolField(TEXT("discard_alpha"), FormatSettings.CompressionNoAlpha);
			for (int32 Variant = 0; Variant < 2; ++Variant)
			{
				UTexture2D* Texture = Variant == 0 ? Original : Candidate;
				FTexturePlatformData* Data = Texture->GetPlatformData();
				const EPixelFormat ExpectedFormat = Variant == 0 ? PF_B8G8R8A8 : bTestBC3 ? PF_DXT5 : PF_BC7;
				if (!Data || Data->Mips.IsEmpty() || Data->PixelFormat != ExpectedFormat)
				{
					bPassed = false;
					break;
				}
				const TCHAR* Label = Variant == 0 ? TEXT("stock") : CandidateLabel;
				if (!Data->TryInlineMipData(0, Texture->GetPathName()))
				{
					UE_LOG(LogTemp, Error, TEXT("Unable to load derived texture mips for %s (%s)"), Path, Label);
					bPassed = false;
					break;
				}
				const auto Entry = MakeShared<FJsonObject>();
				Entry->SetStringField(TEXT("pixel_format"), GPixelFormats[Data->PixelFormat].Name);
				Entry->SetNumberField(TEXT("width"), Data->SizeX);
				Entry->SetNumberField(TEXT("height"), Data->SizeY);
				Entry->SetNumberField(TEXT("mip_count"), Data->Mips.Num());
				int64 MipBytes = 0;
				for (const FTexture2DMipMap& Mip : Data->Mips) MipBytes += Mip.BulkData.GetBulkDataSize();
				Entry->SetNumberField(TEXT("all_mip_bytes"), static_cast<double>(MipBytes));
				TArray<TSharedPtr<FJsonValue>> MipCaptures;
				for (const int32 Index : {0, 2, 4})
				{
					if (!Data->Mips.IsValidIndex(Index)) continue;
					FTexture2DMipMap& Mip = Data->Mips[Index];
					const int64 Size = Mip.BulkData.GetBulkDataSize();
					const uint8* Pixels = static_cast<const uint8*>(Mip.BulkData.LockReadOnly());
					const FString Name = FString::Printf(TEXT("%s_%s_mip%d.bin"), *Original->GetName(), Label, Index);
					if (!Pixels || Size <= 0 || Size > MAX_int32 || !FFileHelper::SaveArrayToFile(MakeArrayView(Pixels, static_cast<int32>(Size)), *(Root / Name))) bPassed = false;
					Mip.BulkData.Unlock();
					const auto Capture = MakeShared<FJsonObject>();
					Capture->SetNumberField(TEXT("index"), Index);
					Capture->SetNumberField(TEXT("width"), Mip.SizeX);
					Capture->SetNumberField(TEXT("height"), Mip.SizeY);
					Capture->SetStringField(TEXT("file"), Name);
					MipCaptures.Add(MakeShared<FJsonValueObject>(Capture));
				}
				Entry->SetArrayField(TEXT("mips"), MipCaptures);
				Row->SetObjectField(Label, Entry);
			}
			Results.Add(MakeShared<FJsonValueObject>(Row));
		}
		Report->SetBoolField(TEXT("passed"), bPassed);
		Report->SetArrayField(TEXT("textures"), Results);
		FString Json;
		const bool bSaved = FJsonSerializer::Serialize(Report, TJsonWriterFactory<>::Create(&Json))
			&& FFileHelper::SaveStringToFile(Json, *(Root / TEXT("compression.json")));
		FPlatformMisc::RequestExitWithStatus(false, bPassed && bSaved ? 0 : 1);
	}

	FAutoConsoleCommand VolcanoTextureCompressionCommand(TEXT("scaleborn.TestVolcanoTextureCompression"),
		TEXT("Compare the stored mips of stock and transient BC7 Volcano textures in an isolated Editor fixture."),
		FConsoleCommandDelegate::CreateStatic(&RunVolcanoTextureCompression));

	void SetVolcanoRenderComparisonTextures(const TArray<FString>& Args, UWorld* World)
	{
		FString Root, UserDir;
		const TCHAR* Cmd = FCommandLine::Get();
		if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
			|| (Args[0] != TEXT("stock") && Args[0] != TEXT("bc3"))
			|| !FParse::Value(Cmd, TEXT("ScalebornFixtureRoot="), Root) || !FParse::Value(Cmd, TEXT("UserDir="), UserDir)) return;
		FPaths::NormalizeDirectoryName(Root);
		FPaths::NormalizeDirectoryName(UserDir);
		if (!FPaths::IsSamePath(FPaths::GetPath(Root), TEXT("F:/ScalebornWork/Temp"))
			|| !FPaths::GetCleanFilename(Root).StartsWith(TEXT("ScalebornVolcanoRender-")) || !FPaths::IsSamePath(Root, UserDir)) return;
		const bool bBC3 = Args[0] == TEXT("bc3");
		const EPixelFormat Format = bBC3 ? PF_DXT5 : PF_B8G8R8A8;
		const FString ReportPath = Root / FString::Printf(TEXT("textures_%s.json"), *Args[0]);
		if (IFileManager::Get().FileExists(*ReportPath)) return;
		TArray<TSharedPtr<FJsonValue>> Evidence;
		bool bReady = true;
		for (const TCHAR* Path : VolcanoComparisonTextures)
		{
			UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, Path);
			if (!Texture) { bReady = false; break; }
			Texture->FinishCachePlatformData();
			// Build the final non-streaming resource before the paused render resumes.
			Texture->NeverStream = true;
			if (bBC3)
			{
				FTextureFormatSettings Settings;
				Texture->GetLayerFormatSettings(0, Settings);
				Settings.CompressionSettings = TC_Default;
				Settings.CompressionNoAlpha = false;
				Settings.CompressionForceAlpha = true;
				Texture->SetLayerFormatSettings(0, Settings);
			}
			Texture->UpdateResourceWithParams(UTexture::EUpdateResourceFlags::Synchronous);
			Texture->BlockOnAnyAsyncBuild();
			FlushRenderingCommands();
			const auto Row = MakeShared<FJsonObject>();
			const FTexturePlatformData* Data = Texture->GetPlatformData();
			const int32 ResidentMips = Texture->GetNumResidentMips();
			Row->SetStringField(TEXT("texture"), Path);
			Row->SetStringField(TEXT("pixel_format"), Data ? GPixelFormats[Data->PixelFormat].Name : TEXT("unavailable"));
			Row->SetNumberField(TEXT("source_width"), Data ? Data->SizeX : 0);
			Row->SetNumberField(TEXT("resident_mips"), ResidentMips);
			Row->SetNumberField(TEXT("available_mips"), Data ? Data->Mips.Num() : 0);
			bReady &= Data && Data->PixelFormat == Format && Data->SizeX == 4096 && Data->Mips.Num() == 13 && ResidentMips == 13;
			Evidence.Add(MakeShared<FJsonValueObject>(Row));
		}
		const auto Report = MakeShared<FJsonObject>();
		Report->SetBoolField(TEXT("passed"), bReady);
		Report->SetArrayField(TEXT("textures"), Evidence);
		FString Json;
		if (FJsonSerializer::Serialize(Report, TJsonWriterFactory<>::Create(&Json))) FFileHelper::SaveStringToFile(Json, *ReportPath);
	}

	FAutoConsoleCommandWithWorldAndArgs VolcanoRenderTextureCommand(TEXT("scaleborn.TestVolcanoRenderTextures"),
		TEXT("Load matching stock or BC3 texture resources in an isolated Editor render process."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SetVolcanoRenderComparisonTextures));
#endif
}

#endif
