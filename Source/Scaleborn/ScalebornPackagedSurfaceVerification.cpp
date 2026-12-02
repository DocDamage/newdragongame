#include "CoreMinimal.h"

#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProperties.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "ScalebornGroundSurface.h"
#include "Serialization/JsonSerializer.h"

#if WITH_SCALEBORN_FOOTSTEP_LITE
#include "FSLFootstepComponent.h"
#include "FSLSoundSet.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Sound/SoundBase.h"
#endif

namespace
{
	bool HasSurfaceFixtureProfile(const TArray<FString>& Args)
	{
		FString Root, UserDir;
		const TCHAR* CommandLine = FCommandLine::Get();
		if (!Args.IsEmpty() || !FParse::Value(CommandLine, TEXT("ScalebornFixtureRoot="), Root)
			|| !FParse::Value(CommandLine, TEXT("UserDir="), UserDir)) return false;
		FString Saved = FPaths::ProjectSavedDir();
		FPaths::NormalizeDirectoryName(Root);
		FPaths::NormalizeDirectoryName(UserDir);
		FPaths::NormalizeDirectoryName(Saved);
		return FPaths::GetCleanFilename(Root).StartsWith(TEXT("ScalebornPackagedSurfaceVerification-"))
			&& FPaths::IsSamePath(Root, UserDir) && FPaths::IsSamePath(Saved, Root / TEXT("Saved"));
	}

	struct FPackagedSurfaceProbe
	{
		TWeakObjectPtr<UWorld> World;
		double Started = FPlatformTime::Seconds();
		TSharedRef<FJsonObject> Evidence = MakeShared<FJsonObject>();

		bool Finish(bool bPassed, const TCHAR* Message)
		{
			Evidence->SetBoolField(TEXT("passed"), bPassed);
			Evidence->SetBoolField(TEXT("cooked"), FPlatformProperties::RequiresCookedData());
			Evidence->SetStringField(TEXT("message"), Message);
			FString Output;
			const auto Writer = TJsonWriterFactory<>::Create(&Output);
			FJsonSerializer::Serialize(Evidence, Writer);
			const FString Filename = FPaths::ProjectSavedDir() / TEXT("packaged_surface_smoke.json");
			IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
			bPassed &= FFileHelper::SaveStringToFile(Output, *Filename);
			UE_LOG(LogTemp, Display, TEXT("SCALEBORN_PACKAGED_SURFACE %s %s"), bPassed ? TEXT("PASS") : TEXT("FAIL"), Message);
			FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
			return false;
		}

		void Capture(const TCHAR* Label, const FHitResult& Hit, const UStaticMesh& Mesh)
		{
			const auto Sample = MakeShared<FJsonObject>();
			Sample->SetStringField(TEXT("mesh"), Mesh.GetPathName());
			Sample->SetStringField(TEXT("physical_material"), Hit.PhysMaterial->GetPathName());
			Sample->SetNumberField(TEXT("x_cm"), Hit.ImpactPoint.X);
			Sample->SetNumberField(TEXT("y_cm"), Hit.ImpactPoint.Y);
			Sample->SetNumberField(TEXT("z_cm"), Hit.ImpactPoint.Z);
			Evidence->SetObjectField(Label, Sample);
		}

		bool Tick()
		{
			if (FPlatformTime::Seconds() - Started > 75.0) return Finish(false, TEXT("Beach terrain loading timed out"));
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
#if WITH_SCALEBORN_FOOTSTEP_LITE
			if (!Evidence->HasField(TEXT("footstep_cues")))
			{
				const APlayerController* Player = Game->GetFirstPlayerController();
				const APawn* Rider = Player ? Player->GetPawn() : nullptr;
				if (!Rider) return true;
				const TInlineComponentArray<UFSLFootstepComponent*> Components(Rider);
				if (Components.IsEmpty()) return true;
				if (Components.Num() != 1) return Finish(false, TEXT("Scarlett has more than one footstep component"));
				const UFSLSoundSet* Sounds = Components[0]->GetSoundSet();
				if (!Sounds) return Finish(false, TEXT("Scarlett has no footstep sound set"));
				const auto Cues = MakeShared<FJsonObject>();
				for (const auto& Sample : {
					TPair<EFSLSurface, const TCHAR*>(EFSLSurface::Sand, TEXT("Sand")),
					TPair<EFSLSurface, const TCHAR*>(EFSLSurface::Mud, TEXT("WetSand"))})
				{
					for (const auto& Motion : {
						TPair<EFSLAction, const TCHAR*>(EFSLAction::Walk, TEXT("Walk")),
						TPair<EFSLAction, const TCHAR*>(EFSLAction::Run, TEXT("Run"))})
					{
						const USoundBase* Cue = Sounds->GetSound(Sample.Key, Motion.Key);
						const FString Name = FString::Printf(TEXT("SC_SB_Boot_%s_%s"), Sample.Value, Motion.Value);
						const FString Path = FString::Printf(TEXT("/Game/Scaleborn/Audio/SurfaceFootsteps/Cues/%s.%s"), *Name, *Name);
						if (!Cue || Cue->GetPathName() != Path) return Finish(false, *FString::Printf(TEXT("Missing active cue %s"), *Name));
						Cues->SetStringField(FString(Sample.Value) + Motion.Value, Path);
					}
				}
				Evidence->SetObjectField(TEXT("footstep_cues"), Cues);
			}
#endif
			for (TActorIterator<AStaticMeshActor> It(Game); It; ++It)
			{
				const AStaticMeshActor* Terrain = *It;
				if (!Terrain->ActorHasTag(TEXT("ScalebornReferenceTerrain")) || !Terrain->ActorHasTag(TEXT("PirateBeach"))) continue;
				const UStaticMesh* Mesh = Terrain->GetStaticMeshComponent()->GetStaticMesh();
				if (!Mesh || !Mesh->GetPathName().Contains(TEXT("/ReferenceCoast/SurfacePilot/SM_PirateBeach")))
					return Finish(false, TEXT("The installed floor is missing the coast pilot mesh"));
				FVector Center, Extent;
				Terrain->GetActorBounds(true, Center, Extent);
				constexpr int32 SamplesPerAxis = 42;
				for (int32 X = 0; X < SamplesPerAxis; ++X)
				{
					for (int32 Y = 0; Y < SamplesPerAxis; ++Y)
					{
						const FVector Point = Center + FVector(Extent.X * (2. * (X + .5) / SamplesPerAxis - 1.),
							Extent.Y * (2. * (Y + .5) / SamplesPerAxis - 1.), 0.);
						const FVector Sweep(0, 0, Extent.Z + 150.0);
						FHitResult Hit;
						if (!ScalebornGroundSurface::Trace(*Game, Point + Sweep, Point - Sweep, nullptr, Hit)
							|| Hit.GetActor() != Terrain || !Hit.PhysMaterial.IsValid()) continue;
						const auto Surface = UScalebornGroundSurfaceLibrary::ClassifyGroundHit(Game, Hit);
						if (Surface == EScalebornGroundSurface::WetSand && !Evidence->HasField(TEXT("wet"))) Capture(TEXT("wet"), Hit, *Mesh);
						if (Surface == EScalebornGroundSurface::DrySand && !Evidence->HasField(TEXT("dry"))) Capture(TEXT("dry"), Hit, *Mesh);
						if (Evidence->HasField(TEXT("wet")) && Evidence->HasField(TEXT("dry")))
						{
							return Finish(true, TEXT("The installed beach returned distinct dry and wet ground contacts"));
						}
					}
				}
				return Finish(false, TEXT("The installed beach did not return both expected material sections"));
			}
			return true;
		}
	};

	void RunPackagedSurfaceProbe(const TArray<FString>& Args, UWorld* World)
	{
		if (!HasSurfaceFixtureProfile(Args))
		{
			UE_LOG(LogTemp, Warning, TEXT("SCALEBORN_PACKAGED_SURFACE refused non-isolated Saved directory %s"), *FPaths::ProjectSavedDir());
			return;
		}
		const auto Probe = MakeShared<FPackagedSurfaceProbe>();
		Probe->World = World && World->WorldType == EWorldType::Game ? World : nullptr;
		if (!FPlatformProperties::RequiresCookedData() && !FParse::Param(FCommandLine::Get(), TEXT("ScalebornFixtureAllowEditor")))
		{
			Probe->Finish(false, TEXT("Use a packaged executable or explicitly opt into the editor control"));
			return;
		}
		FTSTicker::GetCoreTicker().AddTicker(TEXT("ScalebornPackagedSurface"), 0.f, [Probe](float) { return Probe->Tick(); });
	}

	FAutoConsoleCommandWithWorldAndArgs PackagedSurfaceVerification(TEXT("scaleborn.TestPackagedSurface"),
		TEXT("Verify dry and wet contact on the installed coast with an isolated fixture profile."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunPackagedSurfaceProbe));
}
#endif
