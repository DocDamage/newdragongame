#include "CoreMinimal.h"
#if WITH_EDITOR && UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
#include "Components/DynamicMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "DynamicMeshActor.h"
#include "DynamicRHI.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "HAL/FileManager.h"
#include "Materials/Material.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "RenderUtils.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UnrealClient.h"

namespace
{
struct FLivePilotDrySandWitness
{
 TWeakObjectPtr<UStaticMeshComponent> Component;
 FString TerrainActor, MeshPath, MaterialPath, MaterialSlotName;
 FVector Center=FVector::ZeroVector;
 FVector SurfaceNormal=FVector::ZeroVector;
 int32 CollisionFace=INDEX_NONE, Section=INDEX_NONE, MaterialSlot=INDEX_NONE;
};

static bool FindLivePilotDrySandWitness(UWorld* World, FLivePilotDrySandWitness& Out, FString& Error)
{
 if (!World || World->WorldType!=EWorldType::PIE) { Error=TEXT("Not an isolated PIE world"); return false; }
 const IConsoleVariable* Switch=IConsoleManager::Get().FindConsoleVariable(TEXT("scaleborn.ReferenceCoast.SurfacePilot"));
 if (!Switch || Switch->GetInt()!=1) { Error=TEXT("Pilot switch not enabled"); return false; }
 AStaticMeshActor* Found=nullptr;
 for(TActorIterator<AStaticMeshActor> It(World);It;++It)
 {
  if(!It->ActorHasTag(TEXT("ScalebornReferenceTerrain")) || !It->ActorHasTag(TEXT("PirateBeach"))) continue;
  if(Found) { Error=TEXT("Multiple tagged beach terrain actors"); return false; }
  Found=*It;
 }
 UStaticMeshComponent* Component=Found?Found->GetStaticMeshComponent():nullptr;
 UStaticMesh* Mesh=Component?Component->GetStaticMesh():nullptr;
 const FString ExpectedMesh=TEXT("/Game/Scaleborn/World/ReferenceCoast/SurfacePilot/SM_PirateBeach.SM_PirateBeach");
 const FString ExpectedMaterial=TEXT("/Game/Scaleborn/World/ReferenceCoast/SurfacePilot/MI_Coast_PirateBeach_DrySand.MI_Coast_PirateBeach_DrySand");
 if(!Mesh || Mesh->GetPathName()!=ExpectedMesh || !Component->IsRegistered() || !Component->IsVisible())
 { Error=TEXT("Actual visible pilot mesh unavailable"); return false; }
 // The performance route used this anchor; no prior receipt proves its section is DrySand.
 const FVector Anchor(26518.25,-10006.38,249.91);
 FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornLivePilotNormal),true); Query.bReturnFaceIndex=true;
 // Search deterministically, but never substitute a different material or terrain actor.
 for(int32 Radius=0;Radius<=5;++Radius) for(int32 DX=-Radius;DX<=Radius;++DX) for(int32 DY=-Radius;DY<=Radius;++DY)
 {
  if(FMath::Max(FMath::Abs(DX),FMath::Abs(DY))!=Radius) continue;
  const FVector P=Anchor+FVector(DX*100.,DY*100.,0.); FHitResult Hits[5]; bool bOk=true;
  const FVector Offsets[]={ FVector::ZeroVector,FVector(2,0,0),FVector(-2,0,0),FVector(0,2,0),FVector(0,-2,0) };
  int32 Section=INDEX_NONE;
  for(int32 I=0;I<5;++I)
  {
   if(!Component->LineTraceComponent(Hits[I],P+Offsets[I]+FVector(0,0,2000),P+Offsets[I]-FVector(0,0,2000),Query)
      || Hits[I].GetComponent()!=Component || Hits[I].FaceIndex==INDEX_NONE || Hits[I].ImpactNormal.Z<.98)
   { bOk=false; break; }
   int32 CurrentSection=INDEX_NONE; const UMaterialInterface* Material=Component->GetMaterialFromCollisionFaceIndex(Hits[I].FaceIndex,CurrentSection);
   if(!Material || Material->GetPathName()!=ExpectedMaterial || (I && CurrentSection!=Section)) { bOk=false; break; }
   Section=CurrentSection;
  }
  if(!bOk) continue;
  const int32 Slot=Mesh->GetMaterialIndex(FName(TEXT("DrySand")));
  if(Slot==INDEX_NONE || !Component->GetMaterial(Slot) || Component->GetMaterial(Slot)->GetPathName()!=ExpectedMaterial)
  { Error=TEXT("DrySand slot or effective material differs from expected"); return false; }
  Out.Component=Component; Out.TerrainActor=Found->GetPathName(); Out.MeshPath=Mesh->GetPathName(); Out.MaterialPath=Component->GetMaterial(Slot)->GetPathName();
  Out.MaterialSlotName=TEXT("DrySand"); Out.MaterialSlot=Slot; Out.Section=Section; Out.Center=Hits[0].ImpactPoint;
  Out.SurfaceNormal=Hits[0].ImpactNormal; Out.CollisionFace=Hits[0].FaceIndex; return true;
 }
 Error=TEXT("No sufficiently flat five-trace dry-sand patch in bounded anchor search"); return false;
}
// Editor-only opt-in: geometry, UV and normal are fixture-owned; no saved assets.
struct FScalebornSignedNormalRig : TSharedFromThis<FScalebornSignedNormalRig>
{
 TWeakObjectPtr<UWorld> World;
 TWeakObjectPtr<AActor> Actor;
 TWeakObjectPtr<UDynamicMeshComponent> Mesh;
 TWeakObjectPtr<USceneCaptureComponent2D> Capture;
 int32 Frames=0;
 bool bCalibrated=false; FVector GeometricNormal=FVector::ZeroVector;
 bool bDepthCovered=false;
 TSharedRef<FJsonObject> Coverage=MakeShared<FJsonObject>();
 FLivePilotDrySandWitness Pilot; FString PilotError;
 double Started=FPlatformTime::Seconds();
 FString ResultPath;
 bool Finish(const TCHAR* Reason, bool Passed=false, const FVector& Measured=FVector::ZeroVector)
 {
  const FVector Expected=FVector(-.5,0.,1.).GetSafeNormal();
  auto Report=MakeShared<FJsonObject>();
  Report->SetBoolField(TEXT("passed"),Passed); Report->SetStringField(TEXT("reason"),Reason);
  Report->SetStringField(TEXT("scope"),TEXT("transient geometric signed normal and live DrySand identity; no live material sign"));
  Report->SetBoolField(TEXT("calibrated"),bCalibrated);
  Report->SetObjectField(TEXT("geometric_coverage"),Coverage);
  Report->SetStringField(TEXT("pilot_actor"),Pilot.TerrainActor); Report->SetStringField(TEXT("pilot_component"),GetPathNameSafe(Pilot.Component.Get())); Report->SetStringField(TEXT("pilot_mesh"),Pilot.MeshPath);
  Report->SetNumberField(TEXT("pilot_switch"),Pilot.Component.IsValid()?1:0);
  Report->SetStringField(TEXT("pilot_material"),Pilot.MaterialPath); Report->SetStringField(TEXT("pilot_slot_name"),Pilot.MaterialSlotName);
  Report->SetNumberField(TEXT("pilot_slot"),Pilot.MaterialSlot); Report->SetNumberField(TEXT("pilot_section"),Pilot.Section);
  Report->SetNumberField(TEXT("pilot_collision_face"),Pilot.CollisionFace); Report->SetStringField(TEXT("pilot_center"),Pilot.Center.ToString());
  Report->SetStringField(TEXT("pilot_normal"),Pilot.SurfaceNormal.ToString()); Report->SetStringField(TEXT("pilot_error"),PilotError);
  Report->SetStringField(TEXT("rhi"),TEXT("D3D12")); Report->SetStringField(TEXT("renderer"),TEXT("deferred"));
  Report->SetStringField(TEXT("capture_source"),TEXT("SCS_Normal")); Report->SetStringField(TEXT("format"),TEXT("PF_FloatRGBA"));
  Report->SetStringField(TEXT("measured"),Measured.ToString()); Report->SetStringField(TEXT("expected"),Expected.ToString());
  Report->SetNumberField(TEXT("measured_x"),Measured.X); Report->SetNumberField(TEXT("measured_y"),Measured.Y); Report->SetNumberField(TEXT("measured_z"),Measured.Z);
  Report->SetStringField(TEXT("uv_mapping"),TEXT("U=Y/200, V=-X/200; auto tangents not independently verified"));
  Report->SetNumberField(TEXT("sample_x"),32); Report->SetNumberField(TEXT("sample_y"),32);
  FString Text; FJsonSerializer::Serialize(Report,TJsonWriterFactory<>::Create(&Text));
  IFileManager::Get().MakeDirectory(*FPaths::GetPath(ResultPath),true);
  const bool bSaved=FFileHelper::SaveStringToFile(Text,*ResultPath,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
  if (AActor* A=Actor.Get()) A->Destroy();
  UE_LOG(LogTemp,Display,TEXT("SignedNormalRig passed=%d saved=%d reason=%s report=%s"),Passed?1:0,bSaved?1:0,Reason,*ResultPath);
  return false;
 }
 bool Start(UWorld* G)
 {
  World=G; using namespace UE::Geometry;
  FDynamicMesh3 D; D.EnableAttributes(); auto* N=D.Attributes()->PrimaryNormals(); auto* UV=D.Attributes()->PrimaryUV();
  const FVector3d Vertices[]={ {-100.,-100.,-50.},{100.,-100.,50.},{100.,100.,50.},{-100.,100.,-50.} };
  const FVector3f Norm=FVector3f(FVector(-.5,0.,1.).GetSafeNormal());
  for(int32 I=0;I<4;++I) {
   if(D.AppendVertex(Vertices[I])!=I || N->AppendElement(Norm)!=I || UV->AppendElement(FVector2f(Vertices[I].Y/200.,-Vertices[I].X/200.))!=I) return false;
  }
  // Match the clockwise front winding used by UE GeometryCore.
  for(const FIndex3i Tri : {FIndex3i(0,2,1),FIndex3i(0,3,2)}) {
   const int32 Id=D.AppendTriangle(Tri);
   if(Id<0 || FVector::DotProduct(D.GetTriNormal(Id),FVector(Norm))<.999) return false;
   N->SetTriangle(Id,Tri);
   UV->SetTriangle(Id,Tri);
  }
  FActorSpawnParameters Spawn; Spawn.ObjectFlags|=RF_Transient;
  const FVector RigOrigin(0,0,100000.);
  ADynamicMeshActor* A=G->SpawnActor<ADynamicMeshActor>(RigOrigin,FRotator::ZeroRotator,Spawn);
  if(!A) return false;
  Actor=A;

  UDynamicMeshComponent* M=A->GetDynamicMeshComponent();
  if(!M || !M->IsRegistered() || !M->GetComponentLocation().Equals(RigOrigin,0.01)) return false;
  M->SetCanEverAffectNavigation(false);
  M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  M->SetTangentsType(EDynamicMeshComponentTangentsMode::AutoCalculated);
  M->SetMesh(MoveTemp(D));
  Mesh=M;

  auto* C=NewObject<USceneCaptureComponent2D>(A,TEXT("SignedNormalFixtureCapture"),RF_Transient);
  if(!C) return false;
  A->AddInstanceComponent(C);
  C->SetupAttachment(M);
  C->bCaptureEveryFrame=false;
  C->bCaptureOnMovement=false;
  C->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
  C->CaptureSource=SCS_Normal;
  C->FOVAngle=90.f;
  auto* Target=NewObject<UTextureRenderTarget2D>(C,TEXT("SignedNormalFixtureTarget"),RF_Transient);
  if(!Target) return false;
  Target->InitCustomFormat(64,64,PF_FloatRGBA,true);
  C->TextureTarget=Target;
  C->RegisterComponent();
  C->SetRelativeLocationAndRotation(FVector(0,0,500),FRotator(-90,0,0));
  C->ShowOnlyComponent(M);
  Capture=C;
  return true;
 }
 bool ReadCapture(ESceneCaptureSource Source, TArray<FFloat16Color>& Pixels) const
 {
  auto* SceneCapture=Capture.Get();
  if(!SceneCapture || !SceneCapture->TextureTarget) return false;
  SceneCapture->CaptureSource=Source;
  SceneCapture->CaptureScene();
  auto* Resource=SceneCapture->TextureTarget->GameThread_GetRenderTargetResource();
  return Resource && Resource->ReadFloat16Pixels(Pixels,FReadSurfaceDataFlags(RCM_MinMax)) && Pixels.Num()==4096;
 }
 void RecordCoverage(const USceneCaptureComponent2D& SceneCapture, const UDynamicMeshComponent& Component)
 {
  const FVector MeshCenter=Component.GetComponentLocation();
  const FVector PlaneNormal=FVector(-.5,0.,1.).GetSafeNormal();
  const FVector Eye=SceneCapture.GetComponentLocation();
  const FVector Forward=SceneCapture.GetForwardVector();
  const double Denominator=FVector::DotProduct(PlaneNormal,Forward);
  const double Depth=FMath::IsNearlyZero(Denominator)?-1.:FVector::DotProduct(PlaneNormal,MeshCenter-Eye)/Denominator;
  Coverage->SetStringField(TEXT("mesh_location"),MeshCenter.ToString());
  Coverage->SetStringField(TEXT("mesh_bounds_origin"),Component.Bounds.Origin.ToString());
  Coverage->SetStringField(TEXT("mesh_bounds_extent"),Component.Bounds.BoxExtent.ToString());
  Coverage->SetStringField(TEXT("camera_location"),Eye.ToString());
  Coverage->SetStringField(TEXT("camera_forward"),Forward.ToString());
  Coverage->SetBoolField(TEXT("mesh_registered"),Component.IsRegistered());
  Coverage->SetBoolField(TEXT("mesh_proxy"),Component.GetSceneProxy()!=nullptr);
  Coverage->SetBoolField(TEXT("capture_registered"),SceneCapture.IsRegistered());
  Coverage->SetBoolField(TEXT("capture_visible"),SceneCapture.IsVisible());
  Coverage->SetNumberField(TEXT("expected_center_depth_cm"),Depth);
  TArray<FFloat16Color> Pixels;
  if(!ReadCapture(SCS_SceneDepth,Pixels)) return;

  TArray<TSharedPtr<FJsonValue>> Samples;
  for(int32 Y=31;Y<=33;++Y)
  {
   for(int32 X=31;X<=33;++X)
   {
    const double Value=Pixels[Y*64+X].R.GetFloat();
    Samples.Add(MakeShared<FJsonValueString>(FString::SanitizeFloat(Value)));
   }
  }
  Coverage->SetArrayField(TEXT("depth_neighborhood_cm"),Samples);
  const double Sample=Pixels[32*64+32].R.GetFloat();
  if(FMath::IsFinite(Sample)) Coverage->SetNumberField(TEXT("center_depth_cm"),Sample);
  const FVector AxisIntersection=Eye+Depth*Forward;
  const bool bAxisHitsMesh=Depth>0 && FMath::Abs(AxisIntersection.X-MeshCenter.X)<=100.
   && FMath::Abs(AxisIntersection.Y-MeshCenter.Y)<=100.;
  bDepthCovered=bAxisHitsMesh && FMath::IsFinite(Sample) && FMath::Abs(Sample-Depth)<20.;
  Coverage->SetBoolField(TEXT("axis_intersects_rig"),bAxisHitsMesh);
  Coverage->SetBoolField(TEXT("depth_center_on_rig"),bDepthCovered);
 }
 bool Tick()
 {
  if (!World.IsValid() || !Actor.IsValid() || !Mesh.IsValid() || !Capture.IsValid()) return Finish(TEXT("Rig object or world lost"));
  if(FPlatformTime::Seconds()-Started>90.) return Finish(TEXT("Calibration or pilot witness deadline exceeded"),false,GeometricNormal);
  if(bCalibrated)
  {
   PilotError.Reset(); if(!FindLivePilotDrySandWitness(World.Get(),Pilot,PilotError)) return true;
   return Finish(TEXT("Signed geometric control and live DrySand witness passed"),true,GeometricNormal);
  }
  if(++Frames<10) return true;
  auto* C=Capture.Get();
  auto* Component=Mesh.Get();
  if(!C || !Component || !C->TextureTarget || C->TextureTarget->GetFormat()!=PF_FloatRGBA)
   return Finish(TEXT("Float target unavailable"));

  RecordCoverage(*C,*Component);
  TArray<FFloat16Color> Pixels;
  if(!ReadCapture(SCS_Normal,Pixels)) return Finish(TEXT("Float normal readback failed"));

  const FFloat16Color Pixel=Pixels[32*64+32];
  const FVector Got(Pixel.R.GetFloat(),Pixel.G.GetFloat(),Pixel.B.GetFloat());
  TArray<TSharedPtr<FJsonValue>> Samples;
  for(int32 Y=31;Y<=33;++Y)
  {
   for(int32 X=31;X<=33;++X)
   {
    const FFloat16Color Neighbor=Pixels[Y*64+X];
    const FVector N(Neighbor.R.GetFloat(),Neighbor.G.GetFloat(),Neighbor.B.GetFloat());
    Samples.Add(MakeShared<FJsonValueString>(N.ToString()));
   }
  }
  Coverage->SetArrayField(TEXT("normal_neighborhood"),Samples);

  const FVector Expected=FVector(-.5,0.,1.).GetSafeNormal();
  const bool bPass=!Got.ContainsNaN() && Got.X<-.25 && FVector::Distance(Got,Expected)<.10;
  if(!bDepthCovered) return Finish(TEXT("Center depth did not cover the geometric rig"),false,Got);
  if(!bPass) return Finish(TEXT("Signed geometric normal differed at verified rig depth"),false,Got);
  GeometricNormal=Got;
  bCalibrated=true;
  return true;
 }
};
static TWeakPtr<FScalebornSignedNormalRig> ActiveSignedNormalRig;
void RunScalebornSignedNormalRig(const TArray<FString>& Args,UWorld* G)
{
 FString Token; if(!FParse::Value(FCommandLine::Get(),TEXT("ScalebornSignedNormalRig="),Token) || Token!=TEXT("isolated")) { UE_LOG(LogTemp,Warning,TEXT("SignedNormalRig missing opt-in")); return; }
 const FString Saved=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
 if(!Saved.StartsWith(TEXT("F:/ScalebornWork/Temp/"),ESearchCase::IgnoreCase) || ActiveSignedNormalRig.IsValid() || !G || G->WorldType!=EWorldType::PIE || !GDynamicRHI || GDynamicRHI->GetInterfaceType()!=ERHIInterfaceType::D3D12 || IsForwardShadingEnabled(GetFeatureLevelShaderPlatform(G->GetFeatureLevel())))
 { UE_LOG(LogTemp,Warning,TEXT("SignedNormalRig requires isolated F Saved, PIE, D3D12, deferred, and a single instance")); return; }
 auto Rig=MakeShared<FScalebornSignedNormalRig>(); Rig->ResultPath=Saved/TEXT("PlanVerification/signed_normal_geometric_control.json"); ActiveSignedNormalRig=Rig;
 if(!Rig->Start(G)) { Rig->Finish(TEXT("Transient rig construction failed")); return; }
 FTSTicker::GetCoreTicker().AddTicker(TEXT("ScalebornSignedNormalRig"),0.f,[Rig](float){ return Rig->Tick(); });
}
FAutoConsoleCommandWithWorldAndArgs ScalebornSignedNormalRigCommand(TEXT("scaleborn.TestSignedNormalRig"), TEXT("Transient isolated signed-normal geometric control."),FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunScalebornSignedNormalRig));
}
#endif
