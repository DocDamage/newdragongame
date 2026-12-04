#include "CoreMinimal.h"

#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Level.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProperties.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "ScalebornExpedition.h"
#include "ScalebornFabRegions.h"
#include "ScalebornGroundSurface.h"
#include "ScalebornPlayerController.h"
#include "ScalebornSandSlide.h"
#include "ScalebornSnow.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/UnrealType.h"

namespace
{
	const FName Southwest(TEXT("SouthwestIsland"));
	const TCHAR* VillageLevels = TEXT("/Game/NativeAmericanVillage/Levels/");
	const FVector StartOffset(-10233., 114896., 557.755515);
	const FVector EndOffset(-11233., 116396., 503.119493);
	constexpr int32 VillageLevelCount = 5;
	const FVector MineStart(-179135.68, -384985.38, 18522.77);
	const FVector MineWaypoints[] = {FVector(-176459.10, -385360.64, 18043.74),
		FVector(-175679.31, -384810.68, 17956.70), FVector(-174465.64, -385184.72, 17956.70),
		FVector(-174368.11, -385738.89, 17956.70), FVector(-174874.60, -385582.79, 17956.70)};

	TArray<TSharedPtr<FJsonValue>> Coordinates(const FVector& Point)
	{
		return {MakeShared<FJsonValueNumber>(Point.X), MakeShared<FJsonValueNumber>(Point.Y),
			MakeShared<FJsonValueNumber>(Point.Z)};
	}

	enum class EBoundaryStage { Startup, Load, Settle, Walk, CaptureWait, Unload,
		MineWait, MineGround, MineWalk, MineFrame, SnowSurvey, SnowGround, SnowRun, SnowStop };
	enum class EWhiteveinExtra { None, Mine, SnowSlide };

	struct FWhiteveinBoundaryProbe
	{
		FString Output;
		bool bReStream = false;
		bool bCapture = false;
		EBoundaryStage Stage = EBoundaryStage::Startup;
		double StageStarted = FPlatformTime::Seconds();
		double LastSampleTime = -1.;
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<ACharacter> Rider;
		TWeakObjectPtr<AScalebornFabRegions> Regions;
		TWeakObjectPtr<UPrimitiveComponent> Terrain;
		TArray<TWeakObjectPtr<ULevelStreamingDynamic>> FirstGeneration;
		TSharedRef<FJsonObject> Report = MakeShared<FJsonObject>();
		TSharedRef<FJsonObject> Crossing = MakeShared<FJsonObject>();
		TArray<TSharedPtr<FJsonValue>> Crossings;
		TArray<TSharedPtr<FJsonValue>> Samples;
		TArray<FString> Screenshots;
		FVector Start;
		FVector Destination;
		int32 SettledFrames = 0;
		bool bBare = false;
		bool bCovered = false;
		bool bTransitionCaptured = false;
		EWhiteveinExtra Extra = EWhiteveinExtra::None;
		TWeakObjectPtr<UStaticMeshComponent> Mine;
		TWeakObjectPtr<UPrimitiveComponent> MineTread;
		int32 MineLeg = 0;
		TWeakObjectPtr<AScalebornPlayerController> SnowPlayer;
		TWeakObjectPtr<UScalebornSandSlideComponent> Slide;
		TWeakObjectPtr<UScalebornSnowTracksComponent> Tracks;
		int32 SlopeGridIndex = 0;
		int32 SlopeGrid = 0;
		double SlopeScore = TNumericLimits<double>::Max();
		FVector SlopeStart = FVector::ZeroVector;
		FVector SlopeDirection = FVector::ZeroVector;
		FVector SlideFirstPosition = FVector::ZeroVector;
		double SlideRunStart = 0.;
		double SlideSequenceStart = -1.;
		double BestSlideSequence = 0.;
		double PeakSlideSpeed = 0.;
		float NormalWalkableAngle = 0.f;
		int32 PreviousTrackCount = 0;
		int32 TrackIncreaseDuringSlide = 0;
		bool bSnowForward = false;

		void SetSnowForward(bool bHeld)
		{
			if (bSnowForward == bHeld) return;
			if (SnowPlayer.IsValid()) SnowPlayer->SimulateKey(TEXT("W"), bHeld);
			bSnowForward = bHeld;
		}

		void Advance(EBoundaryStage Next, const TCHAR* Name)
		{
			Stage = Next;
			StageStarted = FPlatformTime::Seconds();
			SettledFrames = 0;
			Report->SetStringField(TEXT("stage"), Name);
			UE_LOG(LogTemp, Display, TEXT("SCALEBORN_PACKAGED_WHITEVEIN stage %s"), Name);
		}

		bool Finish(bool bPassed, const TCHAR* Message)
		{
			if (bSnowForward && SnowPlayer.IsValid()) SnowPlayer->SimulateKey(TEXT("W"), false);
			if (Extra == EWhiteveinExtra::SnowSlide) SetSnowForward(false);
			Crossing->SetArrayField(TEXT("samples"), Samples);
			Report->SetArrayField(TEXT("crossings"), Crossings);
			if (!bPassed && (Crossings.IsEmpty() || Crossings.Last()->AsObject().Get() != &Crossing.Get()))
				Report->SetObjectField(TEXT("incomplete_crossing"), Crossing);
			Report->SetBoolField(TEXT("passed"), bPassed);
			Report->SetBoolField(TEXT("cooked"), FPlatformProperties::RequiresCookedData());
			Report->SetStringField(TEXT("message"), Message);
			FString Json;
			const auto Writer = TJsonWriterFactory<>::Create(&Json);
			bPassed &= FJsonSerializer::Serialize(Report, Writer)
				&& FFileHelper::SaveStringToFile(Json, *(Output / TEXT("boundary.json")));
			UE_LOG(LogTemp, Display, TEXT("SCALEBORN_PACKAGED_WHITEVEIN %s %s"),
				bPassed ? TEXT("PASS") : TEXT("FAIL"), Message);
			FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
			return false;
		}


		bool StageRider(FName Region)
		{
			UCharacterMovementComponent* Move = Rider->GetCharacterMovement();
			Move->StopMovementImmediately();
			Move->SetMovementMode(MOVE_None);
			FVector Staging = AScalebornFabRegions::GetRegionCenter(Region);
			Staging.Z = 60000.;
			return Rider->SetActorLocation(Staging, false, nullptr, ETeleportType::TeleportPhysics);
		}

		bool SurveyAndDrop(APlayerController& Player)
		{
			const FVector Center = AScalebornFabRegions::GetRegionCenter(Southwest);
			const FVector StartHint = Center + StartOffset;
			const FVector EndHint = Center + EndOffset;
			const int32 Steps = FMath::CeilToInt(FVector::Dist(StartHint, EndHint) / 65.);
			FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornWhiteveinBoundarySurvey), true, Rider.Get());
			FVector Previous = StartHint;
			TArray<TSharedPtr<FJsonValue>> Survey;
			for (int32 Step = 0; Step <= Steps; ++Step)
			{
				FVector Point = FMath::Lerp(StartHint, EndHint, double(Step) / Steps);
				Point.Z = Previous.Z;
				const FVector Sweep(0, 0, 165.);
				FHitResult Hit;
				if (!World->LineTraceSingleByObjectType(Hit, Point + Sweep, Point - Sweep,
						FCollisionObjectQueryParams(ECC_WorldStatic), Query)
					|| Hit.ImpactNormal.Z < .77 || Hit.ImpactPoint.Z < 85.
					|| FMath::Abs(Hit.ImpactPoint.Z - Previous.Z) > (Step == 0 ? 25. : .72 * 65.))
					return Finish(false, TEXT("Measured cove line lost a walkable surveyed floor"));
				const auto* Part = Cast<UStaticMeshComponent>(Hit.GetComponent());
				const AActor* Owner = Hit.GetActor();
				if (!Part || !Part->GetStaticMesh() || Part->GetStaticMesh()->GetFName() != TEXT("SM_SouthwestIsland")
					|| !Owner || Owner->GetLevel() != World->PersistentLevel
					|| !Owner->ActorHasTag(Southwest) || !Owner->ActorHasTag(TEXT("ScalebornReferenceTerrain")))
					return Finish(false, TEXT("Survey does not hit the persistent Southwest reference terrain"));
				if (!Terrain.IsValid() && Step == 0 && Crossings.IsEmpty())
				{
					Terrain = Hit.GetComponent();
					Report->SetStringField(TEXT("terrain_mesh"), Part->GetStaticMesh()->GetPathName());
					Report->SetStringField(TEXT("terrain_component"), Part->GetPathName());
					Report->SetStringField(TEXT("terrain_level"), Owner->GetLevel()->GetPathName());
				}
				if (Hit.GetComponent() != Terrain.Get())
					return Finish(false, TEXT("Persistent terrain component changed within or across traversals"));
				Previous = Hit.ImpactPoint;
				Survey.Add(MakeShared<FJsonValueArray>(Coordinates(Previous)));
				if (Step == 0) Start = Previous;
			}
			Destination = Previous;
			Crossing->SetArrayField(TEXT("survey_cm"), Survey);
			if (FMath::Abs(Destination.Z - EndHint.Z) > 25.
				|| UScalebornSnowLibrary::GetSnowAmount(World.Get(), Start) > .15f
				|| UScalebornSnowLibrary::GetSnowAmount(World.Get(), Destination) < .6f)
				return Finish(false, TEXT("Survey endpoints no longer bracket the known snow boundary"));

			const FVector Drop = Start + FVector(0, 0, Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.);
			if (!Rider->SetActorLocation(Drop, false, nullptr, ETeleportType::TeleportPhysics))
				return Finish(false, TEXT("Could not place rider at the surveyed start"));
			Rider->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
			Player.SetControlRotation(FRotator(-14., (Destination - Start).Rotation().Yaw, 0.));
			Advance(EBoundaryStage::Settle, TEXT("grounding at surveyed start"));
			return true;
		}

		void Capture(const TCHAR* Label)
		{
			if (!bCapture) return;
			const FString Filename = Output / FString::Printf(TEXT("%02d-%s.png"), Crossings.Num() + 1, Label);
			Screenshots.Add(Filename);
			FScreenshotRequest::RequestScreenshot(Filename, false, false, false, FIntRect(), true);
		}

		bool IsSouthwestFloor(const UPrimitiveComponent* Part) const
		{
			const auto* Mesh = Cast<UStaticMeshComponent>(Part);
			const AActor* Owner = Mesh ? Mesh->GetOwner() : nullptr;
			return Mesh && Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetFName() == TEXT("SM_SouthwestIsland")
				&& Owner && Owner->GetLevel() == World->PersistentLevel && Owner->ActorHasTag(Southwest)
				&& Owner->ActorHasTag(TEXT("ScalebornReferenceTerrain"));
		}

		void RecordCamera(const TCHAR* Label, const APlayerController& Player)
		{
			if (!Player.PlayerCameraManager) return;
			const auto& Camera = *Player.PlayerCameraManager;
			const auto Row = MakeShared<FJsonObject>();
			Row->SetArrayField(TEXT("eye_cm"), Coordinates(Camera.GetCameraLocation()));
			Row->SetArrayField(TEXT("rider_cm"), Coordinates(Rider->GetActorLocation()));
			Row->SetStringField(TEXT("rotation"), Camera.GetCameraRotation().ToString());
			Row->SetNumberField(TEXT("fov_degrees"), Camera.GetFOVAngle());
			Crossing->SetObjectField(Label, Row);
		}

		void RecordSlideCameraClearance(const APlayerController& Player)
		{
			if (!Player.PlayerCameraManager || !World.IsValid() || !Terrain.IsValid()) return;
			const auto& Camera = *Player.PlayerCameraManager;
			const FVector Eye = Camera.GetCameraLocation();
			const FQuat CamQuat = Camera.GetCameraRotation().Quaternion();
			const FVector Forward = CamQuat.GetForwardVector();
			const FVector Right = CamQuat.GetRightVector();
			const FVector Up = CamQuat.GetUpVector();
			const double FovDeg = Camera.GetFOVAngle();
			double Aspect = 16.0 / 9.0;
			if (GEngine && GEngine->GameViewport)
			{
				FVector2D ViewportSize;
				GEngine->GameViewport->GetViewportSize(ViewportSize);
				if (ViewportSize.X > 1.0 && ViewportSize.Y > 1.0) Aspect = ViewportSize.X / ViewportSize.Y;
			}
			const double NearDist = Camera.GetCameraCacheView().GetFinalPerspectiveNearClipPlane();
			const double HalfHorizTan = FMath::Tan(FMath::DegreesToRadians(FovDeg * 0.5));
			const double HalfVertTan = HalfHorizTan / Aspect;

			struct FSampleSpec
			{
				const TCHAR* Label;
				FVector Point;
			};
			const FSampleSpec Specs[] = {
				{TEXT("eye"), Eye},
				{TEXT("near_bottom_center"), Eye + Forward * NearDist - Up * (NearDist * HalfVertTan)},
				{TEXT("near_bottom_left"), Eye + Forward * NearDist - Up * (NearDist * HalfVertTan) - Right * (NearDist * HalfHorizTan)},
				{TEXT("near_bottom_right"), Eye + Forward * NearDist - Up * (NearDist * HalfVertTan) + Right * (NearDist * HalfHorizTan)},
				{TEXT("fg_50cm_bottom_center"), Eye + Forward * 50.0 - Up * (50.0 * HalfVertTan)},
				{TEXT("fg_100cm_bottom_center"), Eye + Forward * 100.0 - Up * (100.0 * HalfVertTan)},
			};

			FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornWhiteveinSlideCameraClearance), true, Rider.Get());
			Query.bReturnPhysicalMaterial = true;
			const FCollisionObjectQueryParams StaticObjects(ECC_WorldStatic);
			constexpr double VerticalHalfSpan = 600.0;

			const auto Summary = MakeShared<FJsonObject>();
			Summary->SetStringField(TEXT("surveyed_terrain"), GetPathNameSafe(Terrain.Get()));
			Summary->SetNumberField(TEXT("near_plane_cm"), NearDist);
			Summary->SetNumberField(TEXT("aspect_ratio"), Aspect);

			TArray<TSharedPtr<FJsonValue>> ProbeRows;
			bool bHasMinClearance = false;
			double MinClearance = 0.0;
			bool bAnyBelowTerrain = false;

			for (const FSampleSpec& Spec : Specs)
			{
				const FVector StartTrace = Spec.Point + FVector(0.0, 0.0, VerticalHalfSpan);
				const FVector EndTrace = Spec.Point - FVector(0.0, 0.0, VerticalHalfSpan);
				TArray<FHitResult> Hits;
				World->LineTraceMultiByObjectType(Hits, StartTrace, EndTrace, StaticObjects, Query);

				const auto Row = MakeShared<FJsonObject>();
				Row->SetStringField(TEXT("label"), Spec.Label);
				Row->SetArrayField(TEXT("point_cm"), Coordinates(Spec.Point));
				Row->SetNumberField(TEXT("hit_count"), Hits.Num());

				if (Hits.IsEmpty())
				{
					Row->SetStringField(TEXT("world_first_hit_status"), TEXT("missing_hit"));
					Row->SetBoolField(TEXT("matches_surveyed_terrain"), false);
				}
				else
				{
					const FHitResult& Primary = Hits[0];
					const UPrimitiveComponent* HitComp = Primary.GetComponent();
					const TCHAR* Status = Primary.bStartPenetrating ? TEXT("ambiguous_start_penetrating")
						: (Hits.Num() > 1 ? TEXT("ambiguous_multiple_hits") : TEXT("ok"));

					Row->SetStringField(TEXT("world_first_hit_status"), Status);
					Row->SetBoolField(TEXT("matches_surveyed_terrain"), HitComp == Terrain.Get());
					Row->SetStringField(TEXT("world_first_hit_component"), GetPathNameSafe(HitComp));
					Row->SetStringField(TEXT("world_first_hit_physical_material"), GetPathNameSafe(Primary.PhysMaterial.Get()));
				}

				FHitResult TerrainHit;
				if (!Terrain->LineTraceComponent(TerrainHit, StartTrace, EndTrace, Query))
				{
					Row->SetStringField(TEXT("surveyed_terrain_status"), TEXT("missing_hit"));
				}
				else if (TerrainHit.bStartPenetrating)
				{
					Row->SetStringField(TEXT("surveyed_terrain_status"), TEXT("ambiguous_start_penetrating"));
				}
				else
				{
					const double Clearance = Spec.Point.Z - TerrainHit.ImpactPoint.Z;
					Row->SetStringField(TEXT("surveyed_terrain_status"), TEXT("ok"));
					Row->SetStringField(TEXT("surveyed_terrain_physical_material"), GetPathNameSafe(TerrainHit.PhysMaterial.Get()));
					Row->SetNumberField(TEXT("surveyed_terrain_z_cm"), TerrainHit.ImpactPoint.Z);
					Row->SetNumberField(TEXT("surveyed_terrain_clearance_cm"), Clearance);
					Row->SetNumberField(TEXT("surveyed_terrain_normal_z"), TerrainHit.ImpactNormal.Z);
					MinClearance = bHasMinClearance ? FMath::Min(MinClearance, Clearance) : Clearance;
					bHasMinClearance = true;
					bAnyBelowTerrain |= Clearance < 0.0;
				}
				ProbeRows.Add(MakeShared<FJsonValueObject>(Row));
			}

			if (bHasMinClearance) Summary->SetNumberField(TEXT("min_clearance_cm"), MinClearance);
			Summary->SetBoolField(TEXT("any_below_terrain"), bAnyBelowTerrain);
			Summary->SetArrayField(TEXT("samples"), ProbeRows);
			Crossing->SetObjectField(TEXT("slide_camera_clearance"), Summary);
		}

		bool BeginMine(APlayerController& Player)
		{
			const auto* Streams = Regions->FindTrackedRegionStreams(Southwest);
			if (!Streams) return true;
			AActor* Site = nullptr;
			int32 MatchingOpenings = 0;
			TArray<TSharedPtr<FJsonValue>> Candidates;
			for (TActorIterator<AActor> It(World.Get()); It; ++It)
			{
				if (!It->ActorHasTag(TEXT("Whitevein"))) continue;
				const bool bOwnedByVillage = Streams->ContainsByPredicate([&It](const auto& Stream)
				{
					return Stream.IsValid() && Stream->GetLoadedLevel() == It->GetLevel();
				});
				TInlineComponentArray<UStaticMeshComponent*> Parts(*It);
				for (UStaticMeshComponent* Part : Parts)
				{
					if (!Part->GetStaticMesh() || Part->GetStaticMesh()->GetFName() != TEXT("SM_Mine_Construction_Site")) continue;
					const FVector Opening = Part->GetComponentTransform().TransformPosition(FVector(-285., 78., 0.));
					const auto Candidate = MakeShared<FJsonObject>();
					Candidate->SetStringField(TEXT("component"), Part->GetPathName());
					Candidate->SetArrayField(TEXT("opening_cm"), Coordinates(Opening));
					const bool bPawnFloor = Part->IsQueryCollisionEnabled() && Part->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block;
					Candidate->SetBoolField(TEXT("tracked_region"), bOwnedByVillage);
					Candidate->SetBoolField(TEXT("pawn_floor_collision"), bPawnFloor);
					Candidates.Add(MakeShared<FJsonValueObject>(Candidate));
					// The snow layer shares the mesh and transform. Only the constructed floor blocks the rider.
					if (!bOwnedByVillage || !bPawnFloor || !Opening.Equals(MineWaypoints[UE_ARRAY_COUNT(MineWaypoints) - 1], 25.)) continue;
					++MatchingOpenings;
					Site = *It;
					Mine = Part;
					Destination = Opening;
				}
			}
			Crossing->SetArrayField(TEXT("mine_candidates"), Candidates);
			if (MatchingOpenings > 1)
				return Finish(false, TEXT("More than one mine matched the surveyed Whitevein opening"));
			if (!Site) return true;
			TInlineComponentArray<UStaticMeshComponent*> Parts(Site);
			for (UStaticMeshComponent* Part : Parts)
				if (Part->ComponentHasTag(TEXT("ScalebornArchitectureApproach")))
				{
					if (MineTread.IsValid()) return Finish(false, TEXT("Expected one constructed approach tread"));
					MineTread = Part;
				}
			if (!MineTread.IsValid()) return Finish(false, TEXT("Expected the authored mine approach tread"));

			FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornWhiteveinMine), false, Rider.Get());
			Query.AddIgnoredActor(Site);
			FHitResult Floor;
			const FVector Sweep(0., 0., 1100.);
			if (!World->LineTraceSingleByObjectType(Floor, MineStart + Sweep, MineStart - Sweep,
					FCollisionObjectQueryParams(ECC_WorldStatic), Query)
				|| !IsSouthwestFloor(Floor.GetComponent()) || Floor.ImpactNormal.Z < .72)
				return Finish(false, TEXT("Mine plaza start did not hit walkable Southwest terrain"));
			Terrain = Floor.GetComponent();
			Crossing->SetStringField(TEXT("mine"), Mine->GetPathName());
			Crossing->SetStringField(TEXT("mine_asset"), Mine->GetStaticMesh()->GetPathName());
			Crossing->SetStringField(TEXT("approach_tread"), MineTread->GetPathName());
			Crossing->SetStringField(TEXT("terrain_component"), Terrain->GetPathName());
			Crossing->SetArrayField(TEXT("target_cm"), Coordinates(Destination));
			const FVector Drop = Floor.ImpactPoint + FVector(0., 0., Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.);
			if (!Rider->SetActorLocation(Drop, false, nullptr, ETeleportType::TeleportPhysics))
				return Finish(false, TEXT("Could not place rider at the surveyed mine plaza"));
			Rider->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
			Player.SetControlRotation(FRotator(-8., (MineWaypoints[0] - Drop).Rotation().Yaw, 0.));
			Advance(EBoundaryStage::MineGround, TEXT("grounding at the Whitevein plaza"));
			return true;
		}

		void SurveyMineBuildings(const TCHAR* Label, const APlayerController& Player)
		{
			if (!World.IsValid() || !Rider.IsValid() || !Terrain.IsValid()) return;
			const FVector Anchor = Rider->GetActorLocation();
			const APlayerCameraManager* Camera = Player.PlayerCameraManager;
			const FVector Eye = Camera ? Camera->GetCameraLocation() : Anchor;
			const FRotator View = Camera ? Camera->GetCameraRotation() : Player.GetControlRotation();
			const double HalfFov = Camera ? Camera->GetFOVAngle() * 0.5 : 45.0;
			constexpr double MaxSurveyDistanceCm = 7500.0;
			constexpr double TerrainTraceHalfSpan = 1200.0;
			FCollisionQueryParams TerrainQuery(SCENE_QUERY_STAT(ScalebornWhiteveinMineBuildingSurvey), true, Rider.Get());
			TerrainQuery.bReturnPhysicalMaterial = true;

			TArray<TSharedPtr<FJsonValue>> Items;
			int32 FilteredBackdropOrTiny = 0;
			int32 FilteredNonBuilding = 0;

			for (TActorIterator<AActor> It(World.Get()); It; ++It)
			{
				const AActor* Actor = *It;
				if (!Actor || Actor == Rider.Get() || Actor == Terrain->GetOwner() || Actor->IsHidden()
					|| Actor->GetClass()->GetName().Contains(TEXT("Water")))
					continue;

				const bool bExpeditionActor = Actor->IsA<AScalebornExpeditionSite>()
					|| Actor->ActorHasTag(TEXT("Whitevein"))
					|| Actor->ActorHasTag(TEXT("ScalebornExpedition"))
					|| Actor->ActorHasTag(TEXT("ScalebornArchiveArchitecture"));

				TInlineComponentArray<UStaticMeshComponent*> Parts(Actor);
				for (const UStaticMeshComponent* Comp : Parts)
				{
					if (!Comp || !Comp->IsVisible() || Comp == Terrain.Get() || !Comp->GetStaticMesh()
						|| Comp->ComponentHasTag(TEXT("ScalebornSnowLayer"))) continue;
					const double Dist2D = FVector::Dist2D(Anchor, Comp->Bounds.Origin);
					if (Dist2D > MaxSurveyDistanceCm) continue;

					const FVector Extent = Comp->Bounds.BoxExtent;
					const double MaxExtent = FMath::Max3(Extent.X, Extent.Y, Extent.Z);
					if (Extent.X > 3500.0 || Extent.Y > 3500.0 || MaxExtent < 18.0)
					{
						++FilteredBackdropOrTiny;
						continue;
					}

					const FString MeshName = Comp->GetStaticMesh()->GetName();
					const bool bTaggedArch = Comp->ComponentHasTag(TEXT("ScalebornArchitectureFooting"))
						|| Comp->ComponentHasTag(TEXT("ScalebornArchitectureApproach"))
						|| Comp->ComponentHasTag(TEXT("ScalebornArchitectureRamp"));
					const bool bLooksRelevant = bExpeditionActor || bTaggedArch
						|| MeshName.Contains(TEXT("House")) || MeshName.Contains(TEXT("Cottage"))
						|| MeshName.Contains(TEXT("Building")) || MeshName.Contains(TEXT("Mine"))
						|| MeshName.Contains(TEXT("Forge")) || MeshName.Contains(TEXT("Tavern"))
						|| MeshName.Contains(TEXT("Tower")) || MeshName.Contains(TEXT("Longhouse"))
						|| MeshName.Contains(TEXT("Cabin")) || MeshName.Contains(TEXT("Shack"))
						|| MeshName.Contains(TEXT("Hut")) || MeshName.Contains(TEXT("Tent"))
						|| MeshName.Contains(TEXT("Tipi")) || MeshName.Contains(TEXT("Barrel"))
						|| MeshName.Contains(TEXT("Crate")) || MeshName.Contains(TEXT("Cart"))
						|| MeshName.Contains(TEXT("Well")) || MeshName.Contains(TEXT("Gate"))
						|| MeshName.Contains(TEXT("Cube"));
					if (!bLooksRelevant)
					{
						++FilteredNonBuilding;
						continue;
					}

					const FTransform& Xform = Comp->GetComponentTransform();
					const FBox LocalBox = Comp->GetStaticMesh()->GetBoundingBox();
					const FVector LocalCenter = LocalBox.GetCenter();
					const FVector LocalHalf = LocalBox.GetExtent();
					const double BaseZ = LocalBox.Min.Z;

					struct FFootSample
					{
						const TCHAR* Name;
						FVector LocalPoint;
						bool bInset;
					};
					const FFootSample Footprint[] = {
						{TEXT("base_center"), FVector(LocalCenter.X, LocalCenter.Y, BaseZ), true},
						{TEXT("inset_nw"), FVector(LocalCenter.X - LocalHalf.X * 0.7, LocalCenter.Y + LocalHalf.Y * 0.7, BaseZ), true},
						{TEXT("inset_ne"), FVector(LocalCenter.X + LocalHalf.X * 0.7, LocalCenter.Y + LocalHalf.Y * 0.7, BaseZ), true},
						{TEXT("inset_sw"), FVector(LocalCenter.X - LocalHalf.X * 0.7, LocalCenter.Y - LocalHalf.Y * 0.7, BaseZ), true},
						{TEXT("inset_se"), FVector(LocalCenter.X + LocalHalf.X * 0.7, LocalCenter.Y - LocalHalf.Y * 0.7, BaseZ), true},
						{TEXT("edge_front"), FVector(LocalCenter.X + LocalHalf.X, LocalCenter.Y, BaseZ), false},
						{TEXT("edge_back"), FVector(LocalCenter.X - LocalHalf.X, LocalCenter.Y, BaseZ), false},
						{TEXT("edge_left"), FVector(LocalCenter.X, LocalCenter.Y - LocalHalf.Y, BaseZ), false},
						{TEXT("edge_right"), FVector(LocalCenter.X, LocalCenter.Y + LocalHalf.Y, BaseZ), false},
						{TEXT("corner_00"), FVector(LocalBox.Min.X, LocalBox.Min.Y, BaseZ), false},
						{TEXT("corner_01"), FVector(LocalBox.Min.X, LocalBox.Max.Y, BaseZ), false},
						{TEXT("corner_10"), FVector(LocalBox.Max.X, LocalBox.Min.Y, BaseZ), false},
						{TEXT("corner_11"), FVector(LocalBox.Max.X, LocalBox.Max.Y, BaseZ), false},
					};

					TArray<TSharedPtr<FJsonValue>> SampleRows;
					bool bHasHit = false;
					bool bHasInsetHit = false;
					double MinClearance = 0.0, MaxClearance = 0.0;
					double InsetMinClearance = 0.0, InsetMaxClearance = 0.0;
					double MinTerrainZ = 0.0, MaxTerrainZ = 0.0;
					int32 MissingOrAmbiguous = 0;

					for (const FFootSample& Pt : Footprint)
					{
						const FVector WorldPt = Xform.TransformPosition(Pt.LocalPoint);
						FHitResult Hit;
						const bool bHit = Terrain->LineTraceComponent(
							Hit,
							WorldPt + FVector(0.0, 0.0, TerrainTraceHalfSpan),
							WorldPt - FVector(0.0, 0.0, TerrainTraceHalfSpan),
							TerrainQuery);
						const auto S = MakeShared<FJsonObject>();
						S->SetStringField(TEXT("sample"), Pt.Name);
						S->SetBoolField(TEXT("inset"), Pt.bInset);
						S->SetArrayField(TEXT("world_cm"), Coordinates(WorldPt));
						if (!bHit || Hit.bStartPenetrating)
						{
							++MissingOrAmbiguous;
							S->SetStringField(TEXT("status"), !bHit ? TEXT("missing_hit") : TEXT("start_penetrating"));
						}
						else
						{
							const double Clearance = WorldPt.Z - Hit.ImpactPoint.Z;
							S->SetStringField(TEXT("status"), TEXT("ok"));
							S->SetNumberField(TEXT("terrain_z_cm"), Hit.ImpactPoint.Z);
							S->SetNumberField(TEXT("clearance_cm"), Clearance);
							S->SetNumberField(TEXT("normal_z"), Hit.ImpactNormal.Z);
							S->SetStringField(TEXT("physical_material"), GetPathNameSafe(Hit.PhysMaterial.Get()));
							MinClearance = bHasHit ? FMath::Min(MinClearance, Clearance) : Clearance;
							MaxClearance = bHasHit ? FMath::Max(MaxClearance, Clearance) : Clearance;
							MinTerrainZ = bHasHit ? FMath::Min(MinTerrainZ, Hit.ImpactPoint.Z) : Hit.ImpactPoint.Z;
							MaxTerrainZ = bHasHit ? FMath::Max(MaxTerrainZ, Hit.ImpactPoint.Z) : Hit.ImpactPoint.Z;
							bHasHit = true;
							if (Pt.bInset)
							{
								InsetMinClearance = bHasInsetHit ? FMath::Min(InsetMinClearance, Clearance) : Clearance;
								InsetMaxClearance = bHasInsetHit ? FMath::Max(InsetMaxClearance, Clearance) : Clearance;
								bHasInsetHit = true;
							}
						}
						SampleRows.Add(MakeShared<FJsonValueObject>(S));
					}

					const TCHAR* Ownership = Actor->IsA<AScalebornExpeditionSite>()
						? (bTaggedArch ? TEXT("ScalebornExpeditionSite_FootingOrApproach") : TEXT("ScalebornExpeditionSite"))
						: (Actor->GetLevel() != World->PersistentLevel ? TEXT("StreamedSublevel") : TEXT("PersistentLevel"));

					const auto Entry = MakeShared<FJsonObject>();
					Entry->SetStringField(TEXT("actor"), Actor->GetPathName());
					Entry->SetStringField(TEXT("actor_class"), Actor->GetClass()->GetName());
					Entry->SetStringField(TEXT("component"), Comp->GetPathName());
					Entry->SetStringField(TEXT("mesh"), Comp->GetStaticMesh()->GetPathName());
					Entry->SetStringField(TEXT("level"), Actor->GetLevel() ? Actor->GetLevel()->GetPathName() : FString());
					Entry->SetStringField(TEXT("ownership"), Ownership);
					Entry->SetNumberField(TEXT("distance_2d_cm"), Dist2D);
					const FVector CameraSpace = View.UnrotateVector(Comp->Bounds.Origin - Eye);
					const double HalfViewWidth = FMath::Max(CameraSpace.X, 0.0) * FMath::Tan(FMath::DegreesToRadians(HalfFov));
					Entry->SetBoolField(TEXT("near_camera_horizontal_view"),
						CameraSpace.X > -Comp->Bounds.SphereRadius
						&& FMath::Abs(CameraSpace.Y) <= HalfViewWidth + Comp->Bounds.SphereRadius);
					Entry->SetBoolField(TEXT("blocks_pawn"),
						Comp->IsQueryCollisionEnabled() && Comp->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block);
					Entry->SetArrayField(TEXT("location_cm"), Coordinates(Xform.GetLocation()));
					Entry->SetStringField(TEXT("rotation"), Xform.Rotator().ToString());
					Entry->SetArrayField(TEXT("scale"), Coordinates(Xform.GetScale3D()));
					Entry->SetNumberField(TEXT("missing_or_ambiguous_hits"), MissingOrAmbiguous);
					Entry->SetStringField(TEXT("bounds_uncertainty"),
						TEXT("oriented_local_aabb_corners_may_overhang_non_rectangular_meshes;use_inset_metrics_for_interior"));
					if (bHasHit)
					{
						Entry->SetNumberField(TEXT("max_burial_cm"), FMath::Max(0.0, -MinClearance));
						Entry->SetNumberField(TEXT("max_exposed_cm"), FMath::Max(0.0, MaxClearance));
						Entry->SetNumberField(TEXT("terrain_relief_cm"), MaxTerrainZ - MinTerrainZ);
					}
					if (bHasInsetHit)
					{
						Entry->SetNumberField(TEXT("inset_max_burial_cm"), FMath::Max(0.0, -InsetMinClearance));
						Entry->SetNumberField(TEXT("inset_max_exposed_cm"), FMath::Max(0.0, InsetMaxClearance));
					}
					Entry->SetArrayField(TEXT("footprint_samples"), SampleRows);
					Items.Add(MakeShared<FJsonValueObject>(Entry));
				}
			}

			const auto SurveyObj = MakeShared<FJsonObject>();
			SurveyObj->SetArrayField(TEXT("anchor_cm"), Coordinates(Anchor));
			SurveyObj->SetNumberField(TEXT("radius_cm"), MaxSurveyDistanceCm);
			SurveyObj->SetStringField(TEXT("terrain_component"), Terrain->GetPathName());
			SurveyObj->SetNumberField(TEXT("filtered_backdrop_or_tiny"), FilteredBackdropOrTiny);
			SurveyObj->SetNumberField(TEXT("filtered_non_building"), FilteredNonBuilding);
			SurveyObj->SetArrayField(TEXT("components"), Items);
			Crossing->SetObjectField(Label, SurveyObj);
		}

		bool TickMine(APlayerController& Player)
		{
			if (Stage == EBoundaryStage::MineWait) return BeginMine(Player);
			if (!Mine.IsValid() || !MineTread.IsValid() || !Terrain.IsValid())
				return Finish(false, TEXT("Live Whitevein mine, tread or terrain was lost"));
			auto* Move = Rider->GetCharacterMovement();
			const FHitResult& Hit = Move->CurrentFloor.HitResult;
			const auto* Part = Hit.GetComponent();
			if (Stage == EBoundaryStage::MineGround)
			{
				if (!Move->IsMovingOnGround()) return true;
				if (Part != Terrain.Get()) return Finish(false, TEXT("Rider grounded on an unexpected plaza support"));
				if (++SettledFrames < 32) return true;
				RecordCamera(TEXT("plaza_camera"), Player);
				SurveyMineBuildings(TEXT("plaza_building_survey"), Player);
				Capture(TEXT("mine-plaza"));
				Advance(EBoundaryStage::MineWalk, TEXT("walking the surveyed mine approach"));
				return true;
			}
			if (Stage == EBoundaryStage::MineFrame)
			{
				if (!Move->IsMovingOnGround() || Part != Mine.Get())
					return Finish(false, TEXT("Mine camera station lost its grounded constructed floor"));
				if (++SettledFrames < 32) return true;
				RecordCamera(TEXT("entrance_camera"), Player);
				SurveyMineBuildings(TEXT("entrance_building_survey"), Player);
				Capture(TEXT("mine-entrance"));
				Advance(EBoundaryStage::CaptureWait, TEXT("finalizing mine evidence"));
				return true;
			}
			const double Now = World->GetTimeSeconds();
			if (Now == LastSampleTime) return true;
			LastSampleTime = Now;
			const FVector At = Rider->GetActorLocation();
			const double Remaining = FVector::Dist2D(At, Destination);
			const auto Row = MakeShared<FJsonObject>();
			Row->SetNumberField(TEXT("world_seconds"), Now);
			Row->SetNumberField(TEXT("frame"), double(GFrameCounter));
			Row->SetNumberField(TEXT("waypoint"), MineLeg);
			Row->SetNumberField(TEXT("remaining_cm"), Remaining);
			Row->SetArrayField(TEXT("rider_cm"), Coordinates(At));
			Row->SetArrayField(TEXT("floor_cm"), Coordinates(Hit.ImpactPoint));
			Row->SetBoolField(TEXT("grounded"), Move->IsMovingOnGround());
			Row->SetStringField(TEXT("floor"), GetPathNameSafe(Part));
			const AActor* Support = Part ? Part->GetOwner() : nullptr;
			const auto* StaticFloor = Cast<UStaticMeshComponent>(Part);
			Row->SetStringField(TEXT("floor_asset"), StaticFloor ? GetPathNameSafe(StaticFloor->GetStaticMesh()) : FString());
			const bool bMineLevel = Support && Support->GetLevel() == Mine->GetOwner()->GetLevel();
			const bool bWhiteveinConstruction = bMineLevel && Support->ActorHasTag(TEXT("Whitevein"));
			bool bLanternrockFooting = false;
			if (bMineLevel && Support->IsA<AScalebornExpeditionSite>()
				&& (Part->ComponentHasTag(TEXT("ScalebornArchitectureFooting"))
					|| Part->ComponentHasTag(TEXT("ScalebornArchitectureApproach"))))
			{
				TInlineComponentArray<UStaticMeshComponent*> ShelterParts(Support);
				bLanternrockFooting = ShelterParts.ContainsByPredicate([](const UStaticMeshComponent* ShelterPart)
				{
					const UStaticMesh* Mesh = ShelterPart->GetStaticMesh();
					return Mesh && Mesh->GetFName() == TEXT("SM_Lanternrock_Mine_Entrance");
				});
			}
			Row->SetBoolField(TEXT("whitevein_construction"), bWhiteveinConstruction);
			Row->SetBoolField(TEXT("lanternrock_footing"), bLanternrockFooting);
			Row->SetStringField(TEXT("floor_material"), GetNameSafe(Hit.PhysMaterial.Get()));
			Samples.Add(MakeShared<FJsonValueObject>(Row));
			if (!Move->IsMovingOnGround() || !Part || !Move->IsWalkable(Hit)
				|| (Part != Terrain.Get() && !bWhiteveinConstruction && !bLanternrockFooting))
				return Finish(false, TEXT("Mine route lost an expected grounded support"));
			constexpr int32 LastLeg = UE_ARRAY_COUNT(MineWaypoints) - 1;
			if (MineLeg < LastLeg && FVector::Dist2D(At, MineWaypoints[MineLeg]) <= 80.) ++MineLeg;
			if (MineLeg == LastLeg && Remaining <= 46.)
			{
				if (Part != Mine.Get()) return Finish(false, TEXT("Rider reached range without standing on the mine floor"));
				Rider->ConsumeMovementInputVector();
				Move->StopMovementImmediately();
				Player.SetControlRotation(FRotator(-8., 166.35112, 0.));
				Advance(EBoundaryStage::MineFrame, TEXT("settling the matched grounded mine entrance camera"));
				return true;
			}
			const FVector Delta = (MineLeg == LastLeg ? Destination : MineWaypoints[MineLeg]) - At;
			Player.SetControlRotation(FRotator(-8., Delta.Rotation().Yaw, 0.));
			Rider->AddMovementInput(Delta.GetSafeNormal2D(), .6f, false);
			return true;
		}

		bool SnowFloorAt(const FVector& Hint, double Extent, float MinimumSnow, FHitResult& Hit) const
		{
			const FVector Lift(0., 0., Extent);
			return ScalebornGroundSurface::Trace(*World.Get(), Hint + Lift, Hint - Lift, Rider.Get(), Hit)
				&& IsSouthwestFloor(Hit.GetComponent()) && Hit.ImpactPoint.Z > 85.
				&& Hit.PhysMaterial.IsValid() && Hit.PhysMaterial->GetFName() == TEXT("PM_SB_Snow")
				&& UScalebornSnowLibrary::GetSnowAmount(World.Get(), Hit.ImpactPoint) >= MinimumSnow;
		}

		bool SurveySnowSlide(APlayerController& Player)
		{
			// Search the mine vicinity first. The broader fallback is still confined to the same island mesh.
			const double Pitch = SlopeGrid == 0 ? 800. : 2200.;
			FVector Origin = SlopeGrid == 0 ? MineStart : AScalebornFabRegions::GetRegionCenter(Southwest);
			Origin.Z = 18000.;
			constexpr int32 Side = 41;
			constexpr int32 Batch = 96;
			const int32 BatchEnd = FMath::Min(SlopeGridIndex + Batch, Side * Side);
			for (; SlopeGridIndex < BatchEnd; ++SlopeGridIndex)
			{
				const FVector Hint = Origin + FVector((SlopeGridIndex / Side - Side / 2) * Pitch,
					(SlopeGridIndex % Side - Side / 2) * Pitch, 0.);
				FHitResult StartHit;
				if (!SnowFloorAt(Hint, 17900., .95f, StartHit)) continue;
				const double Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(StartHit.ImpactNormal.Z, 0., 1.)));
				if (Angle < 20. || Angle > 36. || FMath::Abs(Angle - 28.) >= SlopeScore) continue;
				const FVector Down = StartHit.ImpactNormal.GetSafeNormal2D();
				FHitResult Landing;
				if (!SnowFloorAt(StartHit.ImpactPoint - Down * 150., 260., .90f, Landing)
					|| Landing.GetComponent() != StartHit.GetComponent()) continue;
				FVector Previous = StartHit.ImpactPoint;
				TArray<TSharedPtr<FJsonValue>> Line;
				Line.Add(MakeShared<FJsonValueArray>(Coordinates(Landing.ImpactPoint)));
				Line.Add(MakeShared<FJsonValueArray>(Coordinates(Previous)));
				for (int32 Step = 1; Step <= 5; ++Step)
				{
					const FVector HintStep = FVector(StartHit.ImpactPoint.X, StartHit.ImpactPoint.Y, Previous.Z) + Down * (300. * Step);
					FHitResult Next;
					if (!SnowFloorAt(HintStep, 400., .6f, Next) || Next.GetComponent() != StartHit.GetComponent()
						|| Previous.Z - Next.ImpactPoint.Z < 18. || Previous.Z - Next.ImpactPoint.Z > 255.) break;
					Previous = Next.ImpactPoint;
					Line.Add(MakeShared<FJsonValueArray>(Coordinates(Previous)));
				}
				if (Line.Num() < 6) continue;
				SlopeScore = FMath::Abs(Angle - 28.);
				SlopeDirection = Down;
				SlopeStart = Landing.ImpactPoint;
				Terrain = Landing.GetComponent();
				Crossing->SetNumberField(TEXT("start_slope_degrees"), Angle);
				Crossing->SetArrayField(TEXT("slope_survey_cm"), Line);
			}
			if (SlopeGridIndex < Side * Side) return true;
			if (!Terrain.IsValid())
			{
				if (SlopeGrid != 0) return Finish(false, TEXT("No surveyed snow slide slope on the Southwest reference terrain"));
				++SlopeGrid;
				SlopeGridIndex = 0;
				return true;
			}
			SnowPlayer = Cast<AScalebornPlayerController>(&Player);
			Slide = Rider->FindComponentByClass<UScalebornSandSlideComponent>();
			Tracks = Rider->FindComponentByClass<UScalebornSnowTracksComponent>();
			if (!SnowPlayer.IsValid() || !Slide.IsValid() || !Slide->GetSlideLogic() || !Tracks.IsValid())
				return Finish(false, TEXT("Native rider input, snow tracks or slide components were not installed"));
			Crossing->SetStringField(TEXT("slide_logic"), Slide->GetSlideLogic()->GetClass()->GetPathName());
			Crossing->SetStringField(TEXT("terrain"), Terrain->GetPathName());
			Crossing->SetArrayField(TEXT("downhill"), Coordinates(SlopeDirection));
			const FVector Drop = SlopeStart + FVector(0., 0., Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.);
			const FRotator Facing = SlopeDirection.Rotation();
			if (!Rider->SetActorLocationAndRotation(Drop, Facing, false, nullptr, ETeleportType::TeleportPhysics))
				return Finish(false, TEXT("Could not place rider on surveyed snow slope"));
			Rider->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
			Player.SetControlRotation(FRotator(-15., Facing.Yaw, 0.));
			Advance(EBoundaryStage::SnowGround, TEXT("grounding upslope before native input"));
			return true;
		}

		bool HasSnowSpray() const
		{
			const UActorComponent* Logic = Slide->GetSlideLogic();
			const auto* Property = Logic ? FindFProperty<FObjectPropertyBase>(Logic->GetClass(), TEXT("ParticleComp")) : nullptr;
			const auto* Particles = Property ? Cast<UPrimitiveComponent>(Property->GetObjectPropertyValue_InContainer(Logic)) : nullptr;
			if (!Particles) return false;
			for (int32 Index = 0; Index < Particles->GetNumMaterials(); ++Index)
			{
				const auto* Material = Particles->GetMaterial(Index);
				if (Material && Material->GetFName() == TEXT("M_SB_SnowSpray")) return true;
			}
			return false;
		}

		bool TickSnowSlide(APlayerController& Player)
		{
			if (Stage == EBoundaryStage::SnowSurvey) return SurveySnowSlide(Player);
			if (!SnowPlayer.IsValid() || !Slide.IsValid() || !Tracks.IsValid() || !Terrain.IsValid())
				return Finish(false, TEXT("Live snow slide components were lost"));
			auto* Move = Rider->GetCharacterMovement();
			const double Now = World->GetTimeSeconds();
			if (Now == LastSampleTime) return true;
			LastSampleTime = Now;
			const FHitResult& Floor = Move->CurrentFloor.HitResult;
			if (Stage == EBoundaryStage::SnowGround)
			{
				if (!Move->IsMovingOnGround()) return true;
				if (Floor.GetComponent() != Terrain.Get() || Slide->IsSliding())
					return Finish(false, TEXT("Snow start must ground without an active slide"));
				if (++SettledFrames < 15) return true;
				NormalWalkableAngle = Move->GetWalkableFloorAngle();
				PreviousTrackCount = Tracks->GetTrackCount();
				SlideRunStart = Now;
				SnowPlayer->SimulateKey(TEXT("W"), true);
				bSnowForward = true;
				Advance(EBoundaryStage::SnowRun, TEXT("giving ordinary downhill input"));
				return true;
			}
			if (Stage == EBoundaryStage::SnowStop)
			{
				if (!Slide->IsSliding() && Move->IsMovingOnGround()
					&& Floor.GetComponent() == Terrain.Get() && FMath::IsNearlyEqual(Move->GetWalkableFloorAngle(), NormalWalkableAngle))
				{
					Crossing->SetBoolField(TEXT("normal_walk_restored"), true);
					Crossing->SetNumberField(TEXT("contiguous_slide_seconds"), BestSlideSequence);
					Crossing->SetNumberField(TEXT("peak_downhill_speed_cm_s"), PeakSlideSpeed);
					Crossing->SetNumberField(TEXT("tracks_added_during_slide"), TrackIncreaseDuringSlide);
					Advance(EBoundaryStage::CaptureWait, TEXT("finalizing snow slide evidence"));
				}
				return true;
			}
			FHitResult Ground;
			const bool bSliding = Slide->IsSliding();
			const bool bTraced = UScalebornGroundSurfaceLibrary::TraceCharacterGround(Rider.Get(), Ground);
			const auto Surface = UScalebornGroundSurfaceLibrary::ClassifyGroundHit(World.Get(), Ground);
			const double DownhillSpeed = FVector::DotProduct(SlopeDirection, Rider->GetVelocity());
			const double Snow = UScalebornSnowLibrary::GetSnowAmount(World.Get(), Floor.ImpactPoint);
			const bool bSnowSpray = bSliding && HasSnowSpray();
			const int32 TrackCount = Tracks->GetTrackCount();
			const auto Row = MakeShared<FJsonObject>();
			Row->SetNumberField(TEXT("world_seconds"), Now);
			Row->SetNumberField(TEXT("frame"), double(GFrameCounter));
			Row->SetBoolField(TEXT("native_sliding"), bSliding);
			Row->SetBoolField(TEXT("grounded"), Move->IsMovingOnGround());
			Row->SetNumberField(TEXT("snow"), Snow);
			Row->SetNumberField(TEXT("downhill_speed_cm_s"), DownhillSpeed);
			Row->SetNumberField(TEXT("track_count"), TrackCount);
			Row->SetBoolField(TEXT("snow_spray_material"), bSnowSpray);
			Row->SetStringField(TEXT("surface"), StaticEnum<EScalebornGroundSurface>()->GetNameStringByValue(int64(Surface)));
			Row->SetStringField(TEXT("physical_material"), GetPathNameSafe(Ground.PhysMaterial.Get()));
			Row->SetStringField(TEXT("floor"), GetPathNameSafe(Floor.GetComponent()));
			Row->SetStringField(TEXT("trace_component"), GetPathNameSafe(Ground.GetComponent()));
			Row->SetArrayField(TEXT("rider_cm"), Coordinates(Rider->GetActorLocation()));
			Samples.Add(MakeShared<FJsonValueObject>(Row));
			if (bSliding && Move->IsMovingOnGround() && Floor.GetComponent() == Terrain.Get()
				&& bTraced && Ground.GetComponent() == Terrain.Get() && Surface == EScalebornGroundSurface::Snow
				&& Snow > .5 && DownhillSpeed > 100.)
			{
				if (SlideSequenceStart < 0.)
				{
					SlideSequenceStart = Now;
					SlideFirstPosition = Rider->GetActorLocation();
				}
				BestSlideSequence = FMath::Max(BestSlideSequence, Now - SlideSequenceStart);
				PeakSlideSpeed = FMath::Max(PeakSlideSpeed, DownhillSpeed);
				TrackIncreaseDuringSlide += FMath::Max(0, TrackCount - PreviousTrackCount);
				const double Travel = FVector::DotProduct(SlopeDirection, Rider->GetActorLocation() - SlideFirstPosition);
				if (Now - SlideSequenceStart >= .5 && Travel >= 150. && bSnowSpray && TrackIncreaseDuringSlide > 0)
				{
					Crossing->SetNumberField(TEXT("qualified_downhill_travel_cm"), Travel);
					RecordCamera(TEXT("slide_camera"), Player);
					RecordSlideCameraClearance(Player);
					Capture(TEXT("snow-slide"));
					SnowPlayer->SimulateKey(TEXT("W"), false);
					bSnowForward = false;
					Advance(EBoundaryStage::SnowStop, TEXT("verifying return from the native snow slide"));
					return true;
				}
			}
			else SlideSequenceStart = -1.;
			PreviousTrackCount = TrackCount;
			if (Now - SlideRunStart > 12.) return Finish(false, TEXT("No qualifying native snow slide with spray and grooves"));
			return true;
		}

		bool ObserveWalk()
		{
			const double Now = World->GetTimeSeconds();
			if (Now == LastSampleTime) return true;
			LastSampleTime = Now;
			const auto* Move = Rider->GetCharacterMovement();
			const FHitResult& Floor = Move->CurrentFloor.HitResult;
			const FVector Delta = Destination - Rider->GetActorLocation();
			const double Remaining = Delta.Size2D();
			FHitResult Hit;
			const bool bTraced = UScalebornGroundSurfaceLibrary::TraceCharacterGround(Rider.Get(), Hit);
			const double Difference = bTraced ? FVector::Dist(Hit.ImpactPoint, Floor.ImpactPoint) : -1.;
			const bool bMatched = bTraced && Floor.GetComponent() == Terrain.Get()
				&& Hit.GetComponent() == Terrain.Get() && Difference <= 25.;
			const auto* Material = bTraced ? Hit.PhysMaterial.Get() : nullptr;
			const auto Surface = UScalebornGroundSurfaceLibrary::ClassifyGroundHit(World.Get(), Hit);
			const float Snow = UScalebornSnowLibrary::GetSnowAmount(World.Get(), Floor.ImpactPoint);
			const auto Row = MakeShared<FJsonObject>();
			Row->SetNumberField(TEXT("world_seconds"), Now);
			Row->SetNumberField(TEXT("frame"), double(GFrameCounter));
			Row->SetArrayField(TEXT("floor_cm"), Coordinates(Floor.ImpactPoint));
			Row->SetBoolField(TEXT("grounded"), Move->IsMovingOnGround());
			Row->SetBoolField(TEXT("matched"), bMatched);
			Row->SetNumberField(TEXT("trace_difference_cm"), Difference);
			Row->SetNumberField(TEXT("remaining_cm"), Remaining);
			Row->SetNumberField(TEXT("snow"), Snow);
			Row->SetStringField(TEXT("surface"), StaticEnum<EScalebornGroundSurface>()->GetNameStringByValue(int64(Surface)));
			Row->SetStringField(TEXT("physical_material"), Material ? Material->GetPathName() : FString());
			Samples.Add(MakeShared<FJsonValueObject>(Row));
			if (!Move->IsMovingOnGround() || !bMatched || !Material || Material->GetFName() != TEXT("PM_SB_Snow"))
				return Finish(false, TEXT("Live walk lost grounded contact or its exact snow material witness"));
			bBare |= Snow <= .15f && Surface == EScalebornGroundSurface::Unknown;
			bCovered |= Snow >= .6f && Surface == EScalebornGroundSurface::Snow;
			if (!bTransitionCaptured && Snow >= .35f)
			{
				bTransitionCaptured = true;
				Capture(TEXT("transition"));
			}
			if (Remaining > 40.)
			{
				Rider->AddMovementInput(Delta.GetSafeNormal2D(), .65f, false);
				return true;
			}
			Rider->GetCharacterMovement()->StopMovementImmediately();
			if (!bBare || !bCovered || !bTransitionCaptured)
				return Finish(false, TEXT("Walk did not witness both sides of the snow boundary"));
			Capture(TEXT("covered"));
			Advance(EBoundaryStage::CaptureWait, TEXT("finalizing walk evidence"));
			return true;
		}

		bool Tick()
		{
			const double Elapsed = FPlatformTime::Seconds() - StageStarted;
			const bool bSlowStage = Stage == EBoundaryStage::Startup || Stage == EBoundaryStage::Load
				|| Stage == EBoundaryStage::Unload;
			const double Timeout = bSlowStage ? 180. : Stage == EBoundaryStage::MineWalk ? 90. : 30.;
			if (Elapsed > Timeout) return Finish(false, TEXT("Fixture stage timed out"));
			if (!World.IsValid() && Stage == EBoundaryStage::Startup && GEngine)
			{
				for (const FWorldContext& Context : GEngine->GetWorldContexts())
					if (Context.WorldType == EWorldType::Game && Context.World() && Context.World()->HasBegunPlay())
					{
						World = Context.World();
						break;
					}
			}
			UWorld* Game = World.Get();
			APlayerController* Player = Game ? Game->GetFirstPlayerController() : nullptr;
			if (Stage == EBoundaryStage::Startup)
			{
				if (!Game || !Game->HasBegunPlay() || !Player) return true;
				auto* Character = Cast<ACharacter>(Player->GetPawn());
				if (!Character || !Character->GetCharacterMovement()->IsMovingOnGround()) return true;
				if (Game->GetNetMode() != NM_Standalone || Game->IsPaused()
					|| !Game->GetMapName().EndsWith(TEXT("LV_PirateBeach")))
					return Finish(false, TEXT("Expected the standalone Pirate Beach gameplay world"));
				for (TActorIterator<AScalebornFabRegions> It(Game); It; ++It) { Regions = *It; break; }
				if (!Regions.IsValid()) return true;
				auto* Clock = IConsoleManager::Get().FindConsoleVariable(TEXT("scaleborn.WorldHour"));
				if (!Clock || (bCapture && (!GEngine || !GEngine->GameViewport)))
					return Finish(false, TEXT("World clock or requested game viewport unavailable"));
				Clock->Set(13.f, ECVF_SetByConsole);
				Report->SetNumberField(TEXT("world_hour_override"), Clock->GetFloat());
				Report->SetStringField(TEXT("map"), Game->GetMapName());
				Rider = Character;
				Rider->SetCanBeDamaged(false);
				if (!StageRider(Southwest)) return Finish(false, TEXT("Could not stage Southwest streaming"));
				Advance(EBoundaryStage::Load, TEXT("waiting for Southwest stream"));
				return true;
			}
			if (!Game || !Player || !Rider.IsValid() || Player->GetPawn() != Rider.Get()
				|| !Regions.IsValid() || Game->IsPaused())
				return Finish(false, TEXT("Fixture lost its live rider or world"));
			if (Stage == EBoundaryStage::Unload)
			{
				const FString Status = Regions->GetStreamingStatus(Southwest);
				const auto* Streams = Regions->FindTrackedRegionStreams(Southwest);
				if (!Streams) return Finish(false, TEXT("Southwest has no tracked stream set"));
				if (Status != TEXT("out of range") || !Streams->IsEmpty()) return true;
				Report->SetStringField(TEXT("unloaded_stream_status"), Status);
				if (!Terrain.IsValid()) return Finish(false, TEXT("Persistent terrain disappeared while village unloaded"));
				Samples.Reset();
				Screenshots.Reset();
				Crossing = MakeShared<FJsonObject>();
				bBare = bCovered = bTransitionCaptured = false;
				if (!StageRider(Southwest)) return Finish(false, TEXT("Could not return to Southwest streaming"));
				Advance(EBoundaryStage::Load, TEXT("waiting for a new Southwest stream generation"));
				return true;
			}
			if (Stage == EBoundaryStage::Load)
			{
				if (!Regions->IsRegionVisible(Southwest))
				{
					SettledFrames = 0;
					return true;
				}
				if (++SettledFrames < 30) return true;
				const auto* Streams = Regions->FindTrackedRegionStreams(Southwest);
				if (!Streams || Streams->Num() != VillageLevelCount)
					return Finish(false, TEXT("Expected five tracked visible village streams"));
				TArray<TSharedPtr<FJsonValue>> Names;
				TSet<FString> DistinctPackages;
				for (const TWeakObjectPtr<ULevelStreamingDynamic>& Identity : *Streams)
				{
					const ULevelStreamingDynamic* Stream = Identity.Get();
					if (!Stream || !Stream->IsLevelVisible() || !Stream->GetLoadedLevel())
						return Finish(false, TEXT("Village generation is missing a visible loaded level"));
					FString Source = Stream->PackageNameToLoad.ToString();
					if (!Source.StartsWith(VillageLevels))
					{
						Source = Stream->GetWorldAssetPackageName();
						Source.RemoveFromStart(TEXT("/Temp"));
						int32 InstanceSuffix;
						if (Source.FindLastChar(TEXT('_'), InstanceSuffix)
							&& Source.Mid(InstanceSuffix + 1).IsNumeric())
							Source.RemoveFromEnd(FString(TEXT("_LevelInstance")) + Source.Mid(InstanceSuffix));
					}
					if (!Source.StartsWith(VillageLevels) || DistinctPackages.Contains(Source))
						return Finish(false, TEXT("Tracked village streams must resolve to distinct village packages"));
					DistinctPackages.Add(Source);
					if (Crossings.IsEmpty()) FirstGeneration.Add(Identity);
					else if (FirstGeneration.Contains(Identity))
						return Finish(false, TEXT("Village stream reused an original generation"));
					const auto Level = MakeShared<FJsonObject>();
					Level->SetStringField(TEXT("source"), Source);
					Level->SetStringField(TEXT("instance"), Stream->GetLoadedLevel()->GetPathName());
					Names.Add(MakeShared<FJsonValueObject>(Level));
				}
				Crossing->SetArrayField(TEXT("visible_village_levels"), Names);
				Crossing->SetStringField(TEXT("stream_status"), Regions->GetStreamingStatus(Southwest));
				if (Extra == EWhiteveinExtra::Mine)
				{
					Advance(EBoundaryStage::MineWait, TEXT("waiting for streamed Whitevein mine"));
					return true;
				}
				if (Extra == EWhiteveinExtra::SnowSlide)
				{
					Advance(EBoundaryStage::SnowSurvey, TEXT("surveying live snowy Southwest slopes"));
					return true;
				}
				return SurveyAndDrop(*Player);
			}
			if (!Regions->IsRegionVisible(Southwest)) return Finish(false, TEXT("Village stream unloaded during the walk"));
			if (Stage != EBoundaryStage::CaptureWait && Extra == EWhiteveinExtra::Mine) return TickMine(*Player);
			if (Stage != EBoundaryStage::CaptureWait && Extra == EWhiteveinExtra::SnowSlide) return TickSnowSlide(*Player);
			if (Stage == EBoundaryStage::Settle)
			{
				const auto* Move = Rider->GetCharacterMovement();
				if (!Move->IsMovingOnGround()) return true;
				if (Move->CurrentFloor.HitResult.GetComponent() != Terrain.Get())
					return Finish(false, TEXT("Rider grounded on a different component at the route start"));
				if (++SettledFrames < 32) return true;
				Capture(TEXT("clear"));
				LastSampleTime = -1.;
				Advance(EBoundaryStage::Walk, TEXT("walking the boundary"));
				return true;
			}
			if (Stage == EBoundaryStage::Walk) return ObserveWalk();

			for (const FString& Filename : Screenshots)
				if (IFileManager::Get().FileSize(*Filename) <= 0) return true;
			TArray<TSharedPtr<FJsonValue>> Images;
			for (const FString& Filename : Screenshots)
				Images.Add(MakeShared<FJsonValueString>(FPaths::GetCleanFilename(Filename)));
			Crossing->SetArrayField(TEXT("screenshots"), Images);
			Crossing->SetArrayField(TEXT("samples"), Samples);
			Crossings.Add(MakeShared<FJsonValueObject>(Crossing));
			if (Extra == EWhiteveinExtra::Mine)
				return Finish(true, TEXT("Grounded Whitevein mine approach completed"));
			if (Extra == EWhiteveinExtra::SnowSlide)
				return Finish(true, TEXT("Native Whitevein snow slide and grounded recovery completed"));
			if (!bReStream || Crossings.Num() == 2)
				return Finish(true, TEXT("Grounded snow boundary traversal completed"));
			if (!StageRider(TEXT("NortheastReach"))) return Finish(false, TEXT("Could not stage the village unload"));
			Advance(EBoundaryStage::Unload, TEXT("waiting for Southwest stream removal"));
			return true;
		}
	};

	void RunWhiteveinBoundary(const TArray<FString>& Args, UWorld* World)
	{
		FString Root, UserDir;
		const TCHAR* Command = FCommandLine::Get();
		if (!FPlatformProperties::RequiresCookedData() || Args.IsEmpty() || Args.Num() > 2
			|| (Args[0] != TEXT("Walk") && Args[0] != TEXT("ReStream") && Args[0] != TEXT("Mine") && Args[0] != TEXT("SnowSlide"))
			|| (Args.Num() == 2 && Args[1] != TEXT("Capture"))
			|| (Args.Num() == 2 && FParse::Param(Command, TEXT("nullrhi")))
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
			|| !Token.RemoveFromStart(TEXT("ScalebornPackagedWhitevein-")) || Token.Len() != 8
			|| !FPaths::IsSamePath(Root, UserDir) || !FPaths::IsSamePath(Saved, Root / TEXT("Saved")))
		{
			UE_LOG(LogTemp, Warning, TEXT("SCALEBORN_PACKAGED_WHITEVEIN refused non-isolated Saved directory"));
			return;
		}
		for (TCHAR Character : Token)
			if (!FChar::IsHexDigit(Character)) return;
		static bool bStarted = false;
		const FString Output = Saved / TEXT("WhiteveinBoundary");
		auto& Files = IFileManager::Get();
		if (bStarted || Files.DirectoryExists(*Output) || !Files.MakeDirectory(*Output, true)) return;
		bStarted = true;

		const auto Probe = MakeShared<FWhiteveinBoundaryProbe>();
		Probe->Output = Output;
		Probe->bReStream = Args[0] == TEXT("ReStream");
		if (Args[0] == TEXT("Mine")) Probe->Extra = EWhiteveinExtra::Mine;
		if (Args[0] == TEXT("SnowSlide")) Probe->Extra = EWhiteveinExtra::SnowSlide;
		Probe->bCapture = Args.Num() == 2;
		Probe->Report->SetStringField(TEXT("mode"), Args[0]);
		Probe->Report->SetBoolField(TEXT("capture_requested"), Probe->bCapture);
		if (World && World->WorldType == EWorldType::Game) Probe->World = World;
		Probe->Advance(EBoundaryStage::Startup, TEXT("waiting for installed world and rider"));
		FTSTicker::GetCoreTicker().AddTicker(TEXT("ScalebornPackagedWhitevein"), 0.f, [Probe](float) { return Probe->Tick(); });
	}

	FAutoConsoleCommandWithWorldAndArgs WhiteveinBoundaryCommand(TEXT("scaleborn.TestPackagedWhiteveinBoundary"),
		TEXT("Replay the installed Whitevein boundary, mine, or snow slide: Walk|ReStream|Mine|SnowSlide [Capture]."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunWhiteveinBoundary));
}
#endif
