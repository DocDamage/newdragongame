#include "ScalebornWorldBoss.h"

#if WITH_EDITOR && !UE_BUILD_SHIPPING
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/AnimationAsset.h"
#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "CoreGlobals.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Rendering/SkeletalMeshRenderData.h"

namespace
{
	constexpr int32 SampleLOD = 0;
	constexpr uint32 MaxSampleVertices = 250000;

	void SampleInfernalSkinnedBounds(const TArray<FString>& Args, UWorld* World)
	{
		if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 2)
		{
			UE_LOG(LogTemp, Warning, TEXT("scaleborn.TestInfernalSkinnedBounds <ExpectedAction> <SampleLabel> requires live PIE."));
			return;
		}

		AScalebornWorldBoss* Boss = nullptr;
		for (TActorIterator<AScalebornWorldBoss> It(World); It; ++It)
		{
			if (It->GetBossKind() == EScalebornBoss::Infernal && !It->IsHidden() && It->GetHealth() > 0.f)
			{
				if (Boss)
				{
					UE_LOG(LogTemp, Warning, TEXT("SCALEBORN_INFERNAL_SKIN SKIP label=%s reason=ambiguous_live_boss"), *Args[1]);
					return;
				}
				Boss = *It;
			}
		}
		if (!Boss)
		{
			UE_LOG(LogTemp, Warning, TEXT("SCALEBORN_INFERNAL_SKIN SKIP label=%s reason=no_live_boss"), *Args[1]);
			return;
		}

		const FString Action = StaticEnum<EScalebornBossAction>()->GetNameStringByValue(static_cast<int64>(Boss->GetBossAction()));
		USkeletalMeshComponent* Mesh = Boss->GetMesh();
		UAnimSingleNodeInstance* Anim = Mesh->GetSingleNodeInstance();
		UAnimationAsset* Clip = Anim ? Anim->GetCurrentAsset() : nullptr;
		USkeletalMesh* Asset = Mesh->GetSkeletalMeshAsset();
		const uint32 PoseFrame = Mesh->GetCurrentBoneTransformFrame();
		const uint32 PoseAge = static_cast<uint32>(GFrameCounter) - PoseFrame;
		if (!Action.Equals(Args[0], ESearchCase::IgnoreCase) || !Clip || !Asset || Mesh->IsCompiling()
			|| Mesh->IsRunningParallelEvaluation() || PoseFrame == 0 || PoseAge > 1 || Mesh->GetPredictedLODLevel() != SampleLOD
			|| Mesh->GetComponentSpaceTransforms().Num() < Asset->GetRefBasesInvMatrix().Num())
		{
			UE_LOG(LogTemp, Warning, TEXT("SCALEBORN_INFERNAL_SKIN SKIP label=%s reason=pose_not_ready action=%s clip=%s pose_age=%u lod=%d"),
				*Args[1], *Action, *GetNameSafe(Clip), PoseAge, Mesh->GetPredictedLODLevel());
			return;
		}

		const FSkeletalMeshRenderData* RenderData = Mesh->GetSkeletalMeshRenderData();
		if (!RenderData || !RenderData->LODRenderData.IsValidIndex(SampleLOD)
			|| RenderData->GetPendingFirstLODIdx(SampleLOD) != SampleLOD)
		{
			UE_LOG(LogTemp, Warning, TEXT("SCALEBORN_INFERNAL_SKIN SKIP label=%s reason=lod0_not_resident"), *Args[1]);
			return;
		}
		const FSkeletalMeshLODRenderData& LOD = RenderData->LODRenderData[SampleLOD];
		const FPositionVertexBuffer& PositionBuffer = LOD.StaticVertexBuffers.PositionVertexBuffer;
		const FSkinWeightVertexBuffer* Weights = Mesh->GetSkinWeightBuffer(SampleLOD);
		const uint32 VertexCount = LOD.GetNumVertices();
		if (VertexCount == 0 || VertexCount > MaxSampleVertices || !PositionBuffer.GetAllowCPUAccess()
			|| !PositionBuffer.GetVertexData() || PositionBuffer.GetNumVertices() != VertexCount || !Weights
			|| !Weights->GetNeedsCPUAccess() || !Weights->GetDataVertexBuffer()->GetWeightData()
			|| Weights->GetNumVertices() != VertexCount
			|| (Weights->GetVariableBonesPerVertex() && (!Weights->GetLookupVertexBuffer()->GetNeedsCPUAccess()
				|| Weights->GetLookupVertexBuffer()->GetNumVertices() != VertexCount)))
		{
			UE_LOG(LogTemp, Warning, TEXT("SCALEBORN_INFERNAL_SKIN SKIP label=%s reason=cpu_buffers_or_budget vertices=%u"), *Args[1], VertexCount);
			return;
		}

		const double Start = FPlatformTime::Seconds();
		TArray<FMatrix44f> RefToLocal;
		Mesh->CacheRefToLocalMatrices(RefToLocal);
		TArray<FVector3f> Positions;
		USkinnedMeshComponent::ComputeSkinnedPositions(Mesh, Positions, RefToLocal, LOD, *Weights);

		const FTransform MeshToWorld = Mesh->GetComponentTransform();
		const UCapsuleComponent* Capsule = Boss->GetCapsuleComponent();
		const FVector CapsuleOrigin = Capsule->GetComponentLocation();
		const double CapsuleBaseZ = CapsuleOrigin.Z - Capsule->GetScaledCapsuleHalfHeight();
		FBox Box(ForceInit);
		FVector Lowest = FVector::ZeroVector;
		int32 Evaluated = 0;
		for (const FSkelMeshRenderSection& Section : LOD.RenderSections)
		{
			if (!Section.IsValid() || !Mesh->IsMaterialSectionShown(Section.MaterialIndex, SampleLOD))
			{
				continue;
			}
			const uint32 End = Section.BaseVertexIndex + Section.NumVertices;
			if (End > static_cast<uint32>(Positions.Num()))
			{
				UE_LOG(LogTemp, Warning, TEXT("SCALEBORN_INFERNAL_SKIN SKIP label=%s reason=invalid_section_range"), *Args[1]);
				return;
			}
			for (uint32 Index = Section.BaseVertexIndex; Index < End; ++Index)
			{
				const FVector Point = MeshToWorld.TransformPosition(FVector(Positions[Index]));
				if (Point.ContainsNaN())
				{
					UE_LOG(LogTemp, Warning, TEXT("SCALEBORN_INFERNAL_SKIN SKIP label=%s reason=nonfinite_vertex index=%u"), *Args[1], Index);
					return;
				}
				if (!Box.IsValid || Point.Z < Lowest.Z)
				{
					Lowest = Point;
				}
				Box += Point;
				++Evaluated;
			}
		}
		if (!Box.IsValid)
		{
			UE_LOG(LogTemp, Warning, TEXT("SCALEBORN_INFERNAL_SKIN SKIP label=%s reason=no_visible_vertices"), *Args[1]);
			return;
		}

		const double ElapsedMs = (FPlatformTime::Seconds() - Start) * 1000.0;
		FHitResult TerrainHit;
		FCollisionQueryParams TerrainQuery(SCENE_QUERY_STAT(ScalebornInfernalSkinFloor), false, Boss);
		const bool bFloorFound = World->LineTraceSingleByObjectType(TerrainHit,
			Lowest + FVector::UpVector * 120.0, Lowest - FVector::UpVector * 500.0,
			FCollisionObjectQueryParams(ECC_WorldStatic), TerrainQuery) && TerrainHit.ImpactNormal.Z > 0.69;
		const FString FloorComponent = bFloorFound ? GetPathNameSafe(TerrainHit.GetComponent()) : TEXT("none");
		const FString FloorClearance = bFloorFound ? FString::Printf(TEXT("%.2f"), Lowest.Z - TerrainHit.ImpactPoint.Z) : TEXT("unknown");
		const double ClipLength = Anim->GetLength();
		const double ClipTime = Anim->GetCurrentTime();
		const double Phase = ClipLength > UE_SMALL_NUMBER ? ClipTime / ClipLength : 0.0;
		UE_LOG(LogTemp, Display,
			TEXT("SCALEBORN_INFERNAL_SKIN SAMPLE label=%s encounter=%s action=%s clip=%s sim_s=%.4f clip_s=%.4f phase=%.4f pose_frame=%u pose_age=%u revision=%u lod=%d vertices=%d max_influences=%u cpu_ms=%.3f scale=%s world_min=%s world_max=%s size_cm=%s capsule_origin=%s skin_bottom_above_capsule_base_cm=%.2f lowest_vertex_world=%s floor_clearance_cm=%s floor_component=%s"),
			*Args[1], *Boss->GetEncounterId().ToString(), *Action, *Clip->GetName(), World->GetTimeSeconds(),
			ClipTime, Phase, PoseFrame, PoseAge, Mesh->GetBoneTransformRevisionNumber(), SampleLOD, Evaluated,
			Weights->GetMaxBoneInfluences(), ElapsedMs, *MeshToWorld.GetScale3D().ToCompactString(),
			*Box.Min.ToCompactString(), *Box.Max.ToCompactString(), *Box.GetSize().ToCompactString(),
			*CapsuleOrigin.ToCompactString(), Box.Min.Z - CapsuleBaseZ, *Lowest.ToCompactString(), *FloorClearance, *FloorComponent);
	}

	FAutoConsoleCommandWithWorldAndArgs InfernalSkinnedBoundsCommand(
		TEXT("scaleborn.TestInfernalSkinnedBounds"),
		TEXT("Report one Infernal LOD0 bone-skinned bounds sample in live PIE: <ExpectedAction> <SampleLabel>."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SampleInfernalSkinnedBounds));
}
#endif
