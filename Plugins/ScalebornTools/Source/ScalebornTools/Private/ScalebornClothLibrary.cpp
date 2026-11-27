#include "ScalebornClothLibrary.h"

#include "ChaosCloth/ChaosClothConfig.h"
#include "ClothingAsset.h"
#include "ClothingAssetFactoryInterface.h"
#include "ClothingSystemEditorInterfaceModule.h"
#include "Engine/SkeletalMesh.h"
#include "Modules/ModuleManager.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PointWeightMap.h"
#include "Rendering/SkeletalMeshLODModel.h"
#include "Rendering/SkeletalMeshModel.h"
#include "SkeletalMeshTypes.h"

FString UScalebornClothLibrary::CreateSectionCloth(USkeletalMesh* Mesh, int32 LodIndex, int32 SectionIndex, const FString& AssetName,
	UPhysicsAsset* CollisionPhysicsAsset, float PinTopZ, float FadeLength, float MaxDistance, float BackstopRadius,
	float BackstopDistance)
{
	if (!Mesh || !Mesh->GetImportedModel())
	{
		return TEXT("No mesh");
	}
	FSkeletalMeshModel* Model = Mesh->GetImportedModel();
	if (!Model->LODModels.IsValidIndex(LodIndex) || !Model->LODModels[LodIndex].Sections.IsValidIndex(SectionIndex))
	{
		return FString::Printf(TEXT("LOD %d / section %d out of range"), LodIndex, SectionIndex);
	}

	Mesh->Modify();
	FScopedSkeletalMeshPostEditChange ScopedPostEditChange(Mesh);

	FSkeletalMeshClothBuildParams Params;
	Params.AssetName = AssetName;
	Params.LodIndex = LodIndex;
	Params.SourceSection = SectionIndex;
	Params.bRemoveFromMesh = false;
	Params.PhysicsAsset = CollisionPhysicsAsset;

	FClothingSystemEditorInterfaceModule& ClothingEditorModule =
		FModuleManager::LoadModuleChecked<FClothingSystemEditorInterfaceModule>("ClothingSystemEditorInterface");
	UClothingAssetFactoryBase* Factory = ClothingEditorModule.GetClothingAssetFactory();
	UClothingAssetCommon* Cloth = Cast<UClothingAssetCommon>(Factory ? Factory->CreateFromSkeletalMesh(Mesh, Params) : nullptr);
	if (!Cloth || Cloth->LodData.Num() == 0)
	{
		return TEXT("Clothing factory did not create an asset");
	}
	FClothLODDataCommon& ClothLod = Cloth->LodData[0];
	const TArray<FVector3f>& Verts = ClothLod.PhysicalMeshData.Vertices;
	const TArray<FVector3f>& Normals = ClothLod.PhysicalMeshData.Normals;
	if (BackstopRadius > 0.0f && Normals.Num() != Verts.Num())
	{
		return TEXT("Cloth physical mesh has no matching normals for the backstop");
	}
	Mesh->AddClothingAsset(Cloth);
	Cloth->PhysicsAsset = CollisionPhysicsAsset;

	// Max distance mask from vertex height. Simulation vertices are in component space, in cm.
	FPointWeightMap& Mask = ClothLod.PointWeightMaps.AddDefaulted_GetRef();
	Mask.Initialize(Verts.Num());
	Mask.Name = TEXT("MaxDistance (height ramp)");
	Mask.CurrentTarget = (uint8)EWeightMapTargetCommon::MaxDistance;
	Mask.bEnabled = true;
	const float Fade = FMath::Max(FadeLength, 1.0f);
	for (int32 i = 0; i < Verts.Num(); ++i)
	{
		const float Below = PinTopZ - Verts[i].Z;
		Mask.Values[i] = FMath::Clamp(Below / Fade, 0.0f, 1.0f) * MaxDistance;
	}
	if (BackstopRadius > 0.0f)
	{
		const int32 RadiusIndex = ClothLod.PointWeightMaps.AddDefaulted(2);
		FPointWeightMap& RadiusMask = ClothLod.PointWeightMaps[RadiusIndex];
		FPointWeightMap& DistanceMask = ClothLod.PointWeightMaps[RadiusIndex + 1];
		RadiusMask.Initialize(Verts.Num());
		RadiusMask.Name = TEXT("Cape backstop radius");
		RadiusMask.CurrentTarget = static_cast<uint8>(EWeightMapTargetCommon::BackstopRadius);
		RadiusMask.bEnabled = true;
		DistanceMask.Initialize(Verts.Num());
		DistanceMask.Name = TEXT("Cape inward travel");
		DistanceMask.CurrentTarget = static_cast<uint8>(EWeightMapTargetCommon::BackstopDistance);
		DistanceMask.bEnabled = true;
		for (int32 VertexIndex = 0; VertexIndex < Verts.Num(); ++VertexIndex)
		{
			// Scarlett faces +Y. Leave the wraparound collar and inward-facing edge normals alone.
			const float RearFacingWeight = FMath::Clamp((-Normals[VertexIndex].Y - 0.2f) / 0.4f, 0.0f, 1.0f);
			RadiusMask.Values[VertexIndex] = RearFacingWeight * BackstopRadius;
			DistanceMask.Values[VertexIndex] = BackstopDistance;
		}
	}
	Cloth->ApplyParameterMasks(/*bUpdateFixedVertData*/ true);

	// Bind to the section and record the binding in the section user data, as the mesh editor does.
	FSkeletalMeshLODModel& LodModel = Model->LODModels[LodIndex];
	const FSkelMeshSection& Section = LodModel.Sections[SectionIndex];
	FSkelMeshSourceSectionUserData& UserData = LodModel.UserSectionsData.FindOrAdd(Section.OriginalDataSectionIndex);
	if (!Cloth->BindToSkeletalMesh(Mesh, LodIndex, SectionIndex, 0))
	{
		return TEXT("BindToSkeletalMesh failed");
	}
	int32 AssetIndex = INDEX_NONE;
	Mesh->GetMeshClothingAssets().Find(Cloth, AssetIndex);
	UserData.CorrespondClothAssetIndex = static_cast<int16>(AssetIndex);
	UserData.ClothingData.AssetGuid = Cloth->GetAssetGuid();
	UserData.ClothingData.AssetLodIndex = 0;

	Mesh->MarkPackageDirty();
	return FString();
}

int32 UScalebornClothLibrary::RemoveAllCloth(USkeletalMesh* Mesh)
{
	if (!Mesh || !Mesh->GetImportedModel())
	{
		return 0;
	}
	Mesh->Modify();
	FScopedSkeletalMeshPostEditChange ScopedPostEditChange(Mesh);
	FSkeletalMeshModel* Model = Mesh->GetImportedModel();
	for (int32 Lod = 0; Lod < Model->LODModels.Num(); ++Lod)
	{
		FSkeletalMeshLODModel& LodModel = Model->LODModels[Lod];
		for (int32 S = 0; S < LodModel.Sections.Num(); ++S)
		{
			if (UClothingAssetBase* Asset = Mesh->GetSectionClothingAsset(Lod, S))
			{
				Asset->UnbindFromSkeletalMesh(Mesh, Lod, S);
				FSkelMeshSourceSectionUserData& UserData = LodModel.UserSectionsData.FindOrAdd(LodModel.Sections[S].OriginalDataSectionIndex);
				UserData.CorrespondClothAssetIndex = INDEX_NONE;
				UserData.ClothingData.AssetGuid = FGuid();
				UserData.ClothingData.AssetLodIndex = INDEX_NONE;
			}
		}
	}
	const int32 Removed = Mesh->GetMeshClothingAssets().Num();
	Mesh->GetMeshClothingAssets().Empty();
	Mesh->MarkPackageDirty();
	return Removed;
}

FString UScalebornClothLibrary::TuneChaosCloth(USkeletalMesh* Mesh, float Density, float Damping, bool bBendingElements, float BucklingRatio,
	float BendingStiffness, bool bSelfCollision, float CollisionThickness, bool bContinuousCollision,
	float LinearVelocityScale, float AngularVelocityScale, float DragCoefficient)
{
	if (!Mesh)
	{
		return TEXT("No mesh");
	}
	FString Summary;
	for (UClothingAssetBase* Base : Mesh->GetMeshClothingAssets())
	{
		UClothingAssetCommon* Cloth = Cast<UClothingAssetCommon>(Base);
		if (!Cloth)
		{
			continue;
		}
		UChaosClothConfig* Config = Cloth->GetClothConfig<UChaosClothConfig>();
		if (!Config)
		{
			Summary += Cloth->GetName() + TEXT(": no Chaos config; ");
			continue;
		}
		Cloth->Modify();
		Config->Modify();
		Config->MassMode = EClothMassMode::Density;
		Config->Density = Density;
		Config->DampingCoefficient = Damping;
		Config->bUseBendingElements = bBendingElements;
		Config->BucklingRatio = BucklingRatio;
		Config->BendingStiffnessWeighted = FChaosClothWeightedValue{ BendingStiffness, BendingStiffness };
		Config->BucklingStiffnessWeighted = FChaosClothWeightedValue{ BendingStiffness, BendingStiffness };
		Config->bUseSelfCollisions = bSelfCollision;
		Config->CollisionThickness = CollisionThickness;
		Config->bUseCCD = bContinuousCollision;
		Config->LinearVelocityScale = FVector(LinearVelocityScale);
		Config->AngularVelocityScale = AngularVelocityScale;
		Config->Drag = FChaosClothWeightedValue{ DragCoefficient, DragCoefficient };
		Config->PostEditChange();
		Summary += FString::Printf(TEXT("%s: density %.2f damping %.3f bending-elements %d buckling %.2f bend %.2f self %d thickness %.1f ccd %d vel %.2f/%.2f drag %.3f; "),
			*Cloth->GetName(), Density, Damping, bBendingElements, BucklingRatio, BendingStiffness, bSelfCollision, CollisionThickness,
			bContinuousCollision, LinearVelocityScale, AngularVelocityScale, DragCoefficient);
	}
	Mesh->MarkPackageDirty();
	return Summary;
}

TArray<FString> UScalebornClothLibrary::DescribeSections(USkeletalMesh* Mesh, int32 LodIndex)
{
	TArray<FString> Out;
	if (!Mesh || !Mesh->GetImportedModel() || !Mesh->GetImportedModel()->LODModels.IsValidIndex(LodIndex))
	{
		return Out;
	}
	const FSkeletalMeshLODModel& LodModel = Mesh->GetImportedModel()->LODModels[LodIndex];
	const TArray<FSkeletalMaterial>& Materials = Mesh->GetMaterials();
	for (const FSkelMeshSection& Section : LodModel.Sections)
	{
		const FName Slot = Materials.IsValidIndex(Section.MaterialIndex) ? Materials[Section.MaterialIndex].MaterialSlotName : NAME_None;
		Out.Add(FString::Printf(TEXT("%d:%s:%d"), Section.MaterialIndex, *Slot.ToString(), Section.NumVertices));
	}
	return Out;
}
