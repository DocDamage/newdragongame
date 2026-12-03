#include "CoreMinimal.h"

#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Level.h"
#include "Engine/LevelStreaming.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PhysicsVolume.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProperties.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ScalebornFabRegions.h"
#include "ScalebornPlayerController.h"
#include "Serialization/JsonSerializer.h"

namespace ScalebornPackagedFjordstead
{
	const FName Northeast(TEXT("NortheastReach"));
	const FName PierTag(TEXT("Assembly.Northeast.Pier"));
	const FName BedTag(TEXT("ScalebornFjordsteadBed"));
	const FName ShoulderTag(TEXT("ScalebornFjordsteadSeabedShoulders"));
	const FName RampTag(TEXT("ScalebornFjordsteadRampSupport"));
	const FName PoolTag(TEXT("ScalebornFjordsteadNearshoreWater"));
	const FName LightTag(TEXT("ScalebornFjordsteadPierLights"));
	const FName MapPackage(TEXT("/Game/Scaleborn/World/Locations/LV_NortheastReach"));
	const TCHAR* DeckNames[] = {TEXT("StaticMeshActor_311"), TEXT("StaticMeshActor_315"), TEXT("StaticMeshActor_319"),
		TEXT("StaticMeshActor_323"), TEXT("StaticMeshActor_327"), TEXT("StaticMeshActor_331"), TEXT("StaticMeshActor_335")};

	const FVector PierOrigin(336268.776619, 446988.710831, 290.);
	constexpr double PierYaw = 46.710488;
	const FVector LandStart(337092.284449, 447862.916673, 188.674721);
	const FVector Targets[] = {FVector(336783.726145, 447535.362444, 188.459554),
		FVector(334979.688593, 445620.262052, 288.)};
	const FVector SwimPoints[] = {FVector(335755.368195, 445466.570302, 338.),
		FVector(334779.984491, 446385.388363, 338.), FVector(334725.985098, 445350.939686, 338.),
		FVector(334417.426794, 445023.385457, 338.)};
	const FVector LampPoints[] = {FVector(335956.681564, 446898.037363, 421.),
		FVector(335058.434041, 445944.490618, 421.), FVector(335298.640479, 445718.214519, 421.)};

	TArray<TSharedPtr<FJsonValue>> Coordinates(const FVector& Value)
	{
		return {MakeShared<FJsonValueNumber>(Value.X), MakeShared<FJsonValueNumber>(Value.Y),
			MakeShared<FJsonValueNumber>(Value.Z)};
	}

	enum class EWaterfrontStage { Startup, Load, Ground, Walk, Camera, Screenshot, SwimStage, Swim, Unload };

	struct FFjordsteadReplay
	{
		FString Output;
		bool bNight = false;
		bool bForwardHeld = false;
		EWaterfrontStage Stage = EWaterfrontStage::Startup;
		double StageStart = FPlatformTime::Seconds();
		double LastGameTime = -1.;
		double CaptureReady = 0.;
		FVector BeachArrival = FVector::ZeroVector;
		FRotator BeachFacing = FRotator::ZeroRotator;
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<AScalebornPlayerController> Player;
		TWeakObjectPtr<ACharacter> Rider;
		TWeakObjectPtr<AScalebornFabRegions> Regions;
		TWeakObjectPtr<ULevel> FirstLevel;
		TWeakObjectPtr<ULevel> LiveLevel;
		TWeakObjectPtr<APhysicsVolume> Pool;
		TSet<const AActor*> DeckAndRamp;
		TSet<const AActor*> SeenSupports;
		FString FirstInstance;
		TSharedRef<FJsonObject> Report = MakeShared<FJsonObject>();
		TSharedRef<FJsonObject> Visit = MakeShared<FJsonObject>();
		TArray<TSharedPtr<FJsonValue>> Visits, WalkSamples, Swims, Images;
		TArray<TSharedPtr<FJsonValue>> SwimFrames;
		TSharedPtr<FJsonObject> CurrentImage;
		FString PendingImage;
		FVector CaptureRider = FVector::ZeroVector;
		int32 TargetIndex = 0;
		int32 CameraIndex = 0;
		int32 SwimIndex = 0;
		int32 SettleFrames = 0;

		void Advance(EWaterfrontStage Next, const TCHAR* Label)
		{
			Stage = Next;
			StageStart = FPlatformTime::Seconds();
			SettleFrames = 0;
			LastGameTime = -1.;
			Report->SetStringField(TEXT("stage"), Label);
			UE_LOG(LogTemp, Display, TEXT("SCALEBORN_PACKAGED_FJORDSTEAD stage %s"), Label);
		}

		void SetForward(bool bPressed)
		{
			if (bPressed == bForwardHeld) return;
			if (Player.IsValid()) Player->SimulateKey(TEXT("W"), bPressed);
			bForwardHeld = bPressed;
		}

		void SnapshotVisit()
		{
			Visit->SetArrayField(TEXT("walk_samples"), WalkSamples);
			Visit->SetArrayField(TEXT("swims"), Swims);
			Visit->SetArrayField(TEXT("screenshots"), Images);
			Visit->SetNumberField(TEXT("visited_supports"), SeenSupports.Num());
		}

		bool Finish(bool bPassed, const TCHAR* Message)
		{
			SetForward(false);
			SnapshotVisit();
			Report->SetArrayField(TEXT("visits"), Visits);
			if (!bPassed && (Visits.IsEmpty() || Visits.Last()->AsObject().Get() != &Visit.Get()))
				Report->SetObjectField(TEXT("incomplete_visit"), Visit);
			Report->SetBoolField(TEXT("passed"), bPassed);
			Report->SetBoolField(TEXT("cooked"), FPlatformProperties::RequiresCookedData());
			Report->SetStringField(TEXT("message"), Message);
			FString Json;
			const auto Writer = TJsonWriterFactory<>::Create(&Json);
			bPassed &= FJsonSerializer::Serialize(Report, Writer)
				&& FFileHelper::SaveStringToFile(Json, *(Output / TEXT("waterfront.json")));
			UE_LOG(LogTemp, Display, TEXT("SCALEBORN_PACKAGED_FJORDSTEAD %s %s"),
				bPassed ? TEXT("PASS") : TEXT("FAIL"), Message);
			FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
			return false;
		}

		ULevelStreaming* FindStream() const
		{
			for (ULevelStreaming* Stream : World->GetStreamingLevels())
				if (IsValid(Stream) && Stream->PackageNameToLoad == MapPackage) return Stream;
			return nullptr;
		}

		AActor* FindByTag(FName Tag) const
		{
			AActor* Match = nullptr;
			for (TActorIterator<AActor> It(World.Get()); It; ++It)
				if (It->ActorHasTag(Tag))
				{
					if (Match) return nullptr;
					Match = *It;
				}
			return Match;
		}

		bool CheckLanterns(AActor& Site)
		{
			TInlineComponentArray<UStaticMeshComponent*> Meshes(&Site);
			TInlineComponentArray<UPointLightComponent*> Lights(&Site);
			int32 Housings = 0;
			int32 Cores = 0;
			for (const UStaticMeshComponent* Mesh : Meshes)
			{
				const bool bHousing = Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetFName() == TEXT("SM_Lantern");
				const bool bCore = Mesh->ComponentHasTag(TEXT("ScalebornFjordsteadLanternCore"));
				if ((bHousing || bCore) && (!Mesh->IsVisible() || Mesh->GetCollisionEnabled() != ECollisionEnabled::NoCollision))
					return false;
				Housings += bHousing;
				Cores += bCore;
			}
			if (Housings != 3 || Cores != 3 || Lights.Num() != 3) return false;
			TSet<int32> Positions;
			TArray<TSharedPtr<FJsonValue>> Rows;
			for (const UPointLightComponent* Light : Lights)
			{
				if (!Light->IsVisible() || !FMath::IsNearlyEqual(Light->Intensity, 3900.f)
					|| !FMath::IsNearlyEqual(Light->AttenuationRadius, 760.f)) return false;
				int32 Slot = 0;
				while (Slot < UE_ARRAY_COUNT(LampPoints) && !Light->GetComponentLocation().Equals(LampPoints[Slot], .1)) ++Slot;
				if (Slot == UE_ARRAY_COUNT(LampPoints) || Positions.Contains(Slot)) return false;
				Positions.Add(Slot);
				const auto Row = MakeShared<FJsonObject>();
				Row->SetStringField(TEXT("component"), Light->GetPathName());
				Row->SetArrayField(TEXT("position_cm"), Coordinates(Light->GetComponentLocation()));
				Row->SetNumberField(TEXT("intensity"), Light->Intensity);
				Rows.Add(MakeShared<FJsonValueObject>(Row));
			}
			Visit->SetStringField(TEXT("lantern_site"), Site.GetPathName());
			Visit->SetArrayField(TEXT("pier_lanterns"), Rows);
			return true;
		}

		bool InspectWaterfront(ULevel& Level)
		{
			const auto InLevel = [&Level](const AActor* Actor) { return Actor && Actor->GetLevel() == &Level; };
			AActor* Pier = FindByTag(PierTag);
			auto* Bed = Cast<AStaticMeshActor>(FindByTag(BedTag));
			auto* Shoulder = Cast<AStaticMeshActor>(FindByTag(ShoulderTag));
			AActor* Ramp = FindByTag(RampTag);
			auto* Water = Cast<APhysicsVolume>(FindByTag(PoolTag));
			if (!InLevel(Pier) || !InLevel(Bed) || !InLevel(Shoulder) || !InLevel(Ramp) || !InLevel(Water)
				|| !Pier->GetActorLocation().Equals(PierOrigin, .06)
				|| FMath::Abs(FMath::FindDeltaAngleDegrees(Pier->GetActorRotation().Yaw, PierYaw)) >= .01
				|| Bed->GetAttachParentActor() != Pier || Shoulder->GetAttachParentActor() != Pier
				|| Ramp->GetAttachParentActor() != Pier || Ramp->GetFName() != TEXT("StaticMeshActor_7"))
				return Finish(false, TEXT("Installed pier, bed, visual shoulder, ramp or pool identity mismatch"));

			const UStaticMeshComponent* BedPart = Bed->GetStaticMeshComponent();
			const UStaticMeshComponent* ShoulderPart = Shoulder->GetStaticMeshComponent();
			if (!BedPart->GetStaticMesh() || BedPart->GetStaticMesh()->GetFName() != TEXT("SM_FjordsteadNearshoreBed")
				|| !ShoulderPart->GetStaticMesh() || ShoulderPart->GetStaticMesh()->GetFName() != TEXT("SM_FjordsteadSeabedShoulders")
				|| BedPart->GetCollisionEnabled() == ECollisionEnabled::NoCollision || !ShoulderPart->IsVisible()
				|| ShoulderPart->GetCollisionEnabled() != ECollisionEnabled::NoCollision
				|| !BedPart->GetMaterial(0) || ShoulderPart->GetMaterial(0) != BedPart->GetMaterial(0)
				|| !Shoulder->GetActorLocation().Equals(Bed->GetActorLocation(), .02))
				return Finish(false, TEXT("Installed seabed shoulder mesh, material or collision did not match"));
			const auto* Extent = Cast<UBoxComponent>(Water->GetRootComponent());
			if (!Water->bWaterVolume || Water->Priority != 0 || Water->bPhysicsOnContact || !Extent
				|| !Extent->GetUnscaledBoxExtent().Equals(FVector(2075., 1400., 1400.), .01)
				|| !Water->GetActorLocation().Equals(FVector(335428.812346, 446097.035430, -1200.), .05)
				|| !Water->ActorHasTag(TEXT("ScalebornWaterOffset=22")) || FindByTag(TEXT("ScalebornOceanCoveragePilot")))
				return Finish(false, TEXT("Expected the installed scoped nearshore physics volume"));

			TSet<FName> DeckIdentities;
			for (const TCHAR* Name : DeckNames) DeckIdentities.Add(FName(Name));
			DeckAndRamp.Add(Ramp);
			int32 Timber = 0, Boards = 0, Attached = 0;
			TArray<TSharedPtr<FJsonValue>> Boats;
			for (AActor* Actor : Level.Actors)
			{
				auto* MeshActor = Cast<AStaticMeshActor>(Actor);
				if (!IsValid(MeshActor) || MeshActor->GetAttachParentActor() != Pier) continue;
				++Attached;
				Timber += Actor->ActorHasTag(TEXT("ScalebornFjordsteadTimber"));
				Boards += Actor->ActorHasTag(TEXT("ScalebornFjordsteadRampBoard"));
				if (Actor->ActorHasTag(TEXT("ScalebornNortheastPier")))
				{
					if (!DeckIdentities.Remove(Actor->GetFName()))
						return Finish(false, TEXT("Unexpected deck collider"));
					DeckAndRamp.Add(Actor);
				}
				const FName Name = Actor->GetFName();
				if (Name != TEXT("StaticMeshActor_338") && Name != TEXT("StaticMeshActor_339")) continue;
				const int32 BoatIndex = Name == TEXT("StaticMeshActor_338") ? 0 : 1;
				const FVector BoatPositions[] = {FVector(335539.053004, 445684.078861, 117.653852),
					FVector(335078.581896, 446255.227598, 117.653852)};
				const auto* Part = MeshActor->GetStaticMeshComponent();
				if (!Part->GetStaticMesh() || Part->GetStaticMesh()->GetFName() != TEXT("SM_VikingBoat_01a")
					|| !Part->GetMaterial(0) || Part->GetMaterial(0)->GetFName() != TEXT("MI_VikingBoat_01a")
					|| !Actor->GetActorLocation().Equals(BoatPositions[BoatIndex], .06)
					|| FMath::Abs(FMath::FindDeltaAngleDegrees(Actor->GetActorRotation().Yaw, PierYaw + 180.)) >= .01)
					return Finish(false, TEXT("Installed mooring mesh, material or pose differs"));
				const auto Boat = MakeShared<FJsonObject>();
				Boat->SetStringField(TEXT("actor"), Actor->GetPathName());
				Boat->SetStringField(TEXT("mesh"), Part->GetStaticMesh()->GetPathName());
				Boat->SetArrayField(TEXT("position_cm"), Coordinates(Actor->GetActorLocation()));
				Boats.Add(MakeShared<FJsonValueObject>(Boat));
			}
			if (!DeckIdentities.IsEmpty() || DeckAndRamp.Num() != 8 || Timber != 56 || Boards != 2
				|| Attached != 91 || Boats.Num() != 2)
				return Finish(false, TEXT("Installed deck, attachments or boats were incomplete"));
			if (bNight)
			{
				AActor* Lights = FindByTag(LightTag);
				if (!InLevel(Lights) || !CheckLanterns(*Lights))
					return Finish(false, TEXT("Expected three live pier lanterns, cores and lights at the verified deck positions"));
			}
			Pool = Water;
			Visit->SetStringField(TEXT("pier"), Pier->GetPathName());
			Visit->SetStringField(TEXT("bed_mesh"), BedPart->GetStaticMesh()->GetPathName());
			Visit->SetStringField(TEXT("shoulders_mesh"), ShoulderPart->GetStaticMesh()->GetPathName());
			Visit->SetStringField(TEXT("shoulders_actor"), Shoulder->GetPathName());
			Visit->SetStringField(TEXT("pool"), Water->GetPathName());
			Visit->SetArrayField(TEXT("boats"), Boats);
			return true;
		}

		bool StageAt(const FVector& Position, const FRotator& Facing)
		{
			auto* Move = Rider->GetCharacterMovement();
			SetForward(false);
			Move->StopMovementImmediately();
			Rider->ConsumeMovementInputVector();
			Move->SetMovementMode(MOVE_None);
			return Rider->SetActorLocationAndRotation(Position, Facing, false, nullptr, ETeleportType::TeleportPhysics);
		}

		bool StageLandApproach()
		{
			const double HalfHeight = Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			const FRotator Facing = (Targets[0] - LandStart).GetSafeNormal2D().Rotation();
			if (!StageAt(LandStart + FVector(0., 0., HalfHeight + 20.), Facing))
				return Finish(false, TEXT("Could not stage the surveyed land approach"));
			Player->SetControlRotation(Facing);
			Advance(EWaterfrontStage::Load, TEXT("waiting for Northeast waterfront"));
			return true;
		}

		bool ObserveWalk()
		{
			auto* Move = Rider->GetCharacterMovement();
			const AActor* Floor = Move->CurrentFloor.HitResult.GetActor();
			const FVector Position = Rider->GetActorLocation();
			const bool bDeckOrRamp = DeckAndRamp.Contains(Floor);
			const auto Sample = MakeShared<FJsonObject>();
			Sample->SetArrayField(TEXT("rider_cm"), Coordinates(Position));
			Sample->SetBoolField(TEXT("grounded"), Move->IsMovingOnGround());
			Sample->SetStringField(TEXT("support"), Floor ? Floor->GetPathName() : FString());
			Sample->SetNumberField(TEXT("world_seconds"), World->GetTimeSeconds());
			WalkSamples.Add(MakeShared<FJsonValueObject>(Sample));
			if (!Move->IsMovingOnGround() || !Floor || (!bDeckOrRamp &&
				(!Floor->ActorHasTag(TEXT("ScalebornReferenceTerrain")) || !Floor->ActorHasTag(Northeast))))
				return Finish(false, TEXT("Walk lost an expected Northeast, ramp or deck support"));
			if (bDeckOrRamp) SeenSupports.Add(Floor);
			if (FVector::Dist2D(Position, Targets[TargetIndex]) < 30.)
			{
				if (++TargetIndex == UE_ARRAY_COUNT(Targets))
				{
					SetForward(false);
					Rider->ConsumeMovementInputVector();
					Move->StopMovementImmediately();
					if (SeenSupports.Num() != DeckAndRamp.Num())
						return Finish(false, TEXT("Walk did not cover the fitted ramp and all seven deck colliders"));
					CaptureRider = Position;
					SetCamera();
					return true;
				}
				StageStart = FPlatformTime::Seconds();
			}
			Player->SetControlRotation((Targets[TargetIndex] - Position).GetSafeNormal2D().Rotation());
			SetForward(true);
			return true;
		}

		void SetCamera()
		{
			Player->SetControlRotation(FRotator(-14., PierYaw + (CameraIndex == 0 ? -49. : 49.), 0.));
			CaptureReady = World->GetTimeSeconds() + 1.3;
			Advance(EWaterfrontStage::Camera, TEXT("settling gameplay mooring camera"));
		}

		bool StartSwim()
		{
			if (!StageAt(SwimPoints[SwimIndex], FRotator::ZeroRotator))
				return Finish(false, TEXT("Could not stage nearshore swim position"));
			SwimFrames.Reset();
			Advance(EWaterfrontStage::SwimStage, TEXT("staging nearshore swimming"));
			return true;
		}

		bool FinishVisit()
		{
			SnapshotVisit();
			Visits.Add(MakeShared<FJsonValueObject>(Visit));
			if (Visits.Num() == 2) return Finish(true, TEXT("Installed Fjordstead waterfront verified across two stream instances"));
			if (!StageAt(BeachArrival + FVector(0., 0., 22.), BeachFacing))
				return Finish(false, TEXT("Could not return to the original beach arrival to unload Northeast"));
			Rider->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
			Advance(EWaterfrontStage::Unload, TEXT("waiting for Northeast stream removal"));
			return true;
		}

		bool Tick()
		{
			const bool bStreaming = Stage == EWaterfrontStage::Startup || Stage == EWaterfrontStage::Load
				|| Stage == EWaterfrontStage::Unload;
			if (FPlatformTime::Seconds() - StageStart > (bStreaming ? 180. : 30.))
				return Finish(false, TEXT("Fjordstead fixture stage timed out"));

			if (!World.IsValid() && Stage == EWaterfrontStage::Startup && GEngine)
			{
				for (const FWorldContext& Context : GEngine->GetWorldContexts())
					if (Context.WorldType == EWorldType::Game && Context.World() && Context.World()->HasBegunPlay())
					{
						World = Context.World();
						break;
					}
			}
			UWorld* Game = World.Get();
			if (Stage == EWaterfrontStage::Startup)
			{
				if (!Game || !Game->HasBegunPlay()) return true;
				auto* Controller = Cast<AScalebornPlayerController>(Game->GetFirstPlayerController());
				auto* Character = Controller ? Cast<ACharacter>(Controller->GetPawn()) : nullptr;
				if (!Character || !Character->GetCharacterMovement()->IsMovingOnGround()) return true;
				if (Game->GetNetMode() != NM_Standalone || Game->IsPaused() || !Game->GetMapName().EndsWith(TEXT("LV_PirateBeach"))
					|| !GEngine || !GEngine->GameViewport)
					return Finish(false, TEXT("Expected rendered standalone Pirate Beach gameplay"));
				for (TActorIterator<AScalebornFabRegions> It(Game); It; ++It) { Regions = *It; break; }
				if (!Regions.IsValid()) return true;
				auto* Clock = IConsoleManager::Get().FindConsoleVariable(TEXT("scaleborn.WorldHour"));
				const auto* Exposure = IConsoleManager::Get().FindConsoleVariable(TEXT("r.EyeAdaptationQuality"));
				const auto* Ocean = IConsoleManager::Get().FindConsoleVariable(TEXT("scaleborn.ReferenceCoast.OceanCoveragePilot"));
				if (!Clock || !Exposure || Exposure->GetInt() <= 0 || !Ocean || Ocean->GetInt() != 0)
					return Finish(false, TEXT("Expected a live world clock, normal exposure and the scoped water setup"));
				const float Hour = bNight ? 22.f : 12.f;
				Clock->Set(Hour, ECVF_SetByConsole);
				if (Clock->GetFloat() != Hour) return Finish(false, TEXT("Requested world hour did not apply"));
				Report->SetNumberField(TEXT("world_hour"), Clock->GetFloat());
				Report->SetNumberField(TEXT("eye_adaptation_quality"), Exposure->GetInt());
				Player = Controller;
				Rider = Character;
				BeachArrival = Rider->GetActorLocation();
				BeachFacing = Rider->GetActorRotation();
				Rider->SetCanBeDamaged(false);
				return StageLandApproach();
			}

			if (!Game || Game->IsPaused() || !Regions.IsValid() || !Rider.IsValid()
				|| !Player.IsValid() || Player->GetPawn() != Rider.Get())
				return Finish(false, TEXT("Live waterfront world, stream controller or rider was lost"));
			const double Now = Game->GetTimeSeconds();
			if (Now == LastGameTime) return true;
			LastGameTime = Now;
			auto* Move = Rider->GetCharacterMovement();

			if (Stage == EWaterfrontStage::Unload)
			{
				const FString Status = Regions->GetStreamingStatus(Northeast);
				if (Status != TEXT("out of range") || FindStream() || FindByTag(PierTag) || FindByTag(PoolTag)
					|| FindByTag(ShoulderTag) || FindByTag(LightTag) || !Move->IsMovingOnGround()) return true;
				if (!Rider->GetActorLocation().Equals(BeachArrival, 35.))
					return Finish(false, TEXT("Rider did not return grounded at the original beach arrival"));
				Report->SetStringField(TEXT("unloaded_stream_status"), Status);
				Report->SetArrayField(TEXT("beach_return_cm"), Coordinates(Rider->GetActorLocation()));
				Visit = MakeShared<FJsonObject>();
				WalkSamples.Reset();
				Swims.Reset();
				Images.Reset();
				DeckAndRamp.Reset();
				SeenSupports.Reset();
				LiveLevel.Reset();
				Pool.Reset();
				TargetIndex = CameraIndex = SwimIndex = 0;
				return StageLandApproach();
			}

			if (Stage == EWaterfrontStage::Load)
			{
				ULevelStreaming* Stream = FindStream();
				ULevel* Level = Stream ? Stream->GetLoadedLevel() : nullptr;
				if (!Level || !Stream->IsLevelVisible() || !Regions->IsRegionVisible(Northeast)
					|| (bNight && !FindByTag(LightTag)))
				{
					SettleFrames = 0;
					return true;
				}
				if (++SettleFrames < 30) return true;
				const FString Instance = Stream->GetWorldAssetPackageName();
				if (Visits.IsEmpty())
				{
					FirstInstance = Instance;
					FirstLevel = Level;
				}
				else if (Instance == FirstInstance || FirstLevel.Get() == Level)
					return Finish(false, TEXT("The second visit reused the first streamed level instance"));
				LiveLevel = Level;
				Visit->SetStringField(TEXT("stream_source"), Stream->PackageNameToLoad.ToString());
				Visit->SetStringField(TEXT("stream_instance"), Instance);
				if (!InspectWaterfront(*Level)) return false;
				Move->SetMovementMode(MOVE_Falling);
				Advance(EWaterfrontStage::Ground, TEXT("grounding at the waterfront approach"));
				return true;
			}
			if (!LiveLevel.IsValid() || !Regions->IsRegionVisible(Northeast) || !Pool.IsValid())
				return Finish(false, TEXT("The installed waterfront unloaded during validation"));

			switch (Stage)
			{
			case EWaterfrontStage::Ground:
				if (!Move->IsMovingOnGround()) return true;
				if (Move->GetPhysicsVolume() && Move->GetPhysicsVolume()->bWaterVolume)
					return Finish(false, TEXT("The land approach started inside water"));
				Advance(EWaterfrontStage::Walk, TEXT("walking from land across ramp and deck"));
				return true;
			case EWaterfrontStage::Walk:
				return ObserveWalk();
			case EWaterfrontStage::Camera:
				if (Now < CaptureReady || !Player->PlayerCameraManager) return true;
				if (!Move->IsMovingOnGround() || !DeckAndRamp.Contains(Move->CurrentFloor.HitResult.GetActor())
					|| !CaptureRider.Equals(Rider->GetActorLocation(), 2.))
					return Finish(false, TEXT("The mooring camera moved off its grounded deck station"));
				CurrentImage = MakeShared<FJsonObject>();
				PendingImage = Output / FString::Printf(TEXT("%02d-%s.png"), Visits.Num() + 1,
					CameraIndex == 0 ? TEXT("port") : TEXT("starboard"));
				CurrentImage->SetStringField(TEXT("file"), FPaths::GetCleanFilename(PendingImage));
				CurrentImage->SetArrayField(TEXT("camera_cm"), Coordinates(Player->PlayerCameraManager->GetCameraLocation()));
				CurrentImage->SetArrayField(TEXT("rider_cm"), Coordinates(Rider->GetActorLocation()));
				CurrentImage->SetNumberField(TEXT("camera_yaw"), Player->PlayerCameraManager->GetCameraRotation().Yaw);
				CurrentImage->SetNumberField(TEXT("camera_pitch"), Player->PlayerCameraManager->GetCameraRotation().Pitch);
				FScreenshotRequest::RequestScreenshot(PendingImage, false, false, false, FIntRect(), true);
				Advance(EWaterfrontStage::Screenshot, TEXT("waiting for mooring PNG"));
				return true;
			case EWaterfrontStage::Screenshot:
				if (IFileManager::Get().FileSize(*PendingImage) <= 0) return true;
				if (!Move->IsMovingOnGround() || !CaptureRider.Equals(Rider->GetActorLocation(), 2.))
					return Finish(false, TEXT("The rider moved during the mooring capture"));
				Images.Add(MakeShared<FJsonValueObject>(CurrentImage.ToSharedRef()));
				if (++CameraIndex == 2) return StartSwim();
				SetCamera();
				return true;
			case EWaterfrontStage::SwimStage:
				Move->StopMovementImmediately();
				Rider->ConsumeMovementInputVector();
				if (++SettleFrames < 2) return true;
				if (!Rider->GetActorLocation().Equals(SwimPoints[SwimIndex], 15.))
					return Finish(false, TEXT("Nearshore staging drifted before activating movement"));
				Move->SetMovementMode(MOVE_Falling);
				Advance(EWaterfrontStage::Swim, TEXT("observing native nearshore swim"));
				return true;
			case EWaterfrontStage::Swim:
				if (!Move->IsSwimming() || Move->GetPhysicsVolume() != Pool.Get())
				{
					SwimFrames.Reset();
					return true;
				}
				SwimFrames.Add(MakeShared<FJsonValueArray>(Coordinates(Rider->GetActorLocation())));
				if (SwimFrames.Num() < 5) return true;
				{
					const auto Probe = MakeShared<FJsonObject>();
					Probe->SetArrayField(TEXT("requested_cm"), Coordinates(SwimPoints[SwimIndex]));
					Probe->SetArrayField(TEXT("consecutive_native_samples_cm"), SwimFrames);
					Probe->SetStringField(TEXT("volume"), Pool->GetPathName());
					Swims.Add(MakeShared<FJsonValueObject>(Probe));
				}
				return ++SwimIndex == UE_ARRAY_COUNT(SwimPoints) ? FinishVisit() : StartSwim();
			default:
				return Finish(false, TEXT("Unexpected Fjordstead fixture stage"));
			}
		}
	};

	void RunFjordstead(const TArray<FString>& Args, UWorld* World)
	{
		FString Root, UserDir;
		const TCHAR* Command = FCommandLine::Get();
		if (!FPlatformProperties::RequiresCookedData() || Args.Num() != 1
			|| (Args[0] != TEXT("Day") && Args[0] != TEXT("Night")) || FParse::Param(Command, TEXT("nullrhi"))
			|| !FParse::Value(Command, TEXT("ScalebornFixtureRoot="), Root)
			|| !FParse::Value(Command, TEXT("UserDir="), UserDir))
			return;

		const auto IsDriveAbsolute = [](const FString& Path)
		{
			return Path.Len() >= 3 && FChar::IsAlpha(Path[0]) && Path[1] == TEXT(':')
				&& (Path[2] == TEXT('/') || Path[2] == TEXT('\\'));
		};
		if (!IsDriveAbsolute(Root) || !IsDriveAbsolute(UserDir)) return;
		Root = FPaths::ConvertRelativePathToFull(Root);
		UserDir = FPaths::ConvertRelativePathToFull(UserDir);
		FString Saved = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
		FPaths::NormalizeDirectoryName(Root);
		FPaths::NormalizeDirectoryName(UserDir);
		FPaths::NormalizeDirectoryName(Saved);
		FString Token = FPaths::GetCleanFilename(Root);
		if (!FPaths::IsSamePath(FPaths::GetPath(Root), TEXT("F:/ScalebornWork/Temp"))
			|| !Token.RemoveFromStart(TEXT("ScalebornPackagedFjordstead-")) || Token.Len() != 8
			|| !FPaths::IsSamePath(Root, UserDir) || !FPaths::IsSamePath(Saved, Root / TEXT("Saved")))
			return;
		for (TCHAR Character : Token)
			if (!FChar::IsHexDigit(Character)) return;
		static bool bStarted = false;
		const FString Output = Saved / TEXT("FjordsteadWaterfront");
		auto& Files = IFileManager::Get();
		if (bStarted || Files.DirectoryExists(*Output) || !Files.MakeDirectory(*Output, true)) return;
		bStarted = true;

		const auto Replay = MakeShared<FFjordsteadReplay>();
		Replay->Output = Output;
		Replay->bNight = Args[0] == TEXT("Night");
		Replay->Report->SetStringField(TEXT("mode"), Args[0]);
		if (World && World->WorldType == EWorldType::Game) Replay->World = World;
		Replay->Advance(EWaterfrontStage::Startup, TEXT("waiting for the installed game world"));
		FTSTicker::GetCoreTicker().AddTicker(TEXT("ScalebornPackagedFjordstead"), 0.f, [Replay](float) { return Replay->Tick(); });
	}

	FAutoConsoleCommandWithWorldAndArgs FjordsteadCommand(TEXT("scaleborn.TestPackagedFjordstead"),
		TEXT("Verify the installed Fjordstead waterfront twice with an isolated rendered Day or Night profile."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunFjordstead));
}
#endif
