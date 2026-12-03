#include "CoreMinimal.h"

#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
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
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "ScalebornFabRegions.h"
#include "ScalebornGroundSurface.h"
#include "ScalebornSnow.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	const FName Southwest(TEXT("SouthwestIsland"));
	const TCHAR* VillageLevels = TEXT("/Game/NativeAmericanVillage/Levels/");
	const FVector StartOffset(-10233., 114896., 557.755515);
	const FVector EndOffset(-11233., 116396., 503.119493);
	constexpr int32 VillageLevelCount = 5;

	TArray<TSharedPtr<FJsonValue>> Coordinates(const FVector& Point)
	{
		return {MakeShared<FJsonValueNumber>(Point.X), MakeShared<FJsonValueNumber>(Point.Y),
			MakeShared<FJsonValueNumber>(Point.Z)};
	}

	enum class EBoundaryStage { Startup, Load, Settle, Walk, CaptureWait, Unload };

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
			if (Elapsed > (bSlowStage ? 180. : 30.)) return Finish(false, TEXT("Fixture stage timed out"));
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
				return SurveyAndDrop(*Player);
			}
			if (!Regions->IsRegionVisible(Southwest)) return Finish(false, TEXT("Village stream unloaded during the walk"));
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
			|| (Args[0] != TEXT("Walk") && Args[0] != TEXT("ReStream"))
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
		Probe->bCapture = Args.Num() == 2;
		Probe->Report->SetStringField(TEXT("mode"), Args[0]);
		Probe->Report->SetBoolField(TEXT("capture_requested"), Probe->bCapture);
		if (World && World->WorldType == EWorldType::Game) Probe->World = World;
		Probe->Advance(EBoundaryStage::Startup, TEXT("waiting for installed world and rider"));
		FTSTicker::GetCoreTicker().AddTicker(TEXT("ScalebornPackagedWhitevein"), 0.f, [Probe](float) { return Probe->Tick(); });
	}

	FAutoConsoleCommandWithWorldAndArgs WhiteveinBoundaryCommand(TEXT("scaleborn.TestPackagedWhiteveinBoundary"),
		TEXT("Walk the Whitevein snow boundary on an isolated installed profile: Walk|ReStream [Capture]."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunWhiteveinBoundary));
}
#endif
