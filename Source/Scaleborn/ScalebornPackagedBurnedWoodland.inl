// Scratch companion included inside FProbe. Uses the established packaged boarding/setup and Key/Finish methods.
	enum class EWoodlandPhase : uint8
	{
		MountSettle, Climb, Cruise, FinalBrake, Correct, StreamSettle, Dive, LandingSettle,
		Dismount, Walk, OpenDialogue, Remember, Recall, Generated, Remount
	};
	EWoodlandPhase WoodlandPhase = EWoodlandPhase::MountSettle;
	bool bBurnedWoodland = false;
	bool bWoodlandDeparture = false;
	bool bWoodlandEarlyBrake = false;
	bool bWoodlandPulse = false;
	bool bWoodlandRemountWalk = false;
	int32 WoodlandVisitNumber = 0;
	int32 WoodlandWaypoint = 0;
	int32 WoodlandFrames = 0;
	int32 WoodlandGravelSamples = 0;
	int32 WoodlandVentCount = 0;
	double WoodlandPhaseAt = 0.;
	double WoodlandProgressAt = 0.;
	double WoodlandWalked = 0.;
	double WoodlandNearestTree = TNumericLimits<double>::Max();
	double WoodlandNearestVent = TNumericLimits<double>::Max();
	FVector WoodlandPrevious = FVector::ZeroVector;
	FVector WoodlandFlightStart = FVector::ZeroVector;
	TArrayView<const FVector> WoodlandWaypoints;
	TWeakObjectPtr<AScalebornFabRegions> WoodlandRegions;
	TWeakObjectPtr<AScalebornPopulationCharacter> WoodlandResident, WoodlandFirstResident;
	TWeakObjectPtr<ULevel> WoodlandFirstLevel;
	FString WoodlandFirstActorPath, WoodlandFirstLevelPath;
	TWeakObjectPtr<UScalebornResidentDialogue> WoodlandPanel;
	TArray<TWeakObjectPtr<AActor>> WoodlandTrees, WoodlandVents;
	TSharedRef<FJsonObject> WoodlandReport = MakeShared<FJsonObject>();
	TArray<TSharedPtr<FJsonValue>> WoodlandFlights, WoodlandWalks, WoodlandSamples;
	FCometNpcMemoryData WoodlandFirstRecords;
	FString WoodlandPriorId;
	FScalebornAttributedRecallTurn WoodlandRecall;

	static inline const FName WoodlandRegion{TEXT("VolcanoLand")};
	static inline const FName WoodlandPopulation{TEXT("Emberforge")};
	static inline const FString WoodlandIdentity{TEXT("VolcanoLand/Emberforge")};
	static inline const FString WoodlandRemember{TEXT("Please remember my forge token is cinder-anvil-47.")};
	static inline const FString WoodlandSlot{TEXT("ScalebornShatteredOath")};

	void WoodlandAdvance(EWoodlandPhase Phase, double Now, const TCHAR* Label)
	{
		WoodlandPhase = Phase;
		WoodlandPhaseAt = Now;
		WoodlandReport->SetStringField(TEXT("stage"), Label);
		UE_LOG(LogTemp, Display, TEXT("SCALEBORN_BURNED_WOODLAND %s"), Label);
	}

	void WoodlandReleaseFlight() const
	{
		for (const FKey& Input : {EKeys::SpaceBar,EKeys::W,EKeys::Tab,EKeys::LeftShift,EKeys::LeftControl})
			Key(Input, false);
	}

	AScalebornPopulationCharacter* FindWoodlandResident(int32& Matches) const
	{
		AScalebornPopulationCharacter* Found = nullptr;
		Matches = 0;
		for (TActorIterator<AScalebornPopulationCharacter> It(World.Get()); It; ++It)
		{
			if (It->GetPopulationRegion() == WoodlandRegion && It->GetPopulationId() == WoodlandPopulation
				&& !It->IsActorBeingDestroyed())
			{
				++Matches;
				Found = *It;
			}
		}
		return Found;
	}

	bool WoodlandTrackedLevel(ULevel* Level) const
	{
		const auto* Streams = WoodlandRegions->FindTrackedRegionStreams(WoodlandRegion);
		if (!Streams || Streams->Num() != 1 || !(*Streams)[0].IsValid()) return false;
		const auto* Stream = (*Streams)[0].Get();
		return Level && Stream->GetLoadedLevel() == Level && Stream->IsLevelVisible()
			&& Stream->PackageNameToLoad == FName(TEXT("/Game/VolcanoLand/Levels/VolcanoLand"));
	}

	void WoodlandStartClimb(double Now)
	{
		WoodlandFlightStart = Dragon->GetActorLocation();
		WoodlandFlightStart.Z = 0;
		const FVector Bearing = bWoodlandDeparture ? FVector::ZeroVector : ScalebornBurnedWoodlandRouteData::CrossingBearing;
		FaceNortheastDirection(Bearing - Dragon->GetActorLocation());
		bWoodlandEarlyBrake = bWoodlandPulse = false;
		Key(EKeys::SpaceBar, true);
		WoodlandAdvance(EWoodlandPhase::Climb, Now, TEXT("climbing above the Volcanic ridge"));
	}

	void WoodlandStartWalk(double Now, bool bRemount)
	{
		using namespace ScalebornBurnedWoodlandRouteData;
		bWoodlandRemountWalk = bRemount;
		WoodlandWaypoints = bRemount ? MakeArrayView(Remount) :
			WoodlandVisitNumber == 0 ? MakeArrayView(VisitOne) : MakeArrayView(VisitTwo);
		WoodlandWaypoint = WoodlandFrames = WoodlandGravelSamples = WoodlandVentCount = 0;
		WoodlandPrevious = Rider->GetActorLocation();
		WoodlandProgressAt = Now;
		WoodlandWalked = 0.;
		WoodlandNearestTree = WoodlandNearestVent = TNumericLimits<double>::Max();
		WoodlandTrees.Reset(); WoodlandVents.Reset(); WoodlandSamples.Reset();
		for (TActorIterator<AActor> It(World.Get()); It; ++It)
			if (It->ActorHasTag(TEXT("BurnedTree"))) WoodlandTrees.Add(*It);
		for (TActorIterator<AScalebornExpeditionSite> It(World.Get()); It; ++It)
			if (It->ActorHasTag(TEXT("Vent")) || It->GetName().Contains(TEXT("Vent")))
				WoodlandVents.Add(*It);
		WoodlandVentCount = WoodlandVents.Num();
		Key(EKeys::W, true);
		WoodlandAdvance(EWoodlandPhase::Walk, Now, bRemount ? TEXT("walking back to the mounted departure") :
			TEXT("walking surveyed woodland gravel toward Branka"));
	}

	bool WoodlandWalk(double Now)
	{
		using namespace ScalebornBurnedWoodlandRouteData;
		const auto* Movement = Rider->GetCharacterMovement();
		const FHitResult& CurrentFloor = Movement->CurrentFloor.HitResult;
		if (PC->GetPawn() != Rider.Get() || !Movement->IsMovingOnGround() || !CurrentFloor.GetComponent())
			return Finish(false, TEXT("Woodland walk lost native rider support"));
		FHitResult Ground;
		if (!UScalebornGroundSurfaceLibrary::TraceCharacterGround(Rider.Get(), Ground) || !Ground.GetComponent())
			return Finish(false, TEXT("Woodland step lacked a native contact"));
		const FVector At = Rider->GetActorLocation();
		WoodlandWalked += FVector::Dist2D(At, WoodlandPrevious);
		WoodlandPrevious = At;
		++WoodlandFrames;
		const bool bGravel = Ground.GetComponent() == CurrentFloor.GetComponent()
			&& UScalebornGroundSurfaceLibrary::ClassifyGroundHit(World.Get(), Ground) == EScalebornGroundSurface::Gravel
			&& GetNameSafe(Ground.PhysMaterial.Get()) == TEXT("PM_SB_Gravel");
		if (bGravel) ++WoodlandGravelSamples;
		for (const auto& Tree : WoodlandTrees)
			if (Tree.IsValid()) WoodlandNearestTree = FMath::Min(WoodlandNearestTree, FVector::Dist2D(At, Tree->GetActorLocation()));
		for (const auto& Vent : WoodlandVents)
			if (Vent.IsValid()) WoodlandNearestVent = FMath::Min(WoodlandNearestVent, FVector::Dist2D(At, Vent->GetActorLocation()));
		auto Sample = MakeShared<FJsonObject>();
		Sample->SetNumberField(TEXT("game_seconds"), Now);
		Sample->SetArrayField(TEXT("rider_cm"), VecJson(At));
		Sample->SetStringField(TEXT("support"), GetPathNameSafe(CurrentFloor.GetComponent()));
		Sample->SetStringField(TEXT("native_material"), GetPathNameSafe(Ground.PhysMaterial.Get()));
		Sample->SetBoolField(TEXT("grounded"), true);
		Sample->SetBoolField(TEXT("actual_gravel"), bGravel);
		WoodlandSamples.Add(MakeShared<FJsonValueObject>(Sample));

		const AActor* Target = bWoodlandRemountWalk ? static_cast<AActor*>(Dragon.Get()) : WoodlandResident.Get();
		if (!Target) return Finish(false, TEXT("The next woodland interaction actor unloaded"));
		const int32 GravelIndex = bWoodlandRemountWalk ? -1 :
			WoodlandVisitNumber == 0 ? VisitOneGravelIndex : VisitTwoGravelIndex;
		while (WoodlandWaypoints.IsValidIndex(WoodlandWaypoint)
			&& FVector::Dist2D(WoodlandWaypoints[WoodlandWaypoint], At) <= (WoodlandWaypoint == GravelIndex ? 22. : 70.))
		{
			++WoodlandWaypoint;
			WoodlandProgressAt = Now;
		}
		const FString Prompt = PC->GetTraversalPrompt();
		const bool bNearEnd = !WoodlandWaypoints.IsValidIndex(WoodlandWaypoint) ||
			WoodlandWaypoint == WoodlandWaypoints.Num() - 1;
		const bool bPrompt = bNearEnd && Prompt.Contains(bWoodlandRemountWalk ? TEXT("Mount") : TEXT("Talk to Branka Cinders"));
		if (!bPrompt)
		{
			if (Now - WoodlandProgressAt > 12 || Now - WoodlandPhaseAt > 120)
				return Finish(false, TEXT("Woodland walk stalled on a surveyed waypoint"));
			const FVector Aim = WoodlandWaypoints.IsValidIndex(WoodlandWaypoint) ?
				WoodlandWaypoints[WoodlandWaypoint] : Target->GetActorLocation();
			FaceNortheastDirection(Aim - At);
			return true;
		}
		if (WoodlandWalked < 11000. || WoodlandFrames < 3 || (!bWoodlandRemountWalk &&
			(WoodlandGravelSamples < 3 || WoodlandNearestTree > 1500. || WoodlandNearestVent <= 400.)))
			return Finish(false, TEXT("Woodland walk missed required gravel, burned trees, duration or vent clearance"));
		Key(EKeys::W, false);
		FaceNortheastDirection(Target->GetActorLocation() - At);
		const auto Row = MakeShared<FJsonObject>();
		Row->SetStringField(TEXT("prompt"), Prompt);
		Row->SetNumberField(TEXT("distance_cm"), WoodlandWalked);
		Row->SetNumberField(TEXT("gravel_frames"), WoodlandGravelSamples);
		Row->SetNumberField(TEXT("burned_tree_nearest_cm"), WoodlandTrees.IsEmpty() ? -1. : WoodlandNearestTree);
		Row->SetNumberField(TEXT("loaded_vents"), WoodlandVentCount);
		Row->SetNumberField(TEXT("nearest_vent_cm"), WoodlandVents.IsEmpty() ? -1. : WoodlandNearestVent);
		Row->SetArrayField(TEXT("grounded_samples"), MoveTemp(WoodlandSamples));
		WoodlandWalks.Add(MakeShared<FJsonValueObject>(Row));
		Key(EKeys::E, true);
		WoodlandAdvance(bWoodlandRemountWalk ? EWoodlandPhase::Remount : EWoodlandPhase::OpenDialogue, Now,
			bWoodlandRemountWalk ? TEXT("ordinary E remount") : TEXT("ordinary E opens Branka dialogue"));
		return true;
	}

	bool FinishWoodlandDialogue(bool bSaveOrdinary)
	{
		auto* Panel = WoodlandPanel.Get();
		if (!Panel) return Finish(false, TEXT("Recreated Branka panel disappeared"));
		UCometforgeFunctions::CloseDialogue(Panel);
		if (Panel->IsInViewport() || PC->ShouldShowMouseCursor() || (bSaveOrdinary && !PC->ScalebornSave()))
			return Finish(false, TEXT("Recreated Branka interaction did not restore gameplay input or save the optional turn"));
		return Finish(true, TEXT("Connected Burned Woodland gravel route and exact Branka recreation recall passed"));
	}

	bool TickWoodland(double Now)
	{
		using namespace ScalebornBurnedWoodlandRouteData;
		if (!WoodlandRegions.IsValid() || !PC.IsValid() || !Dragon.IsValid() || !Rider.IsValid())
			return Finish(false, TEXT("Woodland fixture owner disappeared"));
		const double Elapsed = Now - WoodlandPhaseAt;
		const FVector At = Dragon->GetActorLocation();
		const double Speed = Dragon->GetVelocity().Size();
		const double Distance = FVector::Dist2D(At, DiveEntry);
		const auto* Flight = Dragon->GetCharacterMovement();
		const bool bVisible = WoodlandRegions->IsRegionVisible(WoodlandRegion);
		auto* Memory = UScalebornResidentMemory::Find(World.Get());
		switch (WoodlandPhase)
		{
		case EWoodlandPhase::MountSettle:
			if (Elapsed >= 2.5) WoodlandStartClimb(Now);
			return true;
		case EWoodlandPhase::Climb:
			if (!Flight->IsFlying() || At.Z < 26000.)
				return Elapsed < 60. || Finish(false, TEXT("Climb did not clear the 22,080 cm ridge"));
			Key(EKeys::SpaceBar, false); Key(EKeys::W, true); Key(EKeys::LeftShift, true);
			WoodlandAdvance(EWoodlandPhase::Cruise, Now, TEXT("crossing under ordinary mounted flight"));
			return true;
		case EWoodlandPhase::Cruise:
			if (!Flight->IsFlying() || Elapsed > 420.)
				return Finish(false, TEXT("Mounted cruise stopped before landing approach or unload"));
			if (bWoodlandDeparture)
			{
				int32 Matches = 0;
				FindWoodlandResident(Matches);
				if (!bVisible && Matches == 0 && !WoodlandFirstResident.IsValid()
					&& WoodlandRegions->GetStreamingStatus(WoodlandRegion) == TEXT("out of range"))
				{
					WoodlandReleaseFlight();
					const auto Row = MakeShared<FJsonObject>();
					Row->SetBoolField(TEXT("fully_unloaded"), true);
					Row->SetBoolField(TEXT("first_actor_invalid"), true);
					Row->SetArrayField(TEXT("departure_end_cm"), VecJson(At));
					WoodlandFlights.Add(MakeShared<FJsonValueObject>(Row));
					bWoodlandDeparture = false;
					++WoodlandVisitNumber;
					WoodlandStartClimb(Now);
				}
				else FaceNortheastDirection(-At);
				return true;
			}
			if (Distance <= 6000.)
			{
				Key(EKeys::W, false); Key(EKeys::LeftShift, false);
				if (!bWoodlandEarlyBrake) Key(EKeys::Tab, true);
				WoodlandAdvance(EWoodlandPhase::FinalBrake, Now, TEXT("settling at measured dive run-in"));
				return true;
			}
			if (!bWoodlandEarlyBrake && Distance < 32000.)
			{
				Key(EKeys::LeftShift, false); Key(EKeys::Tab, true);
				bWoodlandEarlyBrake = true;
			}
			FaceNortheastDirection((Distance > 45000. ? CrossingBearing : DiveEntry) - At);
			return true;
		case EWoodlandPhase::FinalBrake:
			if (!Flight->IsFlying() || Elapsed > 30.) return Finish(false, TEXT("Final brake did not settle in flight"));
			if (Speed < 125.) WoodlandAdvance(EWoodlandPhase::Correct, Now, TEXT("correcting the dive entry with W pulses"));
			return true;
		case EWoodlandPhase::Correct:
			if (!Flight->IsFlying() || Elapsed > 45.) return Finish(false, TEXT("Dive-entry correction stalled"));
			if (Distance <= 600.)
			{
				if (bWoodlandPulse) Key(EKeys::W, false);
				bWoodlandPulse = false;
				WoodlandAdvance(EWoodlandPhase::StreamSettle, Now, TEXT("waiting for visible VolcanoLand and low speed"));
			}
			else
			{
				const bool bPulse = (Distance > 900. && Speed < 450.) || Speed < 110.;
				if (bPulse != bWoodlandPulse) Key(EKeys::W, bPulse);
				bWoodlandPulse = bPulse;
				FaceNortheastDirection(DiveEntry - At);
			}
			return true;
		case EWoodlandPhase::StreamSettle:
			if (!Flight->IsFlying() || Elapsed > 220.) return Finish(false, TEXT("VolcanoLand did not settle before dive"));
			if (!bVisible || Speed >= 125.) return true;
			if (Distance > 1000.) return Finish(false, TEXT("Dragon drifted outside its measured dive run-in"));
			FaceNortheastDirection(Touchdown - At);
			Key(EKeys::LeftControl, true);
			WoodlandAdvance(EWoodlandPhase::Dive, Now, TEXT("native Ctrl dive toward burned woodland"));
			return true;
		case EWoodlandPhase::Dive:
			if (!Flight->IsMovingOnGround()) return Elapsed < 45. || Finish(false, TEXT("Volcano dive did not land"));
			{
				WoodlandReleaseFlight();
				FCollisionQueryParams Query(SCENE_QUERY_STAT(BurnedWoodlandTouchdown), true, Dragon.Get());
				Query.AddIgnoredActor(Rider.Get());
				Query.bReturnPhysicalMaterial = true;
				FHitResult Hit;
				const double Error = FVector::Dist2D(At, Touchdown);
				if (!bVisible || Error > 450. || !World->LineTraceSingleByObjectType(Hit,
					At + FVector(0, 0, 80), At - FVector(0, 0, 1200), FCollisionObjectQueryParams(ECC_WorldStatic), Query)
					|| !Hit.GetActor() || !Hit.GetActor()->ActorHasTag(WoodlandRegion) || Hit.ImpactNormal.Z < .69
					|| GetNameSafe(Hit.PhysMaterial.Get()) != TEXT("PM_SB_Gravel"))
					return Finish(false, TEXT("Woodland touchdown missed the native gravel contact"));
				const auto Row = MakeShared<FJsonObject>();
				Row->SetArrayField(TEXT("touchdown_cm"), VecJson(At));
				Row->SetNumberField(TEXT("touchdown_error_xy_cm"), Error);
				Row->SetNumberField(TEXT("flight_distance_cm"), FVector::Dist2D(At, WoodlandFlightStart));
				Row->SetStringField(TEXT("surface"), GetPathNameSafe(Hit.PhysMaterial.Get()));
				Row->SetStringField(TEXT("support"), GetPathNameSafe(Hit.GetComponent()));
				WoodlandFlights.Add(MakeShared<FJsonValueObject>(Row));
				WoodlandAdvance(EWoodlandPhase::LandingSettle, Now, TEXT("grounded gravel touchdown"));
			}
			return true;
		case EWoodlandPhase::LandingSettle:
			if (Elapsed < 1.) return true;
			Key(EKeys::E, true);
			WoodlandAdvance(EWoodlandPhase::Dismount, Now, TEXT("ordinary E dismount"));
			return true;
		case EWoodlandPhase::Dismount:
			{
				if (Elapsed < .1) return true;
				Key(EKeys::E, false);
				const auto* Volume = Rider->GetCharacterMovement()->GetPhysicsVolume();
				if (PC->GetPawn() != Rider.Get() || PC->GetViewTarget() != Rider.Get() || Rider->GetAttachParentActor() ||
					!Rider->GetCharacterMovement()->IsMovingOnGround() || !Volume || Volume->bWaterVolume)
					return Elapsed < 35. || Finish(false, TEXT("Grounded E dismount did not restore the rider and camera"));
				int32 Matches = 0;
				auto* Resident = FindWoodlandResident(Matches);
				if (Matches > 1) return Finish(false, TEXT("Duplicate Branka identity"));
				if (!Resident || !WoodlandTrackedLevel(Resident->GetLevel()))
					return Elapsed < 60. || Finish(false, TEXT("Branka was not in the exclusively tracked Volcano stream"));
				if (Resident->GetPopulationName() != TEXT("Branka Cinders"))
					return Finish(false, TEXT("Wrong Emberforge actor"));
				WoodlandResident = Resident;
				if (WoodlandVisitNumber == 0)
				{
					WoodlandFirstResident = Resident;
					WoodlandFirstLevel = Resident->GetLevel();
					WoodlandFirstActorPath = Resident->GetPathName();
					WoodlandFirstLevelPath = Resident->GetLevel()->GetPathName();
					WoodlandReport->SetStringField(TEXT("first_actor"), WoodlandFirstActorPath);
					WoodlandReport->SetStringField(TEXT("first_level"), WoodlandFirstLevelPath);
				}
				else
				{
					if (Resident->GetPathName() == WoodlandFirstActorPath ||
						Resident->GetLevel()->GetPathName() == WoodlandFirstLevelPath || WoodlandFirstLevel.Get() == Resident->GetLevel())
						return Finish(false, TEXT("Branka or its Volcano stream was not recreated"));
					WoodlandReport->SetStringField(TEXT("second_actor"), Resident->GetPathName());
					WoodlandReport->SetStringField(TEXT("second_level"), Resident->GetLevel()->GetPathName());
				}
				WoodlandStartWalk(Now, false);
			}
			return true;
		case EWoodlandPhase::Walk:
			return WoodlandWalk(Now);
		case EWoodlandPhase::OpenDialogue:
			{
				if (Elapsed < .1) return true;
				Key(EKeys::E, false);
				TArray<UUserWidget*> Panels;
				UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World.Get(), Panels, UScalebornResidentDialogue::StaticClass(), true);
				auto* Dialogue = Panels.Num() == 1 ? Cast<UScalebornResidentDialogue>(Panels[0]) : nullptr;
				if (!Dialogue || !Memory || !Memory->CanConverse())
					return Elapsed < 90. || Finish(false, TEXT("Branka panel or packaged local model unavailable"));
				if (Dialogue->NpcId != WoodlandIdentity) return Finish(false, TEXT("Branka panel had incorrect memory ownership"));
				WoodlandPanel = Dialogue;
				if (WoodlandVisitNumber == 0)
				{
					Dialogue->SubmitResidentLine(WoodlandRemember);
					if (!Memory->IsReplyPending()) return Finish(false, TEXT("Remember statement did not enter native dialogue"));
					WoodlandAdvance(EWoodlandPhase::Remember, Now, TEXT("waiting for the remembered statement and acknowledgement"));
					return true;
				}
				const auto Snapshot = Memory->CaptureCheckpoint();
				const auto* Returned = Snapshot.Npcs.Find(WoodlandIdentity);
				if (!Returned || !FCometNpcMemoryData::StaticStruct()->CompareScriptStruct(Returned, &WoodlandFirstRecords, 0)
					|| !WoodlandRecall.Begin(*Dialogue, *Memory, *PC, WoodlandIdentity, WoodlandPriorId, WoodlandRemember, false))
					return Finish(false, TEXT("Recreated Branka did not carry the exact original checkpoint records"));
				WoodlandAdvance(EWoodlandPhase::Recall, Now, TEXT("checking exact attributed recall on recreated Branka"));
			}
			return true;
		case EWoodlandPhase::Remember:
			{
				if (!Memory || !WoodlandPanel.IsValid()) return Finish(false, TEXT("Branka dialogue owner disappeared"));
				if (Memory->IsReplyPending()) return Elapsed < 120. || Finish(false, TEXT("Branka acknowledgement timed out"));
				const auto Checkpoint = Memory->CaptureCheckpoint();
				const auto* Records = Checkpoint.Npcs.Find(WoodlandIdentity);
				const FString Spoken = TEXT("Scarlett: ") + WoodlandRemember;
				const FString Heard = WoodlandIdentity + TEXT(": I'll remember what you said.");
				const auto* PlayerRecord = Records ? Records->Records.FindByPredicate([&](const auto& Record)
					{ return Record.Content == Spoken && Record.Tags.Contains(TEXT("role:player")) && !Record.Id.IsEmpty(); }) : nullptr;
				const auto* NpcRecord = Records ? Records->Records.FindByPredicate([&](const auto& Record)
					{ return Record.Content == Heard && Record.Tags.Contains(TEXT("role:npc")) && !Record.Id.IsEmpty(); }) : nullptr;
				if (!Records || Records->Records.Num() != 2 || !PlayerRecord || !NpcRecord || PlayerRecord->Id == NpcRecord->Id)
					return Finish(false, TEXT("Expected exactly two native remembered statement records"));
				WoodlandPriorId = PlayerRecord->Id;
				WoodlandFirstRecords = *Records;
				WoodlandReport->SetStringField(TEXT("saved_player_record_id"), PlayerRecord->Id);
				WoodlandReport->SetStringField(TEXT("saved_resident_record_id"), NpcRecord->Id);
				UCometforgeFunctions::CloseDialogue(WoodlandPanel.Get());
				if (WoodlandPanel->IsInViewport() || PC->ShouldShowMouseCursor() || !PC->ScalebornSave())
					return Finish(false, TEXT("Could not return input or persist the completed Branka exchange"));
				const auto* Save = Cast<UScalebornOathProgress>(UGameplayStatics::LoadGameFromSlot(WoodlandSlot, 0));
				const auto* SavedRecords = Save ? Save->ResidentMemory.Npcs.Find(WoodlandIdentity) : nullptr;
				if (!SavedRecords || !FCometNpcMemoryData::StaticStruct()->CompareScriptStruct(SavedRecords, &WoodlandFirstRecords, 0))
					return Finish(false, TEXT("Isolated primary did not persist both exact Branka records"));
				WoodlandStartWalk(Now, true);
			}
			return true;
		case EWoodlandPhase::Recall:
			{
				TSharedPtr<FJsonObject> Evidence;
				const auto Outcome = WoodlandRecall.Poll(Evidence);
				if (Outcome == FScalebornAttributedRecallTurn::EResult::Pending) return true;
				if (Outcome != FScalebornAttributedRecallTurn::EResult::Passed || !Evidence.IsValid())
					return Finish(false, *WoodlandRecall.Failure);
				WoodlandReport->SetObjectField(TEXT("exact_recall"), Evidence);
				auto* Panel = WoodlandPanel.Get();
				if (FParse::Param(FCommandLine::Get(), TEXT("ScalebornWoodlandGenerate")))
				{
					if (!Panel || !Memory ||
						!WoodlandRecall.Begin(*Panel, *Memory, *PC, WoodlandIdentity, WoodlandPriorId, WoodlandRemember, true))
						return Finish(false, TEXT("Could not begin ordinary generated Branka conversation"));
					WoodlandAdvance(EWoodlandPhase::Generated, Now, TEXT("checking ordinary generated conversation after exact recall"));
					return true;
				}
				return FinishWoodlandDialogue(false);
			}
		case EWoodlandPhase::Generated:
			{
				TSharedPtr<FJsonObject> Evidence;
				const auto Outcome = WoodlandRecall.Poll(Evidence);
				if (Outcome == FScalebornAttributedRecallTurn::EResult::Pending) return true;
				if (Outcome != FScalebornAttributedRecallTurn::EResult::Passed || !Evidence.IsValid())
					return Finish(false, *WoodlandRecall.Failure);
				WoodlandReport->SetObjectField(TEXT("ordinary_generated"), Evidence);
				return FinishWoodlandDialogue(true);
			}
		case EWoodlandPhase::Remount:
			if (Elapsed < .1) return true;
			Key(EKeys::E, false);
			if (!PC->IsControllingDragon() || PC->GetViewTarget() != Dragon.Get() || Rider->GetAttachParentActor() != Dragon.Get())
				return Elapsed < 25. || Finish(false, TEXT("Ordinary E did not remount the same dragon"));
			bWoodlandDeparture = true;
			WoodlandStartClimb(Now);
			return true;
		}
		return Finish(false, TEXT("Unknown Burned Woodland fixture stage"));
	}
