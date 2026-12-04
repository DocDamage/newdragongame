#include "CoreMinimal.h"
#include "ScalebornArenaSharedRender.h"
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS && !WITH_EDITOR
#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Level.h"
#include "Engine/LevelStreaming.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"
#include "PrimitiveSceneProxy.h"
#include "Rendering/NaniteStreamingManager.h"
#include "RenderingThread.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "HAL/IConsoleManager.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/PlatformMisc.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProperties.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ScalebornArenaTrial.h"
#include "ScalebornCampaignSlots.h"
#include "ScalebornFabGameplay.h"
#include "ScalebornOathShard.h"
#include "ScalebornRiderActionComponent.h"
#include "ScalebornRiderInteractable.h"
#if !WITH_EDITOR
#include "ScalebornArenaCombatCompanionV2.h"
#endif
#include "ScalebornFabRegions.h"
#include "ScalebornPlayerController.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/UnrealType.h"
#include "UnrealClient.h"

namespace ScalebornPackagedArenaCandidate
{
using ScalebornArenaRoundOneDraft::EFixtureMode;
constexpr const TCHAR* CandidatePath = TEXT("/ScalebornArenaCandidate/Maps/LV_SoutheastCandidate");
constexpr const TCHAR* InstalledPath = TEXT("/Game/Scaleborn/World/Locations/LV_SoutheastCoast");
constexpr const TCHAR* TerrainPath = TEXT("/Game/Scaleborn/World/ReferenceCoast/SM_MedievalKingdom.SM_MedievalKingdom");
constexpr const TCHAR* GatePath = TEXT("/Game/Gladiator_Arena/Mesh/SM_MainEntrance.SM_MainEntrance");
constexpr const TCHAR* OuterPath = TEXT("/ScalebornArenaCandidate/Meshes/SM_ArenaFit_OuterFooting.SM_ArenaFit_OuterFooting");
constexpr const TCHAR* InnerPath = TEXT("/ScalebornArenaCandidate/Meshes/SM_ArenaFit_InnerFooting.SM_ArenaFit_InnerFooting");
constexpr const TCHAR* InstalledSandPath = TEXT("/Game/Scaleborn/World/Locations/SoutheastArenaFit/SM_ArenaFit_Sand.SM_ArenaFit_Sand");
constexpr const TCHAR* InstalledOuterPath = TEXT("/Game/Scaleborn/World/Locations/SoutheastArenaFit/SM_ArenaFit_OuterFooting.SM_ArenaFit_OuterFooting");
constexpr const TCHAR* InstalledInnerPath = TEXT("/Game/Scaleborn/World/Locations/SoutheastArenaFit/SM_ArenaFit_InnerFooting.SM_ArenaFit_InnerFooting");
constexpr const TCHAR* FrameNames[] = { TEXT("harbor_cobblestones"), TEXT("turning_junction"),
 TEXT("arena_approach"), TEXT("arena_portal"), TEXT("arena_sand_and_inner_trim") };

FVector Vector(const TArray<TSharedPtr<FJsonValue>>& A)
{
 check(A.Num() == 3); return FVector(A[0]->AsNumber(), A[1]->AsNumber(), A[2]->AsNumber());
}
TArray<TSharedPtr<FJsonValue>> Values(const FVector& V)
{
 return {MakeShared<FJsonValueNumber>(V.X),MakeShared<FJsonValueNumber>(V.Y),MakeShared<FJsonValueNumber>(V.Z)};
}
float SegmentDistance(const FVector& P,const FVector& A,const FVector& B)
{
 const FVector2D AP(P.X-A.X,P.Y-A.Y), AB(B.X-A.X,B.Y-A.Y);
 const double T=FMath::Clamp(FVector2D::DotProduct(AP,AB)/AB.SizeSquared(),0.,1.);
 return FVector2D::Distance(FVector2D(P.X,P.Y),FVector2D(A.X+T*AB.X,A.Y+T*AB.Y));
}
FVector OnAxis(const FVector& Base,double Yaw,double Along,double Across)
{
 return Base+FVector(FMath::Cos(Yaw)*Along-FMath::Sin(Yaw)*Across,
                     FMath::Sin(Yaw)*Along+FMath::Cos(Yaw)*Across,0.);
}
bool InsideTriangle2D(const FVector2D& P,const FVector2D& A,const FVector2D& B,const FVector2D& C)
{
 const double D=(B.Y-C.Y)*(A.X-C.X)+(C.X-B.X)*(A.Y-C.Y);
 if(FMath::Abs(D)<1.e-8) return false;
 const double U=((B.Y-C.Y)*(P.X-C.X)+(C.X-B.X)*(P.Y-C.Y))/D;
 const double V=((C.Y-A.Y)*(P.X-C.X)+(A.X-C.X)*(P.Y-C.Y))/D;
 return U>=-1.e-6 && V>=-1.e-6 && U+V<=1.+1.e-6;
}
bool ParseGeometry(const TSharedPtr<FJsonObject>& G,TArray<FVector>& Vertices,TArray<FIntVector>& Triangles)
{
 if(!G.IsValid()) return false;
 for(const auto& V:G->GetArrayField(TEXT("vertices")))
 {
  const auto& A=V->AsArray(); if(A.Num()!=3) return false; Vertices.Add(Vector(A));
 }
 for(const auto& V:G->GetArrayField(TEXT("triangles")))
 {
  const auto& A=V->AsArray(); if(A.Num()!=3) return false;
  const FIntVector T(A[0]->AsNumber(),A[1]->AsNumber(),A[2]->AsNumber());
  if(!Vertices.IsValidIndex(T.X) || !Vertices.IsValidIndex(T.Y) || !Vertices.IsValidIndex(T.Z)) return false;
  Triangles.Add(T);
 }
 return !Vertices.IsEmpty() && !Triangles.IsEmpty();
}

struct FHarborResidency
{
 TAtomic<bool> Complete{false};
 bool bSafe=false;
 bool bPrefetchDispatched=false;
 uint32 Resident=0;
 uint32 Total=0;
 uint32 FortressResident=0;
 uint32 FortressTotal=0;
 bool bFortressPrefetchDispatched=false;
 float QualityScale=0.f;
};

struct FProbe : TSharedFromThis<FProbe>
{
 enum class EStage : uint8 { World, Stream, Settle, WalkRoad, WalkEntry, FrameSettle, FrameWait, HarborHold, Combat };
 EStage Stage=EStage::World;
 EFixtureMode Mode=EFixtureMode::Candidate;
 FString Root, Failure;
 double Started=FPlatformTime::Seconds(), StageStarted=Started;
 TWeakObjectPtr<UWorld> World;
 TWeakObjectPtr<AScalebornPlayerController> Player;
 TWeakObjectPtr<ACharacter> Rider;
 TWeakObjectPtr<AScalebornFabRegions> Regions;
 TWeakObjectPtr<UStaticMeshComponent> Terrain;
 TArray<TWeakObjectPtr<UStaticMeshComponent>> RoadMeshes;
 TArray<FVector> RoadVertices,GateVertices;
 TArray<FIntVector> RoadTriangles,GateTriangles;
 TWeakObjectPtr<UStaticMeshComponent> OuterFooting;
 TArray<TWeakObjectPtr<AActor>> OuterWalls;
 bool RoadTrianglesCrossed[9] = {};
 int32 RoadFrontSign=0;
 TWeakObjectPtr<AActor> Gate, Entry, Approach;
 TWeakObjectPtr<ULevel> CandidateLevel;
#if !WITH_EDITOR
 TWeakObjectPtr<AScalebornArenaTrial> TrialActor;
 ScalebornArenaRoundOneDraft::FRunner Combat;
#endif
 TSharedPtr<FJsonObject> Input;
 TSharedRef<FJsonObject> Report=MakeShared<FJsonObject>();
 TArray<TSharedPtr<FJsonValue>> Samples, Frames, RenderEvidence;
 FVector Origin, Road[3], PreviousPosition;
 float Distance=0.f;
 int32 Waypoint=1, FrameIndex=0, SettledFrames=0;
 bool bHeldW=false;
 bool bFramePlaced=false;
 bool bColdObserve=false;
 bool bHoldHarbor=false;
 bool bPrefetchHarbor=false;
 bool bPrefetchFortress=false;
 FString HarborMeshVariant;
 FString FortressMeshVariant;
 TWeakObjectPtr<UStaticMeshComponent> FortressVariantComponent;
 TSharedPtr<FHarborResidency,ESPMode::ThreadSafe> HarborResidency;
 bool bLateHarborRequested=false;
 double HarborFirstCapture=0.;
 int32 FortressPrefetchTicks=0;
 uint32 FortressPrefetchPeak=0;
 bool bExactRoadTrianglesVerified=false, bGateVisualEnvelopeVerified=false;
 bool bFootingRailVerified=false, bCookedProvenanceVerified=false;
 FString PendingFrame;
 FVector FrameRider,FrameCamera;
 FRotator FrameRotation;

 const Nanite::FResources* HarborRoadResources() const
 {
  const UStaticMeshComponent* RoadPart=RoadMeshes.IsEmpty() ? nullptr : RoadMeshes[0].Get();
  const UStaticMesh* Mesh=RoadPart ? RoadPart->GetStaticMesh() : nullptr;
  const FStaticMeshRenderData* Data=Mesh ? Mesh->GetRenderData() : nullptr;
  return Data ? Data->NaniteResourcesPtr.Get() : nullptr;
 }

 const Nanite::FResources* HarborFortressResources() const
 {
  if(const UStaticMeshComponent* Component=FortressVariantComponent.Get())
  {
   const UStaticMesh* Mesh=Component->GetStaticMesh();
   const auto* Data=Mesh ? Mesh->GetRenderData() : nullptr;
   return Data ? Data->NaniteResourcesPtr.Get() : nullptr;
  }
  for(TActorIterator<AStaticMeshActor> It(World.Get());It;++It)
  {
   const auto* Component=It->GetStaticMeshComponent();
   const UStaticMesh* Mesh=Component ? Component->GetStaticMesh() : nullptr;
   if(It->GetLevel()!=CandidateLevel.Get() || !Mesh || Mesh->GetFName()!=FName(TEXT("SM_Sea_Cliff_Fortress"))) continue;
   const auto* Data=Mesh->GetRenderData();
   return Data ? Data->NaniteResourcesPtr.Get() : nullptr;
  }
  return nullptr;
 }

 void QueueHarborResidency(bool bRequestPrefetch=false)
 {
  const Nanite::FResources* Resources=HarborRoadResources();
  const Nanite::FResources* FortressResources=HarborFortressResources();
  HarborResidency=MakeShared<FHarborResidency,ESPMode::ThreadSafe>();
  ENQUEUE_RENDER_COMMAND(ScalebornSampleHarborResidency)(
      [Resources, FortressResources, bRequestPrefetch,
       bRequestFortress=bPrefetchFortress && !bLateHarborRequested, Result=HarborResidency](FRHICommandListImmediate&)
      {
       Result->bSafe=Resources && Nanite::GStreamingManager.IsSafeForRendering();
       if(Result->bSafe)
       {
        Result->Resident=Resources->NumResidentClusters;
        Result->Total=Resources->NumClusters;
        Result->QualityScale=Nanite::GStreamingManager.GetQualityScaleFactor();
        if(bRequestPrefetch)
        {
         Nanite::GStreamingManager.PrefetchResource(Resources,30u);
         Result->bPrefetchDispatched=true;
        }
       }
       if(FortressResources && Nanite::GStreamingManager.IsSafeForRendering())
       {
        Result->FortressResident=FortressResources->NumResidentClusters;
        Result->FortressTotal=FortressResources->NumClusters;
        if(bRequestFortress)
        {
         Nanite::GStreamingManager.PrefetchResource(FortressResources,30u);
         Result->bFortressPrefetchDispatched=true;
        }
       }
       Result->Complete.Store(true);
      });
 }


 bool IsInstalled() const { return Mode==EFixtureMode::Installed; }
 const TCHAR* ExpectedMap() const { return IsInstalled() ? InstalledPath : CandidatePath; }

 void StopInput()
 {
  if (bHeldW && Player.IsValid()) Player->SimulateKey(EKeys::W.GetFName(),false);
  bHeldW=false;
  if (Rider.IsValid()) Rider->GetCharacterMovement()->StopMovementImmediately();
 }
 bool Finish(bool Passed,const FString& Message)
 {
  StopInput();
#if !WITH_EDITOR
  Combat.Abort();
#endif
  Report->SetBoolField(TEXT("passed"),Passed); Report->SetBoolField(TEXT("finished"),true);
  Report->SetBoolField(TEXT("cooked"),FPlatformProperties::RequiresCookedData());
  Report->SetStringField(TEXT("message"),Message); Report->SetArrayField(TEXT("walk_samples"),Samples);
  Report->SetArrayField(TEXT("rendered_views"),Frames); Report->SetArrayField(TEXT("render_evidence"),RenderEvidence); Report->SetNumberField(TEXT("walk_distance_cm"),Distance);
  const FString Folder=Root/TEXT("Saved/PlanVerification/ArenaCandidate");
  IFileManager::Get().MakeDirectory(*Folder,true);
  FString Text; auto Writer=TJsonWriterFactory<>::Create(&Text); FJsonSerializer::Serialize(Report,Writer);
  const FString Output=Folder/(bColdObserve ? TEXT("arena-installed-cold.json") : TEXT("arena-candidate.json"));
  // No arbitrary output path, overwrite, or normal user save is permitted.
  const bool Saved=!IFileManager::Get().FileExists(*Output) && FFileHelper::SaveStringToFile(Text,*Output);
  FPlatformMisc::RequestExitWithStatus(false,Passed && Saved ? 0 : 1); return false;
 }
 bool FloorAt(const FVector& At,FHitResult& Hit) const
 {
  if (!World.IsValid() || !Rider.IsValid()) return false;
  FCollisionQueryParams Q(SCENE_QUERY_STAT(ArenaCandidateFloor),true,Rider.Get());
  const FVector Point(At.X,At.Y,Origin.Z);
  return World->LineTraceSingleByObjectType(Hit,Point+FVector(0,0,1900),Point+FVector(0,0,950),
      FCollisionObjectQueryParams(ECC_WorldStatic),Q)
      && Hit.GetComponent()==Terrain.Get() && !Hit.bStartPenetrating && Hit.ImpactNormal.Z>.82;
 }
 bool UniqueTagged(FName Tag,AActor*& Out) const
 {
  Out=nullptr; int32 Count=0;
  for (TActorIterator<AActor> It(World.Get());It;++It) if(It->ActorHasTag(Tag)) {Out=*It;++Count;}
  return Count==1;
 }
 bool ReadInput()
 {
  FString Text; const FString Path=Root/TEXT("Input/packaged-candidate-input.json");
  if (!FFileHelper::LoadFileToString(Text,*Path)) return false;
  const auto Reader=TJsonReaderFactory<>::Create(Text);
  if(!FJsonSerializer::Deserialize(Reader,Input) || !Input.IsValid()
      || Input->GetIntegerField(TEXT("version"))!=1 || Input->GetStringField(TEXT("candidate_map"))!=ExpectedMap()) return false;
  const auto RoadData=Input->GetObjectField(TEXT("road_geometry")), GateData=Input->GetObjectField(TEXT("gate_geometry"));
  if(RoadData->GetStringField(TEXT("verified_source_mesh"))!=TEXT("/Game/CastleTown/Static_Mesh/Cobblestone_Road/SM_Cobbles_4M.SM_Cobbles_4M")
      || GateData->GetStringField(TEXT("verified_source_mesh"))!=GatePath) return false;
  RoadFrontSign=Input->GetIntegerField(TEXT("road_front_sign"));
  if(RoadFrontSign < -1 || RoadFrontSign > 1) return false;
  return ParseGeometry(RoadData,RoadVertices,RoadTriangles) && ParseGeometry(GateData,GateVertices,GateTriangles);
 }
 bool CheckCandidate()
 {
  AActor *GateActor=nullptr,*EntryActor=nullptr,*ApproachActor=nullptr;
  if (!UniqueTagged(TEXT("ScalebornSoutheastArenaArchitecture"),GateActor)
      || !UniqueTagged(TEXT("ScalebornSoutheastArenaEntryMarker"),EntryActor)
      || !UniqueTagged(TEXT("ScalebornSoutheastArenaApproachMarker"),ApproachActor)) return false;
  Gate=GateActor; Entry=EntryActor; Approach=ApproachActor; CandidateLevel=GateActor->GetLevel();
  if (!CandidateLevel.IsValid() || EntryActor->GetLevel()!=CandidateLevel.Get() || ApproachActor->GetLevel()!=CandidateLevel.Get()) return false;
  const FString Prefix=FString(ExpectedMap())+TEXT("_LevelInstance_");
  int32 MatchingStreams=0;
  for (const ULevelStreaming* Stream : World->GetStreamingLevels())
  {
   if(!Stream || Stream->GetLoadedLevel()!=CandidateLevel.Get() || !Stream->IsLevelVisible()) continue;
   // UE 5.9 LoadLevelInstance_Internal sets the generated WorldAsset and
   // independently records the original on-disk package in PackageNameToLoad.
   FString Package=Stream->GetWorldAssetPackageName(); Package.RemoveFromStart(TEXT("/Temp"));
   const FString Suffix=Package.RightChop(Prefix.Len());
   const FString SourcePackage=Stream->PackageNameToLoad.ToString();
   UE_LOG(LogTemp,Log,TEXT("Arena %s stream instance=%s source=%s"),
      IsInstalled() ? TEXT("installed") : TEXT("candidate"),*Package,*SourcePackage);
   if(Package.StartsWith(Prefix) && Suffix.IsNumeric() && SourcePackage==ExpectedMap()) ++MatchingStreams;
  }
  if (MatchingStreams!=1) return false;
  auto* GateMesh=GateActor->FindComponentByClass<UStaticMeshComponent>();
  if (!GateMesh || !GateMesh->GetStaticMesh() || GateMesh->GetStaticMesh()->GetPathName()!=GatePath
      || GateMesh->GetCollisionEnabled()!=ECollisionEnabled::NoCollision) return false;
  TMap<FString,AActor*> ByName;
  for (TActorIterator<AActor> It(World.Get());It;++It) if(It->GetLevel()==CandidateLevel.Get())
  { if(ByName.Contains(It->GetName())) return false; ByName.Add(It->GetName(),*It); }
  const auto& Roles=Input->GetArrayField(TEXT("roles")); if(Roles.Num()!=55) return false;
  TMap<FString,AActor*> Selected;
  for (const auto& V : Roles)
  {
   const auto J=V->AsObject(); const FString Role=J->GetStringField(TEXT("role"));
   AActor* const* Found=ByName.Find(J->GetStringField(TEXT("name"))); if(!Found || !IsValid(*Found)) return false;
   AActor* A=*Found; if(A->GetClass()->GetName()!=J->GetStringField(TEXT("class")) || Selected.Contains(Role)) return false;
   for(const auto& Tag : J->GetArrayField(TEXT("tags"))) if(!A->ActorHasTag(*Tag->AsString())) return false;
   if(J->GetBoolField(TEXT("check_pose")))
   {
    const auto Pose=J->GetObjectField(TEXT("pose"));
    const auto Q=Pose->GetArrayField(TEXT("quat_xyzw")); if(Q.Num()!=4) return false;
    const FQuat Expected(Q[0]->AsNumber(),Q[1]->AsNumber(),Q[2]->AsNumber(),Q[3]->AsNumber());
    if(!A->GetActorLocation().Equals(Origin+Vector(Pose->GetArrayField(TEXT("location_cm"))),.05)
       || !A->GetActorQuat().Equals(Expected,.0001)
       || !A->GetActorScale3D().Equals(Vector(Pose->GetArrayField(TEXT("scale"))),.0001)) return false;
   }
   const TSharedPtr<FJsonValue> MeshValue=J->TryGetField(TEXT("mesh"));
   if(MeshValue.IsValid() && MeshValue->Type!=EJson::Null)
   {
    auto* C=A->FindComponentByClass<UStaticMeshComponent>();
    if(!C || !C->GetStaticMesh() || C->GetStaticMesh()->GetPathName()!=MeshValue->AsString()) return false;
    const TSharedPtr<FJsonValue> Collision=J->TryGetField(TEXT("collision"));
    if(Collision.IsValid() && Collision->Type!=EJson::Null && C->GetCollisionProfileName().ToString()!=Collision->AsString()) return false;
   }
   Selected.Add(Role,A);
  }
  if(Selected.Num()!=55 || Selected.FindRef(TEXT("portal"))!=GateActor
      || Selected.FindRef(TEXT("inside_entry"))!=EntryActor || Selected.FindRef(TEXT("outer_approach"))!=ApproachActor) return false;
  // Private native properties are read, never modified; check the actual actor references.
  AActor* Trial=Selected.FindRef(TEXT("trial")); if(!Cast<AScalebornArenaTrial>(Trial)) return false;
#if !WITH_EDITOR
  TrialActor=Cast<AScalebornArenaTrial>(Trial);
#endif
  auto CheckArray=[&](const TCHAR* Property,const TArray<FString>& Names)->bool
  {
   const FArrayProperty* Array=FindFProperty<FArrayProperty>(Trial->GetClass(),Property);
   const FObjectPropertyBase* Inner=Array ? CastField<FObjectPropertyBase>(Array->Inner) : nullptr;
   if(!Inner) return false; FScriptArrayHelper Helper(Array,Array->ContainerPtrToValuePtr<void>(Trial));
   if(Helper.Num()!=Names.Num()) return false;
   for(int32 I=0;I<Names.Num();++I) if(Inner->GetObjectPropertyValue(Helper.GetRawPtr(I))!=Selected.FindRef(Names[I])) return false;
   return true;
  };
  if(!CheckArray(TEXT("OpeningGuards"),{TEXT("opening_shield"),TEXT("opening_charger"),TEXT("opening_archer")})
     || !CheckArray(TEXT("ReinforcementPosts"),{TEXT("reinforcement_shield"),TEXT("reinforcement_charger")})) return false;
  const FObjectPropertyBase* Reward=FindFProperty<FObjectPropertyBase>(Trial->GetClass(),TEXT("RewardPost"));
  if(!Reward || Reward->GetObjectPropertyValue_InContainer(Trial)!=Selected.FindRef(TEXT("reward_post"))) return false;
  if(IsInstalled())
  {
   const AActor* SandActor=Selected.FindRef(TEXT("sand_floor"));
   const auto* Sand=SandActor ? SandActor->FindComponentByClass<UStaticMeshComponent>() : nullptr;
   if(!Sand || !Sand->GetStaticMesh() || Sand->GetStaticMesh()->GetPathName()!=InstalledSandPath
      || Sand->GetCollisionEnabled()!=ECollisionEnabled::NoCollision) return false;
  }
  const TCHAR* ExpectedOuter=IsInstalled() ? InstalledOuterPath : OuterPath;
  const TCHAR* ExpectedInner=IsInstalled() ? InstalledInnerPath : InnerPath;
  int32 Outer=0,Inner=0;
  for(TActorIterator<AStaticMeshActor> It(World.Get());It;++It) if(It->GetLevel()==CandidateLevel.Get())
  {
   auto* C=It->GetStaticMeshComponent(); if(!C || !C->GetStaticMesh()) continue;
   const FString Path=C->GetStaticMesh()->GetPathName();
   if(Path==ExpectedOuter || Path==ExpectedInner)
   {
    if(C->GetCollisionProfileName()!=TEXT("BlockAll") || C->GetCollisionResponseToChannel(ECC_Pawn)!=ECR_Block) return false;
    if(Path==ExpectedOuter) { ++Outer; OuterFooting=C; } else ++Inner;
   }
  }
  if(Outer!=1 || Inner!=1) return false;
  for(int32 Sector=0;Sector<18;++Sector) if(Sector!=9)
  {
   AActor* Wall=Selected.FindRef(FString::Printf(TEXT("outer_wall_%02d"),Sector));
   if(!Wall) return false; OuterWalls.Add(Wall);
  }
  if(OuterWalls.Num()!=17) return false;
  if(IsInstalled())
  {
   Report->SetStringField(TEXT("loaded_installed_level"),CandidateLevel->GetOutermost()->GetName());
   Report->SetStringField(TEXT("stream_source_package"),InstalledPath);
   Report->SetBoolField(TEXT("installed_fit_mesh_paths_verified"),true);
  }
  else Report->SetStringField(TEXT("loaded_candidate_level"),CandidateLevel->GetOutermost()->GetName());
  Report->SetNumberField(TEXT("matched_roles"),Selected.Num()); Report->SetBoolField(TEXT("trial_refs_match"),true);
  return true;
 }
 bool FindTerrain()
 {
  UStaticMeshComponent* Found=nullptr;
  for(TActorIterator<AStaticMeshActor> It(World.Get());It;++It)
  {
   auto* C=It->GetStaticMeshComponent();
   if(It->ActorHasTag(TEXT("ScalebornReferenceTerrain")) && It->ActorHasTag(TEXT("MedievalKingdom")) && C && C->GetStaticMesh()
      && C->GetStaticMesh()->GetPathName()==TerrainPath) { if(Found) return false; Found=C; }
  }
  Terrain=Found; return Found && Found->GetCollisionEnabled()!=ECollisionEnabled::NoCollision;
 }
 bool CheckRoadActors()
 {
  const auto& Expected=Input->GetArrayField(TEXT("road_poses"));
  if(Expected.Num()!=9) return false;
  for(const auto& V:Expected)
  {
   const auto J=V->AsObject(); AStaticMeshActor* Found=nullptr;
   for(TActorIterator<AStaticMeshActor> It(World.Get());It;++It)
    if(It->GetLevel()==CandidateLevel.Get() && It->GetName()==J->GetStringField(TEXT("name")))
    { if(Found) return false; Found=*It; }
   if(!Found) return false; auto* C=Found->GetStaticMeshComponent();
   if(!C || !C->GetStaticMesh() || C->GetStaticMesh()->GetPathName()!=J->GetStringField(TEXT("mesh"))
      || C->GetCollisionEnabled()!=ECollisionEnabled::NoCollision
      || C->GetCollisionProfileName()!=TEXT("NoCollision")
      || !Found->GetActorLocation().Equals(Origin+Vector(J->GetArrayField(TEXT("position_cm"))),.05)
      || !Found->GetActorScale3D().Equals(Vector(J->GetArrayField(TEXT("scale"))),.0001)) return false;
   const FVector E=Vector(J->GetArrayField(TEXT("rotation_deg")));
   if(!Found->GetActorRotation().Equals(FRotator(E.X,E.Y,E.Z),.02)) return false;
   const auto& Materials=J->GetArrayField(TEXT("materials"));
   if(C->GetNumMaterials()!=Materials.Num()) return false;
   for(int32 I=0;I<Materials.Num();++I)
    if(!C->GetMaterial(I) || C->GetMaterial(I)->GetPathName()!=Materials[I]->AsString()) return false;
   RoadMeshes.Add(C);
  }
  return RoadMeshes.Num()==9;
 }

 bool ApplyHarborMeshVariant()
 {
  if(HarborMeshVariant.IsEmpty()) return true;
  const FString AssetName=FString(TEXT("SM_Cobbles_"))+HarborMeshVariant;
  const FString AssetPath=TEXT("/ScalebornArenaResidencyProbe/Meshes/")+AssetName+TEXT(".")+AssetName;
  UStaticMesh* Replacement=LoadObject<UStaticMesh>(nullptr,*AssetPath);
  UStaticMesh* Original=RoadMeshes.IsEmpty() ? nullptr : RoadMeshes[0]->GetStaticMesh();
  if(!Replacement || !Original)
  {
   Report->SetStringField(TEXT("harbor_substitution_failure"),TEXT("Missing source or packaged variant mesh"));
   return false;
  }
  const FVector OriginDelta=Replacement->GetBounds().Origin-Original->GetBounds().Origin;
  const FVector ExtentDelta=Replacement->GetBounds().BoxExtent-Original->GetBounds().BoxExtent;
  Report->SetArrayField(TEXT("harbor_bounds_center_delta_cm"),Values(OriginDelta));
  Report->SetArrayField(TEXT("harbor_bounds_extent_delta_cm"),Values(ExtentDelta));
  if(Replacement->GetStaticMaterials().Num()!=Original->GetStaticMaterials().Num()
     || OriginDelta.GetAbsMax()>5.0 || ExtentDelta.GetAbsMax()>5.0)
  {
   Report->SetStringField(TEXT("harbor_substitution_failure"),TEXT("Material count or cooked bounds mismatch"));
   return false;
  }
  for(int32 Slot=0; Slot<Original->GetStaticMaterials().Num(); ++Slot)
   if(Replacement->GetMaterial(Slot)!=Original->GetMaterial(Slot))
   {
    Report->SetStringField(TEXT("harbor_substitution_failure"),TEXT("Cooked material identity changed"));
    return false;
   }
  int32 Replaced=0;
  for(TActorIterator<AStaticMeshActor> It(World.Get()); It; ++It)
  {
   if(It->GetLevel()!=CandidateLevel.Get()) continue;
   UStaticMeshComponent* Part=It->GetStaticMeshComponent();
   if(!Part || !Part->IsRegistered() || Part->GetStaticMesh()!=Original || Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision)
    continue;
   Part->UnregisterComponent();
   const bool Changed=Part->SetStaticMesh(Replacement);
   Part->RegisterComponent();
   if(!Changed || !Part->IsRegistered() || Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision) return false;
   ++Replaced;
  }
  if(Replaced<9 || RoadMeshes.ContainsByPredicate([Replacement](const auto& Part)
      {return !Part.IsValid() || Part->GetStaticMesh()!=Replacement;})) return false;
  Report->SetStringField(TEXT("harbor_mesh_variant"),HarborMeshVariant);
  Report->SetStringField(TEXT("harbor_mesh_path"),Replacement->GetPathName());
  Report->SetNumberField(TEXT("harbor_mesh_components_changed"),Replaced);
  return true;
 }

 bool ApplyFortressMeshVariant()
 {
  if(FortressMeshVariant.IsEmpty()) return true;
  const auto Fail=[this](const TCHAR* Reason)
  {
   Report->SetStringField(TEXT("fortress_substitution_failure"),Reason);
   return false;
  };
  UStaticMeshComponent* Selected=nullptr;
  const FVector HarborFortressLocation(-259596.446,344886.171,1208.930);
  for(TActorIterator<AStaticMeshActor> It(World.Get());It;++It)
  {
   if(It->GetLevel()!=CandidateLevel.Get() || !It->GetActorLocation().Equals(HarborFortressLocation,5.)) continue;
   UStaticMeshComponent* Part=It->GetStaticMeshComponent();
   const UStaticMesh* Mesh=Part ? Part->GetStaticMesh() : nullptr;
   if(!Mesh || Mesh->GetFName()!=FName(TEXT("SM_Sea_Cliff_Fortress"))) continue;
   if(Selected) return Fail(TEXT("Found duplicate harbor fortress actor"));
   Selected=Part;
  }
  if(!Selected || !Selected->IsRegistered()) return Fail(TEXT("Installed harbor actor missing or unregistered"));
  const UStaticMesh* Original=Selected->GetStaticMesh();
  const FString Name=FString(TEXT("SM_Fortress_"))+FortressMeshVariant;
  const FString Path=TEXT("/ScalebornFortressResidencyProbe/Meshes/")+Name+TEXT(".")+Name;
  UStaticMesh* Replacement=LoadObject<UStaticMesh>(nullptr,*Path);
  if(!Replacement || !Replacement->HasValidNaniteData()) return Fail(TEXT("Cooked variant missing or lacks Nanite resources"));
  Report->SetNumberField(TEXT("fortress_original_lod0_triangles"),Original->GetNumTriangles(0));
  Report->SetNumberField(TEXT("fortress_variant_lod0_triangles"),Replacement->GetNumTriangles(0));
  if(Replacement->GetNumTriangles(0)!=Original->GetNumTriangles(0)
     || Replacement->GetStaticMaterials().Num()!=Original->GetStaticMaterials().Num()) return Fail(TEXT("Fallback triangles or material count differ"));
  for(int32 Slot=0;Slot<Original->GetStaticMaterials().Num();++Slot)
   if(Replacement->GetMaterial(Slot)!=Original->GetMaterial(Slot)) return Fail(TEXT("Cooked variant material identity differs"));
  const FBoxSphereBounds OriginalBounds=Original->GetBounds();
  const FBoxSphereBounds NewBounds=Replacement->GetBounds();
  Report->SetArrayField(TEXT("fortress_bounds_origin_delta_cm"),Values(NewBounds.Origin-OriginalBounds.Origin));
  Report->SetArrayField(TEXT("fortress_bounds_extent_delta_cm"),Values(NewBounds.BoxExtent-OriginalBounds.BoxExtent));
  if(!OriginalBounds.Origin.Equals(NewBounds.Origin,5.) || !OriginalBounds.BoxExtent.Equals(NewBounds.BoxExtent,5.)) return Fail(TEXT("Cooked variant bounds differ"));
  const auto Collision=Selected->GetCollisionEnabled();
  const FTransform Transform=Selected->GetComponentTransform();
  Selected->UnregisterComponent();
  const bool bChanged=Selected->SetStaticMesh(Replacement);
  Selected->RegisterComponent();
  if(!bChanged || !Selected->IsRegistered() || Selected->GetCollisionEnabled()!=Collision
     || !Selected->GetComponentTransform().Equals(Transform)) return Fail(TEXT("Substitution changed registration, collision or transform"));
  FortressVariantComponent=Selected;
  Report->SetStringField(TEXT("fortress_mesh_variant"),FortressMeshVariant);
  Report->SetStringField(TEXT("fortress_variant_component"),Selected->GetPathName());
  return true;
 }

 bool ObserveColdCheckpoint()
 {
  const auto* Trial=TrialActor.Get();
  const auto* Gameplay=Player->GetFabGameplay();
  const auto* Actions=Rider->FindComponentByClass<UScalebornRiderActionComponent>();
  auto* Slots=UScalebornCampaignSlots::Find(World.Get());
  if(!Trial || !Gameplay || !Actions || !Slots || Slots->HasPendingCampaign()
     || FVector::DistSquared(Rider->GetActorLocation(),Trial->GetActorLocation())<=FMath::Square(1750.0))
   return Finish(false,TEXT("Cold Arena bindings or isolated observation position failed"));
  bool bCampaignChanged=false;
  const int32 Campaign=Slots->ClaimCampaign(bCampaignChanged);
  if(bCampaignChanged || Campaign<1 || Campaign>UScalebornCampaignSlots::Count)
   return Finish(false,TEXT("Cold Arena campaign identity invalid"));
  const FString Slot=Campaign==1 ? TEXT("ScalebornShatteredOath")
     : FString::Printf(TEXT("ScalebornShatteredOath_Campaign%d"),Campaign);
  // Startup already loaded progress through the normal player controller. Read
  // the primary checkpoint separately so there is no second restore or save.
  const auto* Saved=Cast<UScalebornOathProgress>(UGameplayStatics::LoadGameFromSlot(Slot,0));
  if(!Saved || Saved->ProgressVersion!=UScalebornOathProgress::CurrentVersion || !Saved->PlayerState.bHasLeveling)
   return Finish(false,TEXT("Cold Arena primary checkpoint missing or incompatible"));
  FScalebornPlayerSnapshot Live;
  Gameplay->CapturePlayerStats(Live);
  Actions->CaptureFirearms(Live.Firearms);
  const FScalebornPlayerSnapshot& Checkpoint=Saved->PlayerState;
  const bool bMatched=Live.bHasLeveling && FMath::IsNearlyEqual(Live.UpgradeCurrency,Checkpoint.UpgradeCurrency,.01)
     && FMath::IsNearlyEqual(Live.Health,Checkpoint.Health,.05f) && Live.Firearms.Rifle==Checkpoint.Firearms.Rifle
     && Live.Firearms.RifleReserve==Checkpoint.Firearms.RifleReserve;

  int32 RewardHearths=0;
  for(TActorIterator<AScalebornRiderInteractable> It(World.Get());It;++It)
   if(It->GetLevel()==Trial->GetLevel() && It->ActorHasTag(TEXT("ScalebornSoutheastArenaReward")) && It->IsHearth())
    ++RewardHearths;
  Report->SetNumberField(TEXT("subsystem_campaign"),Campaign);
  Report->SetStringField(TEXT("observed_save_slot"),Slot);
  Report->SetStringField(TEXT("cold_load_path"),TEXT("normal packaged startup"));
  Report->SetNumberField(TEXT("saved_currency"),Checkpoint.UpgradeCurrency);
  Report->SetNumberField(TEXT("loaded_currency"),Live.UpgradeCurrency);
  Report->SetNumberField(TEXT("saved_health"),Checkpoint.Health);
  Report->SetNumberField(TEXT("loaded_health"),Live.Health);
  Report->SetNumberField(TEXT("saved_rifle_ammo"),Checkpoint.Firearms.Rifle);
  Report->SetNumberField(TEXT("loaded_rifle_ammo"),Live.Firearms.Rifle);
  Report->SetNumberField(TEXT("saved_rifle_reserve"),Checkpoint.Firearms.RifleReserve);
  Report->SetNumberField(TEXT("loaded_rifle_reserve"),Live.Firearms.RifleReserve);
  Report->SetNumberField(TEXT("round_after_cold_load"),Trial->GetRound());
  Report->SetBoolField(TEXT("cleared_after_cold_load"),Trial->IsCleared());
  Report->SetNumberField(TEXT("reward_hearth_count_after_cold_load"),RewardHearths);
  Report->SetBoolField(TEXT("cold_observation_complete"),true);
  Report->SetBoolField(TEXT("cold_checkpoint_matched"),bMatched);
  return Finish(bMatched,bMatched ? TEXT("Installed Arena cold checkpoint and live trial observed")
     : TEXT("Installed Arena cold live player state differed from the primary checkpoint"));
 }
 bool OnRoadTriangles(const UStaticMeshComponent& Mesh,const FVector& Position) const
 {
  const FVector2D Point(Position.X,Position.Y);
  for(const FIntVector& T:RoadTriangles)
  {
   const FVector A=Mesh.GetComponentTransform().TransformPosition(RoadVertices[T.X]);
   const FVector B=Mesh.GetComponentTransform().TransformPosition(RoadVertices[T.Y]);
   const FVector C=Mesh.GetComponentTransform().TransformPosition(RoadVertices[T.Z]);
   const double Cross=FVector::CrossProduct(B-A,C-A).Z;
   if(RoadFrontSign && Cross*RoadFrontSign<=0.) continue;
   if(InsideTriangle2D(Point,FVector2D(A.X,A.Y),FVector2D(B.X,B.Y),FVector2D(C.X,C.Y))) return true;
  }
  return false;
 }
 bool RecordGrounded(const FVector* Route,int32 Count)
 {
  auto* M=Rider->GetCharacterMovement(); const FVector Position=Rider->GetActorLocation();
  float Offset=FLT_MAX; for(int32 I=1;I<Count;++I) Offset=FMath::Min(Offset,SegmentDistance(Position,Route[I-1],Route[I]));
  const FHitResult& Floor=M->CurrentFloor.HitResult;
  if(!M->IsMovingOnGround() || !Floor.bBlockingHit || Floor.bStartPenetrating || Floor.GetComponent()!=Terrain.Get()
     || Offset>195.f-Rider->GetCapsuleComponent()->GetScaledCapsuleRadius()) return false;
  Distance+=FVector::Dist2D(Position,PreviousPosition); PreviousPosition=Position;
  auto J=MakeShared<FJsonObject>(); J->SetArrayField(TEXT("position_cm"),Values(Position));
  J->SetNumberField(TEXT("offset_cm"),Offset); J->SetStringField(TEXT("floor"),Floor.GetComponent()->GetPathName());
  Samples.Add(MakeShared<FJsonValueObject>(J)); return true;
 }
 bool SurveyEntry()
 {
  const FVector A=Approach->GetActorLocation(), B=Entry->GetActorLocation();
  const FVector Axis=(B-A).GetSafeNormal2D(), Side(-Axis.Y,Axis.X,0);
  const float Length=FVector::Dist2D(A,B), Radius=Rider->GetCapsuleComponent()->GetScaledCapsuleRadius();
  const float Half=Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
  if(!FMath::IsNearlyEqual(Length,1240.f,1.f)) return false;
  int32 Count=0; FCollisionObjectQueryParams Objects; Objects.AddObjectTypesToQuery(ECC_WorldStatic);
  Objects.AddObjectTypesToQuery(ECC_WorldDynamic); Objects.AddObjectTypesToQuery(ECC_Pawn);
  for(float Lateral : {-Radius,0.f,Radius}) for(int32 Along=0;Along<=1200;Along+=80)
  {
   const FVector P=A+Axis*Along+Side*Lateral, N=A+Axis*FMath::Min(Length,float(Along+80))+Side*Lateral;
   FHitResult F0,F1; if(!FloorAt(P,F0) || !FloorAt(N,F1)) return false;
   FCollisionQueryParams Q(SCENE_QUERY_STAT(ArenaCandidateCapsule),false,Rider.Get()); FHitResult Hit;
   const bool bHit=World->SweepSingleByObjectType(Hit,F0.ImpactPoint+FVector(0,0,Half+3),
       F1.ImpactPoint+FVector(0,0,Half+3),FQuat::Identity,Objects,FCollisionShape::MakeCapsule(Radius,Half),Q);
   if(bHit && Hit.GetComponent()!=Terrain.Get() && Hit.GetComponent()
      && Hit.GetComponent()->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block) return false;
   ++Count;
  }
  Report->SetNumberField(TEXT("entry_capsule_sweeps"),Count); return Count==48;
 }
 bool CheckGateEnvelope()
 {
  auto* Mesh=Gate->FindComponentByClass<UStaticMeshComponent>(); if(!Mesh) return false;
  const FVector A=Approach->GetActorLocation(), B=Entry->GetActorLocation();
  const FVector Axis=(B-A).GetSafeNormal2D(), Side(-Axis.Y,Axis.X,0);
  const float Plane=FVector::DotProduct(Gate->GetActorLocation()-A,Axis);
  FHitResult Floor; if(!FloorAt(A+Axis*Plane,Floor)) return false;
  const double Radius=Rider->GetCapsuleComponent()->GetScaledCapsuleRadius();
  const double Half=Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
  int32 HitCount=0, RayCount=0;
  for(double Offset:{-Radius,-.5*Radius,0.,.5*Radius,Radius})
  for(double Fraction:{.16,.33,.50,.67,.83})
  {
   const FVector2D Query(Offset,3.+2.*Half*Fraction); bool Hit=false;
   for(const FIntVector& T:GateTriangles)
   {
    const FVector P0=Mesh->GetComponentTransform().TransformPosition(GateVertices[T.X]);
    const FVector P1=Mesh->GetComponentTransform().TransformPosition(GateVertices[T.Y]);
    const FVector P2=Mesh->GetComponentTransform().TransformPosition(GateVertices[T.Z]);
    const FVector2D X0(FVector::DotProduct(P0-A,Side),P0.Z-Floor.ImpactPoint.Z);
    const FVector2D X1(FVector::DotProduct(P1-A,Side),P1.Z-Floor.ImpactPoint.Z);
    const FVector2D X2(FVector::DotProduct(P2-A,Side),P2.Z-Floor.ImpactPoint.Z);
    if(InsideTriangle2D(Query,X0,X1,X2)) {Hit=true;break;}
   }
   ++RayCount; if(Hit) ++HitCount;
  }
  Report->SetNumberField(TEXT("gate_source_projection_rays"),RayCount);
  Report->SetNumberField(TEXT("gate_source_projection_intersections"),HitCount);
  // These are projected certified source triangles through the live transform;
  // equality to the mounted cooked mesh remains a separate provenance gate.
  bGateVisualEnvelopeVerified=RayCount==25 && HitCount==0; return bGateVisualEnvelopeVerified;
 }
 void CaptureRenderEvidence(const FVector& Camera)
 {
  const auto Frame=ScalebornArenaSharedRender::CaptureRenderEvidence(World.Get(),Camera,FrameNames[FrameIndex]);
  RenderEvidence.Add(MakeShared<FJsonValueObject>(Frame));
 }

 bool CheckOuterRail()
 {
  // Measure the approved footing and retain both terrain and scene hits for diagnosis.
  auto D=MakeShared<FJsonObject>(); Report->SetObjectField(TEXT("rail_363_diagnostic"),D);
  D->SetStringField(TEXT("stage"),TEXT("setup"));
  D->SetStringField(TEXT("outer_component"),GetPathNameSafe(OuterFooting.Get()));
  D->SetStringField(TEXT("terrain_component"),GetPathNameSafe(Terrain.Get()));
  D->SetArrayField(TEXT("origin_cm"),Values(Origin));
  if(!OuterFooting.IsValid() || !Terrain.IsValid() || !Rider.IsValid() || !World.IsValid())
  {D->SetStringField(TEXT("failure"),TEXT("missing_component_or_world"));return false;}
  D->SetBoolField(TEXT("outer_registered"),OuterFooting->IsRegistered());
  D->SetStringField(TEXT("outer_profile"),OuterFooting->GetCollisionProfileName().ToString());
  D->SetNumberField(TEXT("outer_collision_enabled"),(int32)OuterFooting->GetCollisionEnabled());
  D->SetNumberField(TEXT("outer_object_type"),(int32)OuterFooting->GetCollisionObjectType());
  D->SetArrayField(TEXT("outer_bounds_origin_cm"),Values(OuterFooting->Bounds.Origin));
  D->SetArrayField(TEXT("outer_bounds_extent_cm"),Values(OuterFooting->Bounds.BoxExtent));
  const double OuterRadius=Input->GetNumberField(TEXT("outer_rail_radius_cm"));
  D->SetNumberField(TEXT("expected_outer_radius_cm"),OuterRadius);
  if(OuterRadius<1800. || OuterRadius>2000.) {D->SetStringField(TEXT("failure"),TEXT("invalid_radius"));return false;}
  const FVector Center=Origin+FVector(6400,850,0);D->SetArrayField(TEXT("center_cm"),Values(Center));
  FCollisionObjectQueryParams Objects; Objects.AddObjectTypesToQuery(ECC_WorldStatic); Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
  auto RecordHit=[](const FHitResult& H,bool bHit) {
   auto J=MakeShared<FJsonObject>();J->SetBoolField(TEXT("hit"),bHit);J->SetBoolField(TEXT("start_penetrating"),H.bStartPenetrating);
   J->SetStringField(TEXT("actor"),GetPathNameSafe(H.GetActor()));J->SetStringField(TEXT("component"),GetPathNameSafe(H.GetComponent()));
   J->SetArrayField(TEXT("impact_cm"),Values(H.ImpactPoint));J->SetArrayField(TEXT("normal"),Values(H.ImpactNormal));return J;
  };
  auto FloorProbe=[&](const FVector& At,const TCHAR* Label,FHitResult& Out)->bool {
   FCollisionQueryParams Q(SCENE_QUERY_STAT(ArenaRailFloorDiagnostic),true,Rider.Get());
   const FVector P(At.X,At.Y,Origin.Z),A=P+FVector(0,0,1900),B=P+FVector(0,0,950);
   const bool bAny=World->LineTraceSingleByObjectType(Out,A,B,FCollisionObjectQueryParams(ECC_WorldStatic),Q);
   FHitResult Direct;const bool bDirect=Terrain->LineTraceComponent(Direct,A,B,Q);
   auto J=MakeShared<FJsonObject>();J->SetArrayField(TEXT("start_cm"),Values(A));J->SetArrayField(TEXT("end_cm"),Values(B));
   J->SetObjectField(TEXT("scene"),RecordHit(Out,bAny));J->SetObjectField(TEXT("terrain_only"),RecordHit(Direct,bDirect));
   // Sample the footing datum on the exact terrain. The scene can hit a retained wall above it.
   const bool SceneFloor = bAny && Out.GetComponent() == Terrain.Get()
       && !Out.bStartPenetrating && Out.ImpactNormal.Z > .82;
   const bool TerrainDatum = bDirect && Direct.GetComponent() == Terrain.Get()
       && !Direct.bStartPenetrating && Direct.ImpactNormal.Z > .82;
   J->SetBoolField(TEXT("scene_first_hit_is_terrain"), SceneFloor);
   J->SetBoolField(TEXT("terrain_datum_gate"), TerrainDatum);
   D->SetObjectField(Label, J);
   Out = Direct;
   return TerrainDatum;
  };
  int32 RayHits=0;TArray<TSharedPtr<FJsonValue>> Rays;
  for(double Offset:{-.2,.2})
  {
   const double Angle=FMath::DegreesToRadians(363.+Offset);const FVector Radial(FMath::Cos(Angle),FMath::Sin(Angle),0.);
   const FVector Lip=Center+Radial*OuterRadius+FVector(0,0,1217.);const FVector Outside=Lip+Radial*30.,Inside=Lip-Radial*18.;
   FHitResult F0,F1;const bool A=FloorProbe(Outside,Offset<0?TEXT("ray_minus_outside_floor"):TEXT("ray_plus_outside_floor"),F0);
   const bool B=FloorProbe(Inside,Offset<0?TEXT("ray_minus_inside_floor"):TEXT("ray_plus_inside_floor"),F1);
   auto J=MakeShared<FJsonObject>();J->SetNumberField(TEXT("angle_deg"),363.+Offset);J->SetBoolField(TEXT("floors_pass"),A&&B);
   if(A&&B){const double Base=FMath::Max(F0.ImpactPoint.Z,F1.ImpactPoint.Z),Z=.5*(Base+Origin.Z+1217.);
    FCollisionQueryParams Q(SCENE_QUERY_STAT(ArenaCandidateRailRay),false,Rider.Get());Q.AddIgnoredActor(Terrain->GetOwner());
    const FVector Start(Outside.X,Outside.Y,Z),End(Inside.X,Inside.Y,Z);FHitResult H;
    const bool Hit=World->LineTraceSingleByObjectType(H,Start,End,Objects,Q);const double Radius=FVector::Dist2D(H.ImpactPoint,Center),Normal=FVector::DotProduct(H.ImpactNormal,Radial);
    const bool Pass=Hit && !H.bStartPenetrating && H.GetComponent()==OuterFooting.Get() && FMath::Abs(Radius-OuterRadius)<=5. && Normal>=.7;
    J->SetArrayField(TEXT("start_cm"),Values(Start));J->SetArrayField(TEXT("end_cm"),Values(End));J->SetObjectField(TEXT("result"),RecordHit(H,Hit));J->SetNumberField(TEXT("hit_radius_cm"),Radius);J->SetNumberField(TEXT("radial_normal_dot"),Normal);J->SetBoolField(TEXT("original_gate"),Pass);if(Pass)++RayHits;
   }else J->SetBoolField(TEXT("original_gate"),false);
   Rays.Add(MakeShared<FJsonValueObject>(J));
  }
  D->SetArrayField(TEXT("offset_rays"),Rays);D->SetNumberField(TEXT("offset_pass_count"),RayHits);
  if(RayHits!=2){D->SetStringField(TEXT("failure"),TEXT("offset_floor_or_rail"));return false;}
  const double Angle=FMath::DegreesToRadians(363.);const FVector Radial(FMath::Cos(Angle),FMath::Sin(Angle),0.);
  const FVector Lip=Center+Radial*OuterRadius+FVector(0,0,1217.);const float Radius=Rider->GetCapsuleComponent()->GetScaledCapsuleRadius(),Half=Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
  const FVector Outside=Lip+Radial*(Radius+50.),Inside=Lip-Radial*(Radius+20.);FHitResult F0,F1;
  const bool A=FloorProbe(Outside,TEXT("capsule_outside_floor"),F0),B=FloorProbe(Inside,TEXT("capsule_inside_floor"),F1);
  if(!A||!B){D->SetStringField(TEXT("failure"),TEXT("capsule_floor"));return false;}
  const double Z=FMath::Max(F0.ImpactPoint.Z,F1.ImpactPoint.Z)+Half+3.;FCollisionQueryParams Q(SCENE_QUERY_STAT(ArenaCandidateRailCapsule),false,Rider.Get());Q.AddIgnoredActor(Terrain->GetOwner());
  for(const auto& Wall:OuterWalls){if(!Wall.IsValid()){D->SetStringField(TEXT("failure"),TEXT("missing_wall_ignore"));return false;}Q.AddIgnoredActor(Wall.Get());}
  const FVector Start(Outside.X,Outside.Y,Z),End(Inside.X,Inside.Y,Z);FHitResult H;const bool Hit=World->SweepSingleByObjectType(H,Start,End,FQuat::Identity,Objects,FCollisionShape::MakeCapsule(Radius,Half),Q);
  const double HitRadius=FVector::Dist2D(H.ImpactPoint,Center),Normal=FVector::DotProduct(H.ImpactNormal,Radial);
  bFootingRailVerified=RayHits==2 && Hit && !H.bStartPenetrating && H.GetComponent()==OuterFooting.Get() && FMath::Abs(HitRadius-OuterRadius)<=5. && Normal>=.7;
  auto J=RecordHit(H,Hit);J->SetArrayField(TEXT("start_cm"),Values(Start));J->SetArrayField(TEXT("end_cm"),Values(End));J->SetNumberField(TEXT("capsule_radius_cm"),Radius);J->SetNumberField(TEXT("capsule_half_height_cm"),Half);J->SetNumberField(TEXT("hit_radius_cm"),HitRadius);J->SetNumberField(TEXT("radial_normal_dot"),Normal);J->SetBoolField(TEXT("original_gate"),bFootingRailVerified);D->SetObjectField(TEXT("capsule"),J);
  D->SetStringField(TEXT("stage"),TEXT("complete"));D->SetStringField(TEXT("failure"),bFootingRailVerified?TEXT(""):TEXT("capsule_trace"));
  Report->SetNumberField(TEXT("rail_offset_hits"),RayHits);Report->SetBoolField(TEXT("rail_capsule_hit"),bFootingRailVerified);Report->SetNumberField(TEXT("rail_capsule_hit_radius_cm"),HitRadius);Report->SetNumberField(TEXT("rail_capsule_normal_dot"),Normal);return bFootingRailVerified;
 }
 bool Tick(float)
 {
  if(FPlatformTime::Seconds()-Started>(FParse::Param(FCommandLine::Get(),TEXT("ScalebornArenaCombat"))?720.:240.)) return Finish(false,TEXT("Fixture timeout"));
  if(!World.IsValid()) return false;
  if(Stage==EStage::World)
  {
   if(World->GetMapName()!=TEXT("LV_PirateBeach") || (!Input.IsValid() && !ReadInput())) return Finish(false,TEXT("Bad persistent map or Arena manifest"));
   if(!bColdObserve && (!GEngine || !GEngine->GameViewport || !GEngine->GameViewport->Viewport
      || GEngine->GameViewport->Viewport->GetSizeXY()!=FIntPoint(1280,720))) return Finish(false,TEXT("Expected normal 1280x720 game viewport"));
   Player=Cast<AScalebornPlayerController>(World->GetFirstPlayerController()); Rider=Player.IsValid()?Cast<ACharacter>(Player->GetPawn()):nullptr;
   if(!Rider.IsValid() || !Rider->GetCharacterMovement()->IsMovingOnGround()) return true;
   if(bColdObserve && !Player->CanLoadProgress()) return true;
   for(TActorIterator<AScalebornFabRegions> It(World.Get());It;++It) {Regions=*It;break;} if(!Regions.IsValid()) return true;
   Origin=AScalebornFabRegions::GetRegionCenter(TEXT("SoutheastCoast"));
   Rider->SetCanBeDamaged(false); auto* M=Rider->GetCharacterMovement(); M->StopMovementImmediately(); M->SetMovementMode(MOVE_None);
   if(!Rider->SetActorLocation(Origin+FVector(0,65000,5500),false,nullptr,ETeleportType::TeleportPhysics)) return Finish(false,TEXT("Stream staging failed"));
   Stage=EStage::Stream; StageStarted=FPlatformTime::Seconds(); return true;
  }
  if(!Player.IsValid() || !Rider.IsValid() || !Regions.IsValid()) return Finish(false,TEXT("Lost player or region"));
  if(Stage==EStage::Stream)
  {
   if(!Regions->IsRegionVisible(TEXT("SoutheastCoast"))) return true;
   if(!FindTerrain() || !CheckCandidate() || !CheckRoadActors()) return Finish(false,TEXT("Candidate identity, actor roles, references, road poses, or terrain mismatch"));
   if(!ApplyHarborMeshVariant()) return Finish(false,TEXT("Isolated harbor mesh substitution failed"));
   if(bColdObserve) return ObserveColdCheckpoint();
   if(!SurveyEntry() || !CheckGateEnvelope() || !CheckOuterRail())
    return Finish(false,TEXT("Entry floor/capsule, gate source projection, or static footing rail failed"));
   Road[0]=Origin+FVector(7750,-3850,0); Road[1]=Origin+FVector(6850,-2100,0); Road[2]=Approach->GetActorLocation();
   FHitResult Floor; if(!FloorAt(Road[0],Floor)) return Finish(false,TEXT("Harbor floor mismatch"));
   const FRotator Facing=(Road[1]-Road[0]).GetSafeNormal2D().Rotation();
   const FVector Start=Floor.ImpactPoint+FVector(0,0,Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+12);
   if(!Rider->TeleportTo(Start,Facing)) return Finish(false,TEXT("Harbor start teleport failed"));
   Player->SetControlRotation(Facing); Rider->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
   Stage=EStage::Settle; StageStarted=FPlatformTime::Seconds(); return true;
  }
  if(Stage==EStage::Settle)
  {
   if(!Rider->GetCharacterMovement()->IsMovingOnGround()) return true;
   PreviousPosition=Rider->GetActorLocation(); Player->SimulateKey(EKeys::W.GetFName(),true); bHeldW=true;
   Stage=EStage::WalkRoad; StageStarted=FPlatformTime::Seconds(); return true;
  }
  if(Stage==EStage::WalkRoad || Stage==EStage::WalkEntry)
  {
   if(FPlatformTime::Seconds()-StageStarted>60.) return Finish(false,TEXT("Walking timeout"));
   const FVector EntryRoute[2]={Approach->GetActorLocation(),Entry->GetActorLocation()};
   if(!RecordGrounded(Stage==EStage::WalkRoad?Road:EntryRoute,Stage==EStage::WalkRoad?3:2)) return Finish(false,TEXT("Lost owner-5 floor or route width"));
   if(Stage==EStage::WalkRoad) for(int32 I=0;I<RoadMeshes.Num();++I)
   {
    if(!RoadMeshes[I].IsValid()) return Finish(false,TEXT("Lost road mesh"));
    if(OnRoadTriangles(*RoadMeshes[I],Rider->GetActorLocation())) RoadTrianglesCrossed[I]=true;
   }
   const FVector Target=Stage==EStage::WalkRoad?Road[Waypoint]:EntryRoute[1];
   if(FVector::Dist2D(Rider->GetActorLocation(),Target)<=40.)
   {
    if(Stage==EStage::WalkRoad && Waypoint==1) ++Waypoint;
    else if(Stage==EStage::WalkRoad)
    {
     if(Distance<=2500.) return Finish(false,TEXT("Road walk too short"));
     for(bool bCrossed:RoadTrianglesCrossed) if(!bCrossed) return Finish(false,TEXT("Road source-triangle footprint not crossed"));
     bExactRoadTrianglesVerified=true;
     Report->SetBoolField(TEXT("all_nine_source_triangle_footprints_crossed"),true);
     Stage=EStage::WalkEntry; StageStarted=FPlatformTime::Seconds();
    }
    else
    {
     const FVector Axis=(EntryRoute[1]-EntryRoute[0]).GetSafeNormal2D();
     const float Plane=FVector::DotProduct(Gate->GetActorLocation()-EntryRoute[0],Axis);
     if(FVector::DotProduct(Rider->GetActorLocation()-EntryRoute[0],Axis)<=Plane+Rider->GetCapsuleComponent()->GetScaledCapsuleRadius())
      return Finish(false,TEXT("Rider did not cross gate"));
     if(!bExactRoadTrianglesVerified || !bGateVisualEnvelopeVerified || !bFootingRailVerified)
      return Finish(false,TEXT("Route or candidate-geometry checks did not pass"));
     StopInput(); Stage=EStage::FrameSettle; StageStarted=FPlatformTime::Seconds(); SettledFrames=0; return true;
    }
   }
   const FVector Next=Stage==EStage::WalkRoad?Road[Waypoint]:EntryRoute[1];
   Player->SetControlRotation((Next-Rider->GetActorLocation()).GetSafeNormal2D().Rotation()); return true;
  }
  if(Stage==EStage::FrameSettle)
  {
   const double H=FMath::Atan2(Road[1].Y-Road[0].Y,Road[1].X-Road[0].X);
   const double A=FMath::Atan2(Road[2].Y-Road[1].Y,Road[2].X-Road[1].X);
   const FVector Places[]={OnAxis(Road[0],H,390,0),OnAxis(Road[1],H,-210,65),OnAxis(Road[2],A,-430,-45),
                           Origin+FVector(6400,-1230,0),Origin+FVector(6470,290,0)};
   const FVector Targets[]={Road[1],OnAxis(Road[1],A,130,0),Road[2],Origin+FVector(6400,400,0),Origin+FVector(6920,2000,0)};
   if(!bFramePlaced)
   {
    FHitResult Floor; if(!FloorAt(Places[FrameIndex],Floor)) return Finish(false,TEXT("Capture floor mismatch"));
    const FRotator Facing=(Targets[FrameIndex]-Places[FrameIndex]).GetSafeNormal2D().Rotation();
    if(!Rider->TeleportTo(Floor.ImpactPoint+FVector(0,0,Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+12),Facing)) return Finish(false,TEXT("Capture placement failed"));
    Player->SetControlRotation(FRotator(-27,Facing.Yaw,0)); Rider->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
    bFramePlaced=true;
   }
   if(!Rider->GetCharacterMovement()->IsMovingOnGround()) return true;
   if(Rider->GetCharacterMovement()->CurrentFloor.HitResult.GetComponent()!=Terrain.Get()) return Finish(false,TEXT("Capture actual floor mismatch"));
   if(FrameIndex==0 && SettledFrames==0 && !ApplyFortressMeshVariant()) return Finish(false,TEXT("Isolated fortress mesh substitution failed"));
   if(++SettledFrames<24 || !Player->PlayerCameraManager) return true;
   const FString Folder=Root/TEXT("Saved/PlanVerification/ArenaCandidate"); IFileManager::Get().MakeDirectory(*Folder,true);
   PendingFrame=Folder/(FString(FrameNames[FrameIndex])+TEXT(".png"));
   if(IFileManager::Get().FileExists(*PendingFrame)) return Finish(false,TEXT("Capture already exists"));
   FrameRider=Rider->GetActorLocation(); FrameCamera=Player->PlayerCameraManager->GetCameraLocation();
   FrameRotation=Player->PlayerCameraManager->GetCameraRotation();
   CaptureRenderEvidence(FrameCamera);
   if(bHoldHarbor && FrameIndex==0) QueueHarborResidency(bPrefetchHarbor);
   FScreenshotRequest::RequestScreenshot(PendingFrame,false,false,false,FIntRect(),true);
   Stage=EStage::FrameWait; StageStarted=FPlatformTime::Seconds(); return true;
  }
  if(Stage==EStage::HarborHold)
  {
   const bool bStillHolding=FPlatformTime::Seconds()-HarborFirstCapture<12.;
   if(bPrefetchFortress)
   {
    if(HarborResidency)
    {
     if(!HarborResidency->Complete.Load()) return true;
     FortressPrefetchPeak=FMath::Max(FortressPrefetchPeak,HarborResidency->FortressResident);
     HarborResidency.Reset();
    }
    if(bStillHolding && (++FortressPrefetchTicks % 8)==0) QueueHarborResidency();
   }
   if(bStillHolding) return true;
   PendingFrame=Root/TEXT("Saved/PlanVerification/ArenaCandidate/harbor_cobblestones_held.png");
   if(IFileManager::Get().FileExists(*PendingFrame)) return Finish(false,TEXT("Held harbor capture already exists"));
   const auto Render=ScalebornArenaSharedRender::CaptureRenderEvidence(World.Get(),
       Player->PlayerCameraManager->GetCameraLocation(),TEXT("harbor_cobblestones_held"));
   Report->SetObjectField(TEXT("held_harbor_render_evidence"),Render);
   bLateHarborRequested=true;
   QueueHarborResidency();
   FScreenshotRequest::RequestScreenshot(PendingFrame,false,false,false,FIntRect(),true);
   Stage=EStage::FrameWait; StageStarted=FPlatformTime::Seconds(); return true;
  }
  if(Stage==EStage::FrameWait)
  {
   if(FPlatformTime::Seconds()-StageStarted>25.) return Finish(false,TEXT("Screenshot timeout"));
   if(IFileManager::Get().FileSize(*PendingFrame)<=0) return true;
   if(HarborResidency && !HarborResidency->Complete.Load()) return true;
   if(!Rider->GetCharacterMovement()->IsMovingOnGround()
      || Rider->GetCharacterMovement()->CurrentFloor.HitResult.GetComponent()!=Terrain.Get()
      || FVector::Dist(Rider->GetActorLocation(),FrameRider)>2.
      || FVector::Dist(Player->PlayerCameraManager->GetCameraLocation(),FrameCamera)>5.
      || !Player->PlayerCameraManager->GetCameraRotation().Equals(FrameRotation,1.))
      return Finish(false,TEXT("Captured view did not remain grounded and stable"));
   auto J=MakeShared<FJsonObject>(); J->SetStringField(TEXT("name"),FrameNames[FrameIndex]);
   J->SetStringField(TEXT("image"),PendingFrame); J->SetArrayField(TEXT("rider_position_cm"),Values(Rider->GetActorLocation()));
   J->SetBoolField(TEXT("grounded"),true); J->SetStringField(TEXT("floor_component"),Terrain->GetPathName());
   J->SetArrayField(TEXT("camera_position_cm"),Values(Player->PlayerCameraManager->GetCameraLocation()));
   const FRotator R=Player->PlayerCameraManager->GetCameraRotation();
   J->SetArrayField(TEXT("camera_rotation_deg"),Values(FVector(R.Pitch,R.Yaw,R.Roll)));
   if(HarborResidency)
   {
    const auto Residency=MakeShared<FJsonObject>();
    Residency->SetBoolField(TEXT("safe_render_thread_sample"),HarborResidency->bSafe);
    Residency->SetBoolField(TEXT("prefetch_dispatched"),HarborResidency->bPrefetchDispatched);
    if(HarborResidency->bSafe)
    {
     Residency->SetNumberField(TEXT("resident_clusters"),HarborResidency->Resident);
     Residency->SetNumberField(TEXT("total_clusters"),HarborResidency->Total);
     Residency->SetNumberField(TEXT("quality_scale"),HarborResidency->QualityScale);
    }
    J->SetObjectField(TEXT("nanite_road_residency"),Residency);
    if(HarborResidency->FortressTotal)
    {
     const auto Fortress=MakeShared<FJsonObject>();
     Fortress->SetNumberField(TEXT("resident_clusters"),HarborResidency->FortressResident);
     Fortress->SetNumberField(TEXT("total_clusters"),HarborResidency->FortressTotal);
     Fortress->SetBoolField(TEXT("prefetch_dispatched"),HarborResidency->bFortressPrefetchDispatched);
     J->SetObjectField(TEXT("nanite_fortress_residency"),Fortress);
    }
    HarborResidency.Reset();
   }
   if(bLateHarborRequested && FrameIndex==0)
   {
    J->SetStringField(TEXT("name"),TEXT("harbor_cobblestones_held"));
    J->SetNumberField(TEXT("held_seconds"),FPlatformTime::Seconds()-HarborFirstCapture);
    if(bPrefetchFortress) J->SetNumberField(TEXT("fortress_prefetch_peak_clusters"),FortressPrefetchPeak);
    Report->SetObjectField(TEXT("held_harbor_frame"),J);
   }
   else
   {
    Frames.Add(MakeShared<FJsonValueObject>(J));
    if(bHoldHarbor && FrameIndex==0)
    {
     HarborFirstCapture=FPlatformTime::Seconds();
     Stage=EStage::HarborHold; StageStarted=HarborFirstCapture; return true;
    }
   }
   if(++FrameIndex==5)
   {
    Report->SetBoolField(TEXT("diagnostic_complete"),true);
    Report->SetBoolField(TEXT("cooked_provenance_verified"),bCookedProvenanceVerified);
#if !WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("ScalebornArenaCombat")))
    {
     if(!Combat.Start(World.Get(),Player.Get(),Rider.Get(),TrialActor.Get(),Terrain.Get(),Entry.Get(),Approach.Get(),Gate.Get(),Root,Mode,
       bExactRoadTrianglesVerified && bGateVisualEnvelopeVerified && bFootingRailVerified,Report))
      return Finish(false,TEXT("Arena combat fixture did not start"));
     Stage=EStage::Combat;StageStarted=FPlatformTime::Seconds();return true;
    }
#endif
    // Keep the frames for review, but never label the result accepted until
    // independent cooked provenance and protected-map parity are implemented.
    if(IsInstalled()) return Finish(false,TEXT("Installed route and five views complete; cook provenance requires host verification"));
    return Finish(bCookedProvenanceVerified,bCookedProvenanceVerified
       ? TEXT("Candidate route and five views complete")
       : TEXT("Diagnostic views complete; cooked provenance and protected parity unverified"));
   }
   SettledFrames=0; bFramePlaced=false; Stage=EStage::FrameSettle; StageStarted=FPlatformTime::Seconds(); return true;
  }
#if !WITH_EDITOR
  if(Stage==EStage::Combat)
  {
   if(Combat.Tick())return true;
   if(Combat.State!=ScalebornArenaRoundOneDraft::FRunner::EState::Done)return Finish(false,TEXT("Arena combat/reward/return failed"));
   Report->SetBoolField(TEXT("combat_reward_same_world_return_complete"),true);
   return Finish(false,IsInstalled()
      ? TEXT("Installed Arena combat, reward and same-world return completed; cook provenance requires host verification")
      : TEXT("Combat, reward and same-world return completed; cooked provenance and installed parity remain unverified"));
  }
#endif
  return Finish(false,TEXT("Unexpected state"));
 }
};

void Run(const TArray<FString>& Args,UWorld* World)
{
 FString Root;
 EFixtureMode Mode=EFixtureMode::Candidate;
 if(!Args.IsEmpty() || !World || World->WorldType!=EWorldType::Game || !ScalebornArenaRoundOneDraft::TryGetFixtureRoot(Root,Mode))
 { UE_LOG(LogTemp,Error,TEXT("Arena replay refused: cooked isolated F: candidate or installed fixture required")); return; }
 const TCHAR* Cmd=FCommandLine::Get();
 const bool bColdObserve=FParse::Param(Cmd,TEXT("ScalebornArenaColdObserve"));
 if(bColdObserve && (Mode!=EFixtureMode::Installed || FParse::Param(Cmd,TEXT("ScalebornArenaCombat"))
    || IFileManager::Get().FileExists(*(Root/TEXT("Saved/PlanVerification/ArenaCandidate/arena-installed-cold.json")))))
 { UE_LOG(LogTemp,Error,TEXT("Arena cold observation requires an installed non-combat fixture and a fresh receipt path")); return; }
 const auto Probe=MakeShared<FProbe>(); Probe->Root=Root; Probe->World=World; Probe->Mode=Mode;
 Probe->bColdObserve=bColdObserve;
 FString HarborVariant;
 if(FParse::Value(Cmd,TEXT("ScalebornArenaHarborMesh="),HarborVariant))
 {
  if(Mode!=EFixtureMode::Installed || bColdObserve
     || !FParse::Param(Cmd,TEXT("ScalebornArenaHoldHarbor"))
     || FParse::Param(Cmd,TEXT("ScalebornArenaCombat"))
     || !(HarborVariant==TEXT("Control") || HarborVariant==TEXT("Resident")))
  {
   UE_LOG(LogTemp,Error,TEXT("Harbor mesh substitution requires the isolated installed harbor visual hold"));
   return;
  }
  Probe->HarborMeshVariant=HarborVariant;
 }
 Probe->bHoldHarbor=Mode==EFixtureMode::Installed && !bColdObserve
     && FParse::Param(Cmd,TEXT("ScalebornArenaHoldHarbor"));
 Probe->bPrefetchHarbor=Probe->bHoldHarbor && FParse::Param(Cmd,TEXT("ScalebornArenaPrefetchHarbor"));
 Probe->bPrefetchFortress=Probe->bHoldHarbor && !FParse::Param(Cmd,TEXT("ScalebornArenaCombat"))
     && FParse::Param(Cmd,TEXT("ScalebornArenaPrefetchFortress"));
 FString FortressVariant;
 if(FParse::Value(Cmd,TEXT("ScalebornArenaFortressMesh="),FortressVariant))
 {
  if(!Probe->bHoldHarbor || Probe->bPrefetchFortress || FParse::Param(Cmd,TEXT("ScalebornArenaCombat"))
     || !(FortressVariant==TEXT("Control") || FortressVariant==TEXT("Resident")))
  {
   UE_LOG(LogTemp,Error,TEXT("Fortress mesh substitution requires the isolated installed harbor visual hold"));
   return;
  }
  Probe->FortressMeshVariant=FortressVariant;
 }
 if(Probe->bHoldHarbor) Probe->Report->SetBoolField(TEXT("harbor_prefetch_requested"),Probe->bPrefetchHarbor);
 Probe->Report->SetStringField(TEXT("fixture_mode"),Mode==EFixtureMode::Installed ? TEXT("installed") : TEXT("candidate"));
 if(bColdObserve) Probe->Report->SetBoolField(TEXT("cooked_provenance_verified"),false);
 FTSTicker::GetCoreTicker().AddTicker(TEXT("ScalebornPackagedArenaCandidate"),0.f,[Probe](float Delta){return Probe->Tick(Delta);});
}
FAutoConsoleCommandWithWorldAndArgs Command(TEXT("scaleborn.TestPackagedArenaCandidate"),
 TEXT("Verify an isolated cooked Arena candidate or installed map through real input and normal camera."),FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Run));
}
#endif
