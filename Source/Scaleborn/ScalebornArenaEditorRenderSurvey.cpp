#include "CoreMinimal.h"
#include "ScalebornArenaSharedRender.h"
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS && WITH_EDITOR
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "StaticMeshResources.h"
#include "PrimitiveSceneProxy.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "HAL/IConsoleManager.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
namespace ScalebornArenaEditorSurvey
{

void Capture(const TArray<FString> &Args, UWorld *World)
{
  if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1)
    return;
  FString Path = FPaths::ConvertRelativePathToFull(Args[0]);
  FPaths::NormalizeFilename(Path);
  const FString Prefix(TEXT("F:/ScalebornWork/Temp/ScalebornArenaMatchedSurvey-"));
  if (!Path.StartsWith(Prefix, ESearchCase::IgnoreCase) || Path.Contains(TEXT("..")) ||
      !Path.EndsWith(TEXT("/harbor.json")) || FPaths::FileExists(Path))
    return;
  const FString Leaf = FPaths::GetCleanFilename(FPaths::GetPath(Path));
  if (Leaf.Len() != FString(TEXT("ScalebornArenaMatchedSurvey-")).Len() + 8)
    return;
  for (TCHAR C : Leaf.Right(8))
    if (!FChar::IsHexDigit(C))
      return;
  if (!IFileManager::Get().DirectoryExists(*FPaths::GetPath(Path)))
    return;
  APlayerCameraManager *Manager = UGameplayStatics::GetPlayerCameraManager(World, 0);
  if (!Manager)
    return;
  const FVector Camera = Manager->GetCameraLocation();
  const FRotator Rotation = Manager->GetCameraRotation();
  auto Frame = ScalebornArenaSharedRender::CaptureRenderEvidence(World, Camera, TEXT("harbor_cobblestones"));
  Frame->SetArrayField(TEXT("camera_rotation_deg"), ScalebornArenaSharedRender::Values(FVector(
                                                        Rotation.Pitch, Rotation.Yaw, Rotation.Roll)));
  Frame->SetNumberField(TEXT("camera_fov_deg"), Manager->GetFOVAngle());
  FString Json;
  auto Writer = TJsonWriterFactory<>::Create(&Json);
  if (!FJsonSerializer::Serialize(Frame, Writer))
    return;
  FFileHelper::SaveStringToFile(Json, *Path);
}
FAutoConsoleCommandWithWorldAndArgs Command(TEXT("scaleborn.ArenaEditorRenderSurvey"),
                                            TEXT("Read-only scoped PIE render evidence"),
                                            FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Capture));
} // namespace ScalebornArenaEditorSurvey
#endif
