#include "ScalebornHomestead.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "InputCoreTypes.h"
#include "ScalebornExpedition.h"
#include "ScalebornFabGameplay.h"
#include "ScalebornHyperSite.h"
#include "ScalebornInventory.h"
#include "ScalebornOathShard.h"
#include "ScalebornPlayerController.h"
#include "ScalebornRiderActionComponent.h"
#include "TimerManager.h"

namespace
{
	const FName Garden(TEXT("GardenBed"));
	const FName VendorGarden(TEXT("Farm_Plot_Small"));
	const FName Irrigated(TEXT("IrrigatedBed"));
	const FName Barrel(TEXT("RainBarrel"));
	const FName HomeStorageChest(TEXT("StorageChest"));
	const FName Rack(TEXT("DryingRack"));
	const FName Smoker(TEXT("FishSmoker"));
	const FName Timber(TEXT("Timber"));
	const FName HempFiber(TEXT("HempFiber"));
	constexpr double WateringRange = 630.0;
	constexpr int32 StorageLimit = 80;
	constexpr int32 CropTime = 26;
	constexpr int32 IrrigatedCropTime = 17;

	const ScalebornHomestead::FSupply HomeSupplies[] = {
		{TEXT("Timber"), TEXT("Timber"), .75f},
		{TEXT("Berries"), TEXT("Berries"), .12f},
		{TEXT("FreshFish"), TEXT("Fresh fish"), .38f},
		{TEXT("HempFiber"), TEXT("Hemp fiber"), .18f},
		{TEXT("CannabisFlower"), TEXT("Cannabis flower"), .10f},
		{TEXT("TrailRation"), TEXT("Berry trail ration"), .22f, 45.f},
		{TEXT("DriedFish"), TEXT("Dried fish"), .22f, 30.f},
		{TEXT("SmokedFish"), TEXT("Smoked fish"), .25f, 70.f},
		{TEXT("CuredCannabis"), TEXT("Cured cannabis"), .10f, 0.f, true},
	};
	struct FHomePlan
	{
		FName Id;
		const TCHAR* Label;
		int32 Cost = 0;
		FName Quest;
		bool bVendor = false;
	};
	const FHomePlan Carpentry[] = {
		{VendorGarden, TEXT("growing plot"), 0, NAME_None, true},
		{TEXT("Home_Foundation"), TEXT("timber foundation"), 0, NAME_None, true},
		{TEXT("Home_Railing"), TEXT("timber railing"), 0, NAME_None, true},
	};
	const FHomePlan Workshop[] = {
		{Garden, TEXT("garden bed"), 1}, {Barrel, TEXT("rain barrel"), 2},
		{HomeStorageChest, TEXT("storage chest"), 2}, {Rack, TEXT("drying rack"), 2},
		{Irrigated, TEXT("irrigated bed"), 2, TEXT("SealedCistern")}, {Smoker, TEXT("fish smoker"), 3, TEXT("TideCave")},
	};
	struct FHomeCrop
	{
		FName Id;
		const TCHAR* Label;
		FName Harvest;
		bool bVendor;
	};
	const FHomeCrop HomeCrops[] = {
		{TEXT("Strawberry"), TEXT("strawberry"), TEXT("Berries"), true},
		{TEXT("Blackberry"), TEXT("blackberry"), TEXT("Berries"), true},
		{TEXT("Hemp"), TEXT("hemp"), HempFiber, false},
		{TEXT("Cannabis"), TEXT("cannabis"), TEXT("CannabisFlower"), false},
	};
	struct FRecipe { FName From; FName To; int32 Cost; int32 Seconds; const TCHAR* Action; };
	const FRecipe RackRecipes[] = {
		{TEXT("Berries"), TEXT("TrailRation"), 2, 14, TEXT("Dry berry trail ration (2 berries)")},
		{TEXT("FreshFish"), TEXT("DriedFish"), 1, 14, TEXT("Dry fish (1 fresh fish)")},
		{TEXT("CannabisFlower"), TEXT("CuredCannabis"), 1, 18, TEXT("Cure cannabis (1 flower)")},
	};
	const FRecipe SmokerRecipe{TEXT("FreshFish"), TEXT("SmokedFish"), 1, 20, TEXT("Smoke fish (1 fresh fish)")};

	int64 HomeNow() { return FDateTime::UtcNow().ToUnixTimestamp(); }
	const FHomeCrop* FindHomeCrop(FName Id)
	{
		return MakeArrayView(HomeCrops).FindByPredicate([Id](const FHomeCrop& Crop) { return Id == Crop.Id; });
	}
	const FHomePlan* FindHomePlan(FName Id)
	{
		const auto Match = [Id](const FHomePlan& Plan) { return Id == Plan.Id; };
		if (const auto* Plan = MakeArrayView(Workshop).FindByPredicate(Match)) return Plan;
		return MakeArrayView(Carpentry).FindByPredicate(Match);
	}
	bool KnowsHomePlan(const FHomePlan& Plan, const AScalebornPlayerController* Player)
	{
		return Plan.Quest.IsNone() || (Player && (Player->GetExpeditionSteps(Plan.Quest) & ScalebornExpedition::CompletionFlag));
	}
	const FHomePlan& SelectedHomePlan(bool bWorkshop, int32 Index, const AScalebornPlayerController* Player)
	{
		if (!bWorkshop) return Carpentry[FMath::Clamp(Index, 0, UE_ARRAY_COUNT(Carpentry) - 1)];
		const auto& Plan = Workshop[FMath::Clamp(Index, 0, UE_ARRAY_COUNT(Workshop) - 1)];
		return KnowsHomePlan(Plan, Player) ? Plan : Workshop[0];
	}
	const FRecipe& HomeRecipe(FName Piece, int32 Index)
	{
		return Piece == Smoker ? SmokerRecipe : RackRecipes[FMath::Clamp(Index, 0, UE_ARRAY_COUNT(RackRecipes) - 1)];
	}

	template<class T> T* HomeAsset(const TCHAR* Path)
	{
		const FString Package(Path);
		return LoadObject<T>(nullptr, *(Package + TEXT(".") + FPaths::GetBaseFilename(Package)), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	UStaticMeshComponent* HomeMesh(AActor& Owner, const TCHAR* Path, FVector Local, double Width, bool bBlocks = false, double Yaw = 0)
	{
		auto* Mesh = HomeAsset<UStaticMesh>(Path);
		if (!Mesh || !Owner.GetRootComponent()) return nullptr;
		const FBox Bounds = Mesh->GetBoundingBox();
		const FVector Size = Bounds.GetSize();
		const double Scale = Width / FMath::Max(1.0, FMath::Max(Size.X, Size.Y));
		const FRotator Facing(0, Yaw, 0);
		const FVector Base(Bounds.GetCenter().X, Bounds.GetCenter().Y, Bounds.Min.Z);
		auto* Component = NewObject<UStaticMeshComponent>(&Owner);
		Component->SetStaticMesh(Mesh);
		Component->SetMobility(EComponentMobility::Movable);
		Component->SetCollisionProfileName(bBlocks ? TEXT("BlockAll") : TEXT("NoCollision"));
		Component->SetGenerateOverlapEvents(false);
		Component->SetupAttachment(Owner.GetRootComponent());
		Component->SetRelativeTransform(FTransform(Facing, Local - Facing.RotateVector(Base * Scale), FVector(Scale)));
		Owner.AddInstanceComponent(Component);
		Component->RegisterComponent();
		return Component;
	}

	AActor* HomeVisual(AActor& Site, const FTransform& Pose)
	{
		FActorSpawnParameters Spawn;
		Spawn.OverrideLevel = Site.GetLevel();
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		auto* Visual = Site.GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), Pose, Spawn);
		if (!Visual) return nullptr;
		auto* Root = NewObject<USceneComponent>(Visual, TEXT("HomeVisual"));
		Visual->SetRootComponent(Root);
		Visual->AddInstanceComponent(Root);
		Root->RegisterComponent();
		Visual->SetActorTransform(Pose);
		return Visual;
	}

}

TConstArrayView<ScalebornHomestead::FSupply> ScalebornHomestead::Supplies()
{
	return MakeArrayView(HomeSupplies);
}

const ScalebornHomestead::FSupply* ScalebornHomestead::FindSupply(FName Item)
{
	return Supplies().FindByPredicate([Item](const FSupply& Supply) { return Supply.Id == Item; });
}

void AScalebornHyperSite::PrepareHomestead(ULevel& Level, ACharacter& Rider, const FTransform& HomePlacement)
{
	auto* Player = Cast<AScalebornPlayerController>(Rider.GetController());
	if (!Player) return;
	TArray<AScalebornHyperSite*> Bays;
	for (AActor* Actor : Level.Actors)
	{
		auto* Site = Cast<AScalebornHyperSite>(Actor);
		if (!IsValid(Site)) continue;
		if (Site->ActorHasTag(TEXT("ScalebornHomeHyperBuildSite"))) Bays.Add(Site);
		if (Site->ActorHasTag(TEXT("ScalebornHomeHyperFarmSite")))
		{
			Site->HomeId = FName(*(FString(TEXT("Porch_")) + Site->Crop.ToString()));
			Site->ApplyHomeState(*Player, Rider);
		}
	}
	Bays.Sort([&](const AScalebornHyperSite& A, const AScalebornHyperSite& B)
	{
		return HomePlacement.InverseTransformPosition(A.GetActorLocation()).Y < HomePlacement.InverseTransformPosition(B.GetActorLocation()).Y;
	});
	for (int32 Index = 0; Index < Bays.Num(); ++Index)
	{
		Bays[Index]->HomeId = FName(*FString::Printf(TEXT("CarpentryBay%d"), Index + 1));
		Bays[Index]->ApplyHomeState(*Player, Rider);
	}

	const auto Place = [&](FName Id, FVector Local, EScalebornHyperSiteType Type)
	{
		const FVector At = HomePlacement.TransformPosition(Local);
		FHitResult Ground;
		if (!Rider.GetWorld()->LineTraceSingleByObjectType(Ground, At + FVector(0,0,135), At - FVector(0,0,130),
			FCollisionObjectQueryParams(ECC_WorldStatic)) || Ground.ImpactNormal.Z < .72f || FMath::Abs(Ground.ImpactPoint.Z - At.Z) > 65) return false;
		FActorSpawnParameters Spawn;
		Spawn.OverrideLevel = &Level;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (auto* Site = Rider.GetWorld()->SpawnActor<AScalebornHyperSite>(Ground.ImpactPoint + FVector(0,0,3), HomePlacement.Rotator(), Spawn))
		{
			Site->HomeId = Id;
			Site->SiteKind = Type;
			Site->bWorkshop = Type == EScalebornHyperSiteType::Building;
			Site->Tags = {Site->bWorkshop ? FName(TEXT("ScalebornHomesteadBay")) : FName(TEXT("ScalebornHomesteadWoodpile")), Id};
			if (Site->bWorkshop)
			{
				for (double Side : {-1., 1.}) HomeMesh(*Site, TEXT("/Game/Hyper/ResourcePack/Raw_Resources/Plank/SM_Wooden_Plank"), {0,Side * 72,0}, 125);
			}
			else
			{
				HomeMesh(*Site, TEXT("/Game/Viking_Village/Meshes/Props/WoodLogs/sm_WoodLog_01a"), FVector::ZeroVector, 124, true);
				HomeMesh(*Site, TEXT("/Game/Viking_Village/Meshes/Props/WoodLogs/sm_WoodLog_01b"), {4,24,12}, 109, false, 13);
				HomeMesh(*Site, TEXT("/Game/Viking_Village/Meshes/Props/WoodLogs/sm_WoodLog_01c"), {-8,-24,10}, 112, false, -14);
			}
			Site->ApplyHomeState(*Player, Rider);
			return true;
		}
		return false;
	};
	const FVector WorkBays[] = {{505,410,-230},{786,410,-230},{1060,410,-230},{505,689,-230},{786,689,-230},{1060,689,-230}};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(WorkBays); ++Index)
	{
		const FName Id(*FString::Printf(TEXT("WorkshopBay%d"), Index + 1));
		if (!Place(Id, WorkBays[Index], EScalebornHyperSiteType::Building))
			UE_LOG(LogTemp, Warning, TEXT("Missing working floor for homestead site %s"), *Id.ToString());
	}
	for (const FVector& Point : {FVector(345, 610, -230), FVector(1070, 88, -230), FVector(845, -412, -230)})
		if (Place(TEXT("Woodpile"), Point, EScalebornHyperSiteType::Woodpile)) return;
	UE_LOG(LogTemp, Warning, TEXT("Missing working floor for the homestead woodpile"));
}

void AScalebornHyperSite::RestoreHomestead(AScalebornPlayerController& Player)
{
	auto* Rider = Cast<ACharacter>(Player.GetPawn());
	if (!Rider || Player.IsControllingDragon()) return;
	for (TActorIterator<AScalebornHyperSite> Site(Player.GetWorld()); Site; ++Site)
		if (!Site->HomeId.IsNone()) Site->ApplyHomeState(Player, *Rider);
}

bool AScalebornHyperSite::IsHomeBed() const
{
	return SiteKind == EScalebornHyperSiteType::Farming || HomeState.Piece == Garden || HomeState.Piece == VendorGarden || HomeState.Piece == Irrigated;
}

bool AScalebornHyperSite::IsHomeStorage() const
{
	return HomeState.Piece == HomeStorageChest && VendorActor.IsValid();
}

FString AScalebornHyperSite::GetHomesteadPrompt() const
{
	const auto* Player = Cast<AScalebornPlayerController>(GetWorld()->GetFirstPlayerController());
	if (SiteKind == EScalebornHyperSiteType::Woodpile)
		return HomeState.BatchReadyAt > HomeNow() ? TEXT("The woodpile is being replenished") : TEXT("E / Y Gather timber");
	if (SiteKind == EScalebornHyperSiteType::Building && HomeState.Piece.IsNone())
	{
		const auto& Plan = SelectedHomePlan(bWorkshop, PieceIndex, Player);
		FString Prompt = FString::Printf(TEXT("E / Y Build %s"), Plan.Label);
		const bool bFiber = (Plan.Id == Rack || Plan.Id == Smoker) && Player && Player->GetHomeSupplyCount(HempFiber) > 0;
		if (Plan.Cost > 0) Prompt += FString::Printf(TEXT(" (%d timber%s)"), Plan.Cost - int32(bFiber), bFiber ? TEXT(" + hemp fiber") : TEXT(""));
		return Prompt + TEXT("   Shift+E / D-pad Right Select piece");
	}
	const TCHAR* Dismantle = TEXT("   Ctrl+E / D-pad Left Dismantle");
	if (IsHomeBed())
	{
		if (HomeState.Crop.IsNone())
		{
			const FName Seed = SiteKind == EScalebornHyperSiteType::Farming ? Crop : HomeCrops[CropIndex].Id;
			const auto* Selected = FindHomeCrop(Seed);
			return FString::Printf(TEXT("E / Y Plant %s%s"), Selected ? Selected->Label : TEXT("crop"),
				SiteKind == EScalebornHyperSiteType::Farming ? TEXT("") : TEXT("   Shift+E / D-pad Right Select crop"));
		}
		if (HomeState.CropReadyAt <= 0) return TEXT("E / Y Water crop");
		if (HomeState.CropReadyAt > HomeNow()) return TEXT("Crop is growing");
		const auto* Planted = FindHomeCrop(HomeState.Crop);
		return Planted && IsBuildingSite() ? FString::Printf(TEXT("E / Y Harvest crop (%s)"), Planted->Label) : TEXT("E / Y Harvest crop");
	}
	if (HomeState.Piece == Barrel) return FString(TEXT("E / Y Water nearby beds")) + Dismantle;
	if (HomeState.Piece == HomeStorageChest) return FString(TEXT("E / Y Open storage chest")) + Dismantle;
	if (HomeState.Piece == Rack || HomeState.Piece == Smoker)
	{
		if (!HomeState.Batch.IsNone()) return HomeState.BatchReadyAt <= HomeNow() ? TEXT("E / Y Collect provisions") : TEXT("Preparing provisions");
		return FString(TEXT("E / Y ")) + HomeRecipe(HomeState.Piece, RecipeIndex).Action
			+ (HomeState.Piece == Rack ? TEXT("   Shift+E / D-pad Right Select recipe") : TEXT("")) + Dismantle;
	}
	return FString(TEXT("E / Y Rotate")) + Dismantle;
}

bool AScalebornHyperSite::UseHomeShortcut(AScalebornPlayerController& Player, bool bDismantle)
{
	if (!bDismantle)
	{
		if (HomeState.Piece.IsNone())
		{
			const auto Plans = bWorkshop ? MakeArrayView(Workshop) : MakeArrayView(Carpentry);
			do { PieceIndex = (PieceIndex + 1) % Plans.Num(); } while (!KnowsHomePlan(Plans[PieceIndex], &Player));
			return true;
		}
		if (IsHomeBed() && HomeState.Crop.IsNone())
		{
			CropIndex = (CropIndex + 1) % UE_ARRAY_COUNT(HomeCrops);
			return true;
		}
		if (HomeState.Piece == Rack && HomeState.Batch.IsNone())
		{
			RecipeIndex = (RecipeIndex + 1) % UE_ARRAY_COUNT(RackRecipes);
			return true;
		}
		return false;
	}
	if (HomeState.Piece.IsNone()) return false;
	if (!HomeState.Crop.IsNone() || !HomeState.Batch.IsNone() || !HomeState.Stored.IsEmpty())
	{
		Player.ClientMessage(TEXT("Empty the station before dismantling it."));
		return true;
	}
	if (auto* Build = VendorActor.Get()) DestroyHomeBuild(*Build);
	VendorActor.Reset();
	HomeState = {};
	PersistHomeState(Player);
	return true;
}

bool AScalebornHyperSite::UseHomestead(ACharacter& Rider, AScalebornPlayerController& Player)
{
	auto* Inventory = Rider.FindComponentByClass<UScalebornInventoryComponent>();
	if (!Inventory) return false;
	if (SiteKind == EScalebornHyperSiteType::Woodpile)
	{
		if (HomeState.BatchReadyAt > HomeNow()) return true;
		if (const int32 Gathered = Inventory->AddHomeSupply(Timber, 6); Gathered > 0)
		{
			HomeState.BatchReadyAt = HomeNow() + 48;
			PersistHomeState(Player);
			Player.ClientMessage(FString::Printf(TEXT("Gathered %d timber."), Gathered));
		}
		else Player.ClientMessage(TEXT("Your pack is full."));
		return true;
	}
	if (IsBuildingSite())
	{
		if (Player.IsInputKeyDown(EKeys::LeftControl) || Player.IsInputKeyDown(EKeys::RightControl))
		{
			UseHomeShortcut(Player, true);
			return true;
		}
		if (Player.IsInputKeyDown(EKeys::LeftShift) || Player.IsInputKeyDown(EKeys::RightShift))
		{
			UseHomeShortcut(Player, false);
			return true;
		}
	}
	if (IsHomeBed()) return UseHomeCrop(Rider, Player);
	if (HomeState.Piece == Barrel)
	{
		const int32 Watered = WaterNearbyHomeCrops(Player);
		Player.ClientMessage(Watered > 0 ? FString::Printf(TEXT("Watered %d nearby beds."), Watered) : TEXT("No nearby beds need water."));
		return true;
	}
	if (HomeState.Piece == HomeStorageChest) return Player.OpenHomeStorage(*this);
	if (HomeState.Piece == Rack || HomeState.Piece == Smoker) return UseHomeProcessor(Rider, Player);
	if (auto* Build = VendorActor.Get())
	{
		if (RotateHomeBuild(*Build))
		{
			HomeState.QuarterTurns = (HomeState.QuarterTurns + 1) % 4;
			PersistHomeState(Player);
		}
		return true;
	}
	const auto& Plan = SelectedHomePlan(bWorkshop, PieceIndex, &Player);
	const bool bFiber = (Plan.Id == Rack || Plan.Id == Smoker) && Inventory->CountHomeSupply(HempFiber) > 0;
	const int32 Cost = Plan.Cost - int32(bFiber);
	if (Inventory->CountHomeSupply(Timber) < Cost)
	{
		Player.ClientMessage(FString::Printf(TEXT("You need %d timber. Gather it at the woodpile."), Cost));
		return true;
	}
	if (auto* Build = SpawnHomePiece(Rider, Plan.Id, 0))
	{
		if (Cost > 0 && !Inventory->SpendHomeSupply(Timber, Cost)) { Build->Destroy(); return false; }
		if (bFiber && !Inventory->SpendHomeSupply(HempFiber, 1))
		{
			Inventory->AddHomeSupply(Timber, Cost);
			Build->Destroy();
			return false;
		}
		VendorActor = Build;
		HomeState.Piece = Plan.Id;
		PersistHomeState(Player);
		if (Plan.Id == Barrel) WaterNearbyHomeCrops(Player);
		if (bFiber) Player.ClientMessage(TEXT("Used hemp fiber in place of one timber."));
		return true;
	}
	Player.ClientMessage(TEXT("This piece could not be placed."));
	return true;
}

bool AScalebornHyperSite::UseHomeCrop(ACharacter& Rider, AScalebornPlayerController& Player)
{
	if (HomeState.Crop.IsNone())
	{
		HomeState.Crop = SiteKind == EScalebornHyperSiteType::Farming ? Crop : HomeCrops[CropIndex].Id;
		HomeState.HarvestRemaining = 2;
		SpawnHomeCrop(Rider, Player);
		if (!CropActor.IsValid())
		{
			HomeState.Crop = NAME_None;
			HomeState.HarvestRemaining = 0;
			Player.ClientMessage(TEXT("The plant asset is unavailable."));
			return true;
		}
		if (HomeState.Piece == Irrigated || HasNearbyBarrel()) WaterHomeCrop(Player);
		else PersistHomeState(Player);
		if (auto* Actions = Rider.FindComponentByClass<UScalebornRiderActionComponent>())
			Actions->PlayCropAnimation(TEXT("Mixamo/Field_Work/Plant_Tree"),
				TEXT("Mixamo/Farming/Dig_And_Plant_Seeds"), CropActor->GetActorLocation(), 2.8f);
		return true;
	}
	if (HomeState.CropReadyAt <= 0)
	{
		if (!WaterHomeCrop(Player)) return false;
		if (auto* Actions = Rider.FindComponentByClass<UScalebornRiderActionComponent>())
			Actions->PlayCropAnimation(TEXT("Mixamo/Farming/Watering"), NAME_None,
				CropActor.IsValid() ? CropActor->GetActorLocation() : GetActorLocation(), 2.1f);
		return true;
	}
	if (HomeState.CropReadyAt > HomeNow()) return true;
	const auto* Planted = FindHomeCrop(HomeState.Crop);
	auto* Inventory = Rider.FindComponentByClass<UScalebornInventoryComponent>();
	if (!Planted || !Inventory) return false;
	const int32 Collected = Inventory->AddHomeSupply(Planted->Harvest, HomeState.HarvestRemaining);
	if (Collected == 0) { Player.ClientMessage(TEXT("Your pack is full.")); return true; }
	if (auto* Actions = Rider.FindComponentByClass<UScalebornRiderActionComponent>())
	{
		const bool bPull = HomeState.Crop == TEXT("Hemp") || HomeState.Crop == TEXT("Cannabis");
		Actions->PlayCropAnimation(bPull ? TEXT("Mixamo/Field_Work/Pull_Plant") : TEXT("Mixamo/Field_Work/Pick_Fruit"),
			TEXT("Mixamo/Farming/Pull_Plant"), CropActor.IsValid() ? CropActor->GetActorLocation() : GetActorLocation(), 1.85f);
	}
	HomeState.HarvestRemaining -= Collected;
	if (HomeState.HarvestRemaining <= 0)
	{
		if (auto* Plant = CropActor.Get()) Plant->Destroy();
		CropActor.Reset();
		GetWorldTimerManager().ClearTimer(HomeCropVisualTimer);
		HomeState.Crop = NAME_None;
		HomeState.CropReadyAt = 0;
	}
	PersistHomeState(Player);
	Player.ClientMessage(FString::Printf(TEXT("Added %d %s to your pack."), Collected, ScalebornHomestead::FindSupply(Planted->Harvest)->Name));
	return true;
}

bool AScalebornHyperSite::WaterHomeCrop(AScalebornPlayerController& Player)
{
	if (HomeState.Crop.IsNone() || HomeState.CropReadyAt > 0) return false;
	HomeState.CropReadyAt = HomeNow() + (HomeState.Piece == Irrigated ? IrrigatedCropTime : CropTime);
	if (auto* Plant = CropActor.Get(); Plant && !Plant->ActorHasTag(TEXT("ScalebornHomeCannabisCrop"))) WaterVendorCrop(*Plant, Player);
	PersistHomeState(Player);
	return true;
}

bool AScalebornHyperSite::HasNearbyBarrel() const
{
	for (TActorIterator<AScalebornHyperSite> Site(GetWorld()); Site; ++Site)
		if (Site->GetLevel() == GetLevel() && Site->HomeState.Piece == Barrel && Site->VendorActor.IsValid()
			&& FVector::DistSquared2D(Site->GetActorLocation(), GetActorLocation()) <= FMath::Square(WateringRange)) return true;
	return false;
}

int32 AScalebornHyperSite::WaterNearbyHomeCrops(AScalebornPlayerController& Player)
{
	int32 Watered = 0;
	for (TActorIterator<AScalebornHyperSite> Site(GetWorld()); Site; ++Site)
		if (Site->GetLevel() == GetLevel() && Site->IsHomeBed()
			&& FVector::DistSquared2D(Site->GetActorLocation(), GetActorLocation()) <= FMath::Square(WateringRange)
			&& Site->WaterHomeCrop(Player)) ++Watered;
	return Watered;
}

bool AScalebornHyperSite::UseHomeProcessor(ACharacter& Rider, AScalebornPlayerController& Player)
{
	auto* Inventory = Rider.FindComponentByClass<UScalebornInventoryComponent>();
	if (!Inventory) return false;
	if (!HomeState.Batch.IsNone())
	{
		if (HomeState.BatchReadyAt > HomeNow()) return true;
		if (Inventory->AddHomeSupply(HomeState.Batch, 1) != 1) { Player.ClientMessage(TEXT("Your pack is full.")); return true; }
		Player.ClientMessage(FString::Printf(TEXT("Packed %s."), ScalebornHomestead::FindSupply(HomeState.Batch)->Name));
		HomeState.Batch = NAME_None;
		HomeState.BatchReadyAt = 0;
	}
	else
	{
		const auto& Recipe = HomeRecipe(HomeState.Piece, RecipeIndex);
		if (!Inventory->SpendHomeSupply(Recipe.From, Recipe.Cost))
		{
			Player.ClientMessage(FString::Printf(TEXT("This recipe needs %d %s."), Recipe.Cost, ScalebornHomestead::FindSupply(Recipe.From)->Name));
			return true;
		}
		HomeState.Batch = Recipe.To;
		HomeState.BatchReadyAt = HomeNow() + Recipe.Seconds;
	}
	PersistHomeState(Player);
	return true;
}

bool AScalebornHyperSite::MoveHomeSupply(AScalebornPlayerController& Player, FName Item, bool bDeposit)
{
	auto* Rider = Cast<ACharacter>(Player.GetPawn());
	auto* Inventory = Rider ? Rider->FindComponentByClass<UScalebornInventoryComponent>() : nullptr;
	if (!Inventory || !IsHomeStorage() || FindNearby(*Rider) != this || !ScalebornHomestead::FindSupply(Item)) return false;
	if (bDeposit)
	{
		int32 Total = 0;
		for (const auto& Entry : HomeState.Stored) Total += Entry.Value;
		if (Total >= StorageLimit || !Inventory->SpendHomeSupply(Item, 1)) return false;
		++HomeState.Stored.FindOrAdd(Item);
	}
	else
	{
		int32* Count = HomeState.Stored.Find(Item);
		if (!Count || *Count <= 0 || Inventory->AddHomeSupply(Item, 1) != 1) return false;
		if (--*Count == 0) HomeState.Stored.Remove(Item);
	}
	PersistHomeState(Player);
	return true;
}

void AScalebornHyperSite::PersistHomeState(AScalebornPlayerController& Player)
{
	Player.SetHomeSiteState(HomeId, HomeState);
}

void AScalebornHyperSite::ApplyHomeState(AScalebornPlayerController& Player, ACharacter& Rider)
{
	GetWorldTimerManager().ClearTimer(HomeCropVisualTimer);
	if (auto* Build = VendorActor.Get()) DestroyHomeBuild(*Build);
	if (auto* Plant = CropActor.Get()) Plant->Destroy();
	VendorActor.Reset();
	CropActor.Reset();
	HomeState = Player.GetHomeSiteState(HomeId);
	if (!HomeState.Piece.IsNone() && IsBuildingSite()) VendorActor = SpawnHomePiece(Rider, HomeState.Piece, HomeState.QuarterTurns);
	if (!HomeState.Crop.IsNone() && IsHomeBed()) SpawnHomeCrop(Rider, Player);
}

AActor* AScalebornHyperSite::SpawnHomePiece(ACharacter& Rider, FName Piece, int32 Turns)
{
	const auto* Plan = FindHomePlan(Piece);
	if (!Plan) return nullptr;
	const FRotator Facing = GetActorRotation() + FRotator(0, (Turns % 4) * 90, 0);
	const FTransform Transform(Facing, GetActorTransform().TransformPosition(PlacementOffset));
	if (Plan->bVendor) return SpawnVendorBuild(Rider, Piece, Transform);
	auto* Visual = HomeVisual(*this, Transform);
	if (!Visual) return nullptr;
	Visual->Tags = {TEXT("ScalebornHomesteadPiece"), Piece, HomeId};
	UStaticMeshComponent* Primary = nullptr;
	if (Piece == Garden || Piece == Irrigated)
	{
		Primary = HomeMesh(*Visual, TEXT("/Game/Hyper/ResourcePack/Structures/Growing_Plot/SM_Growing_Plot_Small"), FVector::ZeroVector, 154, true);
		if (Piece == Irrigated) HomeMesh(*Visual, TEXT("/Game/Viking_Village/Meshes/Props/WoodBarrel_01a/SM_WoodBarrel_01a"), {66,34,0}, 46);
	}
	else if (Piece == HomeStorageChest) Primary = HomeMesh(*Visual, TEXT("/Game/Viking_Village/Meshes/Props/WoodChest/SM_WoodChest_01a"), FVector::ZeroVector, 115, true);
	else if (Piece == Barrel) Primary = HomeMesh(*Visual, TEXT("/Game/Viking_Village/Meshes/Props/WoodBarrel_01a/SM_WoodBarrel_01a"), FVector::ZeroVector, 91, true);
	else if (Piece == Rack || Piece == Smoker)
	{
		Primary = HomeMesh(*Visual, TEXT("/Game/Viking_Village/Meshes/Props/WoodTable/SM_WoodTable_01a"), FVector::ZeroVector, 130, true);
		HomeMesh(*Visual, TEXT("/Game/Viking_Village/Meshes/Props/FoodStorage/SM_FishWoodContainer_01a"), {0,0,60}, 80);
		if (Piece == Smoker) HomeMesh(*Visual, TEXT("/Game/Alchemy_Hut/Meshes/SM_Campfire"), {0,0,1}, 80);
	}
	if (Primary) return Visual;
	Visual->Destroy();
	return nullptr;
}

void AScalebornHyperSite::SpawnHomeCrop(ACharacter& Rider, AScalebornPlayerController& Player)
{
	const auto* Planted = FindHomeCrop(HomeState.Crop);
	if (!Planted) return;
	const FVector Base = GetActorTransform().TransformPosition(PlacementOffset) + FVector(0,0, IsBuildingSite() ? 30 : 0);
	const FTransform Transform(GetActorRotation(), Base);
	if (Planted->bVendor)
	{
		CropActor = SpawnVendorCrop(Rider, Planted->Id, Transform);
		if (auto* Plant = CropActor.Get(); Plant && HomeState.CropReadyAt > 0) WaterVendorCrop(*Plant, Player);
	}
	else if (auto* Plant = HomeVisual(*this, Transform))
	{
		const TCHAR* Path = Planted->Id == TEXT("Hemp") ? TEXT("/Game/Scaleborn/World/Farm/Cannabis/SM_Hemp")
			: TEXT("/Game/Scaleborn/World/Farm/Cannabis/SM_CannabisYoung");
		if (HomeMesh(*Plant, Path, FVector::ZeroVector, Planted->Id == TEXT("Hemp") ? 72 : 84))
		{
			Plant->Tags = {TEXT("ScalebornHomeCannabisCrop"), Planted->Id};
			CropActor = Plant;
		}
		else Plant->Destroy();
	}
	if (CropActor.IsValid())
	{
		UpdateHomeCropVisual();
		if (HomeState.CropReadyAt == 0 || HomeState.CropReadyAt > HomeNow())
			GetWorldTimerManager().SetTimer(HomeCropVisualTimer, this, &AScalebornHyperSite::UpdateHomeCropVisual, 1.f, true);
	}
}

void AScalebornHyperSite::UpdateHomeCropVisual()
{
	auto* Plant = CropActor.Get();
	if (!Plant) { GetWorldTimerManager().ClearTimer(HomeCropVisualTimer); return; }
	const int64 Now = HomeNow();
	const bool bReady = HomeState.CropReadyAt > 0 && HomeState.CropReadyAt <= Now;
	if (Plant->ActorHasTag(TEXT("ScalebornHomeCannabisCrop")))
	{
		const int32 Duration = HomeState.Piece == Irrigated ? IrrigatedCropTime : CropTime;
		const double Progress = HomeState.CropReadyAt > 0 ? 1.0 - FMath::Clamp(double(HomeState.CropReadyAt - Now) / Duration, 0.0, 1.0) : 0.0;
		Plant->SetActorScale3D(FVector(FMath::Lerp(.30, 1.0, Progress)));
		if (bReady && HomeState.Crop == TEXT("Cannabis") && !Plant->ActorHasTag(TEXT("ScalebornHomeRipe")))
		{
			auto* Young = Plant->FindComponentByClass<UStaticMeshComponent>();
			if (HomeMesh(*Plant, TEXT("/Game/Scaleborn/World/Farm/Cannabis/SM_CannabisMature"), FVector::ZeroVector, 84))
			{
				if (Young) Young->DestroyComponent();
				Plant->Tags.Add(TEXT("ScalebornHomeRipe"));
			}
		}
	}
	else if (bReady && !Plant->ActorHasTag(TEXT("ScalebornHomeRipe")))
	{
		const TCHAR* Fruit = HomeState.Crop == TEXT("Strawberry") ? TEXT("/Game/Hyper/ResourcePack/Food/Strawberry/Mesh/SM_Strawberry")
			: TEXT("/Game/Hyper/ResourcePack/Food/Blackberry/Meshes/SM_blackberry_Cluster");
		HomeMesh(*Plant, Fruit, {16,9,35}, 13);
		HomeMesh(*Plant, Fruit, {-17,-12,43}, 10, false, 115);
		Plant->Tags.Add(TEXT("ScalebornHomeRipe"));
	}
	if (bReady) GetWorldTimerManager().ClearTimer(HomeCropVisualTimer);
}

int32 AScalebornPlayerController::GetHomeSupplyCount(FName Item) const
{
	const auto* Inventory = TrackedInventory.Get();
	return Inventory ? Inventory->CountHomeSupply(Item) : 0;
}

bool AScalebornPlayerController::ConsumeHomeSupply(FName Item)
{
	const auto* Supply = ScalebornHomestead::FindSupply(Item);
	auto* Inventory = TrackedInventory.Get();
	auto* Actions = GetRiderActions();
	if (bRestoringProgress || !Supply || !Inventory || !Actions || !Actions->CanUseFabEquipment() || !FabGameplay
		|| FabGameplay->GetHealth() <= 0.f || (Supply->Healing <= 0.f && !Supply->bSmokable)) return false;
	if (Supply->bSmokable)
	{
		if (!OathProgress) return false;
		const bool bNewJoint = GetCannabisPuffsRemaining() == 0;
		if (bNewJoint && Inventory->CountHomeSupply(Item) == 0) return false;
		const bool bMannequin = bNewJoint ? OathProgress->bUseMannequinForNextJoint : !OathProgress->bUseMannequinForNextJoint;
		if (!Actions->StartSmokingCannabis(bMannequin, bNewJoint || !OathProgress->bCannabisJointLit)) return false;
		if (bNewJoint)
		{
			if (!Inventory->SpendHomeSupply(Item, 1))
			{
				Actions->StowCannabis(true);
				return false;
			}
			OathProgress->CannabisPuffsRemaining = ScalebornHomestead::PuffsPerJoint;
			OathProgress->bCannabisJointLit = false;
			OathProgress->bUseMannequinForNextJoint = !bMannequin;
			QueueProgressSave();
		}
		return true;
	}
	{
		const TGuardValue<bool> Transaction(bRestoringProgress, true);
		if (!FabGameplay->ConsumeHealing(Supply->Healing, [Inventory, Item] { return Inventory->SpendHomeSupply(Item, 1); }))
			return false;
	}
	QueueProgressSave();
	return true;
}

int32 AScalebornPlayerController::GetCannabisPuffsRemaining() const
{
	return OathProgress ? FMath::Clamp(OathProgress->CannabisPuffsRemaining, 0, ScalebornHomestead::PuffsPerJoint) : 0;
}

bool AScalebornPlayerController::ConsumeCannabisPuff()
{
	const int32 Remaining = GetCannabisPuffsRemaining();
	if (Remaining <= 0 || !OathProgress->bCannabisJointLit) return false;
	OathProgress->CannabisPuffsRemaining = Remaining - 1;
	if (Remaining == 1) OathProgress->bCannabisJointLit = false;
	QueueProgressSave();
	return true;
}

void AScalebornPlayerController::MarkCannabisJointLit()
{
	if (GetCannabisPuffsRemaining() <= 0 || OathProgress->bCannabisJointLit) return;
	OathProgress->bCannabisJointLit = true;
	QueueProgressSave();
}

bool AScalebornPlayerController::TransferHomeSupply(FName Item, bool bDeposit)
{
	auto* ControlledRider = Cast<ACharacter>(GetPawn());
	if (!ControlledRider || IsControllingDragon()) return false;
	auto* Site = AScalebornHyperSite::FindNearby(*ControlledRider);
	return Site && Site->MoveHomeSupply(*this, Item, bDeposit);
}
