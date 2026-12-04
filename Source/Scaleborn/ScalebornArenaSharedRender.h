#pragma once
#include "CoreMinimal.h"
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "StaticMeshResources.h"
#include "Rendering/NaniteResources.h"
#include "PrimitiveSceneProxy.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "HAL/IConsoleManager.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
namespace ScalebornArenaSharedRender
{
inline TArray<TSharedPtr<FJsonValue>> Values(const FVector &V)
{
  return {MakeShared<FJsonValueNumber>(V.X), MakeShared<FJsonValueNumber>(V.Y),
          MakeShared<FJsonValueNumber>(V.Z)};
}
inline TSharedRef<FJsonObject> CaptureRenderEvidence(UWorld *World, const FVector &Camera,
                                                     const FString &FrameName)

{

  const TSharedRef<FJsonObject> Frame = MakeShared<FJsonObject>();

  Frame->SetStringField(TEXT("frame"), FrameName);

  Frame->SetArrayField(TEXT("camera_cm"), Values(Camera));
  if (APlayerCameraManager *Manager = UGameplayStatics::GetPlayerCameraManager(World, 0))
    Frame->SetNumberField(TEXT("camera_fov_deg"), Manager->GetFOVAngle());

  static const TCHAR *const RenderSettings[] = {

      TEXT("r.Nanite"), TEXT("r.Nanite.ProxyRenderMode"),

      TEXT("r.StaticMeshLODDistanceScale"), TEXT("r.ViewDistanceScale"), TEXT("r.ForceLOD"),
      TEXT("r.Nanite.MaxPixelsPerEdge"), TEXT("r.Nanite.Tessellation"),
      TEXT("r.Nanite.Streaming.StreamingPoolSize"), TEXT("r.MaterialQualityLevel"),
      TEXT("r.ScreenPercentage"), TEXT("sg.ViewDistanceQuality")

  };

  const TSharedRef<FJsonObject> Cvars = MakeShared<FJsonObject>();

  for (const TCHAR *Name : RenderSettings)

  {

    if (const IConsoleVariable *Variable = IConsoleManager::Get().FindConsoleVariable(Name))

    {

      Cvars->SetNumberField(Name, Variable->GetFloat());
    }

    else

    {

      Cvars->SetStringField(Name, TEXT("unavailable"));
    }
  }

  Frame->SetObjectField(TEXT("cvars"), Cvars);

  constexpr double SurveyRadiusCm = 35000.;

  Frame->SetNumberField(TEXT("survey_radius_cm"), SurveyRadiusCm);

  TArray<TSharedPtr<FJsonValue>> Components;

  for (TActorIterator<AActor> It(World); It; ++It)

  {

    TInlineComponentArray<UStaticMeshComponent *> MeshComponents(*It);

    for (const UStaticMeshComponent *Component : MeshComponents)

    {

      const UStaticMesh *Mesh = Component->GetStaticMesh();

      if (!Mesh || FVector::DistSquared(Component->Bounds.Origin, Camera) > FMath::Square(SurveyRadiusCm))

      {

        continue;
      }

      const FString MeshPath = Mesh->GetPathName();

      if (!MeshPath.Contains(TEXT("Cobbles"), ESearchCase::IgnoreCase)

          && !MeshPath.Contains(TEXT("Statue"), ESearchCase::IgnoreCase)
          && !MeshPath.StartsWith(TEXT("/ScalebornFortressResidencyProbe/Meshes/SM_Fortress_"))
          && !MeshPath.EndsWith(TEXT(".SM_Sea_Cliff_Fortress")))

      {

        continue;
      }

      const TSharedRef<FJsonObject> Item = MakeShared<FJsonObject>();

      Item->SetStringField(TEXT("actor"), It->GetPathName());

      Item->SetStringField(TEXT("component"), Component->GetPathName());

      Item->SetStringField(TEXT("mesh"), MeshPath);
      const FTransform Transform = Component->GetComponentTransform();
      Item->SetArrayField(TEXT("transform_location_cm"), Values(Transform.GetLocation()));
      Item->SetArrayField(TEXT("transform_scale"), Values(Transform.GetScale3D()));
      const FQuat Q = Transform.GetRotation();
      TArray<TSharedPtr<FJsonValue>> Quaternion;
      for (double V : {Q.X, Q.Y, Q.Z, Q.W})
        Quaternion.Add(MakeShared<FJsonValueNumber>(V));
      Item->SetArrayField(TEXT("transform_quaternion"), Quaternion);

      Item->SetArrayField(TEXT("bounds_origin_cm"), Values(Component->Bounds.Origin));

      Item->SetArrayField(TEXT("bounds_extent_cm"), Values(Component->Bounds.BoxExtent));

      Item->SetNumberField(TEXT("camera_distance_cm"), FVector::Distance(Component->Bounds.Origin, Camera));

      Item->SetBoolField(TEXT("component_registered"), Component->IsRegistered());

      Item->SetBoolField(TEXT("component_visible"), Component->IsVisible());

      Item->SetBoolField(TEXT("mesh_nanite_data_valid"), Mesh->HasValidNaniteData());

      Item->SetBoolField(TEXT("component_nanite_data_valid"), Component->HasValidNaniteData());

      if (const FStaticMeshRenderData* RenderData = Mesh->GetRenderData())
      {
        if (const Nanite::FResources* Resources = RenderData->NaniteResourcesPtr.Get();
            Resources && Mesh->HasValidNaniteData())
        {
          const TSharedRef<FJsonObject> NaniteData = MakeShared<FJsonObject>();
          NaniteData->SetNumberField(TEXT("input_triangles"), Resources->NumInputTriangles);
          NaniteData->SetNumberField(TEXT("clusters"), Resources->NumClusters);
          NaniteData->SetNumberField(TEXT("root_pages"), Resources->NumRootPages);
          NaniteData->SetNumberField(TEXT("streaming_state_pages"), Resources->PageStreamingStates.Num());
          NaniteData->SetBoolField(TEXT("streamable_bulk_exists"), Resources->StreamablePages.DoesExist());
          Item->SetObjectField(TEXT("nanite_resources"), NaniteData);
        }
      }

      Item->SetBoolField(TEXT("disallow_nanite"), Component->IsDisallowNanite());

      Item->SetBoolField(TEXT("force_disable_nanite"), Component->IsForceDisableNanite());

      Item->SetBoolField(TEXT("force_nanite_masked"), Component->IsForceNaniteForMasked());

      const FPrimitiveSceneProxy *Proxy = Component->GetSceneProxy();

      Item->SetBoolField(TEXT("scene_proxy_exists"), Proxy != nullptr);

      if (Proxy)

      {

        Item->SetBoolField(TEXT("scene_proxy_is_nanite"), Proxy->IsNaniteMesh());
      }

      const int32 MeshMinLOD = Mesh->GetMinLODIdx();

      Item->SetNumberField(TEXT("mesh_min_lod"), MeshMinLOD);

      Item->SetNumberField(TEXT("forced_lod_model"), Component->GetForcedLodModel());

      Item->SetBoolField(TEXT("override_min_lod"), Component->GetOverrideMinLOD());

      Item->SetNumberField(TEXT("component_min_lod"), Component->GetMinLOD());

      TArray<TSharedPtr<FJsonValue>> Lods;

      if (const FStaticMeshRenderData *Data = Mesh->GetRenderData())

      {

        Item->SetNumberField(TEXT("streaming_first_lod"), Data->GetCurrentFirstLODIdx(0));

        for (int32 Index = 0; Index < Data->LODResources.Num(); ++Index)

        {

          const TSharedRef<FJsonObject> Lod = MakeShared<FJsonObject>();

          Lod->SetNumberField(TEXT("index"), Index);

          Lod->SetNumberField(TEXT("triangles"), Mesh->GetNumTriangles(Index));

          Lod->SetNumberField(TEXT("vertices"), Mesh->GetNumVertices(Index));

          Lods.Add(MakeShared<FJsonValueObject>(Lod));
        }
      }

      Item->SetArrayField(TEXT("lods"), Lods);

      TArray<TSharedPtr<FJsonValue>> Materials;

      for (int32 Slot = 0; Slot < Component->GetNumMaterials(); ++Slot)

      {

        const TSharedRef<FJsonObject> Material = MakeShared<FJsonObject>();

        const UMaterialInterface *Effective = Component->GetMaterial(Slot);

        Material->SetNumberField(TEXT("slot"), Slot);

        Material->SetStringField(TEXT("effective"), GetPathNameSafe(Effective));

        if (Effective)

        {

          Material->SetNumberField(TEXT("blend_mode"), static_cast<int32>(Effective->GetBlendMode()));

          Material->SetBoolField(TEXT("masked"), Effective->IsMasked());

          if (const UMaterial *Base = Effective->GetMaterial())

          {

            Material->SetStringField(TEXT("base"), Base->GetPathName());

            Material->SetBoolField(TEXT("base_used_with_nanite"), Base->GetUsageByFlag(MATUSAGE_Nanite));
          }
        }

        Materials.Add(MakeShared<FJsonValueObject>(Material));
      }

      Item->SetArrayField(TEXT("materials"), Materials);

      Components.Add(MakeShared<FJsonValueObject>(Item));
    }
  }

  Frame->SetArrayField(TEXT("components"), Components);

  Frame->SetStringField(TEXT("scope"), TEXT("Nearby static-mesh proxies and LOD residency; actual per-view "
                                            "raster LOD and Nanite clusters are unmeasured."));

  return Frame;
}

} // namespace ScalebornArenaSharedRender
#endif
