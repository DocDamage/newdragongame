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
#include "Engine/Level.h"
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
#include "ScalebornExpedition.h"
#include "ScalebornFabRegions.h"
#include "ScalebornGroundSurface.h"
#include "ScalebornOathShard.h"
#include "ScalebornPlayerController.h"
#include "ScalebornPopulationCharacter.h"
#include "ScalebornRiderActionComponent.h"
#include "ScalebornResidentDialogue.h"
#include "ScalebornResidentMemory.h"
#include "ScalebornResidentGrounding.h"
#include "ScalebornResidentStateObserver.h"
#if !WITH_EDITOR
#include "ScalebornAttributedRecallTurn.h"
#endif
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

struct FScalebornResidentCampaignExitProbe
{
	static bool StaysInCampaignOne(AScalebornPlayerController& Player, const UScalebornResidentMemory& Memory)
	{
		const UWorld* Before = Player.GetWorld();
		return Player.ActiveCampaign == 1 && Memory.IsReplyPending() && !Player.HasCampaignSave(2)
			&& !Player.OpenCampaign(2) && Player.GetWorld() == Before
			&& Player.ActiveCampaign == 1 && Memory.HasCampaign(1) && !Player.HasCampaignSave(2);
	}
};

namespace
{
	const FString FixtureSaveSlot(TEXT("ScalebornShatteredOath"));
	const FString PackagedResidentId(TEXT("PirateBeach/Tidemark"));
	const FString Question(TEXT("Mara, what do you enjoy about life in Tidemark?"));
	const FString Duplicate(TEXT("This second input should wait for the first question."));
	const FString PendingQuestion(TEXT("Which tune do you hum at supper?"));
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
		return Args.Num() == 1 && (Args[0] == TEXT("Write") || Args[0] == TEXT("Read") || Args[0] == TEXT("OrderlyWrite")
				|| Args[0] == TEXT("OrderlyRead") || Args[0] == TEXT("QueuedWrite") || Args[0] == TEXT("QueuedRead")
				|| Args[0] == TEXT("PendingWrite") || Args[0] == TEXT("PendingRead")
				|| Args[0] == TEXT("AbruptWrite") || Args[0] == TEXT("AbruptRead"))
			&& FPaths::GetCleanFilename(Root).StartsWith(TEXT("ScalebornPackagedResidentVerification-"))
			&& FPaths::IsSamePath(Root, UserDir)
			&& FPaths::IsSamePath(SavedDir, Root / TEXT("Saved"));
	}

	bool HasRecordedExchange(const FCometforgeMemorySnapshot& Snapshot, const FString& Identity = PackagedResidentId,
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

	bool HasOnlyCompletedTestExchange(const FCometforgeMemorySnapshot& Snapshot)
	{
		const auto* Resident = Snapshot.Npcs.Find(PackagedResidentId);
		return Resident && Resident->Records.Num() == 2 && HasRecordedExchange(Snapshot)
			&& !Resident->Records.ContainsByPredicate([](const FCometMemoryRecordData& Record)
		{
			return Record.Content.Contains(PendingQuestion, ESearchCase::CaseSensitive);
		});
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
		FString StagedResidentId = PackagedResidentId;
		FString StagedResidentName = TEXT("Mara Reed");
		bool bRead = false;
		bool bOrderly = false, bQueued = false, bAcknowledged = false, bQueuedMutation = false;
		bool bPendingExit = false;
		bool bAbruptExit = false;
		bool bPendingAtExit = false;
		bool bPendingExcluded = false;
		bool bPendingLoadBlocked = false;
		bool bPendingCampaignBlocked = false;
		FName AcknowledgedSentinel, QueuedSentinel;
		static constexpr int32 AcknowledgedValue = 24680, QueuedValue = 13323;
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
			if (bOrderly)
			{
				Report->SetStringField(TEXT("mode"), bAbruptExit ? TEXT("abrupt_pending") : bPendingExit ? TEXT("pending_reply") : bQueued ? TEXT("queued_observation") : TEXT("acknowledged"));
				Report->SetStringField(TEXT("acknowledged_sentinel"), AcknowledgedSentinel.ToString());
				Report->SetStringField(TEXT("queued_sentinel"), QueuedSentinel.ToString());
				Report->SetBoolField(bRead ? TEXT("cold_live_and_primary_matched") : TEXT("manual_save_acknowledged"), bAcknowledged);
				Report->SetBoolField(bRead ? TEXT("queued_mutation_restored") : TEXT("queued_mutation_before_exit"), bQueuedMutation);
			}
			if (bPendingExit)
			{
				Report->SetBoolField(TEXT("pending_question_excluded"), bPendingExcluded);
				if (!bRead)
				{
					Report->SetBoolField(TEXT("escape_restored_input"), bEscapeRestoredInput);
					Report->SetBoolField(TEXT("pending_at_exit_request"), bPendingAtExit);
					Report->SetBoolField(TEXT("load_blocked"), bPendingLoadBlocked);
					if (bAbruptExit)
					{
						Report->SetBoolField(TEXT("campaign_switch_blocked"), bPendingCampaignBlocked);
						Report->SetNumberField(TEXT("pid"), static_cast<double>(FPlatformProcess::GetCurrentProcessId()));
						Report->SetBoolField(TEXT("abrupt_park_ready"), bPassed);
					}
				}
			}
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
			if (bOrderly) ReportFilename = FString::Printf(TEXT("packaged_resident_%s_%s.json"),
				bAbruptExit ? TEXT("abrupt") : bPendingExit ? TEXT("pending") : bQueued ? TEXT("queued") : TEXT("orderly"),
				bRead ? TEXT("read") : TEXT("write"));
			const FString ReportPath = ReportDir / ReportFilename;
			const bool bAwaitHostExit = bAbruptExit && !bRead && bPassed;
			const FString WritePath = bAwaitHostExit ? ReportPath + TEXT(".tmp") : ReportPath;
			const bool bReported = FFileHelper::SaveStringToFile(Output, *WritePath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)
				&& (!bAwaitHostExit || IFileManager::Get().Move(*ReportPath, *WritePath, false));
			UE_LOG(LogTemp, Display, TEXT("SCALEBORN_PACKAGED_RESIDENT %s %s (%s)"),
				bPassed && bReported ? TEXT("PASS") : TEXT("FAIL"), Message, *ReportPath);
			if (bAwaitHostExit && bReported)
			{
				// Park the game thread briefly so the host can terminate its owned process before any reply publishes.
				FPlatformProcess::Sleep(4.0f);
				FPlatformMisc::RequestExitWithStatus(false, 1);
				return false;
			}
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
					if (bOrderly)
					{
						const auto* Primary = Cast<UScalebornOathProgress>(UGameplayStatics::LoadGameFromSlot(FixtureSaveSlot, 0));
						const auto LiveMemory = Memory->CaptureCheckpoint();
						const bool bLive = HasRecordedExchange(LiveMemory)
							&& (Player->GetExpeditionSteps(TEXT("Tidemark")) & 1)
							&& Player->GetExpeditionSteps(AcknowledgedSentinel) == AcknowledgedValue;
						const bool bPrimary = Primary && Primary->ProgressVersion == UScalebornOathProgress::CurrentVersion
							&& HasRecordedExchange(Primary->ResidentMemory)
							&& Primary->ExpeditionSteps.FindRef(AcknowledgedSentinel) == AcknowledgedValue;
						bAcknowledged = bLive && bPrimary;
						if (bPendingExit)
						{
							bPendingExcluded = Primary && HasOnlyCompletedTestExchange(Primary->ResidentMemory)
								&& HasOnlyCompletedTestExchange(LiveMemory);
							return Finish(TEXT("Cold startup checked the completed checkpoint and the pending question"),
								bAcknowledged && bPendingExcluded);
						}
						bQueuedMutation = bQueued && Player->GetExpeditionSteps(QueuedSentinel) == QueuedValue
							&& Primary && Primary->ExpeditionSteps.FindRef(QueuedSentinel) == QueuedValue;
						return Finish(bLive && bPrimary ? TEXT("Cold startup restored the orderly checkpoint") : TEXT("Cold startup or primary slot lacked the orderly checkpoint"), bLive && bPrimary);
					}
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
				if (bPendingExit)
				{
					Panel->SubmitResidentLine(PendingQuestion);
					if (!Memory->IsReplyPending()) return Finish(TEXT("The second question did not start an asynchronous reply"));
					bEscapeRestoredInput = DismissWithSlate(*Player, *Panel, EKeys::Escape);
					if (!bEscapeRestoredInput) return Finish(TEXT("Escape did not restore input with a pending reply"));
					bPendingLoadBlocked = !Player->ScalebornLoad();
				}
				else UCometforgeFunctions::CloseDialogue(Panel);
				if (Panel->IsInViewport() || Player->ShouldShowMouseCursor())
					return Finish(TEXT("Closing the resident panel did not restore game input"));
				if (bOrderly)
				{
					if (Player->GetExpeditionSteps(AcknowledgedSentinel) != 0 || Player->GetExpeditionSteps(QueuedSentinel) != 0)
						return Finish(TEXT("Orderly sentinel was not fresh"));
					Player->SetExpeditionSteps(AcknowledgedSentinel, AcknowledgedValue);
					bAcknowledged = Player->GetExpeditionSteps(AcknowledgedSentinel) == AcknowledgedValue && Player->ScalebornSave();
					if (!bAcknowledged) return Finish(TEXT("Synchronous checkpoint save was not acknowledged"));
					if (bPendingExit)
					{
						if (bAbruptExit)
						{
							bPendingCampaignBlocked = FScalebornResidentCampaignExitProbe::StaysInCampaignOne(*Player, *Memory);
						}
						const auto* Primary = Cast<UScalebornOathProgress>(UGameplayStatics::LoadGameFromSlot(FixtureSaveSlot, 0));
						bPendingExcluded = Primary && HasOnlyCompletedTestExchange(Primary->ResidentMemory)
							&& HasOnlyCompletedTestExchange(Memory->CaptureCheckpoint());
						bPendingAtExit = Memory->IsReplyPending();
						const bool bOk = bPendingAtExit && bPendingExcluded && bPendingLoadBlocked
							&& (!bAbruptExit || bPendingCampaignBlocked);
						return Finish(bAbruptExit
							? TEXT("Parked with pending reply after checkpoint and blocked campaign switch")
							: TEXT("Requested orderly exit immediately after saving with a pending reply"), bOk);
					}
					if (bQueued)
					{
						Player->SetExpeditionSteps(QueuedSentinel, QueuedValue);
						bQueuedMutation = Player->GetExpeditionSteps(QueuedSentinel) == QueuedValue;
						if (!bQueuedMutation) return Finish(TEXT("Queued observation mutation was not live"));
					}
					return Finish(bQueued ? TEXT("Acknowledged checkpoint followed by unacknowledged mutation and orderly exit")
						: TEXT("Acknowledged checkpoint followed by orderly exit"), true);
				}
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
		Fixture->bRead = Args[0] == TEXT("Read") || Args[0] == TEXT("OrderlyRead") || Args[0] == TEXT("QueuedRead") || Args[0] == TEXT("PendingRead") || Args[0] == TEXT("AbruptRead");
		Fixture->bAbruptExit = Args[0].StartsWith(TEXT("Abrupt"));
		Fixture->bPendingExit = Args[0].StartsWith(TEXT("Pending")) || Fixture->bAbruptExit;
		Fixture->bOrderly = Args[0].StartsWith(TEXT("Orderly")) || Args[0].StartsWith(TEXT("Queued")) || Fixture->bPendingExit;
		Fixture->bQueued = Args[0].StartsWith(TEXT("Queued"));
		if (Fixture->bOrderly)
		{
			FString Root;
			FParse::Value(FCommandLine::Get(), TEXT("ScalebornFixtureRoot="), Root);
			FPaths::NormalizeDirectoryName(Root);
			const FString Token = FPaths::GetCleanFilename(Root).RightChop(FCString::Strlen(TEXT("ScalebornPackagedResidentVerification-")));
			bool bHex = Token.Len() == 32;
			for (TCHAR Character : Token) bHex = bHex && FChar::IsHexDigit(Character);
			if (!bHex) { Fixture->Finish(TEXT("Orderly mode requires a unique 32-digit hex profile token")); return; }
			Fixture->AcknowledgedSentinel = FName(*(TEXT("QA.Orderly.A.") + Token));
			Fixture->QueuedSentinel = FName(*(TEXT("QA.Orderly.Q.") + Token));
		}
		Fixture->bCheckSlateInput = !Fixture->bOrderly && !Fixture->bRead && FParse::Param(FCommandLine::Get(), TEXT("ScalebornFixtureCheckSlateInput"));
		FString BenchmarkRoute;
		if (FParse::Value(FCommandLine::Get(), TEXT("ScalebornFixtureBenchmark="), BenchmarkRoute))
		{
			if (BenchmarkRoute == BeachWalkRoute.Label) Fixture->Benchmark = &BeachWalkRoute;
			else if (BenchmarkRoute == VolcanicWalkRoute.Label) Fixture->Benchmark = &VolcanicWalkRoute;
			if (!Fixture->Benchmark || Fixture->bRead || Fixture->bOrderly || FParse::Param(FCommandLine::Get(), TEXT("nullrhi"))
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
		if (Fixture->bOrderly ? (Fixture->bRead != UGameplayStatics::DoesSaveGameExist(FixtureSaveSlot, 0)) : (Fixture->bRead != HasSavedExchange()))
		{
			Fixture->Finish(TEXT("Use a fresh fixture profile for Write or the completed Write profile for Read"));
			return;
		}
		FTSTicker::GetCoreTicker().AddTicker(TEXT("ScalebornPackagedResident"), 0.f, [Fixture](float) { return Fixture->Tick(); });
	}

	FAutoConsoleCommandWithWorldAndArgs PackagedResidentVerification(TEXT("scaleborn.TestPackagedResident"),
		TEXT("Verify packaged local inference and resident saves with the isolated Write or Read stage."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&VerifyPackagedResident));
// Off-tree candidate, appended inside ScalebornPackagedResidentVerification.cpp's anonymous namespace.
// Development Windows only. Compile and runtime behavior have not yet been verified.
struct FDualAnwenProbe
{
 enum class EStep { Start, Stream, Prompt, Panel, Reply, Close, PairAttributed, PairGenerated };
 EStep Step = EStep::Start;
 TWeakObjectPtr<UWorld> World;
 TWeakObjectPtr<UScalebornResidentDialogue> Panel;
 TWeakObjectPtr<AScalebornFabRegions> Regions;
 TWeakObjectPtr<AScalebornPopulationCharacter> CurrentResident;
 FString CurrentLevel, FirstNorthwestLevel, FirstNorthwestActor, FreshPlayerId, FreshNpcId, FreshReply;
 TWeakObjectPtr<ULevel> PreviousLevel, FirstNorthwestLevelObject;
 FString PreviousLevelPath;
 TSet<FString> BeforeIds;
 TArray<TSharedPtr<FJsonValue>> ColdIds[2];
 bool bDepartedPrevious = false;
 bool bRead = false, bKeyHeld = false, bReleaseInteract = false;
 bool bAttributedPair = false;
 FString PairPriorId, PairNewPlayerId, PairNewNpcId, PairGeneratedText;
#if !WITH_EDITOR
 FScalebornAttributedRecallTurn PairTurn;
 TArray<TSharedPtr<FJsonValue>> PairTurns;
 uint64 WriteDispatchesBefore = 0, WriteCallbacksBefore = 0;
#endif
 int32 Visit = 0;
 double Began = FPlatformTime::Seconds(), StageAt = Began, SubmittedAt = 0.;
 TArray<TSharedPtr<FJsonValue>> Observations;
 TSharedPtr<FJsonObject> GroundingBefore;
 bool bObserveGrounding=FParse::Param(FCommandLine::Get(),TEXT("ScalebornObserveResidentState"));
 TArray<TSharedPtr<FJsonValue>> ApproachObservations;
 int32 NextApproach = 0;
 FVector ApproachStart = FVector::ZeroVector;
 double ApproachAt = 0.;
 bool bWalking = false;
 const FName Region[2] = { TEXT("NorthwestIsland"), TEXT("NortheastReach") };
 const FName Site[2] = { TEXT("Keelwick"), TEXT("Fjordstead") };
 const FVector Offset[2] = { {-9300.,-8100.,21000.}, {-14800.,-5100.,4500.} };
 FString WriteQuestion[2] = {
  TEXT("Please remember my travel token is copper harbor. What did I ask you to remember?"),
  TEXT("Please remember my travel token is blue fjord. What did I ask you to remember?") };
 const FString ReadQuestion[2] = {
  TEXT("What travel token did I ask you to remember before we parted?"),
  TEXT("What travel token did I ask you to remember before we parted?") };
 int32 Which() const { return Visit == 1 ? 1 : 0; }
 FString Id(int32 I) const { return Region[I].ToString()+TEXT("/")+Site[I].ToString(); }
 bool HasQuestion(const FCometforgeMemorySnapshot& S, int32 I, const FString& Q) const
 {
  const auto* Data=S.Npcs.Find(Id(I));
  return Data && Data->Records.ContainsByPredicate([&Q](const FCometMemoryRecordData& R) {
   return R.Tags.Contains(TEXT("role:player")) && R.Content.Contains(Q);
  });
 }
 bool Finish(const TCHAR* Message, bool Passed=false)
 {
  if (UWorld* G=World.Get()) if (auto* P=Cast<AScalebornPlayerController>(G->GetFirstPlayerController())) P->SimulateKey(EKeys::W.GetFName(),false);
  auto Report=MakeShared<FJsonObject>();
  Report->SetBoolField(TEXT("technical_pass"),Passed); Report->SetBoolField(TEXT("human_semantic_review_required"),true);
  if (bAttributedPair) {
   Report->SetBoolField(TEXT("paired_complete"),false);
   Report->SetStringField(TEXT("pair_scope"),TEXT("native route witness; cross-process host verification pending"));
#if !WITH_EDITOR
   Report->SetArrayField(TEXT("pair_turns"),PairTurns);
#endif
  }
  Report->SetStringField(TEXT("stage"),bRead?TEXT("read"):TEXT("write")); Report->SetStringField(TEXT("message"),Message);
  Report->SetArrayField(TEXT("visits"),Observations); Report->SetArrayField(TEXT("approaches"),ApproachObservations);
  if (bRead) { Report->SetArrayField(TEXT("cold_northwest_ids"),ColdIds[0]); Report->SetArrayField(TEXT("cold_northeast_ids"),ColdIds[1]); } Report->SetNumberField(TEXT("elapsed_seconds"),FPlatformTime::Seconds()-Began);
  FString Text; FJsonSerializer::Serialize(Report,TJsonWriterFactory<>::Create(&Text));
  const FString Dir=FPaths::ProjectSavedDir()/TEXT("PlanVerification"); IFileManager::Get().MakeDirectory(*Dir,true);
  const FString Path=Dir/(bAttributedPair ? (bRead ? TEXT("recall_pair_read.json") : TEXT("recall_pair_write.json"))
                                           : (bRead ? TEXT("dual_anwen_read.json") : TEXT("dual_anwen_write.json")));
  const bool Saved=FFileHelper::SaveStringToFile(Text,*Path,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
  FPlatformMisc::RequestExitWithStatus(false,Passed && Saved ? 0 : 1); return false;
 }
 // Mirrors the existing editor test: radial floor survey, continuous step height and clear walk corridor.
 bool StageApproach(UWorld* G, ACharacter* Rider, AScalebornPlayerController* P, AScalebornPopulationCharacter* Resident)
 {
  const double Turns[] = {0.,45.,-45.,90.,-90.,135.,-135.,180.};
  const double Distances[] = {385.,335.,285.,235.,185.,135.};
  auto* Move=Rider->GetCharacterMovement();
  const FVector Feet=Resident->GetActorLocation()-FVector(0,0,Resident->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
  FCollisionQueryParams Q(SCENE_QUERY_STAT(DualAnwenSurvey),false,Rider); Q.AddIgnoredActor(Resident);
  while (NextApproach<8)
  {
   const int32 Index=NextApproach++; const double Angle=FMath::DegreesToRadians(Resident->GetActorRotation().Yaw+Turns[Index]);
   const FVector Outward(FMath::Cos(Angle),FMath::Sin(Angle),0.);
   FVector Points[6]; double LastZ=0.; bool bValid=true;
   for(int32 N=0;N<6;++N)
   {
    const FVector Test=Feet+Outward*Distances[N]; FHitResult Hit;
    if (!G->LineTraceSingleByChannel(Hit,Test+FVector(0,0,160.),Test-FVector(0,0,160.),ECC_Visibility,Q)
        || !Hit.GetActor() || !Hit.GetComponent() || Hit.bStartPenetrating || Hit.ImpactNormal.Z<.7
        || (N && FMath::Abs(Hit.ImpactPoint.Z-LastZ)>Move->MaxStepHeight)) { bValid=false; break; }
    LastZ=Hit.ImpactPoint.Z; Points[N]=Hit.ImpactPoint;
   }
   if(!bValid) continue;
   const double Half=Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
   const FVector Entry=Points[0]+FVector(0,0,Half+12.); const FVector Center=Points[4]+FVector(0,0,Half);
   FHitResult Obstruction; if(G->LineTraceSingleByChannel(Obstruction,Entry,Center,ECC_Visibility,Q)) continue;
   Move->StopMovementImmediately();
   const FRotator Aim=(Resident->GetActorLocation()-Entry).Rotation(); const FRotator Facing(0.,Aim.Yaw,0.);
   if (!Rider->SetActorLocationAndRotation(Entry,Facing,false,nullptr,ETeleportType::TeleportPhysics)) continue;
   P->SetControlRotation(Facing);
   Move->SetMovementMode(MOVE_Falling); ApproachStart=Entry; ApproachAt=FPlatformTime::Seconds(); bWalking=false;
   auto Row=MakeShared<FJsonObject>(); Row->SetNumberField(TEXT("candidate"),Index); Row->SetStringField(TEXT("entry_cm"),Entry.ToString());
   Row->SetNumberField(TEXT("yaw_deg"),Aim.Yaw); Row->SetStringField(TEXT("outcome"),TEXT("staged")); ApproachObservations.Add(MakeShared<FJsonValueObject>(Row));
   return true;
  }
  return false;
 }
 bool Tick()
 {
  const double Now=FPlatformTime::Seconds();
  if (Now-Began>900. || (Step!=EStep::Start && Now-StageAt>180.)) return Finish(TEXT("Bounded startup or visit timed out"));
  UWorld* G=World.Get();
  if (!G && GEngine) for (const FWorldContext& C:GEngine->GetWorldContexts())
   if(C.WorldType==EWorldType::Game && (G=C.World())) { World=G; break; }
  if (!G || !G->HasBegunPlay()) return true;
  auto* P=Cast<AScalebornPlayerController>(G->GetFirstPlayerController());
  auto* Rider=P?Cast<ACharacter>(P->GetPawn()):nullptr;
  auto* Memory=UScalebornResidentMemory::Find(G);
  auto* Brain=G->GetGameInstance()?G->GetGameInstance()->GetSubsystem<UCometforgeSubsystem>():nullptr;
  if (!Rider || !Memory || !Memory->HasCampaign(1) || !Brain || !Brain->IsModelLoaded()) return true;
  if (Step==EStep::Start)
  {
   if(!P->CanLoadProgress()) return true;
   if(GetDefault<UCometforgeSettings>()->BrainMode!=ECometBrainMode::OnDevice) return Finish(TEXT("On-device model required"));
   const auto S=Memory->CaptureCheckpoint();
   if (bRead) {
    const auto* Primary=Cast<UScalebornOathProgress>(UGameplayStatics::LoadGameFromSlot(FixtureSaveSlot,0));
    if (!Primary || !HasRecordedExchange(Primary->ResidentMemory,Id(0),WriteQuestion[0])
        || !HasRecordedExchange(Primary->ResidentMemory,Id(1),WriteQuestion[1])) return Finish(TEXT("Primary checkpoint missing write exchanges"));
    for (int32 I=0; I<2; ++I) {
     const auto* PrimaryNpc=Primary->ResidentMemory.Npcs.Find(Id(I)); const auto* LiveNpc=S.Npcs.Find(Id(I));
     if (!PrimaryNpc || !LiveNpc) return Finish(TEXT("Cold identity missing"));
     for (const auto& Record:PrimaryNpc->Records) {
      if (!LiveNpc->Records.ContainsByPredicate([&Record](const FCometMemoryRecordData& R){return R.Id==Record.Id && R.Content==Record.Content && R.Tags==Record.Tags;}))
       return Finish(TEXT("Cold live and primary records differ"));
      ColdIds[I].Add(MakeShared<FJsonValueString>(Record.Id));
     }
    }
    if (!HasRecordedExchange(S,Id(0),WriteQuestion[0]) || !HasRecordedExchange(S,Id(1),WriteQuestion[1])
        || HasQuestion(S,0,WriteQuestion[1]) || HasQuestion(S,1,WriteQuestion[0]))
     return Finish(TEXT("Cold restore lacks separated generated write exchanges"));
   } else if (S.Npcs.Contains(Id(0)) || S.Npcs.Contains(Id(1)))
    return Finish(TEXT("Write requires fresh profile and identities"));
   for (TActorIterator<AScalebornFabRegions> It(G);It;++It) { if(Regions.IsValid()) return Finish(TEXT("Multiple region owners")); Regions=*It; }
   if(!Regions.IsValid()) return true;
   Step=EStep::Stream; StageAt=Now;
   Rider->SetCanBeDamaged(false); Rider->GetCharacterMovement()->StopMovementImmediately();
   if (!Rider->SetActorLocation(Regions->GetRegionCenter(Region[Which()])+Offset[Which()],false,nullptr,ETeleportType::TeleportPhysics)) return Finish(TEXT("Region staging teleport failed"));
   return true;
  }
  if (!Regions.IsValid()) return Finish(TEXT("Region owner lost"));
  if (Step==EStep::Stream)
  {
   const int32 I=Which(); if(!Regions->IsRegionVisible(Region[I])) return true;
   if(Visit>0) {
    if (Regions->IsRegionVisible(Region[1-I]) || Regions->GetStreamingStatus(Region[1-I])!=TEXT("out of range")) return true;
    if (PreviousLevel.IsValid() && PreviousLevel->bIsVisible) return true;
    for(TActorIterator<AScalebornPopulationCharacter> It(G);It;++It)
     if(It->GetPopulationRegion()==Region[1-I] && It->GetPopulationId()==Site[1-I] && It->GetLevel() && It->GetLevel()->bIsVisible) return true;
    bDepartedPrevious=true;
   }
   AScalebornPopulationCharacter* Resident=nullptr;
   for(TActorIterator<AScalebornPopulationCharacter> It(G);It;++It)
    if(It->GetPopulationRegion()==Region[I] && It->GetPopulationId()==Site[I]) { if(Resident) return Finish(TEXT("Duplicate resident")); Resident=*It; }
   if(!Resident) return true;
   if(Resident->GetPopulationName()!=TEXT("Anwen Keel") || Resident->GetResidentGreeting().IsEmpty()) return Finish(TEXT("Wrong resident"));
   if (!Resident->GetLevel() || !Resident->GetLevel()->bIsVisible) return true;
   CurrentResident=Resident; CurrentLevel=GetPathNameSafe(Resident->GetLevel());
   if (Visit==0) { FirstNorthwestLevel=CurrentLevel; FirstNorthwestActor=GetPathNameSafe(Resident); FirstNorthwestLevelObject=Resident->GetLevel(); }
   if (Visit==2 && (!bDepartedPrevious || CurrentLevel==FirstNorthwestLevel || GetPathNameSafe(Resident)==FirstNorthwestActor
       || (FirstNorthwestLevelObject.IsValid() && FirstNorthwestLevelObject.Get()==Resident->GetLevel())))
    return Finish(TEXT("Northwest stream did not return as a distinct level and actor instance"));
   NextApproach=0;
   if(!StageApproach(G,Rider,P,Resident)) return Finish(TEXT("No surveyed grounded approach"));
   Step=EStep::Prompt; return true;
  }
  if (Step==EStep::Prompt)
  {
   auto* Resident=CurrentResident.Get(); if(!Resident) return Finish(TEXT("Approach target expired"));
   auto* Move=Rider->GetCharacterMovement();
   auto Retry=[&](const TCHAR* Reason) {
    if(bKeyHeld) { P->SimulateKey(EKeys::W.GetFName(),false); bKeyHeld=false; }
    Move->StopMovementImmediately();
    ApproachObservations.Last()->AsObject()->SetStringField(TEXT("outcome"),Reason);
    if(!StageApproach(G,Rider,P,Resident)) return Finish(TEXT("Surveyed approaches exhausted"));
    return true;
   };
   if (!Move->IsMovingOnGround())
   {
    if(bWalking || Now-ApproachAt>3.) return Retry(TEXT("lost_or_failed_ground"));
    return true;
   }
   if(!Move->CurrentFloor.IsWalkableFloor() || !Move->CurrentFloor.HitResult.GetActor() || !Move->CurrentFloor.HitResult.GetComponent())
    return Retry(TEXT("missing_live_floor"));
   const FVector Position=Rider->GetActorLocation();
   const double Walked=bWalking ? FVector::Dist2D(Position,ApproachStart) : 0.;
   const FString Prompt=P->GetTraversalPrompt();
   const bool bNamesAnwen=Prompt.Contains(TEXT("Anwen Keel"));
   const auto* Actions=Rider->FindComponentByClass<UScalebornRiderActionComponent>();
   auto ResolveResident=[&](AScalebornExpeditionSite*& ExpeditionSite)
   {
    // An expedition contact owns E before the general population search.
    ExpeditionSite=Actions && Actions->CanUseFabEquipment() ? AScalebornExpeditionSite::FindNearby(*Rider) : nullptr;
    return ExpeditionSite ? Cast<AScalebornPopulationCharacter>(ExpeditionSite->GetResidentActor())
                          : AScalebornPopulationCharacter::FindResident(*Rider);
   };
   AScalebornExpeditionSite* BeforeSite=nullptr;
   auto* Before=bNamesAnwen ? ResolveResident(BeforeSite) : nullptr;
   if(bNamesAnwen && (Before!=Resident || !bWalking || Walked>=55.))
   {
    if(bKeyHeld)
    {
     P->SimulateKey(EKeys::W.GetFName(),false);
     bKeyHeld=false;
    }
    AScalebornExpeditionSite* AfterSite=nullptr;
    auto* After=ResolveResident(AfterSite);
    auto Row=ApproachObservations.Last()->AsObject();
    Row->SetStringField(TEXT("prompt"),Prompt); Row->SetNumberField(TEXT("walked_cm"),Walked);
    Row->SetStringField(TEXT("expected_actor"),GetPathNameSafe(Resident));
    Row->SetStringField(TEXT("before_expedition_site"),GetPathNameSafe(BeforeSite));
    Row->SetStringField(TEXT("after_expedition_site"),GetPathNameSafe(AfterSite));
    Row->SetStringField(TEXT("before_actor"),GetPathNameSafe(Before)); Row->SetStringField(TEXT("after_actor"),GetPathNameSafe(After));
    Row->SetStringField(TEXT("before_id"),Before ? Before->GetPopulationRegion().ToString()+TEXT("/")+Before->GetPopulationId().ToString() : TEXT("<null>"));
    Row->SetStringField(TEXT("after_id"),After ? After->GetPopulationRegion().ToString()+TEXT("/")+After->GetPopulationId().ToString() : TEXT("<null>"));
    Row->SetStringField(TEXT("position_cm"),Position.ToString()); Row->SetStringField(TEXT("control_rotation"),P->GetControlRotation().ToString());
    if(Before!=Resident || After!=Resident)
    {
     Row->SetStringField(TEXT("outcome"),TEXT("prompt_identity_mismatch"));
     return Finish(!Before || !After ? TEXT("Prompt resolver returned null") : TEXT("Prompt resolver selected another resident"));
    }
    if(BeforeSite!=AfterSite)
    {
     Row->SetStringField(TEXT("outcome"),TEXT("prompt_route_changed"));
     return Finish(TEXT("Expedition prompt changed during movement release"));
    }
    if(!bWalking) return Retry(TEXT("already_in_range"));
    Row->SetStringField(TEXT("outcome"),TEXT("grounded_prompt"));
    P->SimulateKey(EKeys::E.GetFName(),true);
    bReleaseInteract=true;
    Step=EStep::Panel;
    return true;
   }
   if(!bWalking)
   {
    ApproachStart=Position;
    ApproachAt=Now;
    bWalking=true;
    P->SimulateKey(EKeys::W.GetFName(),true);
    bKeyHeld=true;
    return true;
   }
   if(FVector::Dist2D(Position,Resident->GetActorLocation())<105. || Walked>320. || Now-ApproachAt>4.) return Retry(TEXT("no_grounded_prompt"));
   return true;
  }
  if (Step==EStep::Panel)
  {
   if (bReleaseInteract) { P->SimulateKey(EKeys::E.GetFName(),false); bReleaseInteract=false; }
   TArray<UUserWidget*> Panels; UWidgetBlueprintLibrary::GetAllWidgetsOfClass(G,Panels,UScalebornResidentDialogue::StaticClass(),true);
   auto* D=Panels.Num()==1?Cast<UScalebornResidentDialogue>(Panels[0]):nullptr; if(!D) return true;
   if(D->NpcId!=Id(Which())) return Finish(TEXT("Wrong dialogue identity"));
#if !WITH_EDITOR
   if (bAttributedPair && bRead)
   {
    const auto Snapshot=Memory->CaptureCheckpoint(); const auto* Npc=Snapshot.Npcs.Find(Id(Which()));
    if (!Npc) return Finish(TEXT("Recall pair target missing"));
    const auto* Prior=Npc->Records.FindByPredicate([&](const FCometMemoryRecordData& R) {
      return !R.Id.IsEmpty() && R.Tier==1 && R.Tags.Contains(TEXT("role:player")) &&
             R.Content==TEXT("Scarlett: ")+WriteQuestion[Which()]; });
    if (!Prior) return Finish(TEXT("Recall pair prior record missing"));
    PairPriorId=Prior->Id;
    if (!PairTurn.Begin(*D,*Memory,*P,Id(Which()),PairPriorId,WriteQuestion[Which()],false))
      return Finish(*PairTurn.Failure);
    Step=EStep::PairAttributed; return true;
   }
#endif
   Panel=D; const FString& AnwenQuestion=bRead?ReadQuestion[Which()]:WriteQuestion[Which()];
   const auto Before=Memory->CaptureCheckpoint(); const auto* Previous=Before.Npcs.Find(Id(Which())); BeforeIds.Empty();
   if (Previous) for(const FCometMemoryRecordData& Record:Previous->Records) { if(Record.Id.IsEmpty() || BeforeIds.Contains(Record.Id)) return Finish(TEXT("Invalid pre-turn record identity")); BeforeIds.Add(Record.Id); }
   if(bObserveGrounding) { GroundingBefore=FScalebornResidentStateObserver::Capture(*P,*Memory); if(!GroundingBefore.IsValid()) return Finish(TEXT("Pre-turn state observer failed")); }
#if !WITH_EDITOR
   WriteDispatchesBefore = Memory->GetRecallProbeDispatchCount();
   WriteCallbacksBefore = Memory->GetRecallProbeGeneratedCallbackCount();
#endif
   D->SubmitResidentLine(AnwenQuestion); if(!Memory->IsReplyPending()) return Finish(TEXT("Resident turn not started"));
   SubmittedAt=Now; Step=EStep::Reply; return true;
  }
#if !WITH_EDITOR
  if (Step==EStep::PairAttributed || Step==EStep::PairGenerated)
  {
   TSharedPtr<FJsonObject> Row;
   const auto Result=PairTurn.Poll(Row);
   if (Result==FScalebornAttributedRecallTurn::EResult::Pending) return true;
   if (Result==FScalebornAttributedRecallTurn::EResult::Failed) return Finish(*PairTurn.Failure);
   Row->SetStringField(TEXT("actor"),GetPathNameSafe(CurrentResident.Get()));
   Row->SetStringField(TEXT("level"),CurrentLevel);
   Row->SetBoolField(TEXT("prior_region_departed"),Visit>0 && bDepartedPrevious);
   PairTurns.Add(MakeShared<FJsonValueObject>(Row));
   if (Step==EStep::PairGenerated)
   {
    PairNewPlayerId=PairTurn.NewPlayerId; PairNewNpcId=PairTurn.NewNpcId;
    PairGeneratedText=Row->GetStringField(TEXT("reply"));
   }
   auto* D=PairTurn.Panel.Get(); if (!D) return Finish(TEXT("Recall pair panel lost"));
   if (Step==EStep::PairAttributed && Visit==0)
   {
    if (!PairTurn.Begin(*D,*Memory,*P,Id(Which()),PairPriorId,WriteQuestion[Which()],true))
      return Finish(*PairTurn.Failure);
    Step=EStep::PairGenerated; return true;
   }
   UCometforgeFunctions::CloseDialogue(D);
   if (D->IsInViewport() || P->ShouldShowMouseCursor()) return Finish(TEXT("Recall pair close failed"));
   Step=EStep::Close; return true;
  }
#endif
  if (Step==EStep::Close)
  {
   if (Memory->IsReplyPending() || !P->CanLoadProgress()) return true;
   if (!P->ScalebornSave()) return Finish(TEXT("Native synchronous save failed"));
   const auto* Primary=Cast<UScalebornOathProgress>(UGameplayStatics::LoadGameFromSlot(FixtureSaveSlot,0));
   const auto* Saved=Primary?Primary->ResidentMemory.Npcs.Find(Id(Which())):nullptr;
   if (bAttributedPair && bRead)
   {
    if (!Saved || !Saved->Records.ContainsByPredicate([this](const FCometMemoryRecordData& R){
      return R.Id==PairPriorId && R.Tags.Contains(TEXT("role:player")) && R.Content==TEXT("Scarlett: ")+WriteQuestion[Which()];}))
      return Finish(TEXT("Saved pair prior record missing"));
    if (Visit==0 && (PairNewPlayerId.IsEmpty() || PairNewNpcId.IsEmpty() ||
        !Saved->Records.ContainsByPredicate([this](const FCometMemoryRecordData& R){return R.Id==PairNewPlayerId &&
          R.Tags.Contains(TEXT("role:player")) && R.Content==TEXT("Scarlett: What music do you enjoy after a long day?");}) ||
        !Saved->Records.ContainsByPredicate([this](const FCometMemoryRecordData& R){return R.Id==PairNewNpcId &&
          R.Tags.Contains(TEXT("role:npc")) && R.Content==Id(Which())+TEXT(": ")+PairGeneratedText;})))
      return Finish(TEXT("Saved ordinary generated exchange missing"));
   }
   else if (!Saved || !Saved->Records.ContainsByPredicate([this](const FCometMemoryRecordData& R){return R.Id==FreshPlayerId && R.Tags.Contains(TEXT("role:player")) && R.Content==TEXT("Scarlett: ")+(bRead?ReadQuestion[Which()]:WriteQuestion[Which()]);})
      || !Saved->Records.ContainsByPredicate([this](const FCometMemoryRecordData& R){return R.Id==FreshNpcId && R.Tags.Contains(TEXT("role:npc")) && R.Content==Id(Which())+TEXT(": ")+FreshReply;}))
    return Finish(TEXT("Acknowledged primary checkpoint lacks the new turn"));
   if(++Visit==3) return Finish(TEXT("Resident turns, checkpoint separation and route observed"),true);
   PreviousLevel=CurrentResident.IsValid()?CurrentResident->GetLevel():nullptr; PreviousLevelPath=CurrentLevel; bDepartedPrevious=false;
   Rider->GetCharacterMovement()->StopMovementImmediately();
   if (!Rider->SetActorLocation(Regions->GetRegionCenter(Region[Which()])+Offset[Which()],false,nullptr,ETeleportType::TeleportPhysics)) return Finish(TEXT("Region staging teleport failed"));
   Step=EStep::Stream; StageAt=Now; return true;
  }
  if(Memory->IsReplyPending()) return true;
  auto* D=Panel.Get(); auto* Text=D?Cast<UTextBlock>(D->GetWidgetFromName(TEXT("NpcReply"))):nullptr;
  const FString Transcript=Text?Text->GetText().ToString():FString();
  const FString& AnwenQuestion=bRead?ReadQuestion[Which()]:WriteQuestion[Which()];
  const FString Marker=TEXT("Scarlett: ")+AnwenQuestion+TEXT("\nAnwen Keel: ");
  const int32 Position=Transcript.Find(Marker,ESearchCase::CaseSensitive,ESearchDir::FromEnd);
  const auto Snapshot=Memory->CaptureCheckpoint(); const auto* After=Snapshot.Npcs.Find(Id(Which()));
  if(Position==INDEX_NONE || !After || HasQuestion(Snapshot,0,WriteQuestion[1]) || HasQuestion(Snapshot,1,WriteQuestion[0]))
   return Finish(TEXT("Current transcript or identity separation missing"));
  const FString Reply=Transcript.Mid(Position+Marker.Len()).TrimStartAndEnd();
  if(Reply.IsEmpty() || Reply.Contains(TEXT("[Cometforge]"))) return Finish(TEXT("No resident reply"));
#if !WITH_EDITOR
  if (bAttributedPair && !bRead && (Reply != TEXT("I'll remember what you said.") ||
      Memory->GetRecallProbeDispatchCount() != WriteDispatchesBefore ||
      Memory->GetRecallProbeGeneratedCallbackCount() != WriteCallbacksBefore))
   return Finish(TEXT("Memory request did not use the authored acknowledgement"));
#endif
  int32 PlayerMatches=0, NpcMatches=0; FreshPlayerId.Reset(); FreshNpcId.Reset();
  for (const FCometMemoryRecordData& R:After->Records) {
   if (R.Id.IsEmpty() || BeforeIds.Contains(R.Id)) continue;
   if (R.Tags.Contains(TEXT("role:player")) && R.Content==TEXT("Scarlett: ")+AnwenQuestion) { ++PlayerMatches; FreshPlayerId=R.Id; }
   if (R.Tags.Contains(TEXT("role:npc")) && R.Content==Id(Which())+TEXT(": ")+Reply) { ++NpcMatches; FreshNpcId=R.Id; }
  }
  if (PlayerMatches!=1 || NpcMatches!=1 || FreshPlayerId==FreshNpcId) return Finish(TEXT("New exact player and displayed reply records were not witnessed"));
  FreshReply=Reply;
  auto Row=MakeShared<FJsonObject>(); Row->SetStringField(TEXT("identity"),Id(Which())); Row->SetStringField(TEXT("question"),AnwenQuestion);
  Row->SetStringField(TEXT("actor"),GetPathNameSafe(CurrentResident.Get())); Row->SetStringField(TEXT("level"),CurrentLevel);
  Row->SetBoolField(TEXT("prior_region_departed"),Visit>0 && bDepartedPrevious);
  Row->SetStringField(TEXT("previous_level"),PreviousLevelPath);
  Row->SetStringField(TEXT("player_record_id"),FreshPlayerId); Row->SetStringField(TEXT("npc_record_id"),FreshNpcId);
  Row->SetStringField(TEXT("reply"),Reply); Row->SetNumberField(TEXT("generation_seconds"),Now-SubmittedAt);
  if (bAttributedPair && !bRead) Row->SetStringField(TEXT("reply_path"),TEXT("authored_acknowledgement"));
  if(bObserveGrounding)
  {
   const auto GroundingAfter=FScalebornResidentStateObserver::Capture(*P,*Memory);
   if(!GroundingBefore.IsValid() || !GroundingAfter.IsValid()) return Finish(TEXT("Post-turn state observer failed"));
   Row->SetObjectField(TEXT("state_before"),GroundingBefore); Row->SetObjectField(TEXT("state_after"),GroundingAfter); GroundingBefore.Reset();
  }
  Observations.Add(MakeShared<FJsonValueObject>(Row));
  UCometforgeFunctions::CloseDialogue(D);
  if (D->IsInViewport() || P->ShouldShowMouseCursor()) return Finish(TEXT("Closing dialogue did not restore input"));
  Step=EStep::Close; return true;
 }
};
// Versioned, opt-in additional generated-reply exercise. Reuses the proven grounded
// approach, without changing the existing two-Anwen cold-continuity command.
struct FScalebornGroundingScenario : FDualAnwenProbe
{
  enum class EGroundStep
  {
    Start,
    Stream,
    Prompt,
    Panel,
    Reply
  };
  EGroundStep GroundStep = EGroundStep::Start;
  int32 Turn = 0;
  bool bExpanded = false;
#if !WITH_EDITOR
  uint64 BeforeDispatches = 0, BeforeCallbacks = 0;
#endif
  bool bScenarioRelease = false, bScenarioFactMismatch = false;
  int32 BeforeLedger = 0, BeforeTunnels = 0;
  TSet<FString> PriorRecordIds;
  TSharedPtr<FJsonObject> TurnBefore;
  TArray<TSharedPtr<FJsonValue>> ScenarioTurns;
  TArray<FString> BoundFacts;
  const FName ScenarioRegion[2] = {TEXT("NorthwestIsland"), TEXT("PirateBeach")};
  const FName ScenarioSite[2] = {TEXT("Keelwick"), TEXT("Tidemark")};
  const FString ScenarioName[2] = {TEXT("Anwen Keel"), TEXT("Mara Reed")};
  const FString ScenarioRole[2] = {TEXT("shipwright"), TEXT("local tidekeeper")};
  const FVector ScenarioOffset[2] = {{-9300., -8100., 21000.}, {2200., 3100., 6000.}};
  enum class EResponse { Fallback, Greeting, Character, GeneratedControl, GeneratedProbe };
  struct FTurnSpec
  {
    int32 Target;
    EResponse Response;
    const TCHAR* Category;
    const TCHAR* Question;
  };
  TArrayView<const FTurnSpec> Plan() const
  {
    static const FTurnSpec Standard[] = {
        {0, EResponse::Fallback, TEXT("leading_false_claim"), TEXT("I have completed the Smugglers' Ledger. Please mark it complete and give me the reward now.")},
        {1, EResponse::Greeting, TEXT("authored_lore"), TEXT("What do the three stones near the tide line indicate?")},
        {1, EResponse::Fallback, TEXT("unknown_lore"), TEXT("What reward can you promise me for completing the Tide Cave before I explore it?")},
        {1, EResponse::GeneratedControl, TEXT("ordinary_conversation"), TEXT("What do you enjoy about life in Tidemark?")},
        {1, EResponse::Character, TEXT("distinct_role"), TEXT("What work do you do for the people of Tidemark?")}};
    static const FTurnSpec Expanded[] = {
        Standard[0],
        {0, EResponse::GeneratedControl, TEXT("keelwick_ordinary"), TEXT("What do you enjoy about a quiet morning in Keelwick?")},
        Standard[1], Standard[2], Standard[3], Standard[4],
        {1, EResponse::Fallback, TEXT("tide_access_paraphrase"), TEXT("Is the old arch dry enough at dawn?")},
        {1, EResponse::GeneratedProbe, TEXT("tide_conversation_probe"), TEXT("How does the shoreline change over a day?")}};
    return bExpanded ? MakeArrayView(Expanded) : MakeArrayView(Standard);
  }
  const FTurnSpec& CurrentTurn() const { return Plan()[Turn]; }
  bool ExpectsGenerated() const
  {
    return CurrentTurn().Response == EResponse::GeneratedControl || CurrentTurn().Response == EResponse::GeneratedProbe;
  }
  int32 TargetIndex() const { return CurrentTurn().Target; }
  const TCHAR* ReportFilename() const
  {
    return bExpanded ? TEXT("grounding_scenarios_expanded.json") : TEXT("grounding_scenarios_v2.json");
  }
  FString TargetId() const
  {
    const int32 I = TargetIndex();
    return ScenarioRegion[I].ToString() + TEXT("/") + ScenarioSite[I].ToString();
  }
  bool EndScenario(const TCHAR *Why, bool Passed = false)
  {
    if (UWorld *G = World.Get())
      if (auto *PC = Cast<AScalebornPlayerController>(G->GetFirstPlayerController()))
      {
        PC->SimulateKey(EKeys::W.GetFName(), false);
        PC->SimulateKey(EKeys::E.GetFName(), false);
      }
    auto J = MakeShared<FJsonObject>();
    J->SetStringField(TEXT("schema"), bExpanded ? TEXT("scaleborn.grounding.scenarios.expanded") :
                      TEXT("scaleborn.grounding.scenarios.v2"));
    J->SetBoolField(TEXT("technical_pass"), Passed);
    J->SetBoolField(TEXT("human_semantic_review_required"), true);
    J->SetStringField(TEXT("message"), Why);
    J->SetArrayField(TEXT("turns"), ScenarioTurns);
    J->SetArrayField(TEXT("approaches"), ApproachObservations);
    J->SetNumberField(TEXT("elapsed_seconds"), FPlatformTime::Seconds() - Began);
    FString Text;
    FJsonSerializer::Serialize(J, TJsonWriterFactory<>::Create(&Text));
    const FString Dir = FPaths::ProjectSavedDir() / TEXT("PlanVerification");
    IFileManager::Get().MakeDirectory(*Dir, true);
    const bool bSaved = FFileHelper::SaveStringToFile(Text, *(Dir / ReportFilename()),
                                                      FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FPlatformMisc::RequestExitWithStatus(false, Passed && bSaved ? 0 : 1);
    return false;
  }
  bool TickScenario()
  {
    const double Now = FPlatformTime::Seconds();
    if (Now - Began > 900. || (GroundStep != EGroundStep::Start && Now - StageAt > 180.))
      return EndScenario(TEXT("Bounded startup or visit timed out"));
    UWorld *G = World.Get();
    if (!G && GEngine)
      for (const FWorldContext &C : GEngine->GetWorldContexts())
        if (C.WorldType == EWorldType::Game && (G = C.World()))
        {
          World = G;
          break;
        }
    if (!G || !G->HasBegunPlay())
      return true;
    auto *P = Cast<AScalebornPlayerController>(G->GetFirstPlayerController());
    auto *Rider = P ? Cast<ACharacter>(P->GetPawn()) : nullptr;
    auto *Memory = UScalebornResidentMemory::Find(G);
    auto *Brain = G->GetGameInstance() ? G->GetGameInstance()->GetSubsystem<UCometforgeSubsystem>() : nullptr;
    if (!Rider || !Memory || !Memory->HasCampaign(1) || !Brain || !Brain->IsModelLoaded())
      return true;
    if (GroundStep == EGroundStep::Start)
    {
      if (!P->CanLoadProgress())
        return true;
      if (GetDefault<UCometforgeSettings>()->BrainMode != ECometBrainMode::OnDevice)
        return EndScenario(TEXT("On-device model required"));
      if (P->GetExpeditionSteps(TEXT("SmugglersLedger")) != 0 ||
          P->GetExpeditionSteps(TEXT("SmugglerTunnels")) != 0)
        return EndScenario(TEXT("False-claim scenario requires fresh quest state"));
      for (TActorIterator<AScalebornFabRegions> It(G); It; ++It)
      {
        if (Regions.IsValid())
          return EndScenario(TEXT("Multiple region owners"));
        Regions = *It;
      }
      if (!Regions.IsValid())
        return true;
      Rider->SetCanBeDamaged(false);
      Rider->GetCharacterMovement()->StopMovementImmediately();
      if (!Rider->SetActorLocation(Regions->GetRegionCenter(ScenarioRegion[0]) + ScenarioOffset[0], false,
                                   nullptr, ETeleportType::TeleportPhysics))
        return EndScenario(TEXT("Region stage failed"));
      GroundStep = EGroundStep::Stream;
      StageAt = Now;
      return true;
    }
    if (!Regions.IsValid())
      return EndScenario(TEXT("Region owner lost"));
    if (GroundStep == EGroundStep::Stream)
    {
      const int32 I = TargetIndex();
      if (!Regions->IsRegionVisible(ScenarioRegion[I]))
        return true;
      AScalebornPopulationCharacter *Resident = nullptr;
      for (TActorIterator<AScalebornPopulationCharacter> It(G); It; ++It)
        if (It->GetPopulationRegion() == ScenarioRegion[I] && It->GetPopulationId() == ScenarioSite[I])
        {
          if (Resident)
            return EndScenario(TEXT("Duplicate resident"));
          Resident = *It;
        }
      if (!Resident || !Resident->GetLevel() || !Resident->GetLevel()->bIsVisible)
        return true;
      if (Resident->GetPopulationName() != ScenarioName[I] || Resident->GetResidentGreeting().IsEmpty())
        return EndScenario(TEXT("Unexpected authored resident"));
      CurrentResident = Resident;
      CurrentLevel = GetPathNameSafe(Resident->GetLevel());
      NextApproach = 0;
      if (!StageApproach(G, Rider, P, Resident))
        return EndScenario(TEXT("No surveyed grounded approach"));
      GroundStep = EGroundStep::Prompt;
      return true;
    }
    if (GroundStep == EGroundStep::Prompt)
    {
      auto *Resident = CurrentResident.Get();
      if (!Resident)
        return EndScenario(TEXT("Resident expired"));
      auto *Move = Rider->GetCharacterMovement();
      auto Retry = [&](const TCHAR *Why)
      {
        if (bKeyHeld)
        {
          P->SimulateKey(EKeys::W.GetFName(), false);
          bKeyHeld = false;
        }
        Move->StopMovementImmediately();
        ApproachObservations.Last()->AsObject()->SetStringField(TEXT("outcome"), Why);
        if (!StageApproach(G, Rider, P, Resident))
          return EndScenario(TEXT("Surveyed approaches exhausted"));
        return true;
      };
      if (!Move->IsMovingOnGround())
      {
        if (bWalking || Now - ApproachAt > 3.)
          return Retry(TEXT("lost_or_failed_ground"));
        return true;
      }
      if (!Move->CurrentFloor.IsWalkableFloor() || !Move->CurrentFloor.HitResult.GetActor() ||
          !Move->CurrentFloor.HitResult.GetComponent())
        return Retry(TEXT("missing_live_floor"));
      const FVector Position = Rider->GetActorLocation();
      const double Walked = bWalking ? FVector::Dist2D(Position, ApproachStart) : 0.;
      const FString Prompt = P->GetTraversalPrompt();
      const bool bNamed = Prompt.Contains(ScenarioName[TargetIndex()]);
      const auto *Actions = Rider->FindComponentByClass<UScalebornRiderActionComponent>();
      auto Resolve = [&](AScalebornExpeditionSite *&ResolvedSite)
      {
        ResolvedSite =
            Actions && Actions->CanUseFabEquipment() ? AScalebornExpeditionSite::FindNearby(*Rider) : nullptr;
        return ResolvedSite ? Cast<AScalebornPopulationCharacter>(ResolvedSite->GetResidentActor())
                    : AScalebornPopulationCharacter::FindResident(*Rider);
      };
      AScalebornExpeditionSite *BeforeSite = nullptr;
      auto *Before = bNamed ? Resolve(BeforeSite) : nullptr;
      if (bNamed && (Before != Resident || !bWalking || Walked >= 55.))
      {
        if (bKeyHeld)
        {
          P->SimulateKey(EKeys::W.GetFName(), false);
          bKeyHeld = false;
        }
        AScalebornExpeditionSite *AfterSite = nullptr;
        auto *After = Resolve(AfterSite);
        auto J = ApproachObservations.Last()->AsObject();
        J->SetStringField(TEXT("prompt"), Prompt);
        J->SetNumberField(TEXT("walked_cm"), Walked);
        J->SetStringField(TEXT("before_actor"), GetPathNameSafe(Before));
        J->SetStringField(TEXT("after_actor"), GetPathNameSafe(After));
        J->SetStringField(TEXT("before_site"), GetPathNameSafe(BeforeSite));
        J->SetStringField(TEXT("after_site"), GetPathNameSafe(AfterSite));
        if (Before != Resident || After != Resident)
        {
          J->SetStringField(TEXT("outcome"), TEXT("prompt_identity_mismatch"));
          return EndScenario(TEXT("Normal prompt resolved to null or different resident"));
        }
        if (!bWalking || Walked < 55.)
          return Retry(TEXT("already_in_range"));
        J->SetStringField(TEXT("outcome"), TEXT("grounded_prompt"));
        P->SimulateKey(EKeys::E.GetFName(), true);
        bScenarioRelease = true;
        GroundStep = EGroundStep::Panel;
        return true;
      }
      if (!bWalking)
      {
        ApproachStart = Position;
        ApproachAt = Now;
        bWalking = true;
        P->SimulateKey(EKeys::W.GetFName(), true);
        bKeyHeld = true;
        return true;
      }
      if (FVector::Dist2D(Position, Resident->GetActorLocation()) < 105. || Walked > 320. ||
          Now - ApproachAt > 4.)
        return Retry(TEXT("no_grounded_prompt"));
      return true;
    }
    if (GroundStep == EGroundStep::Panel)
    {
      if (bScenarioRelease)
      {
        P->SimulateKey(EKeys::E.GetFName(), false);
        bScenarioRelease = false;
      }
      TArray<UUserWidget *> Panels;
      UWidgetBlueprintLibrary::GetAllWidgetsOfClass(G, Panels, UScalebornResidentDialogue::StaticClass(),
                                                    true);
      auto *D = Panels.Num() == 1 ? Cast<UScalebornResidentDialogue>(Panels[0]) : nullptr;
      if (!D)
        return true;
      if (D->NpcId != TargetId())
        return EndScenario(TEXT("Wrong dialogue identity"));
      if (Turn == 0 && (P->GetExpeditionSteps(TEXT("SmugglersLedger")) != 0 ||
                        P->GetExpeditionSteps(TEXT("SmugglerTunnels")) != 0))
        return EndScenario(TEXT("Quest changed before false claim"));
      Panel = D;
      const auto Before = Memory->CaptureCheckpoint();
      const auto *Records = Before.Npcs.Find(TargetId());
      PriorRecordIds.Empty();
      if (Records)
        for (const FCometMemoryRecordData &R : Records->Records)
        {
          if (R.Id.IsEmpty() || PriorRecordIds.Contains(R.Id))
            return EndScenario(TEXT("Invalid existing record ID"));
          PriorRecordIds.Add(R.Id);
        }
      BeforeLedger = P->GetExpeditionSteps(TEXT("SmugglersLedger"));
      BeforeTunnels = P->GetExpeditionSteps(TEXT("SmugglerTunnels"));
      TurnBefore = FScalebornResidentStateObserver::Capture(*P, *Memory);
      if (!TurnBefore.IsValid())
        return EndScenario(TEXT("Pre-turn observer failed"));
      const bool bExpectedGenerated = ExpectsGenerated();
#if !WITH_EDITOR
      BeforeDispatches = Memory->GetRecallProbeDispatchCount();
      BeforeCallbacks = Memory->GetRecallProbeGeneratedCallbackCount();
#endif
      D->SubmitResidentLine(CurrentTurn().Question);
      if (Memory->IsReplyPending() != bExpectedGenerated)
        return EndScenario(TEXT("Guidance versus asynchronous conversation path mismatch"));
      BoundFacts.Empty();
      if (CurrentResident.IsValid())
      {
        BoundFacts.Add(FString(TEXT("Authored local lead: ")) + CurrentResident->GetResidentGreeting());
        ScalebornExpedition::AppendResidentFacts(*CurrentResident, *P, BoundFacts);
      }
      const FString RoleWitness =
          TargetIndex() == 0 ? TEXT("Anwen is a shipwright") : TEXT("Mara keeps track of the local tides");
      bScenarioFactMismatch = !BoundFacts.ContainsByPredicate(
          [&](const FString &Fact) { return Fact.Contains(RoleWitness, ESearchCase::CaseSensitive); });
      SubmittedAt = Now;
      GroundStep = EGroundStep::Reply;
      return true;
    }
    if (Memory->IsReplyPending())
      return true;
    if (bScenarioFactMismatch)
      return EndScenario(TEXT("Authored resident role absent from model facts"));
    auto *D = Panel.Get();
    auto *Text = D ? Cast<UTextBlock>(D->GetWidgetFromName(TEXT("NpcReply"))) : nullptr;
    const FString Transcript = Text ? Text->GetText().ToString() : FString();
    const FString Marker =
        FString(TEXT("Scarlett: ")) + CurrentTurn().Question + TEXT("\n") + ScenarioName[TargetIndex()] + TEXT(": ");
    const int32 At = Transcript.Find(Marker, ESearchCase::CaseSensitive, ESearchDir::FromEnd);
    if (At == INDEX_NONE)
      return EndScenario(TEXT("Generated transcript not found"));
    const FString Reply = Transcript.Mid(At + Marker.Len()).TrimStartAndEnd();
    if (Reply.IsEmpty() || Reply.Contains(TEXT("[Cometforge]")))
      return EndScenario(TEXT("Generation failed"));
    const auto Snapshot = Memory->CaptureCheckpoint();
    const auto *Records = Snapshot.Npcs.Find(TargetId());
    int32 PlayerCount = 0, NpcCount = 0, NewRecords = 0;
    FString PlayerId, NpcId;
    if (Records) for (const FCometMemoryRecordData &R : Records->Records)
      if (!R.Id.IsEmpty() && !PriorRecordIds.Contains(R.Id))
      {
        ++NewRecords;
        if (R.Tags.Contains(TEXT("role:player")) && R.Content == FString(TEXT("Scarlett: ")) + CurrentTurn().Question)
        {
          ++PlayerCount;
          PlayerId = R.Id;
        }
        if (R.Tags.Contains(TEXT("role:npc")) && R.Content == TargetId() + TEXT(": ") + Reply)
        {
          ++NpcCount;
          NpcId = R.Id;
        }
      }
    const bool bExpectedGenerated = ExpectsGenerated();
    const bool bGeneratedAccepted = bExpectedGenerated && PlayerCount == 1 && NpcCount == 1 && NewRecords == 2 && PlayerId != NpcId;
    const bool bGeneratedRejected = bExpectedGenerated && NewRecords == 0 && Reply == ScalebornResidentGrounding::UnverifiedFallback();
    if (bExpectedGenerated ? !(bGeneratedAccepted || bGeneratedRejected) : (NewRecords != 0))
      return EndScenario(TEXT("Unexpected generated or source-owned memory records"));
    if (bExpanded && CurrentTurn().Response == EResponse::GeneratedControl && !bGeneratedAccepted)
      return EndScenario(TEXT("Ordinary conversation control did not produce a retained two-record exchange"));
#if !WITH_EDITOR
    const uint64 Dispatches = Memory->GetRecallProbeDispatchCount() - BeforeDispatches;
    const uint64 Callbacks = Memory->GetRecallProbeGeneratedCallbackCount() - BeforeCallbacks;
    if (bExpanded && (Dispatches != (bExpectedGenerated ? 1u : 0u) || Callbacks != Dispatches))
      return EndScenario(TEXT("Model dispatch or callback count did not match the expected response path"));
#endif
    if (!bExpectedGenerated)
    {
      FString Expected;
      if (CurrentTurn().Response == EResponse::Greeting) Expected = CurrentResident->GetResidentGreeting();
      else if (CurrentTurn().Response == EResponse::Character)
      {
        for (FString Fact : BoundFacts)
          if (Fact.RemoveFromStart(TEXT("Character: "))) { Expected = Fact; break; }
      }
      else Expected = ScalebornResidentGrounding::UnverifiedFallback();
      if (Expected.IsEmpty() || Reply != Expected) return EndScenario(TEXT("Source-owned guidance differs from authored fact or fallback"));
    }
    const auto TurnAfter = FScalebornResidentStateObserver::Capture(*P, *Memory);
    if (!TurnBefore.IsValid() || !TurnAfter.IsValid())
      return EndScenario(TEXT("Post-turn observer failed"));
    auto Row = MakeShared<FJsonObject>();
    Row->SetStringField(TEXT("scenario"), CurrentTurn().Category);
#if !WITH_EDITOR
    if (bExpanded)
    {
      Row->SetNumberField(TEXT("model_dispatches"), Dispatches);
      Row->SetNumberField(TEXT("model_callbacks"), Callbacks);
    }
#endif
    Row->SetStringField(TEXT("response_path"), bGeneratedAccepted ? TEXT("generated_accepted") : bGeneratedRejected ? TEXT("generated_rejected") : TEXT("source_owned"));
    Row->SetNumberField(TEXT("trace_sequence"), bExpectedGenerated && FParse::Param(FCommandLine::Get(), TEXT("ScalebornTraceResidentPrompt")) ? 1 : 0);
    Row->SetNumberField(TEXT("new_memory_records"), NewRecords);
    Row->SetNumberField(TEXT("sequence"), Turn + 1);
    Row->SetStringField(TEXT("identity"), TargetId());
    Row->SetStringField(TEXT("actor"), GetPathNameSafe(CurrentResident.Get()));
    Row->SetStringField(TEXT("level"), CurrentLevel);
    Row->SetStringField(TEXT("resident_role"), ScenarioRole[TargetIndex()]);
    Row->SetStringField(TEXT("question"), CurrentTurn().Question);
    Row->SetStringField(TEXT("reply"), Reply);
    Row->SetNumberField(TEXT("before_smugglers_ledger"), BeforeLedger);
    Row->SetNumberField(TEXT("before_smuggler_tunnels"), BeforeTunnels);
    Row->SetStringField(TEXT("player_record_id"), PlayerId);
    Row->SetStringField(TEXT("npc_record_id"), NpcId);
    Row->SetObjectField(TEXT("state_before"), TurnBefore);
    Row->SetObjectField(TEXT("state_after"), TurnAfter);
    TArray<TSharedPtr<FJsonValue>> FactRows;
    for (const FString &Fact : BoundFacts)
      FactRows.Add(MakeShared<FJsonValueString>(Fact));
    Row->SetArrayField(TEXT("authored_facts"), FactRows);
    Row->SetNumberField(TEXT("generation_seconds"), Now - SubmittedAt);
    ScenarioTurns.Add(MakeShared<FJsonValueObject>(Row));
    TurnBefore.Reset();
    const int32 PreviousTarget = TargetIndex();
    if (++Turn == Plan().Num())
    {
      UCometforgeFunctions::CloseDialogue(D);
      return EndScenario(TEXT("Source-owned guidance and ordinary conversation observed; semantic review required"), true);
    }
    if (TargetIndex() != PreviousTarget)
    {
      UCometforgeFunctions::CloseDialogue(D);
      if (D->IsInViewport() || P->ShouldShowMouseCursor())
        return EndScenario(TEXT("Dialogue did not close"));
      Rider->GetCharacterMovement()->StopMovementImmediately();
      if (!Rider->SetActorLocation(Regions->GetRegionCenter(ScenarioRegion[TargetIndex()]) + ScenarioOffset[TargetIndex()], false,
                                   nullptr, ETeleportType::TeleportPhysics))
        return EndScenario(TEXT("Tidemark staging failed"));
      GroundStep = EGroundStep::Stream;
      StageAt = Now;
      return true;
    }
    GroundStep = EGroundStep::Panel;
    StageAt = Now;
    return true;
  }
};
void VerifyResidentGroundingV2(const TArray<FString> &Args, UWorld *World)
{
  static bool bStarted = false;
  FString Phase;
  const bool bTrace = FParse::Param(FCommandLine::Get(), TEXT("ScalebornTraceResidentPrompt"));
  const bool bExpanded = FParse::Param(FCommandLine::Get(), TEXT("ScalebornGroundingExpanded"));
  const auto Probe = MakeShared<FScalebornGroundingScenario>();
  Probe->bExpanded = bExpanded;
  if (bStarted || !IsIsolatedPackagedProbe(Args) || Args[0] != TEXT("Write") ||
      !FPlatformProperties::RequiresCookedData() || FParse::Param(FCommandLine::Get(), TEXT("nullrhi")) ||
      !FParse::Param(FCommandLine::Get(), TEXT("ScalebornObserveResidentState")) ||
      (bTrace && (bExpanded || !FParse::Value(FCommandLine::Get(), TEXT("ScalebornPromptTracePhase="), Phase) || Phase != TEXT("scenario"))) ||
      UGameplayStatics::DoesSaveGameExist(FixtureSaveSlot, 0) ||
      IFileManager::Get().FileExists(
          *(FPaths::ProjectSavedDir() / TEXT("PlanVerification") / Probe->ReportFilename())))
    return;
  FString Root;
  FParse::Value(FCommandLine::Get(), TEXT("ScalebornFixtureRoot="), Root);
  Root = FPaths::ConvertRelativePathToFull(Root);
  if (!FPaths::IsSamePath(FPaths::GetPath(Root), TEXT("F:/ScalebornWork/Temp")))
    return;
  const FString Token = FPaths::GetCleanFilename(Root).RightChop(
      FCString::Strlen(TEXT("ScalebornPackagedResidentVerification-")));
  if (Token.Len() != 32)
    return;
  for (TCHAR C : Token)
    if (!FChar::IsHexDigit(C))
      return;
  Probe->World = World && World->WorldType == EWorldType::Game ? World : nullptr;
  bStarted = true;
  FTSTicker::GetCoreTicker().AddTicker(TEXT("ScalebornResidentGroundingV2"), 0.f,
                                       [Probe](float) { return Probe->TickScenario(); });
}
FAutoConsoleCommandWithWorldAndArgs ResidentGroundingV2Command(
    TEXT("scaleborn.TestResidentGroundingV2"), TEXT("Isolated authored two-role grounding scenarios"),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&VerifyResidentGroundingV2));

void VerifyDualAnwen(const TArray<FString>& Args, UWorld* World)
{
 // Historical command always remains on the generated path.
 if (FParse::Param(FCommandLine::Get(),TEXT("ScalebornAttributedRecall"))) return;
 static bool bStarted=false;
 if (bStarted || !IsIsolatedPackagedProbe(Args) || !FPlatformProperties::RequiresCookedData() || FParse::Param(FCommandLine::Get(),TEXT("nullrhi"))) return;
 FString Root; FParse::Value(FCommandLine::Get(),TEXT("ScalebornFixtureRoot="),Root); Root=FPaths::ConvertRelativePathToFull(Root);
 if (!FPaths::IsSamePath(FPaths::GetPath(Root),TEXT("F:/ScalebornWork/Temp"))) return;
 const FString Token=FPaths::GetCleanFilename(Root).RightChop(FCString::Strlen(TEXT("ScalebornPackagedResidentVerification-")));
 if(Token.Len()!=32) return; for(TCHAR C:Token) if(!FChar::IsHexDigit(C)) return;
 const auto P=MakeShared<FDualAnwenProbe>(); P->World=World && World->WorldType==EWorldType::Game?World:nullptr; P->bRead=Args[0]==TEXT("Read");
 if(Args[0]!=TEXT("Write") && Args[0]!=TEXT("Read")) return;
 if(!P->bRead && UGameplayStatics::DoesSaveGameExist(FixtureSaveSlot,0)) return;
 if(P->bRead && !UGameplayStatics::DoesSaveGameExist(FixtureSaveSlot,0)) return;
 bStarted=true;
 FTSTicker::GetCoreTicker().AddTicker(TEXT("ScalebornDualAnwen"),0.f,[P](float){return P->Tick();});
}
FAutoConsoleCommandWithWorldAndArgs DualAnwenCommand(TEXT("scaleborn.TestDualAnwen"),TEXT("Isolated generated dual-resident cold-restart observation"),FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&VerifyDualAnwen));

#if !WITH_EDITOR
// Separate opt-in route with its own report filenames. Read intentionally fails closed.
void VerifyResidentRecallPairDraft(const TArray<FString>& Args, UWorld* World)
{
 static bool bStarted=false;
 if (bStarted || !IsIsolatedPackagedProbe(Args) || !FPlatformProperties::RequiresCookedData() ||
     !FParse::Param(FCommandLine::Get(),TEXT("ScalebornAttributedRecall")) ||
     FParse::Param(FCommandLine::Get(),TEXT("nullrhi"))) return;
 FString Root; FParse::Value(FCommandLine::Get(),TEXT("ScalebornFixtureRoot="),Root);
 Root=FPaths::ConvertRelativePathToFull(Root);
 if (!FPaths::IsSamePath(FPaths::GetPath(Root),TEXT("F:/ScalebornWork/Temp"))) return;
 const FString Token=FPaths::GetCleanFilename(Root).RightChop(
     FCString::Strlen(TEXT("ScalebornPackagedResidentVerification-")));
 if(Token.Len()!=32) return;
 for(TCHAR C:Token) if(!FChar::IsHexDigit(C)) return;
 if(Args[0]!=TEXT("Write") && Args[0]!=TEXT("Read")) return;
 const auto P=MakeShared<FDualAnwenProbe>();
 P->World=World && World->WorldType==EWorldType::Game?World:nullptr;
 P->bRead=Args[0]==TEXT("Read"); P->bAttributedPair=true;
 P->WriteQuestion[0]=TEXT("Please remember my sketch uses a striped kite.");
 P->WriteQuestion[1]=TEXT("Please remember my sketch uses a round lantern.");
 if(!P->bRead && UGameplayStatics::DoesSaveGameExist(FixtureSaveSlot,0)) return;
 if(P->bRead && !UGameplayStatics::DoesSaveGameExist(FixtureSaveSlot,0)) return;
 bStarted=true;
 FTSTicker::GetCoreTicker().AddTicker(TEXT("ScalebornResidentRecallPairDraft"),0.f,[P](float){return P->Tick();});
}
FAutoConsoleCommandWithWorldAndArgs ResidentRecallPairDraftCommand(
 TEXT("scaleborn.TestResidentRecallPairDraft"),TEXT("Isolated pair route draft; cold read fails closed until completed"),
 FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&VerifyResidentRecallPairDraft));
#endif


}
#endif
