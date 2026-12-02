#include "CoreMinimal.h"

#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
#include "Algo/AnyOf.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/LightComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/HitResult.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformProperties.h"
#include "ImageUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/ScopeLock.h"
#include "ScalebornFabRegions.h"
#include "ScalebornWarCamp.h"
#include "SceneView.h"
#include "SceneViewExtension.h"
#include "Serialization/JsonSerializer.h"
#include "TextureResource.h"

namespace
{
	const FName KeepRegion(TEXT("MedievalKingdom"));
	const FName KeepMarket(TEXT("KeepMarket"));
	const FName ForgeMesh(TEXT("SM_Blacksmith_Forge"));
	const FName RegionGrade(TEXT("ScalebornRegionColorGrade"));
	constexpr int32 KeepCaptureWidth = 960, KeepCaptureHeight = 540;
	constexpr int32 Hours[] = { 12, 22 };
	constexpr bool GradeEnabled[] = { true, false, true };
	const TCHAR* Variants[] = { TEXT("grade_on"), TEXT("grade_off"), TEXT("grade_on_control") };
	constexpr int32 SkyWarmFrames = 72;
	constexpr double SkyWarmSeconds = 4.0;
	constexpr double SkyWarmTimeoutSeconds = 30.0;
	constexpr uint64 SampleFrameGap = 24;
	constexpr int32 MaxReadbacks = 8;
	constexpr int32 FrozenImagesPerReadback = 8;
	constexpr double SampleTimeoutSeconds = 18.0;
	constexpr int32 RequiredStablePairs = 2;
	constexpr double WarmMeanLimit = .40, FrozenMeanLimit = .25;
	constexpr double WarmChangedFractionLimit = .01, FrozenChangedFractionLimit = .005;

	struct FPixelDrift
	{
		double Mean = 0.;
		int32 Changed = 0;
	};

	struct FDriftPair
	{
		TArray<FColor> Before, After;
		uint64 BeforeFrame = 0, AfterFrame = 0;
		double Mean = 0.;
	};

	struct FEffectiveLightingView
	{
		FVector4 HighlightContrast = FVector4(1.);
		float ExposureBias = 0.f, LocalHighlight = 1.f, LocalShadow = 1.f;
		float EyeExposure = 0.f, AverageSceneLuminance = 0.f;
		double ViewRealTime = 0.0;
		EAutoExposureMethod ExposureMethod = AEM_MAX;
		bool bPhysicalExposure = false, bHasViewState = false, bRendered = false;
		bool bLumenGI = false, bLumenReflections = false;
	};

	class FLightingViewObserver final : public FSceneViewExtensionBase
	{
	public:
		explicit FLightingViewObserver(const FAutoRegister& Tag) : FSceneViewExtensionBase(Tag) {}

		void SetTarget(const FRenderTarget* Target)
		{
			FScopeLock Lock(&Mutex);
			ExpectedTarget = Target;
		}

		void Arm()
		{
			FScopeLock Lock(&Mutex);
			bReadbackArmed = true;
			Current.Reset();
		}

		TOptional<FEffectiveLightingView> Snapshot()
		{
			FScopeLock Lock(&Mutex);
			bReadbackArmed = false;
			return Current;
		}

		int32 RenderedCaptureFrames()
		{
			FScopeLock Lock(&Mutex);
			return RenderedFrames;
		}

		void SetupView(FSceneViewFamily& Family, FSceneView& View) override
		{
			FScopeLock Lock(&Mutex);
			if (!bReadbackArmed || Family.RenderTarget != ExpectedTarget || !View.bIsSceneCapture) return;
			const auto& Settings = View.FinalPostProcessSettings;
			Current.Emplace();
			Current->HighlightContrast = Settings.ColorContrastHighlights;
			Current->ViewRealTime = Family.Time.GetRealTimeSeconds();
			Current->ExposureMethod = Settings.AutoExposureMethod;
			Current->ExposureBias = Settings.AutoExposureBias;
			Current->bPhysicalExposure = Settings.AutoExposureApplyPhysicalCameraExposure;
			Current->LocalHighlight = Settings.LocalExposureHighlightContrastScale;
			Current->LocalShadow = Settings.LocalExposureShadowContrastScale;
			Current->bHasViewState = View.State != nullptr;
			Current->bLumenGI = Settings.DynamicGlobalIlluminationMethod == EDynamicGlobalIlluminationMethod::Lumen;
			Current->bLumenReflections = Settings.ReflectionMethod == EReflectionMethod::Lumen;
		}

		void PostRenderViewFamily_RenderThread(FRDGBuilder&, FSceneViewFamily& Family) override
		{
			FScopeLock Lock(&Mutex);
			if (!ExpectedTarget || Family.RenderTarget != ExpectedTarget || Family.Views.Num() != 1 || !Family.Views[0]->bIsSceneCapture) return;
			++RenderedFrames;
			if (!bReadbackArmed || !Current || Family.Time.GetRealTimeSeconds() != Current->ViewRealTime) return;
			const FSceneView& View = *Family.Views[0];
			Current->EyeExposure = View.GetLastEyeAdaptationExposure();
			Current->AverageSceneLuminance = View.GetLastAverageSceneLuminance();
			Current->bRendered = true;
		}

	private:
		FCriticalSection Mutex;
		const FRenderTarget* ExpectedTarget = nullptr;
		bool bReadbackArmed = false;
		int32 RenderedFrames = 0;
		TOptional<FEffectiveLightingView> Current;
	};

	FPixelDrift CompareReadbacks(const TArray<FColor>& Before, const TArray<FColor>& After)
	{
		FPixelDrift Drift;
		int64 Sum = 0;
		for (int32 Index = 0; Index < After.Num(); ++Index)
		{
			const FColor A = Before[Index], B = After[Index];
			const int32 R = FMath::Abs(int32(A.R) - int32(B.R));
			const int32 G = FMath::Abs(int32(A.G) - int32(B.G));
			const int32 Blue = FMath::Abs(int32(A.B) - int32(B.B));
			Sum += R + G + Blue;
			Drift.Changed += FMath::Max3(R, G, Blue) > 4;
		}
		Drift.Mean = double(Sum) / (3. * After.Num());
		return Drift;
	}

	TArray<TSharedPtr<FJsonValue>> VectorValues(const FVector& Value)
	{
		return { MakeShared<FJsonValueNumber>(Value.X), MakeShared<FJsonValueNumber>(Value.Y), MakeShared<FJsonValueNumber>(Value.Z) };
	}

	void WriteBox(const TSharedRef<FJsonObject>& Out, const TCHAR* Field, const FBox& Box)
	{
		if (!Box.IsValid) return;
		const auto Entry = MakeShared<FJsonObject>();
		Entry->SetArrayField(TEXT("min_cm"), VectorValues(Box.Min));
		Entry->SetArrayField(TEXT("max_cm"), VectorValues(Box.Max));
		Out->SetObjectField(Field, Entry);
	}

	bool IntersectsCamera(const FMinimalViewInfo& Camera, const FBox& Box)
	{
		if (!Box.IsValid) return false;
		const double Horizontal = FMath::Tan(FMath::DegreesToRadians(.5 * Camera.FOV));
		const double Vertical = Horizontal * KeepCaptureHeight / KeepCaptureWidth;
		const FQuat CameraRotation = Camera.Rotation.Quaternion();
		uint8 Outside = 31;
		for (int32 Corner = 0; Corner < 8; ++Corner)
		{
			const FVector Position(Corner & 1 ? Box.Max.X : Box.Min.X, Corner & 2 ? Box.Max.Y : Box.Min.Y,
				Corner & 4 ? Box.Max.Z : Box.Min.Z);
			const FVector Point = CameraRotation.UnrotateVector(Position - Camera.Location);
			const double X = Horizontal * Point.X, Y = Vertical * Point.X;
			Outside &= (Point.X < 1 ? 1 : 0) | (Point.Y > X ? 2 : 0) | (Point.Y < -X ? 4 : 0)
				| (Point.Z > Y ? 8 : 0) | (Point.Z < -Y ? 16 : 0);
		}
		return Outside == 0;
	}

	struct FOccluder
	{
		double Score;
		TSharedRef<FJsonObject> Entry;
	};

	TSharedRef<FJsonObject> ObserveOccluders(UWorld& World, const FMinimalViewInfo& Camera)
	{
		const auto Report = MakeShared<FJsonObject>();
		TArray<FOccluder> Candidates;
		int32 VisibleMeshes = 0;
		for (TActorIterator<AActor> It(&World); It; ++It)
		{
			const AActor& Actor = **It;
			if (Actor.IsHidden()) continue;
			for (USkeletalMeshComponent* Mesh : TInlineComponentArray<USkeletalMeshComponent*>(&Actor))
			{
				if (!Mesh->IsRegistered() || !Mesh->IsVisible() || Mesh->bHiddenInGame) continue;
				const USkeletalMesh* Asset = Mesh->GetSkeletalMeshAsset();
				if (!Asset) continue;
				++VisibleMeshes;
				const FTransform Component = Mesh->GetComponentTransform();
				const FBox Cached = Mesh->Bounds.GetBox();
				const FBox Recomputed = Mesh->CalcBounds(Component).GetBox();
				const FBox Reference = Asset->GetBounds().TransformBy(Component).GetBox();
				const FReferenceSkeleton& Skeleton = Asset->GetRefSkeleton();
				const TArray<FTransform>& RefPose = Skeleton.GetRefBonePose();
				const int32 BoneCount = FMath::Min(Mesh->GetNumBones(), RefPose.Num());
				FBox Pose(ForceInit);
				TArray<FTransform> BoneTransforms;
				BoneTransforms.Reserve(BoneCount);
				if (Mesh->GetBaseComponent()->GetNumComponentSpaceTransforms() > 0)
				{
					for (int32 Index = 0; Index < BoneCount; ++Index)
					{
						const FTransform Bone = Mesh->GetBoneTransform(Index);
						BoneTransforms.Add(Bone);
						if (!Bone.ContainsNaN() && !Bone.Equals(FTransform::Identity)) Pose += Bone.GetLocation();
					}
				}
				const bool bPoseInView = IntersectsCamera(Camera, Pose);
				const bool bComponentInView = IntersectsCamera(Camera, Cached) || IntersectsCamera(Camera, Recomputed);
				const double Size = FMath::Max3(Cached.GetExtent().GetAbsMax(), Recomputed.GetExtent().GetAbsMax(),
					Pose.IsValid ? Pose.GetExtent().GetAbsMax() : 0.0);
				const double ExpectedSize = FMath::Max(1.0, Reference.GetExtent().GetAbsMax());
				const double DistortedSize = Size / ExpectedSize;
				if (!bPoseInView && !bComponentInView && DistortedSize < 4.0) continue;
				const auto Entry = MakeShared<FJsonObject>();
				Entry->SetStringField(TEXT("actor"), Actor.GetPathName());
				Entry->SetStringField(TEXT("actor_class"), Actor.GetClass()->GetPathName());
				Entry->SetStringField(TEXT("component"), Mesh->GetPathName());
				Entry->SetStringField(TEXT("mesh"), Asset->GetPathName());
				Entry->SetStringField(TEXT("outer_level"), Actor.GetLevel()->GetPathName());
				if (const USkinnedMeshComponent* Leader = Mesh->LeaderPoseComponent.Get())
					Entry->SetStringField(TEXT("leader_pose_component"), Leader->GetPathName());
				if (const USceneComponent* Attach = Mesh->GetAttachParent())
					Entry->SetStringField(TEXT("attachment"), Attach->GetPathName());
				TArray<TSharedPtr<FJsonValue>> Tags;
				for (const FName& Tag : Actor.Tags) Tags.Add(MakeShared<FJsonValueString>(Tag.ToString()));
				Entry->SetArrayField(TEXT("actor_tags"), Tags);
				Entry->SetArrayField(TEXT("actor_cm"), VectorValues(Actor.GetActorLocation()));
				Entry->SetArrayField(TEXT("component_world_scale"), VectorValues(Component.GetScale3D()));
				Entry->SetBoolField(TEXT("component_box_in_frustum"), bComponentInView);
				Entry->SetBoolField(TEXT("pose_box_in_frustum"), bPoseInView);
				Entry->SetBoolField(TEXT("recently_rendered"), Mesh->WasRecentlyRendered(.4f));
				Entry->SetNumberField(TEXT("measured_to_reference_extent_ratio"), DistortedSize);
				WriteBox(Entry, TEXT("cached_render_bounds"), Cached);
				WriteBox(Entry, TEXT("recomputed_bounds"), Recomputed);
				WriteBox(Entry, TEXT("asset_reference_bounds"), Reference);
				WriteBox(Entry, TEXT("world_bone_pose_bounds"), Pose);
				if (UAnimSingleNodeInstance* Single = Mesh->GetSingleNodeInstance())
				{
					if (const UAnimationAsset* Clip = Single->GetCurrentAsset()) Entry->SetStringField(TEXT("playing_clip"), Clip->GetPathName());
					Entry->SetNumberField(TEXT("clip_time_s"), Single->GetCurrentTime());
				}
				else if (UAnimInstance* Anim = Mesh->GetAnimInstance())
				{
					Entry->SetStringField(TEXT("anim_instance_class"), Anim->GetClass()->GetPathName());
					if (const UAnimMontage* Montage = Anim->GetCurrentActiveMontage())
					{
						Entry->SetStringField(TEXT("active_montage"), Montage->GetPathName());
						Entry->SetNumberField(TEXT("clip_time_s"), Anim->Montage_GetPosition(Montage));
					}
				}
				TArray<TSharedPtr<FJsonValue>> BoneRows;
				for (int32 Index = 0; Index < BoneTransforms.Num(); ++Index)
				{
					const FName BoneName = Skeleton.GetBoneName(Index);
					const FString Name = BoneName.ToString();
					const int32 Parent = Skeleton.GetParentIndex(Index);
					if (BoneTransforms[Index].ContainsNaN() || BoneTransforms[Index].Equals(FTransform::Identity)
						|| (Parent >= 0 && BoneTransforms[Parent].ContainsNaN())) continue;
					const FTransform Local = BoneTransforms[Index].GetRelativeTransform(Parent >= 0 ? BoneTransforms[Parent] : Component);
					const FVector Live = Local.GetScale3D();
					const FVector Rest = RefPose[Index].GetScale3D();
					const double ScaleRatio = Live.GetAbsMax() / FMath::Max(1.e-8, Rest.GetAbsMax());
					const bool bRootOrFoot = Index == 0 || Name.Contains(TEXT("hip")) || Name.Contains(TEXT("pelvis")) || Name.Contains(TEXT("foot"))
						|| Name.Equals(TEXT("root"), ESearchCase::IgnoreCase);
					if (!bRootOrFoot && (ScaleRatio < 4.0 || BoneRows.Num() >= 12)) continue;
					const auto Row = MakeShared<FJsonObject>();
					Row->SetStringField(TEXT("bone"), Name);
					Row->SetArrayField(TEXT("live_local_scale"), VectorValues(Live));
					Row->SetArrayField(TEXT("rest_local_scale"), VectorValues(Rest));
					Row->SetArrayField(TEXT("live_local_translation_cm"), VectorValues(Local.GetLocation()));
					Row->SetArrayField(TEXT("rest_local_translation_cm"), VectorValues(RefPose[Index].GetLocation()));
					Row->SetArrayField(TEXT("world_cm"), VectorValues(BoneTransforms[Index].GetLocation()));
					Row->SetNumberField(TEXT("local_scale_ratio"), ScaleRatio);
					BoneRows.Add(MakeShared<FJsonValueObject>(Row));
				}
				Entry->SetArrayField(TEXT("roots_and_outlier_bones"), BoneRows);
				const double Score = Size * FMath::Max(1.0, DistortedSize) * (bPoseInView || bComponentInView ? 2.0 : 1.0);
				Candidates.Add({ Score, Entry });
			}
		}
		Candidates.Sort([](const FOccluder& A, const FOccluder& B) { return A.Score > B.Score; });
		TArray<TSharedPtr<FJsonValue>> Rows;
		for (int32 Index = 0; Index < FMath::Min(12, Candidates.Num()); ++Index)
			Rows.Add(MakeShared<FJsonValueObject>(Candidates[Index].Entry));
		Report->SetNumberField(TEXT("visible_skeletal_components_surveyed"), VisibleMeshes);
		Report->SetNumberField(TEXT("frustum_or_outlier_candidates"), Candidates.Num());
		Report->SetArrayField(TEXT("ranked_components"), Rows);
		return Report;
	}

	bool HasLightingFixtureProfile(const TArray<FString>& Args)
	{
		FString Root, UserDir;
		const TCHAR* Command = FCommandLine::Get();
		if (!Args.IsEmpty() || !FParse::Value(Command, TEXT("ScalebornFixtureRoot="), Root)
			|| !FParse::Value(Command, TEXT("UserDir="), UserDir)) return false;
		FString Saved = FPaths::ProjectSavedDir();
		FPaths::NormalizeDirectoryName(Root);
		FPaths::NormalizeDirectoryName(UserDir);
		FPaths::NormalizeDirectoryName(Saved);
		return FPaths::GetCleanFilename(Root).StartsWith(TEXT("ScalebornPackagedLightingVerification-"))
			&& FPaths::IsSamePath(Root, UserDir) && FPaths::IsSamePath(Saved, Root / TEXT("Saved"));
	}

	struct FPackagedLightingProbe
	{
		enum class EPhase : uint8 { World, Region, Ground, Hour, Sample, ReadShot };
		EPhase Phase = EPhase::World;
		double Started = FPlatformTime::Seconds();
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<ACharacter> Rider;
		TWeakObjectPtr<APlayerController> Player;
		TWeakObjectPtr<AScalebornFabRegions> Regions;
		TWeakObjectPtr<ADirectionalLight> Sun;
		TWeakObjectPtr<UPostProcessComponent> Grade;
		TWeakObjectPtr<ASceneCapture2D> Capture;
		TWeakObjectPtr<UPrimitiveComponent> SurveyFloor;
		TSharedPtr<FLightingViewObserver, ESPMode::ThreadSafe> ViewObserver;
		TSharedPtr<FJsonObject> OccluderSample;
		const bool bObserveOccluders = FParse::Param(FCommandLine::Get(), TEXT("ScalebornFixtureOccluders"))
			|| FPlatformMisc::GetEnvironmentVariable(TEXT("SCALEBORN_KEEP_LIGHTING_OBSERVE")) == TEXT("1");
		FMinimalViewInfo View;
		int32 HourIndex = 0, Variant = 0, FramesLeft = 0, ReadyFrames = 0;
		double HourStarted = 0.0, SkyWarmStarted = 0.0, SamplingStarted = 0.0;
		uint64 SampleFrame = 0;
		uint64 LastCaptureFrame = MAX_uint64;
		int32 RenderedFramesAtHourStart = 0;
		int32 Readbacks = 0, StablePairs = 0;
		FPixelDrift StablePairDrift;
		FDriftPair PeakDrift, LatestDrift;
		uint64 PreviousReadFrame = 0;
		TArray<FColor> PreviousPixels;
		TArray<FColor> LastFrozenRawPixels;
		TArray<FIntVector> FrozenPixelSums;
		TArray<TSharedPtr<FJsonValue>> FrozenSampleFrames;
		TSharedRef<FJsonObject> SampleEvidence = MakeShared<FJsonObject>();
		TArray<TSharedPtr<FJsonValue>> SampleHistory;
		double FrozenTime = 0.0;
		double FrozenSunZ = 0.0;
		bool bPaused = false;
		TSharedRef<FJsonObject> Evidence = MakeShared<FJsonObject>();
		TSharedRef<FJsonObject> HourEvidence = MakeShared<FJsonObject>();
		TSharedRef<FJsonObject> Shots = MakeShared<FJsonObject>();
		TArray<TSharedPtr<FJsonValue>> Checkpoints;

		void RecordMemory(const TCHAR* Stage)
		{
			const FPlatformMemoryStats Stats = FPlatformMemory::GetStats();
			constexpr double MiB = 1024.0 * 1024.0;
			const auto Record = MakeShared<FJsonObject>();
			Record->SetStringField(TEXT("stage"), Stage);
			Record->SetNumberField(TEXT("elapsed_seconds"), FPlatformTime::Seconds() - Started);
			Record->SetNumberField(TEXT("process_working_set_mib"), Stats.UsedPhysical / MiB);
			Record->SetNumberField(TEXT("process_peak_working_set_mib"), Stats.PeakUsedPhysical / MiB);
			Record->SetNumberField(TEXT("process_virtual_mib"), Stats.UsedVirtual / MiB);
			Record->SetNumberField(TEXT("process_peak_virtual_mib"), Stats.PeakUsedVirtual / MiB);
			Record->SetNumberField(TEXT("available_physical_mib"), Stats.AvailablePhysical / MiB);
			Record->SetNumberField(TEXT("available_virtual_mib"), Stats.AvailableVirtual / MiB);
			Checkpoints.Add(MakeShared<FJsonValueObject>(Record));
			UE_LOG(LogTemp, Display, TEXT("SCALEBORN_KEEP_LIGHTING_MEMORY %s working=%.0fMiB virtual=%.0fMiB free_physical=%.0fMiB free_virtual=%.0fMiB"),
				Stage, Stats.UsedPhysical / MiB, Stats.UsedVirtual / MiB, Stats.AvailablePhysical / MiB, Stats.AvailableVirtual / MiB);
		}

		FString OutputFolder() const
		{
			return FPaths::ProjectSavedDir() / TEXT("PlanVerification/KeepLighting");
		}

		bool SavePng(const TArray<FColor>& Pixels, const FString& Name) const
		{
			TArray64<uint8> Png;
			FImageUtils::PNGCompressImageArray(KeepCaptureWidth, KeepCaptureHeight, TArrayView64<const FColor>(Pixels.GetData(), Pixels.Num()), Png);
			IFileManager::Get().MakeDirectory(*OutputFolder(), true);
			return !Png.IsEmpty() && FFileHelper::SaveArrayToFile(Png, *(OutputFolder() / Name));
		}

		void ArchiveUnsettledPair(const FDriftPair& Pair, const TCHAR* Label)
		{
			if (Pair.Before.IsEmpty() || Pair.After.IsEmpty()) return;
			const FString Prefix = FString::Printf(TEXT("hour%d_%s_unsettled_%s"), Hours[HourIndex], SampleName(), Label);
			const FString Before = Prefix + TEXT("_before.png"), After = Prefix + TEXT("_after.png");
			const auto Result = MakeShared<FJsonObject>();
			Result->SetStringField(TEXT("before"), Before);
			Result->SetStringField(TEXT("after"), After);
			Result->SetNumberField(TEXT("before_frame"), Pair.BeforeFrame);
			Result->SetNumberField(TEXT("after_frame"), Pair.AfterFrame);
			Result->SetNumberField(TEXT("mean_rgb_delta"), Pair.Mean);
			Result->SetBoolField(TEXT("saved"), SavePng(Pair.Before, Before) && SavePng(Pair.After, After));
			SampleEvidence->SetObjectField(Label, Result);
		}

		bool Finish(bool bPassed, const TCHAR* Message)
		{
			if (!bPassed && (Phase == EPhase::Sample || Phase == EPhase::ReadShot))
			{
				ArchiveUnsettledPair(PeakDrift, TEXT("largest_jump"));
				if (LatestDrift.AfterFrame != PeakDrift.AfterFrame) ArchiveUnsettledPair(LatestDrift, TEXT("last_pair"));
			}
			if (UPostProcessComponent* GradeComponent = Grade.Get()) GradeComponent->bEnabled = true;
			if (bPaused && World.IsValid()) UGameplayStatics::SetGamePaused(World.Get(), false);
			RecordMemory(TEXT("finish"));
			Evidence->SetArrayField(TEXT("memory"), Checkpoints);
			Evidence->SetBoolField(TEXT("passed"), bPassed);
			Evidence->SetBoolField(TEXT("cooked"), FPlatformProperties::RequiresCookedData());
			Evidence->SetStringField(TEXT("message"), Message);
			FString Output;
			const auto Writer = TJsonWriterFactory<>::Create(&Output);
			FJsonSerializer::Serialize(Evidence, Writer);
			IFileManager::Get().MakeDirectory(*OutputFolder(), true);
			bPassed &= FFileHelper::SaveStringToFile(Output, *(OutputFolder() / TEXT("walk.json")));
			UE_LOG(LogTemp, Display, TEXT("SCALEBORN_PACKAGED_KEEP_LIGHTING %s %s"), bPassed ? TEXT("PASS") : TEXT("FAIL"), Message);
			FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
			return false;
		}

		bool WaitWorld(UWorld& Game)
		{
			Evidence->SetStringField(TEXT("map"), Game.GetMapName());
			if (Game.GetMapName() != TEXT("LV_PirateBeach"))
				return Finish(false, TEXT("Expected the live PirateBeach persistent map"));
			APlayerController* PC = Game.GetFirstPlayerController();
			ACharacter* Character = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
			if (!Character || !Character->GetCharacterMovement()->IsMovingOnGround()) return true;
			for (TActorIterator<AScalebornFabRegions> It(&Game); It; ++It) { Regions = *It; break; }
			if (!Regions.IsValid()) return true;
			IConsoleVariable* GradeSwitch = IConsoleManager::Get().FindConsoleVariable(TEXT("scaleborn.World.RegionColorGrading"));
			if (!GradeSwitch) return Finish(false, TEXT("Regional grade console variable is unset"));
			GradeSwitch->Set(1, ECVF_SetByConsole);
			if (GradeSwitch->GetInt() != 1) return Finish(false, TEXT("Could not enable grade before entering KeepMarket"));
			Rider = Character;
			Player = PC;
			Character->SetCanBeDamaged(false);
			Character->GetCharacterMovement()->StopMovementImmediately();
			Character->GetCharacterMovement()->SetMovementMode(MOVE_None);
			FVector Staging = AScalebornFabRegions::GetRegionCenter(KeepRegion);
			Staging.Z = FMath::Max(Staging.Z + 13000.0, 28000.0);
			if (!Character->SetActorLocation(Staging, false, nullptr, ETeleportType::TeleportPhysics))
				return Finish(false, TEXT("Could not stage the controlled rider"));
			RecordMemory(TEXT("keep_requested"));
			Phase = EPhase::Region;
			return true;
		}

		bool WaitRegion(UWorld& Game)
		{
			if (!Regions->IsRegionVisible(KeepRegion)) return true;
			const UStaticMeshComponent* Forge = nullptr;
			for (TActorIterator<AActor> It(&Game); It; ++It)
			{
				if (It->ActorHasTag(KeepMarket))
				{
					for (const UStaticMeshComponent* Mesh : TInlineComponentArray<UStaticMeshComponent*>(*It))
					{
						if (!Mesh->GetStaticMesh() || Mesh->GetStaticMesh()->GetFName() != ForgeMesh) continue;
						if (Forge) return Finish(false, TEXT("Found multiple live KeepMarket forge landmarks"));
						Forge = Mesh;
					}
				}
				if (!It->ActorHasTag(TEXT("ScalebornLandscapeEnvironment")) || !It->ActorHasTag(KeepRegion)) continue;
				for (UPostProcessComponent* Component : TInlineComponentArray<UPostProcessComponent*>(*It))
					if (Component->ComponentHasTag(RegionGrade)) Grade = Component;
			}
			if (!Forge || !Grade.IsValid()) return true;
			if (!Grade->bEnabled || Grade->bUnbound) return Finish(false, TEXT("KeepMarket grade is not active and bounded"));
			// Reuse the verified grounded KeepMarket approach marker from the route recorder.
			const FVector Marker(-279881.33, 215287.59, 3776.75);
			FCollisionQueryParams Query(SCENE_QUERY_STAT(KeepMarketLightingFloor), false, Rider.Get());
			Query.AddIgnoredActor(Forge->GetOwner());
			FHitResult Floor;
			if (!Game.LineTraceSingleByObjectType(Floor, Marker + FVector(0, 0, 800), Marker - FVector(0, 0, 950),
				FCollisionObjectQueryParams(ECC_WorldStatic), Query)
				|| !Floor.GetComponent() || Floor.ImpactNormal.Z < .72)
				return Finish(false, TEXT("Recorded approach marker did not return walkable live collision"));
			SurveyFloor = Floor.GetComponent();
			const FRotator Facing = (Forge->GetComponentLocation() - Floor.ImpactPoint).GetSafeNormal2D().Rotation();
			const FVector Center = Floor.ImpactPoint + FVector(0, 0, Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.2);
			if (!Rider->TeleportTo(Center, Facing)) return Finish(false, TEXT("Could not reach the physical approach marker"));
			Rider->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
			Player->SetControlRotation(FRotator(-8.0, Facing.Yaw, 0.0));
			Evidence->SetStringField(TEXT("forge_component"), Forge->GetPathName());
			Evidence->SetStringField(TEXT("forge_mesh"), Forge->GetStaticMesh()->GetPathName());
			Evidence->SetArrayField(TEXT("survey_floor_cm"), VectorValues(Floor.ImpactPoint));
			Evidence->SetStringField(TEXT("regional_stream"), Regions->GetStreamingStatus(KeepRegion));
			RecordMemory(TEXT("keep_visible"));
			Phase = EPhase::Ground;
			return true;
		}

		bool WaitGround(UWorld& Game)
		{
			const UCharacterMovementComponent& Move = *Rider->GetCharacterMovement();
			if (!Move.IsMovingOnGround()) return true;
			if (!SurveyFloor.IsValid() || Move.CurrentFloor.HitResult.GetComponent() != SurveyFloor.Get())
				return Finish(false, TEXT("The character movement floor did not match the surveyed component"));
			if (++ReadyFrames < 18 || !Player->PlayerCameraManager) return true;
			View = Player->PlayerCameraManager->GetCameraCacheView();
			if (FVector::DistSquared(View.Location, Rider->GetActorLocation()) > FMath::Square(1200.0))
				return Finish(false, TEXT("Player view was still at the streaming staging point"));
			float Distance = FLT_MAX;
			Grade->EncompassesPoint(View.Location, 0.f, &Distance);
			Evidence->SetArrayField(TEXT("camera_cm"), VectorValues(View.Location));
			Evidence->SetNumberField(TEXT("grade_distance_cm"), Distance == FLT_MAX ? -1. : Distance);
			Evidence->SetNumberField(TEXT("grade_radius_cm"), Grade->BlendRadius);
			Evidence->SetNumberField(TEXT("grade_weight"), Grade->BlendWeight);
			const UBoxComponent* Bounds = Cast<UBoxComponent>(Grade->GetAttachParent());
			if (!Bounds) return Finish(false, TEXT("The bounded grade is missing its box shape"));
			Evidence->SetArrayField(TEXT("grade_box_center_cm"), VectorValues(Bounds->Bounds.Origin));
			Evidence->SetArrayField(TEXT("grade_box_extent_cm"), VectorValues(Bounds->Bounds.BoxExtent));
			Evidence->SetBoolField(TEXT("camera_in_grade_box"), Bounds->Bounds.GetBox().IsInsideOrOn(View.Location));
			Evidence->SetBoolField(TEXT("grade_physics_state"), Bounds->IsPhysicsStateCreated());
			Evidence->SetNumberField(TEXT("grade_collision_mode"), int32(Bounds->GetCollisionEnabled()));
			if (!Bounds->IsPhysicsStateCreated() || Bounds->GetCollisionEnabled() != ECollisionEnabled::NoCollision)
				return Finish(false, TEXT("Regional color grade has no registered collisionless shape"));
			if (!FMath::IsNearlyZero(Distance, .5f) || Grade->BlendWeight <= 0.f)
				return Finish(false, TEXT("The grounded camera did not receive the full KeepMarket grade"));
			const FVector Top(View.Location.X, View.Location.Y, Bounds->Bounds.GetBox().Max.Z);
			float InsideBlend = FLT_MAX, OutsideBlend = 0.f;
			Grade->EncompassesPoint(Top + FVector::UpVector * (Grade->BlendRadius * .5), 0.f, &InsideBlend);
			Grade->EncompassesPoint(Top + FVector::UpVector * (Grade->BlendRadius + 100.), 0.f, &OutsideBlend);
			Evidence->SetNumberField(TEXT("grade_half_blend_distance_cm"), InsideBlend == FLT_MAX ? -1. : InsideBlend);
			Evidence->SetBoolField(TEXT("outside_grade_blend_is_unaffected"), OutsideBlend == FLT_MAX);
			if (!FMath::IsNearlyEqual(InsideBlend, Grade->BlendRadius * .5f, 2.f) || OutsideBlend != FLT_MAX)
				return Finish(false, TEXT("Regional color grade did not taper past its visible bounds"));

			const FVector Above = Top + FVector::UpVector * 1000.;
			const FVector Below = Top - FVector::UpVector * 1000.;
			FCollisionQueryParams GradeTest(SCENE_QUERY_STAT(KeepMarketGradePolicy), false, Rider.Get());
			const bool bObjectHit = Game.LineTraceTestByObjectType(Above, Below,
				FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), GradeTest);
			const bool bVisibilityHit = Game.LineTraceTestByChannel(Above, Below, ECC_Visibility, GradeTest);
			const auto* Capsule = Rider->GetCapsuleComponent();
			FCollisionResponseParams RiderResponse;
			Capsule->InitSweepCollisionParams(GradeTest, RiderResponse);
			const bool bRiderHit = Game.SweepTestByChannel(Above, Below, FQuat::Identity, Capsule->GetCollisionObjectType(),
				FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight()),
				GradeTest, RiderResponse);
			Evidence->SetBoolField(TEXT("grade_upper_boundary_scene_queries_clear"), !bObjectHit && !bVisibilityHit && !bRiderHit);
			if (bObjectHit || bVisibilityHit || bRiderHit)
				return Finish(false, TEXT("The grade boundary was obstructed in gameplay scene queries"));
			for (TActorIterator<ADirectionalLight> It(&Game); It; ++It)
			{
				if (It->GetLevel() != Game.PersistentLevel || It->IsHidden() || !It->GetLightComponent()->IsVisible()) continue;
				if (Sun.IsValid()) return Finish(false, TEXT("Multiple visible persistent directional lights"));
				Sun = *It;
			}
			if (!Sun.IsValid()) return Finish(false, TEXT("Persistent sun is missing"));
			FActorSpawnParameters Params;
			Params.ObjectFlags |= RF_Transient;
			Capture = Game.SpawnActor<ASceneCapture2D>(View.Location, View.Rotation, Params);
			if (!Capture.IsValid()) return Finish(false, TEXT("Could not create the fixture capture"));
			USceneCaptureComponent2D& Camera = *Capture->GetCaptureComponent2D();
			ViewObserver = FSceneViewExtensions::NewExtension<FLightingViewObserver>();
			Camera.TextureTarget = UKismetRenderingLibrary::CreateRenderTarget2D(&Game, KeepCaptureWidth, KeepCaptureHeight, RTF_RGBA8_SRGB);
			if (!Camera.TextureTarget) return Finish(false, TEXT("Could not acquire the persistent capture target"));
			ViewObserver->SetTarget(Camera.TextureTarget->GameThread_GetRenderTargetResource());
			Camera.bCaptureEveryFrame = false;
			Camera.bCaptureOnMovement = false;
			Camera.bAlwaysPersistRenderingState = true;
			Camera.CaptureSource = SCS_FinalColorLDR;
			Camera.FOVAngle = View.FOV;
			Camera.PostProcessBlendWeight = 1.f;
			Camera.PostProcessSettings.bOverride_AutoExposureMethod = true;
			Camera.PostProcessSettings.AutoExposureMethod = AEM_Manual;
			Camera.PostProcessSettings.bOverride_AutoExposureBias = true;
			Camera.PostProcessSettings.AutoExposureBias = 0.f;
			Camera.PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
			Camera.PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
			Evidence->SetStringField(TEXT("camera_rotation"), View.Rotation.ToString());
			Evidence->SetArrayField(TEXT("rider_cm"), VectorValues(Rider->GetActorLocation()));
			Evidence->SetStringField(TEXT("floor_component"), SurveyFloor->GetPathName());
			Evidence->SetNumberField(TEXT("fov_deg"), View.FOV);
			Evidence->SetNumberField(TEXT("fixed_exposure_ev"), 0.0);
			Evidence->SetNumberField(TEXT("width"), KeepCaptureWidth);
			Evidence->SetNumberField(TEXT("height"), KeepCaptureHeight);
			FVector2D Viewport = FVector2D::ZeroVector;
			if (GEngine->GameViewport) GEngine->GameViewport->GetViewportSize(Viewport);
			Evidence->SetArrayField(TEXT("viewport_px"), { MakeShared<FJsonValueNumber>(Viewport.X), MakeShared<FJsonValueNumber>(Viewport.Y) });
			RecordMemory(TEXT("grounded_camera"));
			return SetHour();
		}

		bool SetHour()
		{
			IConsoleVariable* Clock = IConsoleManager::Get().FindConsoleVariable(TEXT("scaleborn.WorldHour"));
			if (!Clock) return Finish(false, TEXT("World clock override is unset"));
			Clock->Set(static_cast<float>(Hours[HourIndex]), ECVF_SetByConsole);
			if (!FMath::IsNearlyEqual(Clock->GetFloat(), static_cast<float>(Hours[HourIndex])))
				return Finish(false, TEXT("Could not set the requested world hour"));
			ReadyFrames = 0;
			Capture->GetCaptureComponent2D()->bCameraCutThisFrame = true;
			RenderedFramesAtHourStart = ViewObserver->RenderedCaptureFrames();
			HourStarted = FPlatformTime::Seconds();
			Phase = EPhase::Hour;
			return true;
		}

		bool WaitHour(UWorld& Game)
		{
			const double ExpectedZ = -FMath::Sin(FMath::DegreesToRadians((Hours[HourIndex] - 6) * 15.0));
			const double SunZ = Sun->GetActorForwardVector().Z;
			const double Now = FPlatformTime::Seconds();
			if (Now - HourStarted > SkyWarmTimeoutSeconds)
			{
				Evidence->SetNumberField(TEXT("timed_out_hour"), Hours[HourIndex]);
				Evidence->SetNumberField(TEXT("unpaused_sky_warm_frames"), ReadyFrames);
				Evidence->SetNumberField(TEXT("capture_views_rendered"), ViewObserver->RenderedCaptureFrames() - RenderedFramesAtHourStart);
				return Finish(false, *FString::Printf(TEXT("Sky and capture history did not warm at hour %d"), Hours[HourIndex]));
			}
			if (Game.IsPaused() || ScalebornCamps::DayHour(Game) != Hours[HourIndex] || FMath::Abs(SunZ - ExpectedZ) > .02)
			{
				ReadyFrames = 0;
				return true;
			}
			// The main viewport and the capture have separate Lumen and exposure histories.
			if (RenderCaptureFrame(false))
			{
				if (ReadyFrames == 0) SkyWarmStarted = Now;
				++ReadyFrames;
			}
			if (ReadyFrames < SkyWarmFrames || Now - SkyWarmStarted < SkyWarmSeconds) return true;
			int32 Directional = 0, Skylights = 0, NearLights = 0;
			for (TActorIterator<ADirectionalLight> It(&Game); It; ++It)
				Directional += !It->IsHidden() && It->GetLightComponent()->IsVisible() && It->GetLightComponent()->Intensity > 0.f;
			for (TActorIterator<ASkyLight> It(&Game); It; ++It)
				Skylights += !It->IsHidden() && It->GetLightComponent()->IsVisible() && It->GetLightComponent()->Intensity > 0.f;
			for (TActorIterator<AActor> It(&Game); It; ++It)
			{
				if (It->IsHidden()) continue;
				for (const ULocalLightComponent* Light : TInlineComponentArray<ULocalLightComponent*>(*It))
					NearLights += Light->IsVisible() && Light->Intensity > 0.f
						&& FVector::DistSquared(Light->GetComponentLocation(), View.Location) < FMath::Square(Light->AttenuationRadius);
			}
			HourEvidence = MakeShared<FJsonObject>();
			HourEvidence->SetNumberField(TEXT("clock"), Hours[HourIndex]);
			HourEvidence->SetNumberField(TEXT("expected_sun_z"), ExpectedZ);
			HourEvidence->SetNumberField(TEXT("actual_sun_z"), SunZ);
			HourEvidence->SetNumberField(TEXT("active_directional"), Directional);
			HourEvidence->SetNumberField(TEXT("active_skylights"), Skylights);
			HourEvidence->SetNumberField(TEXT("near_active_local_lights"), NearLights);
			HourEvidence->SetNumberField(TEXT("unpaused_sky_warm_frames"), ReadyFrames);
			HourEvidence->SetNumberField(TEXT("unpaused_sky_warm_seconds"), Now - SkyWarmStarted);
			Shots = MakeShared<FJsonObject>();
			HourEvidence->SetObjectField(TEXT("captures"), Shots);
			Evidence->SetObjectField(FString::Printf(TEXT("hour%d"), Hours[HourIndex]), HourEvidence);
			FrozenSunZ = SunZ;
			Variant = 0;
			return BeginSampling();
		}

		const TCHAR* SampleName() const { return bPaused ? Variants[Variant] : TEXT("unpaused_warmup"); }

		bool BeginSampling()
		{
			Grade->bEnabled = !bPaused || GradeEnabled[Variant];
			Readbacks = StablePairs = 0;
			StablePairDrift = {};
			PeakDrift = LatestDrift = {};
			PreviousPixels.Reset();
			LastFrozenRawPixels.Reset();
			FrozenPixelSums.Reset();
			FrozenSampleFrames.Reset();
			SampleHistory.Reset();
			SampleEvidence = MakeShared<FJsonObject>();
			SampleEvidence->SetBoolField(TEXT("settled"), false);
			SampleEvidence->SetNumberField(TEXT("frame_gap"), SampleFrameGap);
			SampleEvidence->SetNumberField(TEXT("raw_images_per_readback"), bPaused ? FrozenImagesPerReadback : 1);
			SampleEvidence->SetNumberField(TEXT("mean_limit"), bPaused ? FrozenMeanLimit : WarmMeanLimit);
			SampleEvidence->SetNumberField(TEXT("changed_fraction_limit"), bPaused ? FrozenChangedFractionLimit : WarmChangedFractionLimit);
			HourEvidence->SetObjectField(FString(SampleName()) + TEXT("_stability"), SampleEvidence);
			SamplingStarted = FPlatformTime::Seconds();
			Phase = EPhase::Sample;
			return true;
		}

		bool SampleStillValid(UWorld& Game)
		{
			if (Game.IsPaused() != bPaused || (bPaused && Game.GetTimeSeconds() != FrozenTime)
				|| ScalebornCamps::DayHour(Game) != Hours[HourIndex]
				|| !FMath::IsNearlyEqual(Sun->GetActorForwardVector().Z, FrozenSunZ, 1.e-6)
				|| static_cast<bool>(Grade->bEnabled) != (!bPaused || GradeEnabled[Variant]))
				return Finish(false, TEXT("Clock, sun, pause, or grade changed during sampling"));
			return true;
		}

		bool FreezeComparisonScene(UWorld& Game, bool bLiveViewSettled)
		{
			if (!bLiveViewSettled)
			{
				ArchiveUnsettledPair(PeakDrift, TEXT("largest_jump"));
				if (LatestDrift.AfterFrame != PeakDrift.AfterFrame) ArchiveUnsettledPair(LatestDrift, TEXT("last_pair"));
			}
			if (!UGameplayStatics::SetGamePaused(&Game, true)) return Finish(false, TEXT("Could not freeze the warmed game scene"));
			bPaused = true;
			FrozenTime = Game.GetTimeSeconds();
			HourEvidence->SetBoolField(TEXT("grade_comparison_uses_paused_world"), true);
			HourEvidence->SetBoolField(TEXT("live_view_settled"), bLiveViewSettled);
			HourEvidence->SetNumberField(TEXT("frozen_world_time_s"), FrozenTime);
			return BeginSampling();
		}

		bool RenderCaptureFrame(bool bMeasure)
		{
			if (LastCaptureFrame == GFrameCounter) return false;
			if (bMeasure)
			{
				if (bObserveOccluders && (!bPaused || FrozenSampleFrames.Num() == FrozenImagesPerReadback - 1))
					OccluderSample = ObserveOccluders(*World.Get(), View);
				ViewObserver->Arm();
			}
			Capture->GetCaptureComponent2D()->CaptureScene();
			LastCaptureFrame = GFrameCounter;
			return true;
		}

		bool StartSample(UWorld& Game)
		{
			if (!SampleStillValid(Game)) return false;
			if (FrozenSampleFrames.IsEmpty() && (FPlatformTime::Seconds() - SamplingStarted > SampleTimeoutSeconds || Readbacks >= MaxReadbacks))
			{
				// Save live variation independently. Grade isolation requires identical world state and
				// same-grade stability while paused, with every original actor still visible.
				if (!bPaused && Readbacks >= RequiredStablePairs + 1) return FreezeComparisonScene(Game, false);
				return Finish(false, *FString::Printf(TEXT("Renderer did not settle at hour %d (%s) after %d readbacks"),
					Hours[HourIndex], SampleName(), Readbacks));
			}
			if (Readbacks > 0 && FrozenSampleFrames.IsEmpty() && GFrameCounter - SampleFrame < SampleFrameGap)
			{
				RenderCaptureFrame(false);
				return true;
			}
			if (!RenderCaptureFrame(true)) return true;
			SampleFrame = GFrameCounter;
			FramesLeft = 2;
			Phase = EPhase::ReadShot;
			return true;
		}

		bool IntegrateFrozenImage(TArray<FColor>& Pixels, const TSharedRef<FJsonObject>& Sample)
		{
			if (!bPaused) return true;
			if (FrozenSampleFrames.IsEmpty()) FrozenPixelSums.SetNumZeroed(Pixels.Num());
			FrozenSampleFrames.Add(MakeShared<FJsonValueNumber>(SampleFrame));
			for (int32 Index = 0; Index < Pixels.Num(); ++Index)
			{
				const FColor& Pixel = Pixels[Index];
				FrozenPixelSums[Index] += FIntVector(Pixel.R, Pixel.G, Pixel.B);
			}
			if (FrozenSampleFrames.Num() < FrozenImagesPerReadback) return false;

			Sample->SetArrayField(TEXT("raw_image_frames"), FrozenSampleFrames);
			LastFrozenRawPixels = Pixels;
			for (int32 Index = 0; Index < Pixels.Num(); ++Index)
			{
				const FIntVector Rounded = (FrozenPixelSums[Index] + FIntVector(FrozenImagesPerReadback / 2)) / FrozenImagesPerReadback;
				Pixels[Index] = FColor(Rounded.X, Rounded.Y, Rounded.Z, 255);
			}
			FrozenSampleFrames.Reset();
			FrozenPixelSums.Reset();
			return true;
		}

		bool ReadShot(UWorld& Game)
		{
			if (!SampleStillValid(Game)) return false;
			if (FramesLeft-- > 0) return true;
			TArray<FColor> Pixels;
			if (!UKismetRenderingLibrary::ReadRenderTarget(&Game, Capture->GetCaptureComponent2D()->TextureTarget, Pixels)
				|| Pixels.Num() != KeepCaptureWidth * KeepCaptureHeight)
				return Finish(false, TEXT("The game render target did not return a complete image"));
			for (FColor& Pixel : Pixels)
			{
				Pixel.A = 255;
			}
			if (!Algo::AnyOf(Pixels, [&](const FColor& Pixel) { return Pixel != Pixels[0]; }))
				return Finish(false, TEXT("The game render target did not return varied scene colors"));
			const auto Sample = MakeShared<FJsonObject>();
			Sample->SetNumberField(TEXT("frame"), SampleFrame);
			Sample->SetNumberField(TEXT("world_time_s"), Game.GetTimeSeconds());
			Sample->SetNumberField(TEXT("elapsed_s"), FPlatformTime::Seconds() - SamplingStarted);
			if (OccluderSample.IsValid()) Sample->SetObjectField(TEXT("animated_occluders"), OccluderSample);
			const TOptional<FEffectiveLightingView> Effective = ViewObserver->Snapshot();
			const int32 CaptureFrames = ViewObserver->RenderedCaptureFrames() - RenderedFramesAtHourStart;
			Sample->SetNumberField(TEXT("capture_views_rendered"), CaptureFrames);
			if (!bPaused && Readbacks == 0)
				HourEvidence->SetNumberField(TEXT("capture_views_before_first_unpaused_readback"), CaptureFrames - 1);
			bool bEffectiveSettingsMatch = false;
			if (Effective)
			{
				const auto& Contrast = Effective->HighlightContrast;
				const FVector4 ExpectedContrast = Grade->Settings.ColorContrastHighlights;
				const auto ViewReport = MakeShared<FJsonObject>();
				ViewReport->SetArrayField(TEXT("highlight_contrast"), VectorValues(FVector(Contrast.X, Contrast.Y, Contrast.Z)));
				ViewReport->SetBoolField(TEXT("manual_exposure"), Effective->ExposureMethod == AEM_Manual);
				ViewReport->SetNumberField(TEXT("exposure_bias"), Effective->ExposureBias);
				ViewReport->SetBoolField(TEXT("physical_exposure"), Effective->bPhysicalExposure);
				ViewReport->SetNumberField(TEXT("local_highlight_scale"), Effective->LocalHighlight);
				ViewReport->SetNumberField(TEXT("local_shadow_scale"), Effective->LocalShadow);
				ViewReport->SetBoolField(TEXT("has_view_history"), Effective->bHasViewState);
			ViewReport->SetBoolField(TEXT("lumen_gi"), Effective->bLumenGI);
			ViewReport->SetBoolField(TEXT("lumen_reflections"), Effective->bLumenReflections);
				ViewReport->SetBoolField(TEXT("rendered"), Effective->bRendered);
				ViewReport->SetNumberField(TEXT("last_eye_exposure"), Effective->EyeExposure);
				ViewReport->SetNumberField(TEXT("last_average_scene_luminance"), Effective->AverageSceneLuminance);
			ViewReport->SetNumberField(TEXT("view_real_time_s"), Effective->ViewRealTime);
				Sample->SetObjectField(TEXT("effective_view"), ViewReport);
				bEffectiveSettingsMatch = Effective->bRendered && Effective->ExposureMethod == AEM_Manual
					&& FMath::IsNearlyZero(Effective->ExposureBias) && !Effective->bPhysicalExposure
					&& Contrast.Equals(ExpectedContrast, .002) == static_cast<bool>(Grade->bEnabled);
			}
			Sample->SetBoolField(TEXT("effective_view_matches"), bEffectiveSettingsMatch);
			if (!bPaused && Readbacks == 0 && CaptureFrames <= SkyWarmFrames)
				return Finish(false, TEXT("The dedicated capture did not render its warm-up frames"));
			if (!bEffectiveSettingsMatch)
			{
				const FString Name = FString::Printf(TEXT("hour%d_%s_effective_view_mismatch.png"), Hours[HourIndex], SampleName());
				if (SavePng(Pixels, Name)) Sample->SetStringField(TEXT("mismatch_image"), Name);
				SampleHistory.Add(MakeShared<FJsonValueObject>(Sample));
				SampleEvidence->SetArrayField(TEXT("readbacks"), SampleHistory);
				return Finish(false, TEXT("The rendered view did not use the intended grade and exposure"));
			}
			if (!IntegrateFrozenImage(Pixels, Sample))
			{
				Phase = EPhase::Sample;
				return true;
			}
			++Readbacks;
			int64 ColorTotal = 0;
			for (const FColor& Pixel : Pixels) ColorTotal += Pixel.R + Pixel.G + Pixel.B;
			Sample->SetNumberField(TEXT("mean_rgb_value"), double(ColorTotal) / (3. * Pixels.Num()));
			if (!PreviousPixels.IsEmpty())
			{
				const FPixelDrift Drift = CompareReadbacks(PreviousPixels, Pixels);
				LatestDrift = { PreviousPixels, Pixels, PreviousReadFrame, SampleFrame, Drift.Mean };
				if (PeakDrift.Before.IsEmpty() || Drift.Mean > PeakDrift.Mean) PeakDrift = LatestDrift;
				Sample->SetNumberField(TEXT("mean_rgb_delta"), Drift.Mean);
				Sample->SetNumberField(TEXT("pixels_over_4"), Drift.Changed);
				if (Drift.Mean <= (bPaused ? FrozenMeanLimit : WarmMeanLimit)
					&& Drift.Changed <= Pixels.Num() * (bPaused ? FrozenChangedFractionLimit : WarmChangedFractionLimit))
				{
					++StablePairs;
					StablePairDrift.Mean = FMath::Max(StablePairDrift.Mean, Drift.Mean);
					StablePairDrift.Changed = FMath::Max(StablePairDrift.Changed, Drift.Changed);
				}
				else
				{
					StablePairs = 0;
					StablePairDrift = {};
				}
			}
			Sample->SetNumberField(TEXT("consecutive_stable_pairs"), StablePairs);
			SampleHistory.Add(MakeShared<FJsonValueObject>(Sample));
			SampleEvidence->SetArrayField(TEXT("readbacks"), SampleHistory);
			if (StablePairs < RequiredStablePairs)
			{
				PreviousReadFrame = SampleFrame;
				PreviousPixels = MoveTemp(Pixels);
				Phase = EPhase::Sample;
				return true;
			}
			SampleEvidence->SetBoolField(TEXT("settled"), true);
			SampleEvidence->SetNumberField(TEXT("accepted_max_mean_rgb_delta"), StablePairDrift.Mean);
			SampleEvidence->SetNumberField(TEXT("accepted_max_pixels_over_4"), StablePairDrift.Changed);
			if (!bPaused) return FreezeComparisonScene(Game, true);
			const FString Name = FString::Printf(TEXT("hour%d_%s.png"), Hours[HourIndex], Variants[Variant]);
			const FString RawName = FString::Printf(TEXT("hour%d_%s_single_frame.png"), Hours[HourIndex], Variants[Variant]);
			if (!SavePng(Pixels, Name) || !SavePng(LastFrozenRawPixels, RawName))
				return Finish(false, TEXT("Could not save synchronized pixel readback"));
			const auto Shot = MakeShared<FJsonObject>();
			Shot->SetStringField(TEXT("filename"), Name);
			Shot->SetStringField(TEXT("single_frame_filename"), RawName);
			Shot->SetNumberField(TEXT("raw_images_per_readback"), FrozenImagesPerReadback);
			Shot->SetBoolField(TEXT("grade_enabled"), GradeEnabled[Variant]);
			Shot->SetNumberField(TEXT("world_time_s"), FrozenTime);
			Shot->SetNumberField(TEXT("clock"), Hours[HourIndex]);
			Shot->SetNumberField(TEXT("sun_z"), FrozenSunZ);
			Shot->SetNumberField(TEXT("pixels_read"), Pixels.Num());
			Shot->SetNumberField(TEXT("same_state_max_mean_rgb_delta"), StablePairDrift.Mean);
			Shots->SetObjectField(Variants[Variant], Shot);
			if (++Variant < UE_ARRAY_COUNT(Variants)) return BeginSampling();
			RecordMemory(HourIndex == 0 ? TEXT("noon_captured") : TEXT("night_captured"));
			UGameplayStatics::SetGamePaused(&Game, false);
			bPaused = false;
			if (++HourIndex == UE_ARRAY_COUNT(Hours)) return Finish(true, TEXT("Cooked KeepMarket returned both frozen grade comparisons"));
			return SetHour();
		}

		bool Tick()
		{
			if (FPlatformTime::Seconds() - Started > 240.0) return Finish(false, TEXT("KeepMarket capture timed out"));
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
			if (Phase != EPhase::World && (!Player.IsValid() || !Rider.IsValid() || !Regions.IsValid() || Player->GetPawn() != Rider.Get()))
				return Finish(false, TEXT("The controlled pawn or original region stream was lost"));
			if (Phase >= EPhase::Ground
				&& (!Grade.IsValid() || !Regions->IsRegionVisible(KeepRegion)))
				return Finish(false, TEXT("KeepMarket or the live bounded grade was lost"));
			if (Phase >= EPhase::Hour && (!Sun.IsValid() || !Capture.IsValid()))
				return Finish(false, TEXT("The live lighting components were lost"));
			switch (Phase)
			{
			case EPhase::World: return WaitWorld(*Game);
			case EPhase::Region: return WaitRegion(*Game);
			case EPhase::Ground: return WaitGround(*Game);
			case EPhase::Hour: return WaitHour(*Game);
			case EPhase::Sample: return StartSample(*Game);
			case EPhase::ReadShot: return ReadShot(*Game);
			default: return Finish(false, TEXT("Unknown capture state"));
			}
		}
	};

	void RunPackagedLightingProbe(const TArray<FString>& Args, UWorld* Game)
	{
		if (!HasLightingFixtureProfile(Args))
		{
			UE_LOG(LogTemp, Warning, TEXT("SCALEBORN_PACKAGED_KEEP_LIGHTING refused non-isolated Saved directory"));
			return;
		}
		const auto Probe = MakeShared<FPackagedLightingProbe>();
		if (!FPlatformProperties::RequiresCookedData() || FParse::Param(FCommandLine::Get(), TEXT("nullrhi")))
		{
			Probe->Finish(false, TEXT("Use a rendered Windows packaged Development executable"));
			return;
		}
		if (Game && Game->WorldType == EWorldType::Game) Probe->World = Game;
		Probe->RecordMemory(TEXT("fixture_start"));
		FTSTicker::GetCoreTicker().AddTicker(TEXT("ScalebornPackagedKeepLighting"), 0.f, [Probe](float) { return Probe->Tick(); });
	}

	FAutoConsoleCommandWithWorldAndArgs PackagedKeepLighting(TEXT("scaleborn.TestPackagedKeepLighting"),
		TEXT("Capture frozen noon/night KeepMarket grade pairs with an isolated cooked fixture profile."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunPackagedLightingProbe));
}
#endif
