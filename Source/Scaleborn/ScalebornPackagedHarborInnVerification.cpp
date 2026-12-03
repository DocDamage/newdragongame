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
#include "Engine/LevelStreaming.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProperties.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ScalebornFabGameplay.h"
#include "ScalebornFabRegions.h"
#include "ScalebornPlayerController.h"
#include "ScalebornRiderAnimationComponent.h"
#include "Serialization/JsonSerializer.h"
#include "UnrealClient.h"

namespace ScalebornPackagedHarborInn
{
	const FName Southeast(TEXT("SoutheastCoast"));
	const FName MapPackage(TEXT("/Game/Scaleborn/World/Locations/LV_SoutheastCoast"));
	const FName RootTag(TEXT("Assembly.Southeast.Inn"));
	const FName MarkerTags[] = {TEXT("ScalebornSoutheastInnDoorMarker"), TEXT("ScalebornSoutheastInnMarker"),
		TEXT("ScalebornSoutheastHearth"), TEXT("ScalebornSoutheastInnFloor")};
	const FName RestClip(TEXT("Fab/Camp/RestByFire"));
	const FName HeldMove(TEXT("W")), HeldUse(TEXT("E"));
	constexpr int32 InnMemberCount = 23;

	enum class EInnStage { Startup, Stream, Ground, Camera, Screenshot, Walk, Use, Rest, Unload };

	TArray<TSharedPtr<FJsonValue>> Coordinates(const FVector& Value)
	{
		return {MakeShared<FJsonValueNumber>(Value.X), MakeShared<FJsonValueNumber>(Value.Y),
			MakeShared<FJsonValueNumber>(Value.Z)};
	}

	struct FHarborInnReplay
	{
		FString Output;
		EInnStage Stage = EInnStage::Startup;
		double StageStart = FPlatformTime::Seconds();
		double LastGameTime = -1.;
		double ReadyAt = 0.;
		double RestStart = 0.;
		int32 TargetIndex = 0;
		int32 UseFrames = 0;
		bool bReturning = false;
		bool bSawRestLock = false;
		bool bMoveHeld = false;
		bool bUseHeld = false;
		bool bCapturedInterior = false;
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<AScalebornPlayerController> Player;
		TWeakObjectPtr<ACharacter> Rider;
		TWeakObjectPtr<AScalebornFabRegions> Regions;
		TWeakObjectPtr<ULevel> FirstLevel, LiveLevel;
		TWeakObjectPtr<UPrimitiveComponent> InnFloor, Footing, ApproachFloor;
		TSet<const UPrimitiveComponent*> Treads, VisitedTreads;
		TArray<FString> FirstSignature;
		FVector BeachArrival, Approach, DoorStep, Room, Hearth, RestPoint;
		FRotator BeachFacing;
		FString FirstInstance;
		FString PendingImage;
		TSharedPtr<FJsonObject> CurrentImage;
		TSharedRef<FJsonObject> Report = MakeShared<FJsonObject>();
		TSharedRef<FJsonObject> Visit = MakeShared<FJsonObject>();
		TArray<TSharedPtr<FJsonValue>> Visits, Samples, Images;
		float DamagedHealth = 0.f;

		void Advance(EInnStage Next, const TCHAR* Label)
		{
			Stage = Next;
			StageStart = FPlatformTime::Seconds();
			Report->SetStringField(TEXT("stage"), Label);
			UE_LOG(LogTemp, Display, TEXT("SCALEBORN_PACKAGED_HARBOR_INN stage %s"), Label);
		}

		void SetKey(FName Key, bool bPressed, bool& bHeld)
		{
			if (bHeld == bPressed) return;
			if (Player.IsValid()) Player->SimulateKey(Key, bPressed);
			bHeld = bPressed;
		}

		void StopWalking()
		{
			SetKey(HeldMove, false, bMoveHeld);
			if (!Rider.IsValid()) return;
			Rider->ConsumeMovementInputVector();
			Rider->GetCharacterMovement()->StopMovementImmediately();
		}

		void SnapshotVisit()
		{
			Visit->SetArrayField(TEXT("walk_samples"), Samples);
			Visit->SetArrayField(TEXT("screenshots"), Images);
		}

		bool Finish(bool bPassed, const TCHAR* Message)
		{
			StopWalking();
			SetKey(HeldUse, false, bUseHeld);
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
				&& FFileHelper::SaveStringToFile(Json, *(Output / TEXT("harbor-inn.json")));
			UE_LOG(LogTemp, Display, TEXT("SCALEBORN_PACKAGED_HARBOR_INN %s %s"),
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

		TArray<AActor*> FindByTag(FName Tag) const
		{
			TArray<AActor*> Actors;
			for (TActorIterator<AActor> It(World.Get()); It; ++It)
				if (It->ActorHasTag(Tag)) Actors.Add(*It);
			return Actors;
		}

		bool StageAt(const FVector& Position, const FRotator& Facing)
		{
			StopWalking();
			Rider->GetCharacterMovement()->SetMovementMode(MOVE_None);
			return Rider->SetActorLocationAndRotation(Position, Facing, false, nullptr, ETeleportType::TeleportPhysics);
		}

		bool StageSoutheast()
		{
			const FVector Seaward = AScalebornFabRegions::GetRegionCenter(Southeast) + FVector(0., 65000., 5500.);
			if (!StageAt(Seaward, BeachFacing)) return Finish(false, TEXT("Could not stage the Southeast stream"));
			ReadyAt = -1.;
			Advance(EInnStage::Stream, TEXT("waiting for Southeast Coast"));
			return true;
		}

		static FString MeshSignature(const UStaticMeshComponent& Mesh)
		{
			const UStaticMesh* Asset = Mesh.GetStaticMesh();
			FString Result = FString::Printf(TEXT("%s|%s|%s|%d"), *Mesh.GetName(),
				Asset ? *Asset->GetPathName() : TEXT("none"), *Mesh.GetRelativeTransform().ToString(),
				int32(Mesh.GetCollisionEnabled()));
			for (int32 Slot = 0; Slot < Mesh.GetNumMaterials(); ++Slot)
			{
				const auto* Material = Mesh.GetMaterial(Slot);
				Result += Material ? TEXT("|") + Material->GetPathName() : TEXT("|none");
			}
			return Result;
		}

		bool InspectAssembly(ULevel& Level)
		{
			const auto Roots = FindByTag(RootTag);
			if (Roots.Num() != 1 || Roots[0]->GetLevel() != &Level || !Roots[0]->ActorHasTag(TEXT("ScalebornLandAssembly")))
				return Finish(false, TEXT("Expected one Harbor Inn assembly owned by the streamed Southeast level"));
			AActor* Root = Roots[0];
			TArray<AActor*> Children;
			Root->GetAttachedActors(Children);
			if (Children.Num() != InnMemberCount) return Finish(false, TEXT("Harbor Inn lost an authored member"));

			AActor* Markers[UE_ARRAY_COUNT(MarkerTags)] = {};
			for (int32 Index = 0; Index < UE_ARRAY_COUNT(MarkerTags); ++Index)
			{
				const auto Matches = FindByTag(MarkerTags[Index]);
				if (Matches.Num() != 1 || Matches[0]->GetLevel() != &Level || Matches[0]->GetAttachParentActor() != Root)
					return Finish(false, TEXT("Harbor Inn marker is missing or owned by a different assembly"));
				Markers[Index] = Matches[0];
			}
			InnFloor = Markers[3]->FindComponentByClass<UStaticMeshComponent>();
			if (!InnFloor.IsValid() || InnFloor->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
				return Finish(false, TEXT("Missing the authored collision floor"));

			TArray<FString> Signature;
			int32 ComponentCount = Root->GetComponents().Num();
			Signature.Add(TEXT("Root|") + Root->GetActorTransform().ToString());
			for (AActor* Actor : Children)
			{
				if (!IsValid(Actor) || Actor->GetLevel() != &Level || Actor->GetAttachParentActor() != Root
					|| !Actor->GetRootComponent())
					return Finish(false, TEXT("An attached Harbor Inn actor changed its gameplay ownership"));
				ComponentCount += Actor->GetComponents().Num();
				FString Row = Actor->GetName() + TEXT("|") + Actor->GetClass()->GetName() + TEXT("|")
					+ Actor->GetRootComponent()->GetRelativeTransform().ToString();
				TArray<FName> Tags = Actor->Tags;
				Tags.Sort(FNameLexicalLess());
				for (FName Tag : Tags) Row += TEXT("|") + Tag.ToString();
				Signature.Add(Row);
				TInlineComponentArray<UStaticMeshComponent*> Meshes(Actor);
				for (const UStaticMeshComponent* Mesh : Meshes) Signature.Add(Actor->GetName() + TEXT("|") + MeshSignature(*Mesh));
			}
			TInlineComponentArray<UStaticMeshComponent*> RootMeshes(Root);
			int32 Footings = 0;
			for (UStaticMeshComponent* Mesh : RootMeshes)
			{
				if (Mesh->ComponentHasTag(TEXT("ScalebornArchitectureFooting")))
				{
					Footing = Mesh;
					++Footings;
				}
				else if (Mesh->ComponentHasTag(TEXT("ScalebornArchitectureApproach"))) Treads.Add(Mesh);
				else continue;
				if (!Mesh->GetStaticMesh() || Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
					return Finish(false, TEXT("Generated footing or tread has no collision support"));
				// Instance-assigned UObject names can differ on recreation. Compare the authored role and geometry.
				Signature.Add(FString::Printf(TEXT("%s|%s|%s|%s"), Mesh == Footing.Get() ? TEXT("footing") : TEXT("tread"),
					*Mesh->GetStaticMesh()->GetPathName(), *Mesh->GetRelativeTransform().ToString(),
					*GetPathNameSafe(Mesh->GetMaterial(0))));
			}
			if (Treads.Num() != 2 || Footings != 1) return Finish(false, TEXT("Expected two treads and one footing"));
			Signature.Sort();
			if (Visits.IsEmpty()) FirstSignature = Signature;
			else if (Signature != FirstSignature) return Finish(false, TEXT("Recreated inn membership, transforms, materials or supports differ"));
			TArray<TSharedPtr<FJsonValue>> Members;
			for (const FString& Entry : Signature) Members.Add(MakeShared<FJsonValueString>(Entry));
			Visit->SetArrayField(TEXT("assembly_signature"), Members);
			Visit->SetNumberField(TEXT("attached_members"), Children.Num());
			Visit->SetNumberField(TEXT("assembly_components"), ComponentCount);
			Visit->SetNumberField(TEXT("generated_treads"), Treads.Num());
			Visit->SetNumberField(TEXT("generated_footings"), Footings);
			Visit->SetStringField(TEXT("root"), Root->GetPathName());
			Visit->SetStringField(TEXT("hearth"), Markers[2]->GetPathName());

			const FVector Door = Markers[0]->GetActorLocation();
			const FVector Inward = Markers[0]->GetActorForwardVector().GetSafeNormal2D();
			const FVector Outdoor = Door - Inward * 275.;
			DoorStep = Door + Inward * 150.;
			Room = Markers[1]->GetActorLocation();
			Hearth = Markers[2]->GetActorLocation();
			RestPoint = Hearth - (Hearth - Room).GetSafeNormal2D() * 95.;
			const FVector Sweep(0., 0., 480.);
			FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornHarborInnApproach), true, Rider.Get());
			FHitResult Hit;
			if (!World->LineTraceSingleByObjectType(Hit, Outdoor + Sweep, Outdoor - Sweep,
					FCollisionObjectQueryParams(ECC_WorldStatic), Query)
				|| Hit.ImpactNormal.Z < .7 || !Hit.GetActor() || !Hit.GetActor()->ActorHasTag(TEXT("ScalebornReferenceTerrain")))
				return Finish(false, TEXT("Outdoor approach did not hit the live reference floor"));
			Approach = Hit.ImpactPoint;
			ApproachFloor = Hit.GetComponent();
			const double HalfHeight = Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			if (!StageAt(Approach + FVector(0., 0., HalfHeight + 12.), Inward.Rotation()))
				return Finish(false, TEXT("Could not stage the grounded outdoor approach"));
			Player->SetControlRotation(Inward.Rotation());
			Rider->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
			Advance(EInnStage::Ground, TEXT("grounding at exterior approach"));
			return true;
		}

		const TCHAR* Support(const UPrimitiveComponent* Part) const
		{
			if (!Part) return nullptr;
			if (Part == InnFloor.Get()) return TEXT("inn floor");
			if (Treads.Contains(Part)) return TEXT("tread");
			if (Part == Footing.Get()) return TEXT("footing");
			if (Part == ApproachFloor.Get()) return TEXT("reference terrain");
			return nullptr;
		}

		bool BeginCamera(bool bInterior)
		{
			const FVector Target = bInterior ? Hearth : DoorStep;
			const FRotator Facing = (Target - Rider->GetActorLocation()).GetSafeNormal2D().Rotation();
			Player->SetControlRotation(FRotator(-9., Facing.Yaw, 0.));
			bCapturedInterior = bInterior;
			ReadyAt = World->GetTimeSeconds() + 1.3;
			Advance(EInnStage::Camera, bInterior ? TEXT("settling interior view") : TEXT("settling exterior view"));
			return true;
		}

		bool ObserveWalk()
		{
			auto* Move = Rider->GetCharacterMovement();
			const UPrimitiveComponent* Floor = Move->CurrentFloor.HitResult.GetComponent();
			const TCHAR* Role = Support(Floor);
			const auto Sample = MakeShared<FJsonObject>();
			Sample->SetBoolField(TEXT("returning"), bReturning);
			Sample->SetBoolField(TEXT("grounded"), Move->IsMovingOnGround());
			Sample->SetStringField(TEXT("support"), Role ? Role : TEXT("unexpected"));
			Sample->SetStringField(TEXT("component"), GetPathNameSafe(Floor));
			Sample->SetNumberField(TEXT("world_seconds"), World->GetTimeSeconds());
			Sample->SetArrayField(TEXT("rider_cm"), Coordinates(Rider->GetActorLocation()));
			Samples.Add(MakeShared<FJsonValueObject>(Sample));
			if (!Move->IsMovingOnGround() || !Role)
				return Finish(false, TEXT("Harbor Inn entrance/interior/exit lost expected grounded support"));
			if (Treads.Contains(Floor)) VisitedTreads.Add(Floor);
			const FVector EntryTargets[] = {DoorStep, Room, RestPoint};
			const FVector ExitTargets[] = {Room, DoorStep, Approach};
			const FVector Target = bReturning ? ExitTargets[TargetIndex] : EntryTargets[TargetIndex];
			const FVector Delta = Target - Rider->GetActorLocation();
			if (Delta.Size2D() > 30.)
			{
				Player->SetControlRotation(Delta.GetSafeNormal2D().Rotation());
				SetKey(HeldMove, true, bMoveHeld);
				return true;
			}
			StageStart = FPlatformTime::Seconds();
			if (++TargetIndex < UE_ARRAY_COUNT(EntryTargets)) return true;
			StopWalking();
			if (VisitedTreads.Num() != Treads.Num())
				return Finish(false, TEXT("The walking route did not register both treads"));
			if (!bReturning)
			{
				if (Floor != InnFloor.Get()) return Finish(false, TEXT("Hearth must be reached on the authored interior floor"));
				return BeginCamera(true);
			}
			if (Floor != ApproachFloor.Get()) return Finish(false, TEXT("The exit did not reach the exterior reference floor"));
			SnapshotVisit();
			Visit->SetBoolField(TEXT("grounded_exit"), true);
			Visits.Add(MakeShared<FJsonValueObject>(Visit));
			if (!StageAt(BeachArrival + FVector(0., 0., 22.), BeachFacing))
				return Finish(false, TEXT("Could not stage the Southeast unload"));
			Rider->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
			Advance(EInnStage::Unload, TEXT("waiting for Southeast stream and inn removal"));
			return true;
		}

		bool Tick()
		{
			const double Elapsed = FPlatformTime::Seconds() - StageStart;
			const bool bStreaming = Stage == EInnStage::Startup || Stage == EInnStage::Stream || Stage == EInnStage::Unload;
			if (Elapsed > (bStreaming ? 180. : Stage == EInnStage::Rest ? 120. : 30.))
				return Finish(false, TEXT("Harbor Inn replay timed out"));
			if (!World.IsValid() && Stage == EInnStage::Startup && GEngine)
			{
				for (const FWorldContext& Context : GEngine->GetWorldContexts())
					if (Context.WorldType == EWorldType::Game && Context.World() && Context.World()->HasBegunPlay())
					{
						World = Context.World();
						break;
					}
			}
			UWorld* Game = World.Get();
			if (Stage == EInnStage::Startup)
			{
				if (!Game || !Game->HasBegunPlay()) return true;
				auto* Controller = Cast<AScalebornPlayerController>(Game->GetFirstPlayerController());
				auto* Character = Controller ? Cast<ACharacter>(Controller->GetPawn()) : nullptr;
				if (!Character || !Character->GetCharacterMovement()->IsMovingOnGround()) return true;
				if (Game->IsPaused() || Game->GetNetMode() != NM_Standalone || !Game->GetMapName().EndsWith(TEXT("LV_PirateBeach"))
					|| !GEngine || !GEngine->GameViewport)
					return Finish(false, TEXT("Expected a rendered standalone Pirate Beach world"));
				for (TActorIterator<AScalebornFabRegions> It(Game); It; ++It) { Regions = *It; break; }
				if (!Regions.IsValid() || !Controller->GetFabGameplay()) return true;
				auto* Clock = IConsoleManager::Get().FindConsoleVariable(TEXT("scaleborn.WorldHour"));
				const auto* Exposure = IConsoleManager::Get().FindConsoleVariable(TEXT("r.EyeAdaptationQuality"));
				if (!Clock || !Exposure || Exposure->GetInt() <= 0) return Finish(false, TEXT("Expected ordinary exposure and world clock"));
				Clock->Set(12.f, ECVF_SetByConsole);
				if (Clock->GetFloat() != 12.f) return Finish(false, TEXT("Could not establish noon for repeat views"));
				Report->SetNumberField(TEXT("world_hour"), Clock->GetFloat());
				Player = Controller;
				Rider = Character;
				Rider->SetCanBeDamaged(false);
				BeachArrival = Rider->GetActorLocation();
				BeachFacing = Rider->GetActorRotation();
				return StageSoutheast();
			}
			if (!Game || Game->IsPaused() || !Player.IsValid() || !Rider.IsValid()
				|| !Regions.IsValid() || Player->GetPawn() != Rider.Get())
				return Finish(false, TEXT("Live world or fixture pawn was lost"));
			const double Now = Game->GetTimeSeconds();
			if (Now == LastGameTime) return true;
			LastGameTime = Now;
			auto* Move = Rider->GetCharacterMovement();
			if (Stage == EInnStage::Stream)
			{
				ULevelStreaming* Stream = FindStream();
				ULevel* Level = Stream ? Stream->GetLoadedLevel() : nullptr;
				if (!Level || !Regions->IsRegionVisible(Southeast)) { ReadyAt = -1.; return true; }
				if (ReadyAt < 0.) ReadyAt = Now + 1.;
				if (Now < ReadyAt) return true;
				const FString Instance = Stream->GetWorldAssetPackageName();
				if (Visits.IsEmpty()) { FirstInstance = Instance; FirstLevel = Level; }
				else if (Instance == FirstInstance || Level == FirstLevel.Get())
					return Finish(false, TEXT("Southeast Coast reused the original stream instance"));
				LiveLevel = Level;
				Visit->SetStringField(TEXT("stream_source"), Stream->PackageNameToLoad.ToString());
				Visit->SetStringField(TEXT("stream_instance"), Instance);
				Visit->SetNumberField(TEXT("stream_ready_wall_seconds"), Elapsed);
				return InspectAssembly(*Level);
			}
			if (Stage == EInnStage::Unload)
			{
				if (Regions->GetStreamingStatus(Southeast) != TEXT("out of range") || FindStream()
					|| !FindByTag(RootTag).IsEmpty() || !Move->IsMovingOnGround()) return true;
				for (FName Tag : MarkerTags) if (!FindByTag(Tag).IsEmpty()) return true;
				if (!Rider->GetActorLocation().Equals(BeachArrival, 35.))
					return Finish(false, TEXT("Did not return grounded at the original beach"));
				Visit->SetStringField(TEXT("unloaded_stream_status"), TEXT("out of range"));
				Visit->SetNumberField(TEXT("stream_removed_wall_seconds"), Elapsed);
				if (Visits.Num() == 2) return Finish(true, TEXT("Harbor Inn entered, used and exited across two distinct installed streams"));
				Visit = MakeShared<FJsonObject>();
				Samples.Reset();
				Images.Reset();
				Treads.Reset();
				VisitedTreads.Reset();
				Footing.Reset();
				LiveLevel.Reset();
				bReturning = bSawRestLock = bCapturedInterior = false;
				TargetIndex = UseFrames = 0;
				return StageSoutheast();
			}
			if (!LiveLevel.IsValid() || !Regions->IsRegionVisible(Southeast))
				return Finish(false, TEXT("Harbor Inn unloaded during its live route"));
			switch (Stage)
			{
			case EInnStage::Ground:
				if (!Move->IsMovingOnGround()) return true;
				if (Move->CurrentFloor.HitResult.GetComponent() != ApproachFloor.Get())
					return Finish(false, TEXT("Placed capsule did not ground on the surveyed reference component"));
				Rider->SetCanBeDamaged(true);
				UGameplayStatics::ApplyDamage(Rider.Get(), 45.f, nullptr, nullptr, nullptr);
				Rider->SetCanBeDamaged(false);
				DamagedHealth = Player->GetFabGameplay()->GetHealth();
				if (DamagedHealth <= 0.f || DamagedHealth >= Player->GetFabGameplay()->GetMaxHealth())
					return Finish(false, TEXT("Initial hearth health control did not take damage"));
				Visit->SetNumberField(TEXT("damaged_health"), DamagedHealth);
				return BeginCamera(false);
			case EInnStage::Camera:
				if (Now < ReadyAt || !Player->PlayerCameraManager || (!bCapturedInterior && !Player->CanLoadProgress())) return true;
				if (!Move->IsMovingOnGround() || Move->CurrentFloor.HitResult.GetComponent()
					!= (bCapturedInterior ? InnFloor.Get() : ApproachFloor.Get()))
					return Finish(false, TEXT("Camera station lost the expected grounded support"));
				PendingImage = Output / FString::Printf(TEXT("%02d-%s.png"), Visits.Num() + 1,
					bCapturedInterior ? TEXT("interior") : TEXT("exterior"));
				CurrentImage = MakeShared<FJsonObject>();
				CurrentImage->SetStringField(TEXT("file"), FPaths::GetCleanFilename(PendingImage));
				CurrentImage->SetArrayField(TEXT("camera_cm"), Coordinates(Player->PlayerCameraManager->GetCameraLocation()));
				CurrentImage->SetArrayField(TEXT("rider_cm"), Coordinates(Rider->GetActorLocation()));
				CurrentImage->SetNumberField(TEXT("camera_yaw"), Player->PlayerCameraManager->GetCameraRotation().Yaw);
				CurrentImage->SetNumberField(TEXT("camera_pitch"), Player->PlayerCameraManager->GetCameraRotation().Pitch);
				FScreenshotRequest::RequestScreenshot(PendingImage, false, false, false, FIntRect(), true);
				Advance(EInnStage::Screenshot, TEXT("waiting for matched Harbor Inn PNG"));
				return true;
			case EInnStage::Screenshot:
				if (IFileManager::Get().FileSize(*PendingImage) <= 0) return true;
				Images.Add(MakeShared<FJsonValueObject>(CurrentImage));
				if (bCapturedInterior)
				{
					Player->SetControlRotation((Hearth - Rider->GetActorLocation()).GetSafeNormal2D().Rotation());
					Advance(EInnStage::Use, TEXT("waiting for native hearth prompt"));
				}
				else Advance(EInnStage::Walk, TEXT("walking into Harbor Inn"));
				return true;
			case EInnStage::Walk:
				return ObserveWalk();
			case EInnStage::Use:
				if (!Move->IsMovingOnGround() || Move->CurrentFloor.HitResult.GetComponent() != InnFloor.Get())
					return Finish(false, TEXT("Hearth input did not come from the grounded interior"));
				if (!bUseHeld)
				{
					const FString Prompt = Player->GetTraversalPrompt();
					if (!Prompt.Contains(TEXT("Rest by the hearth"))) return true;
					Visit->SetStringField(TEXT("hearth_prompt"), Prompt);
					RestStart = Now;
					SetKey(HeldUse, true, bUseHeld);
					return true;
				}
				if (++UseFrames < 2) return true;
				SetKey(HeldUse, false, bUseHeld);
				Advance(EInnStage::Rest, TEXT("observing real hearth heal and rest release"));
				return true;
			case EInnStage::Rest:
				{
					const auto* Animation = Rider->FindComponentByClass<UScalebornRiderAnimationComponent>();
					if (!Animation || !Move->IsMovingOnGround() || Move->CurrentFloor.HitResult.GetComponent() != InnFloor.Get())
						return Finish(false, TEXT("Rest lost the live rider animation or grounded interior support"));
					bSawRestLock |= Player->IsMoveInputIgnored() && Animation->GetActiveRiderAnimation() == RestClip;
					const auto* Stats = Player->GetFabGameplay();
					if (!bSawRestLock || Player->IsMoveInputIgnored() || Stats->GetHealth() < Stats->GetMaxHealth()) return true;
					Visit->SetNumberField(TEXT("restored_health"), Stats->GetHealth());
					Visit->SetNumberField(TEXT("rest_unlocked_world_seconds"), Now - RestStart);
					Visit->SetStringField(TEXT("rest_clip"), RestClip.ToString());
					bReturning = true;
					TargetIndex = 0;
					VisitedTreads.Reset();
					Advance(EInnStage::Walk, TEXT("walking back through the inn doorway to the exterior"));
					return true;
				}
			default:
				return Finish(false, TEXT("Unexpected Harbor Inn verification stage"));
			}
		}
	};

	void RunHarborInn(const TArray<FString>& Args, UWorld* World)
	{
		FString Root, UserDir;
		const TCHAR* Command = FCommandLine::Get();
		if (!FPlatformProperties::RequiresCookedData() || !Args.IsEmpty() || FParse::Param(Command, TEXT("nullrhi"))
			|| !FParse::Value(Command, TEXT("ScalebornFixtureRoot="), Root) || !FParse::Value(Command, TEXT("UserDir="), UserDir))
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
			|| !Token.RemoveFromStart(TEXT("ScalebornPackagedHarborInn-")) || Token.Len() != 8
			|| !FPaths::IsSamePath(Root, UserDir) || !FPaths::IsSamePath(Saved, Root / TEXT("Saved"))) return;
		for (TCHAR Character : Token) if (!FChar::IsHexDigit(Character)) return;
		static bool bStarted = false;
		const FString Output = Saved / TEXT("HarborInn");
		auto& Files = IFileManager::Get();
		if (bStarted || Files.DirectoryExists(*Output) || !Files.MakeDirectory(*Output, true)) return;
		bStarted = true;
		const auto Replay = MakeShared<FHarborInnReplay>();
		Replay->Output = Output;
		if (World && World->WorldType == EWorldType::Game) Replay->World = World;
		Replay->Advance(EInnStage::Startup, TEXT("waiting for installed gameplay world"));
		FTSTicker::GetCoreTicker().AddTicker(TEXT("ScalebornPackagedHarborInn"), 0.f, [Replay](float) { return Replay->Tick(); });
	}

	FAutoConsoleCommandWithWorldAndArgs HarborInnCommand(TEXT("scaleborn.TestPackagedHarborInn"),
		TEXT("Verify the installed Harbor Inn approach, hearth, exit and re-creation on an isolated packaged profile."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunHarborInn));
}
#endif
