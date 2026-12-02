#include "CoreMinimal.h"

#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "CometforgeFunctions.h"
#include "CometforgeSettings.h"
#include "CometforgeSubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/TextBlock.h"
#include "Containers/Ticker.h"
#include "ContentStreaming.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformProperties.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ProfilingDebugging/MiscTrace.h"
#include "ScalebornGroundSurface.h"
#include "ScalebornOathShard.h"
#include "ScalebornPlayerController.h"
#include "ScalebornPopulationCharacter.h"
#include "ScalebornResidentDialogue.h"
#include "ScalebornResidentMemory.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	const FString FixtureSaveSlot(TEXT("ScalebornShatteredOath"));
	const FString ResidentId(TEXT("PirateBeach/Tidemark"));
	const FString Question(TEXT("Mara, where does the middle stone near the tide line point?"));
	const FString Duplicate(TEXT("This second input should wait for the first question."));
	const FVector FloorCenter(4500.0, 0.0, 6000.0);
	constexpr double FloorHalfHeight = 50.0;
	constexpr double BenchmarkWalkSeconds = 1.5;
	const FString BenchmarkQuestion(TEXT("What should Scarlett know about this place? Give her two sentences."));

	struct FResidentBenchmarkRoute
	{
		const TCHAR* Label;
		FName Region;
		FName PopulationId;
		FVector GroundHint;
		FRotator Facing;
		EScalebornGroundSurface StartSurface;
	};

	// Both starts were traced on the installed geometry by the surface playtest.
	const FResidentBenchmarkRoute BeachWalkRoute{TEXT("Beach"), TEXT("PirateBeach"), TEXT("Tidemark"),
		{26518.25, -10006.38, 249.91}, {0.0, -90.0, 0.0}, EScalebornGroundSurface::DrySand};
	const FResidentBenchmarkRoute VolcanicWalkRoute{TEXT("Volcano"), TEXT("VolcanoLand"), TEXT("Emberforge"),
		{240606.48, 256119.87, 6450.0}, {0.0, 180.0, 0.0}, EScalebornGroundSurface::Gravel};

	struct FResidentBenchmarkFrame
	{
		double Elapsed = 0.0;
		double Milliseconds = 0.0;
		double TravelCm = 0.0;
		int64 TextureOverBudgetBytes = 0;
		int32 WantedTextures = 0;
		bool bGrounded = false;
	};

	struct FResidentBenchmarkPass
	{
		TArray<FResidentBenchmarkFrame> Frames;
		FVector Origin = FVector::ZeroVector;
		double Started = 0.0;
		double LastSample = 0.0;
		uint64 WorkingSetAtStart = 0;
		uint64 WorkingSetAtEnd = 0;

		void Start(const ACharacter& Rider, double Now)
		{
			Origin = Rider.GetActorLocation();
			Started = LastSample = Now;
			WorkingSetAtStart = FPlatformMemory::GetStats().UsedPhysical;
		}

		void Sample(const ACharacter& Rider, double Now)
		{
			FResidentBenchmarkFrame& Frame = Frames.AddDefaulted_GetRef();
			Frame.Elapsed = Now - Started;
			Frame.Milliseconds = (Now - LastSample) * 1000.0;
			Frame.TravelCm = FVector::Dist2D(Origin, Rider.GetActorLocation());
			Frame.bGrounded = Rider.GetCharacterMovement()->IsMovingOnGround();
			LastSample = Now;
			const auto& Manager = IStreamingManager::Get();
			if (Manager.IsTextureStreamingEnabled())
			{
				const auto& Textures = Manager.GetTextureStreamingManager();
				Frame.WantedTextures = Textures.GetNumWantingResources();
				Frame.TextureOverBudgetBytes = Textures.GetMemoryOverBudget();
			}
		}

		TSharedRef<FJsonObject> Summarize(double ThroughSeconds) const
		{
			auto Result = MakeShared<FJsonObject>();
			TArray<double> FrameTimes;
			double TravelCm = 0.0;
			int32 GroundedFrames = 0;
			int32 PeakWantedTextures = 0;
			int64 PeakTextureOverBudgetBytes = 0;
			for (const auto& Frame : Frames)
			{
				if (Frame.Elapsed > ThroughSeconds) break;
				FrameTimes.Add(Frame.Milliseconds);
				TravelCm = Frame.TravelCm;
				GroundedFrames += Frame.bGrounded ? 1 : 0;
				PeakWantedTextures = FMath::Max(PeakWantedTextures, Frame.WantedTextures);
				PeakTextureOverBudgetBytes = FMath::Max(PeakTextureOverBudgetBytes, Frame.TextureOverBudgetBytes);
			}
			FrameTimes.Sort();
			TArray<TSharedPtr<FJsonValue>> Samples;
			Samples.Reserve(FrameTimes.Num());
			for (double Time : FrameTimes) Samples.Add(MakeShared<FJsonValueNumber>(Time));
			Result->SetNumberField(TEXT("frames"), FrameTimes.Num());
			Result->SetArrayField(TEXT("frame_ms"), Samples);
			Result->SetNumberField(TEXT("grounded_frames"), GroundedFrames);
			Result->SetNumberField(TEXT("distance_cm"), TravelCm);
			Result->SetNumberField(TEXT("start_x_cm"), Origin.X);
			Result->SetNumberField(TEXT("start_y_cm"), Origin.Y);
			Result->SetNumberField(TEXT("start_z_cm"), Origin.Z);
			if (!FrameTimes.IsEmpty())
			{
				Result->SetNumberField(TEXT("p50_frame_ms"), FrameTimes[FMath::CeilToInt32(FrameTimes.Num() * .50) - 1]);
				Result->SetNumberField(TEXT("p95_frame_ms"), FrameTimes[FMath::CeilToInt32(FrameTimes.Num() * .95) - 1]);
			}
			Result->SetNumberField(TEXT("working_set_pass_start_mib"), static_cast<double>(WorkingSetAtStart) / (1024.0 * 1024.0));
			Result->SetNumberField(TEXT("working_set_pass_end_mib"), static_cast<double>(WorkingSetAtEnd) / (1024.0 * 1024.0));
			Result->SetNumberField(TEXT("peak_wanted_textures"), PeakWantedTextures);
			Result->SetNumberField(TEXT("peak_texture_over_budget_bytes"), static_cast<double>(PeakTextureOverBudgetBytes));
			return Result;
		}
	};

	bool IsIsolatedPackagedProbe(const TArray<FString>& Args)
	{
		FString Root, UserDir;
		const TCHAR* CommandLine = FCommandLine::Get();
		if (!FParse::Value(CommandLine, TEXT("ScalebornFixtureRoot="), Root)
			|| !FParse::Value(CommandLine, TEXT("UserDir="), UserDir)) return false;
		FString SavedDir = FPaths::ProjectSavedDir();
		FPaths::NormalizeDirectoryName(Root);
		FPaths::NormalizeDirectoryName(UserDir);
		FPaths::NormalizeDirectoryName(SavedDir);
		return Args.Num() == 1 && (Args[0] == TEXT("Write") || Args[0] == TEXT("Read"))
			&& FPaths::GetCleanFilename(Root).StartsWith(TEXT("ScalebornPackagedResidentVerification-"))
			&& FPaths::IsSamePath(Root, UserDir)
			&& FPaths::IsSamePath(SavedDir, Root / TEXT("Saved"));
	}

	bool HasRecordedExchange(const FCometforgeMemorySnapshot& Snapshot, const FString& Identity = ResidentId,
		const FString& PlayerQuestion = Question)
	{
		const auto* Resident = Snapshot.Npcs.Find(Identity);
		if (!Resident) return false;
		const bool bHasQuestion = Resident->Records.ContainsByPredicate([&PlayerQuestion](const FCometMemoryRecordData& Record)
		{
			return Record.Tags.Contains(TEXT("role:player")) && Record.Content.Contains(PlayerQuestion);
		});
		const FString ReplyPrefix = Identity + TEXT(": ");
		const bool bHasReply = Resident->Records.ContainsByPredicate([&ReplyPrefix](const FCometMemoryRecordData& Record)
		{
			return Record.Tags.Contains(TEXT("role:npc")) && Record.Content.StartsWith(ReplyPrefix)
				&& Record.Content.Len() > ReplyPrefix.Len() && !Record.Content.Contains(TEXT("[Cometforge]"));
		});
		return bHasQuestion && bHasReply;
	}

	bool HasSavedExchange()
	{
		const auto* Saved = Cast<UScalebornOathProgress>(UGameplayStatics::LoadGameFromSlot(FixtureSaveSlot, 0));
		return Saved && Saved->ProgressVersion == UScalebornOathProgress::CurrentVersion
			&& HasRecordedExchange(Saved->ResidentMemory) && (Saved->ExpeditionSteps.FindRef(TEXT("Tidemark")) & 1);
	}

	bool SetUpInteraction(UWorld& World, AScalebornPlayerController& Player, ACharacter& Rider, AScalebornPopulationCharacter& Resident)
	{
		auto* Floor = World.SpawnActor<AActor>();
		if (!Floor) return false;
		auto* Box = NewObject<UBoxComponent>(Floor);
		Floor->SetRootComponent(Box);
		Floor->AddInstanceComponent(Box);
		Box->SetBoxExtent({2400.0, 2400.0, FloorHalfHeight});
		Box->SetCollisionProfileName(TEXT("BlockAll"));
		Box->RegisterComponent();
		Floor->SetActorLocation(FloorCenter);

		Rider.SetCanBeDamaged(false);
		auto* Movement = Rider.GetCharacterMovement();
		Movement->StopMovementImmediately();
		Rider.SetActorLocationAndRotation(FloorCenter + FVector(0.0, 0.0, 150.0), FRotator::ZeroRotator,
			false, nullptr, ETeleportType::TeleportPhysics);
		Movement->SetMovementMode(MOVE_Falling);
		Player.SetControlRotation(FRotator::ZeroRotator);

		Resident.SetActorTickEnabled(false);
		Resident.GetCharacterMovement()->DisableMovement();
		const double Height = Resident.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		Resident.SetActorLocation(FloorCenter + FVector(150.0, 0.0, FloorHalfHeight + Height),
			false, nullptr, ETeleportType::TeleportPhysics);
		return true;
	}

	bool DismissWithSlate(AScalebornPlayerController& Player, UScalebornResidentDialogue& Panel, FKey Key)
	{
		if (!FSlateApplication::IsInitialized()) return false;
		auto& Slate = FSlateApplication::Get();
		const FKeyEvent Event(Key, FModifierKeysState(), uint32(0), false, 0, 0);
		const bool bHandled = Slate.ProcessKeyDownEvent(Event);
		Slate.ProcessKeyUpEvent(Event);
		return bHandled && !Panel.IsInViewport() && !Player.ShouldShowMouseCursor();
	}

	struct FPackagedResidentProbe
	{
		enum class EPhase { WaitForGame, FindPrompt, OpenDialogue, WaitForReply, WaitForAutosave, BenchmarkWalk, BenchmarkWaitForReply };
		enum class EBenchmarkTurn { Warmup, Idle, Active };
		EPhase Phase = EPhase::WaitForGame;
		EBenchmarkTurn BenchmarkTurn = EBenchmarkTurn::Warmup;
		const FResidentBenchmarkRoute* Benchmark = nullptr;
		TOptional<FVector> BenchmarkGround;
		FResidentBenchmarkPass IdlePass;
		FResidentBenchmarkPass ActivePass;
		double WalkReadyAt = 0.0;
		double MatchedSeconds = 0.0;
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<UScalebornResidentDialogue> Dialogue;
		const double Started = FPlatformTime::Seconds();
		double SubmittedAt = 0.0;
		double PreviousFrame = 0.0;
		double ReplySeconds = 0.0;
		double SimulationBeforeReply = 0.0;
		double SimulationDuringReply = 0.0;
		int64 ModelBytes = 0;
		TArray<double> FrameMilliseconds;
		FString ModelPath;
		FString RuntimeDir;
		FString DisplayedReply;
		FString Greeting;
		FString StagedResidentId = ResidentId;
		FString StagedResidentName = TEXT("Mara Reed");
		bool bRead = false;
		bool bReleaseInput = false;
		bool bCooked = FPlatformProperties::RequiresCookedData();
		bool bCheckSlateInput = false;
		bool bEscapeRestoredInput = false;
		bool bGamepadRestoredInput = false;

		bool Finish(const TCHAR* Message, bool bPassed = false)
		{
			FrameMilliseconds.Sort();
			const int32 Samples = FrameMilliseconds.Num();
			const int32 Percentile = FMath::Max(0, FMath::CeilToInt32(Samples * .95) - 1);
			const FPlatformMemoryStats Memory = FPlatformMemory::GetStats();
			auto Report = MakeShared<FJsonObject>();
			Report->SetBoolField(TEXT("passed"), bPassed);
			Report->SetBoolField(TEXT("cooked"), bCooked);
			Report->SetStringField(TEXT("message"), Message);
			Report->SetStringField(TEXT("map"), World.IsValid() ? World->GetMapName() : FString());
			Report->SetStringField(TEXT("model_path"), ModelPath);
			Report->SetStringField(TEXT("runtime_directory"), RuntimeDir);
			Report->SetNumberField(TEXT("model_bytes"), static_cast<double>(ModelBytes));
			Report->SetStringField(TEXT("cpu"), FPlatformMisc::GetCPUBrand());
			Report->SetNumberField(TEXT("process_peak_working_set_mib"), static_cast<double>(Memory.PeakUsedPhysical) / (1024.0 * 1024.0));
			Report->SetNumberField(TEXT("total_seconds"), FPlatformTime::Seconds() - Started);
			if (Samples > 0)
			{
				Report->SetNumberField(TEXT("generation_seconds"), ReplySeconds);
				Report->SetNumberField(TEXT("simulation_seconds"), SimulationDuringReply);
				Report->SetNumberField(TEXT("frame_samples"), Samples);
				Report->SetNumberField(TEXT("generation_p95_frame_ms"), FrameMilliseconds[Percentile]);
			}
			if (!DisplayedReply.IsEmpty()) Report->SetStringField(TEXT("generated_reply"), DisplayedReply);
			if (bCheckSlateInput)
			{
				Report->SetBoolField(TEXT("escape_restored_input"), bEscapeRestoredInput);
				Report->SetBoolField(TEXT("gamepad_b_restored_input"), bGamepadRestoredInput);
			}
			if (Benchmark)
			{
				Report->SetStringField(TEXT("benchmark_route"), Benchmark->Label);
				Report->SetStringField(TEXT("benchmark_resident"), StagedResidentId);
				Report->SetNumberField(TEXT("matched_walk_seconds"), MatchedSeconds);
				Report->SetNumberField(TEXT("generation_seconds"), ReplySeconds);
				Report->SetObjectField(TEXT("idle_walk"), IdlePass.Summarize(MatchedSeconds));
				Report->SetObjectField(TEXT("pending_walk"), ActivePass.Summarize(MatchedSeconds));
			}

			FString Output;
			FJsonSerializer::Serialize(Report, TJsonWriterFactory<>::Create(&Output));
			const FString ReportDir = FPaths::ProjectSavedDir() / TEXT("PlanVerification");
			IFileManager::Get().MakeDirectory(*ReportDir, true);
			FString ReportFilename = bRead ? TEXT("packaged_resident_read.json") : TEXT("packaged_resident_write.json");
			if (Benchmark) ReportFilename = FString::Printf(TEXT("packaged_resident_benchmark_%s.json"), Benchmark->Label);
			const FString ReportPath = ReportDir / ReportFilename;
			const bool bReported = FFileHelper::SaveStringToFile(Output, *ReportPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
			UE_LOG(LogTemp, Display, TEXT("SCALEBORN_PACKAGED_RESIDENT %s %s (%s)"),
				bPassed && bReported ? TEXT("PASS") : TEXT("FAIL"), Message, *ReportPath);
			FPlatformMisc::RequestExitWithStatus(false, bPassed && bReported ? 0 : 1);
			return false;
		}

		bool InspectStagedRuntime()
		{
			ModelPath = FPaths::ConvertRelativePathToFull(FPaths::ProjectPluginsDir()
				/ TEXT("CometforgeNPC/Content/Models/Ministral-3-3B-Instruct-2512-Q4_K_M.gguf"));
			ModelBytes = IFileManager::Get().FileSize(*ModelPath);
			RuntimeDir = bCooked ? FString(FPlatformProcess::BaseDir()) : (FPaths::ProjectDir() / TEXT("Binaries/Win64"));
			if (ModelBytes <= 0) return false;
			for (const TCHAR* Library : {TEXT("ggml-base.dll"), TEXT("ggml.dll"), TEXT("ggml-cpu.dll"), TEXT("ggml-vulkan.dll"), TEXT("llama.dll")})
				if (IFileManager::Get().FileSize(*(RuntimeDir / Library)) <= 0) return false;
			return true;
		}

		bool TraceBenchmarkGround(UWorld& Game, const AActor& Ignored, const FVector& At, FHitResult& Hit) const
		{
			const FVector Sweep(0.0, 0.0, 400.0);
			return ScalebornGroundSurface::Trace(Game, At + Sweep, At - Sweep, &Ignored, Hit)
				&& Hit.GetActor() && Hit.GetActor()->ActorHasTag(TEXT("ScalebornReferenceTerrain"))
				&& Hit.GetActor()->ActorHasTag(Benchmark->Region);
		}

		void ReturnToBenchmarkStart(AScalebornPlayerController& Player, ACharacter& Rider, double Now)
		{
			const double Height = Rider.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			Rider.GetCharacterMovement()->StopMovementImmediately();
			Rider.SetActorLocationAndRotation(BenchmarkGround.GetValue() + FVector(0.0, 0.0, Height + 14.0),
				Benchmark->Facing, false, nullptr, ETeleportType::TeleportPhysics);
			Rider.GetCharacterMovement()->SetMovementMode(MOVE_Falling);
			Player.SetControlRotation(Benchmark->Facing);
			WalkReadyAt = Now + 1.0;
		}

		bool PlaceBenchmarkResident(UWorld& Game, ACharacter& Rider, AScalebornPopulationCharacter& Resident) const
		{
			const FVector Ahead = Benchmark->Facing.Vector();
			const FVector Side = FVector::CrossProduct(FVector::UpVector, Ahead);
			const FVector Position = BenchmarkGround.GetValue() + Ahead * 150.0 + Side * 120.0;
			FHitResult Hit;
			if (!TraceBenchmarkGround(Game, Rider, Position, Hit)) return false;
			Resident.SetActorTickEnabled(false);
			Resident.GetCharacterMovement()->DisableMovement();
			const double Height = Resident.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			Resident.SetActorLocation(Hit.ImpactPoint + FVector(0.0, 0.0, Height), false, nullptr, ETeleportType::TeleportPhysics);
			return true;
		}

		bool BeginBenchmarkWalk(AScalebornPlayerController& Player, ACharacter& Rider, UScalebornResidentDialogue& Panel,
			const UScalebornResidentMemory& Memory, double Now)
		{
			if (BenchmarkTurn == EBenchmarkTurn::Warmup)
			{
				UCometforgeFunctions::CloseDialogue(&Panel);
				BenchmarkTurn = EBenchmarkTurn::Idle;
				ReturnToBenchmarkStart(Player, Rider, Now);
				Phase = EPhase::FindPrompt;
				return true;
			}

			const bool bActive = BenchmarkTurn == EBenchmarkTurn::Active;
			if (bActive)
			{
				SubmittedAt = FPlatformTime::Seconds();
				Panel.SubmitResidentLine(BenchmarkQuestion);
				if (!Memory.IsReplyPending()) return Finish(TEXT("The benchmark did not begin an asynchronous resident turn"));
			}
			UCometforgeFunctions::CloseDialogue(&Panel);
			if (Panel.IsInViewport() || Player.ShouldShowMouseCursor()) return Finish(TEXT("The benchmark could not restore movement input"));
			FResidentBenchmarkPass& Pass = bActive ? ActivePass : IdlePass;
			Pass.Start(Rider, FPlatformTime::Seconds());
			TRACE_BOOKMARK(TEXT("Resident benchmark %s walk begin"), bActive ? TEXT("pending") : TEXT("idle"));
			Player.SimulateKey(EKeys::W.GetFName(), true);
			Phase = EPhase::BenchmarkWalk;
			return true;
		}

		bool SampleBenchmarkWalk(AScalebornPlayerController& Player, ACharacter& Rider, const UScalebornResidentMemory& Memory, double Now)
		{
			const bool bActive = BenchmarkTurn == EBenchmarkTurn::Active;
			FResidentBenchmarkPass& Pass = bActive ? ActivePass : IdlePass;
			const bool bReplySettled = bActive && !Memory.IsReplyPending();
			if (!bReplySettled && Now - Pass.Started <= BenchmarkWalkSeconds)
			{
				Pass.Sample(Rider, Now);
				return true;
			}

			Player.SimulateKey(EKeys::W.GetFName(), false);
			TRACE_BOOKMARK(TEXT("Resident benchmark %s walk end"), bActive ? TEXT("pending") : TEXT("idle"));
			Pass.WorkingSetAtEnd = FPlatformMemory::GetStats().UsedPhysical;
			if (bActive) Phase = EPhase::BenchmarkWaitForReply;
			else
			{
				BenchmarkTurn = EBenchmarkTurn::Active;
				ReturnToBenchmarkStart(Player, Rider, Now);
				Phase = EPhase::FindPrompt;
			}
			return true;
		}

		bool FinishBenchmark(const UScalebornResidentMemory& Memory, double Now)
		{
			if (Memory.IsReplyPending()) return true;
			ReplySeconds = Now - SubmittedAt;
			if (IdlePass.Frames.IsEmpty() || ActivePass.Frames.IsEmpty())
				return Finish(TEXT("The generated turn ended before the route had comparable frame samples"));
			MatchedSeconds = FMath::Min(IdlePass.Frames.Last().Elapsed, ActivePass.Frames.Last().Elapsed);
			const auto Idle = IdlePass.Summarize(MatchedSeconds);
			const auto Active = ActivePass.Summarize(MatchedSeconds);
			const bool bMatchedStart = FVector::Dist2D(IdlePass.Origin, ActivePass.Origin) <= 4.0;
			const bool bMoved = Idle->GetNumberField(TEXT("distance_cm")) >= 10.0 && Active->GetNumberField(TEXT("distance_cm")) >= 10.0;
			const bool bGrounded = Idle->GetNumberField(TEXT("grounded_frames")) == Idle->GetNumberField(TEXT("frames"))
				&& Active->GetNumberField(TEXT("grounded_frames")) == Active->GetNumberField(TEXT("frames"));
			const bool bReply = HasRecordedExchange(Memory.CaptureCheckpoint(), StagedResidentId, BenchmarkQuestion);
			return bMatchedStart && bMoved && bGrounded && bReply ? Finish(TEXT("Matched ground walks advanced with the local model idle and answering"), true)
				: Finish(TEXT("The benchmark could not verify grounded motion and a genuine completed turn in both matched walks"));
		}

		bool Tick()
		{
			const double Now = FPlatformTime::Seconds();
			if (Now - Started > 180.0) return Finish(TEXT("Timed out waiting for the packaged resident fixture"));
			UWorld* Game = World.Get();
			if (!Game && GEngine)
				for (const FWorldContext& Context : GEngine->GetWorldContexts())
					if (Context.WorldType == EWorldType::Game && (Game = Context.World())) { World = Game; break; }
			if (!Game || !Game->HasBegunPlay() || Game->GetTimeSeconds() < 1.5) return true;
			auto* Player = Cast<AScalebornPlayerController>(Game->GetFirstPlayerController());
			auto* Rider = Player ? Cast<ACharacter>(Player->GetPawn()) : nullptr;
			const auto* Memory = UScalebornResidentMemory::Find(Game);
			if (!Rider || !Memory || !Memory->HasCampaign(1)) return true;
			if (Phase == EPhase::BenchmarkWalk) return SampleBenchmarkWalk(*Player, *Rider, *Memory, Now);
			if (Phase == EPhase::BenchmarkWaitForReply) return FinishBenchmark(*Memory, Now);

			if (Phase == EPhase::WaitForGame)
			{
				if (!Player->CanLoadProgress()) return true;
				const auto* Brain = Game->GetGameInstance()->GetSubsystem<UCometforgeSubsystem>();
				if (!Brain || !Brain->IsModelLoaded() || GetDefault<UCometforgeSettings>()->BrainMode != ECometBrainMode::OnDevice)
					return Finish(TEXT("The staged local model did not initialize"));
				if (bRead)
				{
					const bool bRestored = HasRecordedExchange(Memory->CaptureCheckpoint())
						&& (Player->GetExpeditionSteps(TEXT("Tidemark")) & 1) && Player->ScalebornSave() && HasSavedExchange();
					return bRestored ? Finish(TEXT("Cold game startup restored the resident exchange and world state"), true)
						: Finish(TEXT("Cold game startup did not restore the resident exchange and world state"));
				}
				if (Benchmark && !BenchmarkGround.IsSet())
				{
					FHitResult Hit;
					if (!TraceBenchmarkGround(*Game, *Rider, Benchmark->GroundHint, Hit)
						|| UScalebornGroundSurfaceLibrary::ClassifyGroundHit(Game, Hit) != Benchmark->StartSurface) return true;
					BenchmarkGround = Hit.ImpactPoint;
					Rider->SetCanBeDamaged(false);
					ReturnToBenchmarkStart(*Player, *Rider, Now);
					return true;
				}
				const FName TargetRegion = Benchmark ? Benchmark->Region : FName(TEXT("PirateBeach"));
				const FName TargetResident = Benchmark ? Benchmark->PopulationId : FName(TEXT("Tidemark"));
				for (TActorIterator<AScalebornPopulationCharacter> It(Game); It; ++It)
				{
					if (It->GetPopulationId() != TargetResident || It->GetPopulationRegion() != TargetRegion) continue;
					Greeting = It->GetResidentGreeting();
					const bool bPlaced = Benchmark ? PlaceBenchmarkResident(*Game, *Rider, **It) : SetUpInteraction(*Game, *Player, *Rider, **It);
					if (Greeting.IsEmpty() || !bPlaced) return Finish(TEXT("Could not stage an approach to the resident"));
					StagedResidentId = TargetRegion.ToString() + TEXT("/") + TargetResident.ToString();
					StagedResidentName = It->GetPopulationName();
					Phase = EPhase::FindPrompt;
					break;
				}
				return true;
			}

			if (Phase == EPhase::FindPrompt)
			{
				if (Now < WalkReadyAt || !Rider->GetCharacterMovement()->IsMovingOnGround()
					|| !Player->GetTraversalPrompt().Contains(StagedResidentName)) return true;
				const FKey& Interact = bEscapeRestoredInput ? EKeys::Gamepad_FaceButton_Top : EKeys::E;
				Player->SimulateKey(Interact.GetFName(), true);
				bReleaseInput = true;
				Phase = EPhase::OpenDialogue;
				return true;
			}
			if (Phase == EPhase::OpenDialogue)
			{
				if (bReleaseInput)
				{
					const FKey& Interact = bEscapeRestoredInput ? EKeys::Gamepad_FaceButton_Top : EKeys::E;
					Player->SimulateKey(Interact.GetFName(), false);
					bReleaseInput = false;
				}
				TArray<UUserWidget*> Panels;
				UWidgetBlueprintLibrary::GetAllWidgetsOfClass(Game, Panels, UScalebornResidentDialogue::StaticClass(), true);
				auto* Panel = Panels.Num() == 1 ? Cast<UScalebornResidentDialogue>(Panels[0]) : nullptr;
				if (!Panel) return true;
				const auto* Text = Cast<UTextBlock>(Panel->GetWidgetFromName(TEXT("NpcReply")));
				if (!Text || Panel->NpcId != StagedResidentId || !Text->GetText().ToString().Contains(Greeting))
					return Finish(TEXT("The dialogue did not show the correct resident and authored greeting"));
				if (Benchmark) return BeginBenchmarkWalk(*Player, *Rider, *Panel, *Memory, Now);
				if (bEscapeRestoredInput)
				{
					bGamepadRestoredInput = DismissWithSlate(*Player, *Panel, EKeys::Gamepad_FaceButton_Right);
					if (!bGamepadRestoredInput) return Finish(TEXT("The focused Slate path did not close the dialogue with controller B"));
					Phase = EPhase::WaitForAutosave;
					return true;
				}
				Dialogue = Panel;
				SubmittedAt = PreviousFrame = Now;
				SimulationBeforeReply = Game->GetTimeSeconds();
				Panel->SubmitResidentLine(Question);
				if (!Memory->IsReplyPending() || Player->CanLoadProgress())
					return Finish(TEXT("The normal dialogue did not begin a protected async turn"));
				Panel->SubmitResidentLine(Duplicate);
				Phase = EPhase::WaitForReply;
				return true;
			}
			if (Phase == EPhase::WaitForReply)
			{
				FrameMilliseconds.Add((Now - PreviousFrame) * 1000.0);
				PreviousFrame = Now;
				if (Memory->IsReplyPending()) return true;
				ReplySeconds = Now - SubmittedAt;
				SimulationDuringReply = Game->GetTimeSeconds() - SimulationBeforeReply;
				auto* Panel = Dialogue.Get();
				const auto* Text = Panel ? Cast<UTextBlock>(Panel->GetWidgetFromName(TEXT("NpcReply"))) : nullptr;
				const FString Transcript = Text ? Text->GetText().ToString() : FString();
				const FString Marker = TEXT("Scarlett: ") + Question + TEXT("\nMara Reed: ");
				const int32 Offset = Transcript.Find(Marker);
				if (SimulationDuringReply <= 0.0 || Offset == INDEX_NONE || Transcript.Contains(Duplicate))
					return Finish(TEXT("The real generated reply, duplicate guard, or simulation progress was missing"));
				DisplayedReply = Transcript.Mid(Offset + Marker.Len()).TrimStartAndEnd();
				if (DisplayedReply.IsEmpty() || !HasRecordedExchange(Memory->CaptureCheckpoint()))
					return Finish(TEXT("The generated reply was missing from the memory checkpoint"));
				if (bCheckSlateInput)
				{
					bEscapeRestoredInput = DismissWithSlate(*Player, *Panel, EKeys::Escape);
					if (!bEscapeRestoredInput) return Finish(TEXT("The focused Slate path did not close the dialogue with Escape"));
					Phase = EPhase::FindPrompt;
					return true;
				}
				UCometforgeFunctions::CloseDialogue(Panel);
				if (Panel->IsInViewport() || Player->ShouldShowMouseCursor())
					return Finish(TEXT("Closing the resident panel did not restore game input"));
				Phase = EPhase::WaitForAutosave;
			}
			if (Phase == EPhase::WaitForAutosave && HasSavedExchange())
				return Finish(TEXT("The staged model replied through E interaction and autosaved the complete exchange"), true);
			return true;
		}
	};

	void VerifyPackagedResident(const TArray<FString>& Args, UWorld* World)
	{
		if (!IsIsolatedPackagedProbe(Args))
		{
			UE_LOG(LogTemp, Warning, TEXT("SCALEBORN_PACKAGED_RESIDENT refused to run with Saved directory %s"), *FPaths::ProjectSavedDir());
			return;
		}
		const auto Fixture = MakeShared<FPackagedResidentProbe>();
		Fixture->World = World && World->WorldType == EWorldType::Game ? World : nullptr;
		Fixture->bRead = Args[0] == TEXT("Read");
		Fixture->bCheckSlateInput = !Fixture->bRead && FParse::Param(FCommandLine::Get(), TEXT("ScalebornFixtureCheckSlateInput"));
		FString BenchmarkRoute;
		if (FParse::Value(FCommandLine::Get(), TEXT("ScalebornFixtureBenchmark="), BenchmarkRoute))
		{
			if (BenchmarkRoute == BeachWalkRoute.Label) Fixture->Benchmark = &BeachWalkRoute;
			else if (BenchmarkRoute == VolcanicWalkRoute.Label) Fixture->Benchmark = &VolcanicWalkRoute;
			if (!Fixture->Benchmark || Fixture->bRead || FParse::Param(FCommandLine::Get(), TEXT("nullrhi"))
				|| UGameplayStatics::DoesSaveGameExist(FixtureSaveSlot, 0))
			{
				Fixture->Finish(TEXT("Use Write with a rendered Beach or Volcano benchmark in a fresh fixture profile"));
				return;
			}
			Fixture->bCheckSlateInput = false;
		}
		if (!Fixture->bCooked && !FParse::Param(FCommandLine::Get(), TEXT("ScalebornFixtureAllowEditor")))
		{
			Fixture->Finish(TEXT("Run the packaged build or explicitly opt in to an editor control run"));
			return;
		}
		if (!Fixture->InspectStagedRuntime())
		{
			Fixture->Finish(TEXT("Could not find the bundled GGUF and five Cometforge Win64 runtime DLLs"));
			return;
		}
		if (Fixture->bRead != HasSavedExchange())
		{
			Fixture->Finish(TEXT("Use a fresh fixture profile for Write or the completed Write profile for Read"));
			return;
		}
		FTSTicker::GetCoreTicker().AddTicker(TEXT("ScalebornPackagedResident"), 0.f, [Fixture](float) { return Fixture->Tick(); });
	}

	FAutoConsoleCommandWithWorldAndArgs PackagedResidentVerification(TEXT("scaleborn.TestPackagedResident"),
		TEXT("Verify packaged local inference and resident saves with the isolated Write or Read stage."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&VerifyPackagedResident));
}
#endif
