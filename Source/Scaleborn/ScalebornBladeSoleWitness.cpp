#include "CoreMinimal.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "BoneWeights.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkinnedMeshComponent.h"
#include "Engine/SkinnedAsset.h"
#include "Engine/SkinnedAssetCommon.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ReferenceSkeleton.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkinWeightVertexBuffer.h"

namespace ScalebornBladeSoleWitness
{
	static constexpr uint32 BootVertexCount = 4444;
	static constexpr const TCHAR* BootAssetPath = TEXT("/Game/XANDRA/Characters/F3/Fantasy/Warriors/Models/SK_F3_Feet_Warrior_Elaine.SK_F3_Feet_Warrior_Elaine");

	static ACharacter* GetFixtureRider(UWorld* World)
	{
		if (!IsInGameThread() || !World || World->WorldType != EWorldType::PIE || !World->HasBegunPlay()
			|| World->GetNumPlayerControllers() != 1) return nullptr;

		const TCHAR* CommandLine = FCommandLine::Get();
		FString Slot;
		FString Profile;
		if (!FParse::Param(CommandLine, TEXT("nop4"))
			|| !FParse::Value(CommandLine, TEXT("ScalebornFixtureSlot="), Slot)
			|| !Slot.StartsWith(TEXT("PlanPilot_")) || Slot.Len() != 18
			|| !FParse::Value(CommandLine, TEXT("UserDir="), Profile) || FPaths::IsRelative(Profile)) return nullptr;

		for (TCHAR Digit : Slot.Right(8))
		{
			if (!FChar::IsDigit(Digit) && (Digit < TEXT('a') || Digit > TEXT('f'))) return nullptr;
		}
		for (const TCHAR* Option : { TEXT("ScalebornBladePreview="), TEXT("ScalebornBladePreviewMetadata="),
			TEXT("ScalebornBladeSoleProbe=") })
		{
			FString OptIn;
			if (!FParse::Value(CommandLine, Option, OptIn) || OptIn != Slot) return nullptr;
		}

		const auto SameDirectory = [](FString Left, FString Right)
		{
			FPaths::NormalizeDirectoryName(Left);
			FPaths::NormalizeDirectoryName(Right);
			return FPaths::IsSamePath(Left, Right);
		};
		if (!SameDirectory(Profile, FPaths::ProjectUserDir())
			|| !SameDirectory(FPaths::GetPath(Profile), FPlatformProcess::UserTempDir())
			|| !SameDirectory(FPaths::Combine(Profile, TEXT("Saved")), FPaths::ProjectSavedDir())
			|| !FPaths::GetCleanFilename(Profile).StartsWith(TEXT("ScalebornBlade-single_blade_walk_"))) return nullptr;

		APlayerController* Controller = World->GetFirstPlayerController();
		return Controller && Controller->IsLocalController() ? Cast<ACharacter>(Controller->GetPawn()) : nullptr;
	}

	static int32 ResolveMaterialIndex(const USkinnedAsset& Asset, int32 LOD, int32 Index, int32 DefaultMaterial)
	{
		// The raster scene proxy applies the LOD remap before testing hidden materials.
		const FSkeletalMeshLODInfo* LODInfo = Asset.GetLODInfo(LOD);
		if (LODInfo && LODInfo->LODMaterialMap.IsValidIndex(Index))
		{
			const int32 MappedIndex = LODInfo->LODMaterialMap[Index];
			if (Asset.IsValidMaterialIndex(MappedIndex)) return MappedIndex;
		}
		return DefaultMaterial;
	}

	static void LogMeshSections(USkinnedMeshComponent& Component)
	{
		const USkinnedAsset* Asset = Component.GetSkinnedAsset();
		const FSkeletalMeshRenderData* RenderData = Component.GetSkeletalMeshRenderData();
		const int32 LOD = Component.GetPredictedLODLevel();
		if (!Asset || !RenderData || !RenderData->LODRenderData.IsValidIndex(LOD)) return;

		const FSkeletalMeshLODRenderData& LODData = RenderData->LODRenderData[LOD];
		for (int32 Index = 0; Index < LODData.RenderSections.Num(); ++Index)
		{
			const FSkelMeshRenderSection& Section = LODData.RenderSections[Index];
			if (!Section.IsValid()) continue;

			const int32 MaterialIndex = ResolveMaterialIndex(*Asset, LOD, Index, Section.MaterialIndex);
			if (!Component.IsMaterialSectionShown(MaterialIndex, LOD)) continue;

			const UMaterialInterface* Material = Component.GetMaterial(MaterialIndex);
			const FString MaterialPath = Material ? Material->GetPathName() : TEXT("none");
			UE_LOG(LogTemp, Display,
				TEXT("SOLE_SECTION frame=%llu component=%s asset=%s lod=%d section=%d material=%s base=%u count=%u caveat=predicted_lod"),
				static_cast<unsigned long long>(GFrameCounter), *Component.GetPathName(), *Asset->GetPathName(),
				LOD, Index, *MaterialPath, Section.BaseVertexIndex, Section.NumVertices);
		}
	}

	static void ExportBootReference(USkinnedMeshComponent& Boot, const USkinnedMeshComponent& Driver)
	{
		const USkinnedAsset* Asset = Boot.GetSkinnedAsset();
		const FSkeletalMeshRenderData* RenderData = Boot.GetSkeletalMeshRenderData();
		if (!Asset || Boot.GetPredictedLODLevel() != 0 || !RenderData || !RenderData->LODRenderData.IsValidIndex(0)
			|| !RenderData->LODRenderData[0].RenderSections.IsValidIndex(0))
		{
			UE_LOG(LogTemp, Error, TEXT("BOOT_EXPORT_REJECT predicted LOD or section unavailable"));
			return;
		}

		const FSkeletalMeshLODRenderData& Data = RenderData->LODRenderData[0];
		const FSkelMeshRenderSection& Section = Data.RenderSections[0];
		const int32 MaterialIndex = ResolveMaterialIndex(*Asset, 0, 0, Section.MaterialIndex);
		const FSkinWeightVertexBuffer* Weights = Boot.GetSkinWeightBuffer(0);
		if (!Data.MultiSizeIndexContainer.IsIndexBufferValid())
		{
			UE_LOG(LogTemp, Error, TEXT("BOOT_EXPORT_REJECT section index buffer unavailable"));
			return;
		}
		const FRawStaticIndexBuffer16or32Interface* Indices = Data.MultiSizeIndexContainer.GetIndexBuffer();
		const uint64 IndexEnd = uint64(Section.BaseIndex) + uint64(Section.NumTriangles) * 3;
		const FPositionVertexBuffer& Positions = Data.StaticVertexBuffers.PositionVertexBuffer;
		if (!Section.IsValid() || !Boot.IsMaterialSectionShown(MaterialIndex, 0)
			|| Section.BaseVertexIndex != 0 || Section.NumVertices != BootVertexCount || Positions.GetNumVertices() < BootVertexCount
			|| !Positions.GetVertexData() || !Weights || Weights->GetNumVertices() != Data.GetNumVertices()
			|| !Weights->GetDataVertexBuffer()->GetWeightData()
			|| (Weights->GetVariableBonesPerVertex() && !Weights->GetLookupVertexBuffer()->GetLookupData())
			|| !Indices || !Indices->GetNeedsCPUAccess()
			|| IndexEnd > uint64(Indices->Num()))
		{
			UE_LOG(LogTemp, Error, TEXT("BOOT_EXPORT_REJECT section geometry or CPU buffers unavailable"));
			return;
		}

		const FReferenceSkeleton& Skeleton = Asset->GetRefSkeleton();
		TArray<FString> VertexWeights;
		VertexWeights.SetNum(BootVertexCount);
		for (uint32 Vertex = 0; Vertex < BootVertexCount; ++Vertex)
		{
			double Sum = 0.0;
			FString& NamesAndWeights = VertexWeights[Vertex];
			for (uint32 Influence = 0; Influence < Weights->GetMaxBoneInfluences(); ++Influence)
			{
				const uint16 RawWeight = Weights->GetBoneWeight(Vertex, Influence);
				if (!RawWeight) continue;
				const int32 LocalBone = Weights->GetBoneIndex(Vertex, Influence);
				if (!Section.BoneMap.IsValidIndex(LocalBone) || !Skeleton.IsValidIndex(Section.BoneMap[LocalBone]))
				{
					UE_LOG(LogTemp, Error, TEXT("BOOT_EXPORT_REJECT invalid skin bone on vertex %u"), Vertex);
					return;
				}
				const double Weight = RawWeight * UE::AnimationCore::InvMaxRawBoneWeightFloat;
				const FString Bone = Skeleton.GetBoneName(Section.BoneMap[LocalBone]).ToString();
				NamesAndWeights += FString::Printf(TEXT("%s%s:%.9f"), NamesAndWeights.IsEmpty() ? TEXT("") : TEXT(","), *Bone, Weight);
				Sum += Weight;
			}
			if (Positions.VertexPosition(Vertex).ContainsNaN() || !FMath::IsNearlyEqual(Sum, 1.0, 0.02))
			{
				UE_LOG(LogTemp, Error, TEXT("BOOT_EXPORT_REJECT invalid position or skin weights on vertex %u"), Vertex);
				return;
			}
		}
		for (uint32 Index = Section.BaseIndex; Index < IndexEnd; ++Index)
		{
			if (Indices->Get(Index) >= BootVertexCount)
			{
				UE_LOG(LogTemp, Error, TEXT("BOOT_EXPORT_REJECT triangle index outside the boot section: %u"), Index);
				return;
			}
		}

		const auto Frame = static_cast<unsigned long long>(GFrameCounter);
		UE_LOG(LogTemp, Display, TEXT("BOOT_LEADER frame=%llu component=%s map_size=%d"),
			Frame, *Driver.GetPathName(), Boot.GetLeaderBoneMap().Num());
		UE_LOG(LogTemp, Display, TEXT("BOOT_EXPORT_BEGIN frame=%llu component=%s asset=%s lod=0 section=0 count=%u triangles=%u"),
			Frame, *Boot.GetPathName(), *Asset->GetPathName(), BootVertexCount, Section.NumTriangles);
		for (uint32 Vertex = 0; Vertex < BootVertexCount; ++Vertex)
		{
			const FVector3f Position = Positions.VertexPosition(Vertex);
			UE_LOG(LogTemp, Display, TEXT("BOOT_VERTEX id=%u p=%.6f,%.6f,%.6f weights=%s"),
				Vertex, Position.X, Position.Y, Position.Z, *VertexWeights[Vertex]);
		}
		for (uint32 Index = Section.BaseIndex; Index < IndexEnd; Index += 3)
		{
			UE_LOG(LogTemp, Display, TEXT("BOOT_TRI a=%u b=%u c=%u"), Indices->Get(Index), Indices->Get(Index + 1), Indices->Get(Index + 2));
		}
		UE_LOG(LogTemp, Display, TEXT("BOOT_EXPORT_END frame=%llu count=%u triangles=%u"), Frame, BootVertexCount, Section.NumTriangles);
	}

	static bool ReadPoseRequest(const FString& RequestedIds, FString& Slot, FName& FloorTag, TArray<int32>& Ids)
	{
		const TCHAR* CommandLine = FCommandLine::Get();
		FString OptIn, AuthorizedIds, AuthorizedFloorTag;
		if (!FParse::Value(CommandLine, TEXT("ScalebornFixtureSlot="), Slot)
			|| !FParse::Value(CommandLine, TEXT("ScalebornBladeSolePose="), OptIn) || OptIn != Slot
			|| !FParse::Value(CommandLine, TEXT("ScalebornBladePoseIds="), AuthorizedIds, false) || AuthorizedIds != RequestedIds
			|| !FParse::Value(CommandLine, TEXT("ScalebornBladePoseFloorTag="), AuthorizedFloorTag)
			|| AuthorizedFloorTag != FString(TEXT("ScalebornBladePoseFloor_")) + Slot)
		{
			return false;
		}

		TArray<FString> Tokens;
		RequestedIds.ParseIntoArray(Tokens, TEXT(","), false);
		if (Tokens.IsEmpty() || Tokens.Num() > 64) return false;
		for (const FString& Token : Tokens)
		{
			int32 Id;
			if (!LexTryParseString(Id, *Token) || Id < 0 || uint32(Id) >= BootVertexCount || Ids.Contains(Id)) return false;
			Ids.Add(Id);
		}
		FloorTag = FName(*AuthorizedFloorTag);
		return true;
	}

	static bool CanSkinBootVertices(USkinnedMeshComponent& Boot, const USkeletalMeshComponent& Driver,
		const FSkeletalMeshLODRenderData& Data, const FSkinWeightVertexBuffer& Weights, const TArray<int32>& Ids)
	{
		const USkinnedAsset& Asset = *Boot.GetSkinnedAsset();
		const FSkelMeshRenderSection& Section = Data.RenderSections[0];
		const FPositionVertexBuffer& Positions = Data.StaticVertexBuffers.PositionVertexBuffer;
		const TArray<int32>& LeaderMap = Boot.GetLeaderBoneMap();
		const TArray<FTransform>& Pose = Driver.GetComponentSpaceTransforms();
		if (!Section.IsValid() || Section.BaseVertexIndex != 0 || Section.NumVertices != BootVertexCount
			|| !Boot.IsMaterialSectionShown(ResolveMaterialIndex(Asset, 0, 0, Section.MaterialIndex), 0)
			|| Positions.GetNumVertices() < BootVertexCount || !Positions.GetVertexData()
			|| Weights.GetNumVertices() != Data.GetNumVertices() || !Weights.GetDataVertexBuffer()->GetWeightData()
			|| (Weights.GetVariableBonesPerVertex() && !Weights.GetLookupVertexBuffer()->GetLookupData())
			|| LeaderMap.Num() != Asset.GetRefSkeleton().GetNum())
		{
			return false;
		}

		for (const int32 Id : Ids)
		{
			for (uint32 Influence = 0; Influence < Weights.GetMaxBoneInfluences(); ++Influence)
			{
				// The engine looks up the section bone even for a zero-weight influence.
				const int32 LocalBone = Weights.GetBoneIndex(Id, Influence);
				if (!Section.BoneMap.IsValidIndex(LocalBone)) return false;
				const int32 Bone = Section.BoneMap[LocalBone];
				if (!LeaderMap.IsValidIndex(Bone) || !Asset.GetRefBasesInvMatrix().IsValidIndex(Bone)) return false;
				const int32 LeaderBone = LeaderMap[Bone];
				if (!Pose.IsValidIndex(LeaderBone) || Pose[LeaderBone].ContainsNaN()) return false;
			}
		}
		return true;
	}

	static const TCHAR* SampleBootPose(UWorld& World, ACharacter& Rider, USkinnedMeshComponent& Boot,
		USkeletalMeshComponent& Driver, const FString& ExpectedFloor, const FString& RequestedIds)
	{
		FString Slot;
		FName FloorTag;
		TArray<int32> Ids;
		if (ExpectedFloor.IsEmpty() || !ReadPoseRequest(RequestedIds, Slot, FloorTag, Ids)) return TEXT("authorization");

		const UCharacterMovementComponent* Movement = Rider.GetCharacterMovement();
		const UPrimitiveComponent* Floor = Movement ? Movement->CurrentFloor.HitResult.GetComponent() : nullptr;
		const AActor* FloorActor = Floor ? Floor->GetOwner() : nullptr;
		if (!Movement || !Movement->IsMovingOnGround() || !Movement->CurrentFloor.IsWalkableFloor()
			|| !FloorActor || !FloorActor->ActorHasTag(FloorTag) || Floor->GetPathName() != ExpectedFloor)
		{
			return TEXT("grounded_fixture_floor");
		}

		if (Driver.GetCurrentBoneTransformFrame() != uint32(GFrameCounter)) return TEXT("driver_frame");
		const FSkeletalMeshRenderData* Render = Boot.GetSkeletalMeshRenderData();
		if (Boot.GetPredictedLODLevel() != 0 || !Render || !Render->LODRenderData.IsValidIndex(0)) return TEXT("boot_lod");
		const FSkeletalMeshLODRenderData& Data = Render->LODRenderData[0];
		FSkinWeightVertexBuffer* Weights = Boot.GetSkinWeightBuffer(0);
		if (!Data.RenderSections.IsValidIndex(0) || !Weights || !CanSkinBootVertices(Boot, Driver, Data, *Weights, Ids))
		{
			return TEXT("boot_skin_buffers");
		}

		const FName SlotNode(TEXT("DefaultSlot"));
		UAnimInstance* Anim = Driver.GetAnimInstance();
		if (!Anim || Anim->GetSlotMontageGlobalWeight(SlotNode) < 0.99f) return TEXT("montage_slot_weight");
		int32 ActiveMontages = 0;
		for (const FAnimMontageInstance* Item : Anim->MontageInstances)
		{
			if (Item && Item->IsActive()) ++ActiveMontages;
		}
		const FAnimMontageInstance* Instance = Anim->GetActiveMontageInstance();
		const UAnimMontage* Montage = Instance ? Instance->Montage : nullptr;
		if (ActiveMontages != 1 || !Montage || Montage->SlotAnimTracks.Num() != 1
			|| Montage->SlotAnimTracks[0].SlotName != SlotNode || Montage->SlotAnimTracks[0].AnimTrack.AnimSegments.Num() != 1)
		{
			return TEXT("montage_identity");
		}
		const float TrackTime = Instance->GetPosition();
		float SourceTime = 0;
		const UAnimSequenceBase* Sequence = Montage->SlotAnimTracks[0].AnimTrack.AnimSegments[0].GetAnimationData(TrackTime, SourceTime);
		const FString Root = FString::Printf(TEXT("/Game/Scaleborn/Verification/BladeFootPreview_%s/"), *Slot.Right(8));
		if (!Sequence || !FMath::IsFinite(TrackTime) || !FMath::IsFinite(SourceTime)
			|| (Sequence->GetPathName() != Root + TEXT("WalkF.WalkF") && Sequence->GetPathName() != Root + TEXT("WalkB.WalkB")))
		{
			return TEXT("montage_source_phase");
		}

		struct FSamplePoint { int32 Id; FVector Position; FHitResult Hit; double Gap; };
		TArray<FSamplePoint> Samples;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(BladeBootFloor), false, &Rider);
		TArray<AActor*> Attached;
		Rider.GetAttachedActors(Attached, true, true);
		Query.AddIgnoredActors(Attached);
		for (const int32 Id : Ids)
		{
			const FVector Local(USkinnedMeshComponent::GetSkinnedVertexPosition(&Boot, Id, Data, *Weights));
			const FVector Position = Boot.GetComponentTransform().TransformPosition(Local);
			FHitResult Hit;
			const FVector VerticalOffset(0, 0, 100);
			if (Position.ContainsNaN() || !World.LineTraceSingleByChannel(Hit, Position + VerticalOffset, Position - VerticalOffset, ECC_Visibility, Query)
				|| Hit.bStartPenetrating || Hit.GetComponent() != Floor || Hit.ImpactNormal.Z < 0.5)
			{
				return TEXT("vertex_floor_trace");
			}
			const double Gap = FVector::DotProduct(Position - Hit.ImpactPoint, Hit.ImpactNormal);
			if (!FMath::IsFinite(Gap)) return TEXT("vertex_floor_gap");
			Samples.Add({Id, Position, Hit, Gap});
		}
		for (const FSamplePoint& Sample : Samples)
		{
			const FVector& Hit = Sample.Hit.ImpactPoint;
			const FVector& Normal = Sample.Hit.ImpactNormal;
			UE_LOG(LogTemp, Display, TEXT("BOOT_POSE frame=%llu driver=%s component=%s sequence=%s montage=%s track=%.6f source=%.6f vertex=%d floor=%s point=%.5f,%.5f,%.5f hit=%.5f,%.5f,%.5f normal=%.6f,%.6f,%.6f gap=%.5f status=cpu_skin_unverified_render"),
				static_cast<unsigned long long>(GFrameCounter), *Driver.GetPathName(), *Boot.GetPathName(), *Sequence->GetPathName(),
				*Montage->GetPathName(), TrackTime, SourceTime, Sample.Id, *ExpectedFloor, Sample.Position.X, Sample.Position.Y,
				Sample.Position.Z, Hit.X, Hit.Y, Hit.Z, Normal.X, Normal.Y, Normal.Z, Sample.Gap);
		}
		return nullptr;
	}

	static void Observe(const TArray<FString>& Args, UWorld* World)
	{
		ACharacter* Rider = GetFixtureRider(World);
		const bool bInventory = Args.Num() == 1 && Args[0] == TEXT("inventory");
		const bool bExport = Args.Num() == 1 && Args[0] == TEXT("export_boot_reference");
		const bool bSample = Args.Num() == 3 && Args[0] == TEXT("sample_boot_pose");
		if (!Rider || (!bInventory && !bExport && !bSample))
		{
			UE_LOG(LogTemp, Error, TEXT("SOLE_REJECT guard_or_args"));
			return;
		}

		TArray<AActor*> Actors;
		Rider->GetAttachedActors(Actors, true, true);
		Actors.AddUnique(Rider);
		USkeletalMeshComponent* Driver = Rider->GetMesh();
		USkinnedMeshComponent* Boot = nullptr;
		for (AActor* Actor : Actors)
		{
			if (!IsValid(Actor) || Actor->IsHidden()) continue;
			for (USkinnedMeshComponent* Part : TInlineComponentArray<USkinnedMeshComponent*>(Actor))
			{
				if (!Part || !Part->IsRegistered() || !Part->ShouldRender()) continue;
				if (bInventory) LogMeshSections(*Part);
				else if (Driver && Part->GetFName() == TEXT("Feet") && Part->LeaderPoseComponent.Get() == Driver
					&& Part->GetSkinnedAsset() && Part->GetSkinnedAsset()->GetPathName() == BootAssetPath)
				{
					if (Boot)
					{
						UE_LOG(LogTemp, Error, TEXT("SOLE_REJECT multiple matching footwear components"));
						return;
					}
					Boot = Part;
				}
			}
		}
		if (bSample)
		{
			const TCHAR* Failure = Boot ? SampleBootPose(*World, *Rider, *Boot, *Driver, Args[1], Args[2]) : TEXT("no_exact_footwear");
			if (Failure) UE_LOG(LogTemp, Display, TEXT("BOOT_POSE_REJECT frame=%llu reason=%s"), static_cast<unsigned long long>(GFrameCounter), Failure);
		}
		else if (bExport && Boot) ExportBootReference(*Boot, *Driver);
		else if (bExport) UE_LOG(LogTemp, Error, TEXT("BOOT_EXPORT_REJECT no exact footwear following the active rider mesh"));
	}

	static FAutoConsoleCommandWithWorldAndArgs SoleCommand(TEXT("scaleborn.BladeSoleWitness"),
		TEXT("Inspect boot sections, export reference geometry, or sample CPU-skinned boot points in the isolated blade fixture."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Observe));
}

#endif
