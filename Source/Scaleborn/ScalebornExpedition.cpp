#include "ScalebornExpedition.h"
#include "ScalebornWarCamp.h"
#include "ScalebornArchiveArchitecture.h"

#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
#include "Components/BrushComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "ScalebornBeachSentry.h"
#include "ScalebornDragonActionComponent.h"
#include "ScalebornFabGameplay.h"
#include "ScalebornHUD.h"
#include "ScalebornPlayerController.h"
#include "ScalebornPopulationCharacter.h"
#include "ScalebornReferenceCoast.h"
#include "ScalebornRiderActionComponent.h"
#include "ScalebornWorldBoss.h"
#include "ScalebornWorldLayout.h"
#include "ScalebornWorldMap.h"

namespace
{
#include "ScalebornExpeditionSites.inl"

	using ESite = AScalebornExpeditionSite::ESite;
	constexpr int32 Started = 1 << 0;
	constexpr int32 TurnedIn = 1 << 1;
	constexpr int32 Complete = ScalebornExpedition::CompletionFlag;
	const FVector BasinScale(.78,.78,1.0);

	const FVillage* FindVillage(FName Id)
	{
		return MakeArrayView(Villages::All).FindByPredicate([Id](const FVillage& Village) { return Id == Village.Id; });
	}

	const FCave* FindCave(FName Id)
	{
		return MakeArrayView(Caves::All).FindByPredicate([Id](const FCave& Cave) { return Id == Cave.Id; });
	}

	const FSettlementChange* FindSettlementChange(FName Village)
	{
		return MakeArrayView(SettlementChanges).FindByPredicate([Village](const FSettlementChange& Change)
		{
			return Village == Change.Village;
		});
	}

	bool IsSettlementRestored(const FSettlementChange& Change, const AScalebornPlayerController& Player)
	{
		return (Player.GetExpeditionSteps(Change.Quest) & Complete) != 0;
	}

	bool HasSpringInn(FName Village, const AScalebornPlayerController* Player)
	{
		const auto* Change = FindSettlementChange(Village);
		return Player && Change && Change->Feature == ESettlementFeature::Spring && IsSettlementRestored(*Change, *Player);
	}

	bool TendNearbyDragon(ACharacter& Rider)
	{
		for (TActorIterator<ACharacter> It(Rider.GetWorld()); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("ScalebornDragon")) || !It->GetCharacterMovement()->IsMovingOnGround()
				|| FVector::DistSquared(It->GetActorLocation(), Rider.GetActorLocation()) > FMath::Square(3600.0)) continue;
			if (auto* Actions = It->FindComponentByClass<UScalebornDragonActionComponent>(); Actions && Actions->RestAtWateringTrough())
				return true;
		}
		return false;
	}

	bool IsRequired(const FCave& Cave)
	{
		return Cave.Style == ECaveStyle::Cistern || Cave.Style == ECaveStyle::Undercroft;
	}

	void ExpeditionNotice(AScalebornPlayerController& Player, const FString& Title, const FString& Text)
	{
		if (auto* HUD = Player.GetHUD<AScalebornHUD>()) HUD->NotifyExpedition(Title, Text);
		Player.ClientMessage(Text);
	}

	bool FindExpeditionGround(UWorld& World, FName Region, FVector Point, double Footprint, FVector& Ground, double Search = 10000.0)
	{
		const auto* Coast = World.GetSubsystem<UScalebornReferenceCoast>();
		const bool bReshaped = Coast && Coast->IsInstalled();
		const auto Trace = [&](FVector Candidate, bool bLowProbe)
		{
			FHitResult Hit;
			const double Above = bLowProbe ? 175.0 : 2100.0;
			const double Below = bLowProbe ? 760.0 : 2100.0;
			if (!World.LineTraceSingleByObjectType(Hit, Candidate + FVector(0,0,Above), Candidate - FVector(0,0,Below),
				FCollisionObjectQueryParams(ECC_WorldStatic)) || !Hit.GetActor()
				|| Hit.GetActor()->ActorHasTag(TEXT("ScalebornExpedition"))
				|| Hit.GetActor()->GetClass()->GetName().Contains(TEXT("Water")) || Hit.ImpactNormal.Z < .72) return false;
			if (bReshaped && FMath::Abs(Candidate.Z - Hit.Location.Z) > 750.0) return false;
			if (World.OverlapBlockingTestByChannel(Hit.ImpactPoint + FVector(0,0,101), FQuat::Identity, ECC_Pawn,
				FCollisionShape::MakeCapsule(38, 87))) return false;
			Ground = Hit.ImpactPoint;
			return true;
		};
		FVector Projected = Point;
		if (!bReshaped || Coast->FindLand(Region, Point, Footprint, Projected, Search))
		{
			if (Trace(Projected, false) || (bReshaped && Trace(Projected, true))) return true;
			for (double Radius : {220.0, 520.0, 850.0, 1400.0})
				for (int32 Index = 0; Index < 8; ++Index)
					if (Trace(Projected + FRotator(0., Index * 45.0, 0.).Vector() * Radius, false)) return true;
		}
		if (bReshaped && Search >= 1700.0)
		{
			for (double Factor : {.18, .32, .52, .76, 1.0})
				for (int32 Index = 0; Index < 12; ++Index)
				{
					const FVector Probe = Point + FRotator(0., Index * 30.0, 0.).Vector() * (Factor * Search);
					if (Coast->FindLand(Region, Probe, Footprint, Projected, 450.0)
						&& (Trace(Projected, false) || Trace(Projected, true))) return true;
				}
		}
		return false;
	}

	template <typename T = UStaticMesh>
	T* ExpeditionAsset(const TCHAR* PackagePath)
	{
		const FString Path(PackagePath);
		return LoadObject<T>(nullptr, *(Path + TEXT(".") + FPaths::GetBaseFilename(Path)), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	UStaticMeshComponent* GroundMesh(AScalebornExpeditionSite& Site, const TCHAR* Path, FVector Feet, double Yaw, FVector Scale,
		bool bCollision = true, FQuat GroundTilt = FQuat::Identity)
	{
		auto* Mesh = ExpeditionAsset(Path);
		if (!Mesh) return nullptr;
		const FBox Bounds = Mesh->GetBoundingBox();
		const FQuat Rotation = GroundTilt * FRotator(0, Yaw, 0).Quaternion();
		const FVector Pivot(Bounds.GetCenter().X, Bounds.GetCenter().Y, Bounds.Min.Z);
		const FVector Position = Feet - Rotation.RotateVector(Pivot * Scale);
		return Site.AddMesh(*Mesh, FTransform(Rotation, Position, Scale), bCollision);
	}

	UStaticMeshComponent* PlaceFjordsteadLantern(AScalebornExpeditionSite& Site, const FVector& LocalGround,
		double Yaw, double Height, float Intensity, float Radius)
	{
		const TCHAR* PostPath = TEXT("/Game/Viking_Village/Meshes/ModularBuildings/ModularSet/SM_WoodPillar_01a");
		const TCHAR* LanternPath = TEXT("/Game/CastleTown/Static_Mesh/Props/Lanterns/SM_Lantern");
		const UStaticMesh* Post = ExpeditionAsset(PostPath);
		if (!Post || !ExpeditionAsset(LanternPath)) return nullptr;
		const double PostHeight = Post->GetBoundingBox().GetSize().Z;
		if (PostHeight < 1.0) return nullptr;

		GroundMesh(Site, PostPath, LocalGround, Yaw, FVector(.62, .62, Height / PostHeight), false);
		const FVector LanternFoot = LocalGround + FVector(0, 0, Height);
		auto* Lantern = GroundMesh(Site, LanternPath, LanternFoot, Yaw, FVector(.8), false);
		if (!Lantern) return nullptr;

		const FBox Bounds = Lantern->GetStaticMesh()->GetBoundingBox();
		const FVector Center = Lantern->GetRelativeTransform().TransformPosition(Bounds.GetCenter());
		if (auto* Sphere = ExpeditionAsset(TEXT("/Engine/BasicShapes/Sphere")))
		{
			if (auto* Glow = ExpeditionAsset<UMaterialInterface>(TEXT("/Game/Scaleborn/FX/M_SB_FireJet")))
			{
				auto* LightCore = Site.AddMesh(*Sphere, FTransform(FRotator::ZeroRotator, Center, FVector(.065, .065, .105)), false);
				LightCore->SetCastShadow(false);
				LightCore->ComponentTags.Add(TEXT("ScalebornFjordsteadLanternCore"));
				if (auto* Tint = LightCore->CreateDynamicMaterialInstance(0, Glow))
				{
					Tint->SetVectorParameterValue(TEXT("HotColor"), FLinearColor(1.f, .50f, .13f));
					Tint->SetScalarParameterValue(TEXT("Glow"), 2.5f);
				}
			}
		}
		Site.AddLight(LanternFoot + FVector(0, 0, 18), FColor(255, 183, 95), Intensity, Radius);
		return Lantern;
	}

	void PlaceFjordsteadTunnelLantern(AScalebornExpeditionSite& Entrance, FName Region)
	{
		const FTransform Transform = Entrance.GetActorTransform();
		constexpr double LanternHeight = 140.0;
		const FCollisionObjectQueryParams StaticObjects(ECC_WorldStatic);
		const FCollisionQueryParams FootingQuery(SCENE_QUERY_STAT(FjordsteadLanternFooting), true, &Entrance);
		const FCollisionQueryParams SightQuery(SCENE_QUERY_STAT(FjordsteadLanternSight), true);
		const FVector ApproachEye = Transform.TransformPosition({1400, 0, 165});
		// The nearer shoulder exposes the housing and post beside the tunnel approach.
		const FVector NearShoulder(373, -241, 0);
		const FVector NearShoulderEye = Transform.TransformPosition({267, -529, 76});
		const FVector Shoulders[] = {NearShoulder, {565, -285, 0}, {565, 285, 0}, {750, -325, 0}, {750, 325, 0},
			{925, -365, 0}, {925, 365, 0}};
		FHitResult Footing;
		for (const FVector& LocalShoulder : Shoulders)
		{
			const FVector Shoulder = Transform.TransformPosition(LocalShoulder);
			FHitResult Candidate;
			if (!Entrance.GetWorld()->LineTraceSingleByObjectType(Candidate, Shoulder + FVector(0, 0, 500),
				Shoulder - FVector(0, 0, 500), StaticObjects, FootingQuery)
				|| !Candidate.GetActor() || !Candidate.GetActor()->ActorHasTag(TEXT("ScalebornReferenceTerrain"))
				|| !Candidate.GetActor()->ActorHasTag(Region) || Candidate.ImpactNormal.Z < .72) continue;

			const FVector Lamp = Candidate.ImpactPoint + FVector(0, 0, LanternHeight + 18);
			// Include the entrance's own boulders when checking what a player can see.
			const bool bNearShoulder = LocalShoulder == NearShoulder;
			const FVector& Eye = bNearShoulder ? NearShoulderEye : ApproachEye;
			if (Entrance.GetWorld()->LineTraceTestByObjectType(Eye, Lamp, StaticObjects, SightQuery)) continue;
			if (bNearShoulder && (Entrance.GetWorld()->LineTraceTestByObjectType(Eye, Lamp + FVector(0, 0, 16), StaticObjects, SightQuery)
				|| Entrance.GetWorld()->LineTraceTestByObjectType(Eye, Lamp - FVector(0, 0, 21), StaticObjects, SightQuery))) continue;
			Footing = Candidate;
			break;
		}
		if (!Footing.bBlockingHit) return;

		const FVector LocalGround = Transform.InverseTransformPosition(Footing.ImpactPoint);
		const FVector Inland = ScalebornWorldLayout::RegionCenter(Region) - Footing.ImpactPoint;
		const double Yaw = Transform.InverseTransformVectorNoScale(Inland).Rotation().Yaw;
		if (auto* Lantern = PlaceFjordsteadLantern(Entrance, LocalGround, Yaw, 140.0, 3400.f, 510.f))
			Lantern->ComponentTags.Add(TEXT("ScalebornFjordsteadTunnelLantern"));
	}

	void PlaceFjordsteadPierLights(UWorld& World, ULevel& Level)
	{
		AActor* Pier = nullptr;
		bool bHasFittedWaterfront = false;
		const FName SiteId(TEXT("ScalebornFjordsteadPierLights"));
		for (AActor* Actor : Level.Actors)
		{
			if (!IsValid(Actor)) continue;
			if (Actor->ActorHasTag(SiteId)) return;
			if (Actor->ActorHasTag(TEXT("Assembly.Northeast.Pier"))) Pier = Actor;
			bHasFittedWaterfront |= Actor->ActorHasTag(TEXT("ScalebornFjordsteadRampSupport"));
		}
		if (!Pier || !bHasFittedWaterfront) return;
		const FTransform Dock(Pier->GetActorRotation(), Pier->GetActorLocation());
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(FjordsteadPierLanternFooting), false);
		TArray<FVector, TInlineAllocator<3>> Positions;
		for (const FVector& Station : {FVector(-280, 165, 0), FVector(-1590, 165, 0), FVector(-1590, -165, 0)})
		{
			const FVector At = Dock.TransformPosition(Station);
			FHitResult Ground;
			if (World.LineTraceSingleByObjectType(Ground, At + FVector(0, 0, 100), At - FVector(0, 0, 90),
				FCollisionObjectQueryParams(ECC_WorldStatic), Query)
				&& Ground.GetActor() && Ground.GetActor()->ActorHasTag(TEXT("ScalebornNortheastPier")) && Ground.GetActor()->GetAttachParentActor() == Pier)
				Positions.Add(Dock.InverseTransformPosition(Ground.ImpactPoint));
		}
		if (Positions.Num() != 3)
		{
			UE_LOG(LogTemp, Warning, TEXT("Fjordstead: %d of 3 pier lantern posts found fitted deck support"), Positions.Num());
			return;
		}
		if (auto* Lights = AScalebornExpeditionSite::Place(World, Level, Dock.GetLocation(), Dock.Rotator(),
			SiteId, ESite::Scenery, TEXT("Fjordstead pier lanterns")))
		{
			for (const FVector& Position : Positions)
				PlaceFjordsteadLantern(*Lights, Position, 0., 115., 3900.f, 760.f);
		}
	}

	AScalebornPopulationCharacter* SpawnExpeditionResident(UWorld& World, ULevel& Level, FName Id, FName Region,
		FVector Feet, FRotator Facing, const TCHAR* Name, const TCHAR* Greeting)
	{
		static const TCHAR* Faces[] = {TEXT("Peasant_Woman_Rigged"), TEXT("Shepherd_Rigged"), TEXT("Village_Elder_Rigged"), TEXT("Peasant_Man_Rigged")};
		const int32 Visual = FCString::Strlen(Name) % UE_ARRAY_COUNT(Faces);
		const FString Appearance = FString::Printf(TEXT("/Game/Scaleborn/World/Population/Villagers/%s/SK_Model"), Faces[Visual]);
		auto* Mesh = ExpeditionAsset<UObject>(*Appearance);
		if (!Mesh) return nullptr;
		const FVector2D Capsule = AScalebornPopulationCharacter::CapsuleSize(176, EScalebornPopulationRole::Resident);
		FActorSpawnParameters Spawn;
		Spawn.OverrideLevel = &Level;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		auto* NPC = World.SpawnActor<AScalebornPopulationCharacter>(Feet + FVector(0,0,Capsule.Y + 6), Facing, Spawn);
		if (!NPC || NPC->Configure(Id, Region, EScalebornPopulationRole::Resident, 176, -90, Greeting, Name, *Mesh)) return NPC;
		NPC->Destroy();
		return nullptr;
	}

	bool GroundLandmark(AScalebornExpeditionSite& Site, FName Region, const TCHAR* Name, FVector Feet, double Yaw, double Width)
	{
		const FString Path = FString::Printf(TEXT("/Game/Scaleborn/World/ArchiveArchitecture/%s/SM_%s"), Name, Name);
		const auto* Mesh = ExpeditionAsset(*Path);
		if (!Mesh) return false;
		const FBox Bounds = Mesh->GetBoundingBox();
		const FVector Size = Bounds.GetSize();
		const double Scale = Width / FMath::Max(1.0, FMath::Max(Size.X, Size.Y));
		const FTransform Transform = Site.GetActorTransform();
		const bool bMine = FCString::Strcmp(Name, TEXT("Mine_Construction_Site")) == 0;
		// The construction yard opens on the -X face, beside the lift tower.
		if (bMine) Yaw += 180.0;
		const bool bForge = FCString::Strcmp(Name,TEXT("Blacksmith_Forge")) == 0;
		const double EntranceOffset = bMine ? (78.0 - Bounds.GetCenter().Y) * Scale : 0.0;
		TOptional<ScalebornArchiveArchitecture::FEntranceApproach> Entrance;
		if (bMine) Entrance = ScalebornArchiveArchitecture::FEntranceApproach{FVector(-1, 0, 0), EntranceOffset};
		const bool bCourtyard = FCString::Strcmp(Name,TEXT("Ruined_Stone_Courtyard")) == 0;
		double SearchRadius = bCourtyard ? 5400. : bMine ? 4800. : (Region == TEXT("SouthwestIsland") ? 3000. : 1080.);
		FVector Anchor = Transform.TransformPosition(Feet);
		if (bForge && Region == TEXT("NorthwestIsland") && Site.ActorHasTag(TEXT("Keelwick")))
		{
			// Keelwick's surveyed shelf is outside the standard search from its service point.
			const FVector2D SurveyedOffset(-10122.50, -6825.04);
			const FVector2D Lot = FVector2D(ScalebornWorldLayout::RegionCenter(Region)) + SurveyedOffset;
			Anchor = FVector(Lot, Anchor.Z);
			SearchRadius = 0.;
		}
		FVector At = Anchor;
		double Rise = 0.;
		FQuat Facing = Transform.GetRotation() * FRotator(0, Yaw, 0).Quaternion();
		const double DefaultYaw[] = {0.0};
		const double MineYaw[] = {0.0, -35.0, 35.0, -70.0, 70.0};
		bool bFound = false;
		for (double Turn : bMine ? MakeArrayView(MineYaw) : MakeArrayView(DefaultYaw))
		{
			const FQuat CandidateFacing = Transform.GetRotation() * FRotator(0, Yaw + Turn, 0).Quaternion();
			if (ScalebornArchiveArchitecture::FindLot(*Site.GetWorld(), Region, Anchor, CandidateFacing, Size * Scale,
				Site.GetActorLocation(), 100., SearchRadius, At, Rise, Entrance))
			{
				bFound = true;
				Facing = CandidateFacing;
				Yaw += Turn;
				break;
			}
		}
		if (!bFound && bMine)
		{
			bFound = ScalebornArchiveArchitecture::FindLot(*Site.GetWorld(), Region, Anchor, Facing, Size * Scale,
				Site.GetActorLocation(), 100., SearchRadius, At, Rise);
			if (bFound)
				UE_LOG(LogTemp, Warning, TEXT("The %s footing fits, but none of the surveyed approach directions are walkable"), Name);
		}
		if (!bFound)
		{
			UE_LOG(LogTemp, Warning, TEXT("Settlement lot rejected for %s in %s at %s"),
				Name, *Region.ToString(), *Anchor.ToCompactString());
			return false;
		}
		// Move the service prompt and light with the workbench on the accepted lot.
		if (bForge) Site.SetActorLocation(At + FVector(0,0,Rise));
		TOptional<FVector> Approach;
		if (bMine) Approach = At + Facing.RotateVector(FVector(-500, 0, 0));
		else if (bForge) Approach = Transform.GetLocation();
		const FVector Top = ScalebornArchiveArchitecture::SeatOnGrade(Site, Region, At, Facing, Size * Scale, Rise,
			Approach, EntranceOffset);
		Feet = Site.GetActorTransform().InverseTransformPosition(Top);
		return GroundMesh(Site, *Path, Feet, Yaw, FVector(Scale)) != nullptr;
	}

	FString VillageHouse(const FVillage& Village, int32 Index)
	{
		const TCHAR* Viking[] = {
			TEXT("/Game/Viking_Village/Meshes/ModularBuildings/Merged/SM_HouseBuilding_001/SM_HouseBuilding_001_a"),
			TEXT("/Game/Viking_Village/Meshes/ModularBuildings/Merged/SM_HouseBuilding_002/SM_HouseBuilding_002_a"),
			TEXT("/Game/Viking_Village/Meshes/ModularBuildings/Merged/SM_HouseBuilding_003/SM_HouseBuilding_003_a")
		};
		const TCHAR* Plains[] = {
			TEXT("/Game/NativeAmericanVillage/StaticMesh/Village/SM_Tipi_01"),
			TEXT("/Game/NativeAmericanVillage/StaticMesh/Village/SM_Tipi_02"),
			TEXT("/Game/NativeAmericanVillage/StaticMesh/Village/SM_LargeTipi")
		};
		if (Village.Kit == EVillageKit::Plains) return Plains[Index % 3];
		const FName Region(Village.Region);
		const TCHAR* const Tidemark[] = {TEXT("Thatched_Cottage_A"), TEXT("Rustic_Timber_Cottage")};
		const TCHAR* const Kingdom[] = {TEXT("Red_Roof_Brick_House"), TEXT("Rustic_Timber_Cottage"), TEXT("Stone_Cottage_A")};
		const TCHAR* const Highlands[] = {TEXT("Stone_Cottage_B"), TEXT("Stone_Longhouse"), TEXT("Stone_Cottage_A")};
		const TCHAR* const Desert[] = {TEXT("Sunlit_Cottage"), TEXT("Stone_Cottage_A"), TEXT("Stone_Cottage_B")};
		const TCHAR* const Volcanic[] = {TEXT("Stone_Cottage_B"), TEXT("Ruined_Cottage"), TEXT("Stone_Longhouse")};
		const TCHAR* Model = nullptr;
		if (FName(Village.Id) == TEXT("Tidemark")) Model = Tidemark[Index % UE_ARRAY_COUNT(Tidemark)];
		else if (Region == TEXT("SouthwestIsland")) Model = Highlands[Index % 3];
		else if (Region == TEXT("PostApocalypticDesert")) Model = Desert[Index % 3];
		else if (Village.Kit == EVillageKit::Castle) Model = Kingdom[Index % 3];
		else if (Village.Kit == EVillageKit::Demonic) Model = Volcanic[Index % 3];
		if (!Model) return Viking[Index % 3];
		// Merged scenery carries its own roof and facade proportions.
		return FString::Printf(TEXT("/Game/Scaleborn/World/ArchiveArchitecture/%s/SM_%s"), Model, Model);
	}

	void PlaceVillageHouse(AScalebornExpeditionSite& Plaza, const FVillage& Village, int32 Index, FVector Lot, double Yaw)
	{
		const FString Path = VillageHouse(Village, Index + static_cast<int32>(Village.Layout));
		const auto* Mesh = ExpeditionAsset(*Path);
		if (!Mesh) return;
		const FName Region(Village.Region);
		const FVector SourceSize = Mesh->GetBoundingBox().GetSize();
		if (SourceSize.X <= 1.0 || SourceSize.Y <= 1.0) return;
		const bool bArchive = Path.StartsWith(TEXT("/Game/Scaleborn/World/ArchiveArchitecture/"));
		const double Scale = bArchive ? (430.0 + 40.0 * (Index % 3)) / FMath::Max(SourceSize.X, SourceSize.Y)
			: 0.77 + (Index % 3) * .09;
		const FVector Size = SourceSize * Scale;
		if (FMath::Min(Size.X, Size.Y) < 140.0)
		{
			UE_LOG(LogTemp, Warning, TEXT("House mesh %s has insufficient depth at settlement scale"), *Mesh->GetName());
			return;
		}
		const bool bTidemark = FName(Village.Id) == TEXT("Tidemark");
		// The surveyed cottages face local +Y after glTF import.
		const double HouseYaw = bTidemark ? Yaw - 90.0 : Yaw;
		const FQuat WorldFacing = FRotator(0, HouseYaw, 0).Quaternion();
		FVector Feet = Lot;
		double Rise = 0.0;
		const double SearchRadius = bTidemark ? 660.0 : 360.0;
		TOptional<ScalebornArchiveArchitecture::FEntranceApproach> Entry;
		if (bTidemark) Entry = ScalebornArchiveArchitecture::FEntranceApproach{FVector(0, 1, 0), 0.0};
		if (!ScalebornArchiveArchitecture::FindLot(*Plaza.GetWorld(), Region, Lot, WorldFacing,
			Size, Plaza.GetActorLocation(), 145.0, SearchRadius, Feet, Rise, Entry))
		{
			UE_LOG(LogTemp, Warning, TEXT("House lot rejected in %s for %s"), Village.Id, *Path);
			return;
		}
		TOptional<FVector> Approach;
		if (Entry) Approach = Feet + WorldFacing.RotateVector(Entry->LocalOutward * 500.0);
		const FVector Top = ScalebornArchiveArchitecture::SeatOnGrade(Plaza, Region, Feet, WorldFacing, Size, Rise, Approach);
		const double LocalYaw = HouseYaw - Village.Yaw;
		if (auto* House = GroundMesh(Plaza, *Path, Plaza.GetActorTransform().InverseTransformPosition(Top), LocalYaw, FVector(Scale)))
			House->ComponentTags.Add(TEXT("ScalebornVillageHouse"));
	}

	void PlaceGaleWatchCottage(AScalebornExpeditionSite& Plaza, FName Region)
	{
		UWorld& World = *Plaza.GetWorld();
		const auto* Coast = World.GetSubsystem<UScalebornReferenceCoast>();
		if (!Coast || !Coast->IsInstalled()) return;

		const TCHAR* Path = TEXT("/Game/Scaleborn/World/ArchiveArchitecture/Stone_Cottage_B/SM_Stone_Cottage_B");
		const auto* Mesh = ExpeditionAsset(Path);
		if (!Mesh) return;
		const FBox Bounds = Mesh->GetBoundingBox();
		const FVector SourceSize = Bounds.GetSize();
		const double Scale = 470. / FMath::Max(SourceSize.X, SourceSize.Y);
		const FVector Size = SourceSize * Scale;
		const FVector SurveyedOffset(11799.824, 8901.622, 34668.276);
		const FVector Anchor = ScalebornWorldLayout::RegionCenter(Region) + SurveyedOffset;
		const FRotator Facing(0., -91.224301, 0.);
		FVector Feet;
		double Rise = 0.;
		if (!ScalebornArchiveArchitecture::FindLot(World, Region, Anchor, Facing.Quaternion(), Size,
			Plaza.GetActorLocation(), 145., 0., Feet, Rise) || Rise > 95.)
		{
			UE_LOG(LogTemp, Warning, TEXT("Gale Watch cottage lot rejected at %s"), *Anchor.ToCompactString());
			return;
		}

		// The recessed door is on the +X facade, with its masonry steps offset toward local -Y.
		constexpr double DoorwayLocalY = -6.7;
		const double EntranceOffset = (DoorwayLocalY - Bounds.GetCenter().Y) * Scale;
		const FVector Approach = Feet + Facing.Vector() * 500.;
		const FVector Top = ScalebornArchiveArchitecture::SeatOnGrade(Plaza, Region, Feet, Facing.Quaternion(),
			Size, Rise, Approach, EntranceOffset, true);
		if (Rise > 22. && Top.Z <= Feet.Z)
		{
			UE_LOG(LogTemp, Warning, TEXT("Gale Watch cottage raised approach rejected at %s"), *Anchor.ToCompactString());
			return;
		}
		const FTransform PlazaTransform = Plaza.GetActorTransform();
		const double LocalYaw = Facing.Yaw - Plaza.GetActorRotation().Yaw;
		if (auto* House = GroundMesh(Plaza, Path, PlazaTransform.InverseTransformPosition(Top), LocalYaw, FVector(Scale)))
			House->ComponentTags.Add(TEXT("ScalebornVillageHouse"));
	}

	TArray<FVector2D> HousePlots(EVillageLayout Layout)
	{
		switch (Layout)
		{
		case EVillageLayout::Harbor: return {{-700,-680},{370,-700},{1450,-760},{-900,580},{350,700}};
		case EVillageLayout::LongStreet: return {{-1080,520},{-120,-580},{760,510},{1710,-570},{2710,610}};
		case EVillageLayout::Terrace: return {{-620,-710},{610,-580},{1310,340},{1510,1440},{-530,1080}};
		case EVillageLayout::Crescent: return {{-1280,-630},{-900,780},{-60,1330},{1010,1160},{1560,430}};
		case EVillageLayout::Square: return {{-860,-820},{980,-880},{1080,760},{-830,820},{1880,20}};
		case EVillageLayout::Ring: return {{-990,-350},{-570,870},{570,900},{1080,-340},{0,-1090}};
		case EVillageLayout::Walled: return {{-900,700},{-80,920},{800,720},{1290,-420},{290,-850},{-960,-630}};
		case EVillageLayout::Ruin: return {{-700,-640},{550,620},{1580,-740},{2350,390}};
		case EVillageLayout::Fjord: return {{-820,-850},{410,-900},{1390,-680},{1990,370}};
		default: return {{-830,-670},{920,730},{1820,-460}};
		}
	}

	const TCHAR* ServiceLabel(EVillageService Service)
	{
		switch (Service)
		{
		case EVillageService::Inn: return TEXT("Rest at the inn");
		case EVillageService::Smith: return TEXT("Resupply at the forge");
		case EVillageService::Supply: return TEXT("Shop at the trading post");
		default: return TEXT("Rest and resupply at the hearth");
		}
	}

	void CreateVillage(UWorld& World, ULevel& Level, const FVillage& Village)
	{
		const FName Id(Village.Id);
		const FName Region(Village.Region);
		const FVector Center = ScalebornWorldLayout::RegionCenter(Region);
		FVector Ground;
		if (!FindExpeditionGround(World, Region, Center + FVector(Village.Offset, 0), 510.0, Ground, 18000.0))
		{
			UE_LOG(LogTemp, Warning, TEXT("Scaleborn settlement placement failed for %s"), Village.Name);
			ScalebornCamps::Place(World, Level, Id, Center + FVector(Village.Offset,0), FRotator(0,Village.Yaw,0).Vector());
			return;
		}
		const FRotator Facing(0, Village.Yaw, 0);
		const bool bAbandoned = Village.Layout == EVillageLayout::Ruin;
		const FString Contact = bAbandoned ? TEXT("Read the burned notice") : FString::Printf(TEXT("Talk to %s"), Village.Resident);
		auto* Plaza = AScalebornExpeditionSite::Place(World, Level, Ground, Facing, Id,
			bAbandoned ? ESite::Abandoned : ESite::Resident, Contact);
		if (!Plaza) return;

		const TCHAR* Landmark = nullptr;
		FVector LandmarkLot = FVector::ZeroVector;
		double LandmarkYaw = 0., LandmarkWidth = 0.;
		const auto Plots = HousePlots(Village.Layout);
		for (int32 Index = 0; Index < Plots.Num(); ++Index)
		{
			const FVector Desired = Ground + Facing.RotateVector(FVector(Plots[Index], 0));
			FVector Lot;
			if (!FindExpeditionGround(World, Region, Desired, 300.0, Lot, 330.0)
				|| FVector::DistSquared2D(Lot, Desired) > FMath::Square(400.0)) continue;
			const double Yaw = (Ground - Lot).Rotation().Yaw + (Village.Layout == EVillageLayout::Terrace ? 28. : 0.);
			const FVector Local = Plaza->GetTransform().InverseTransformPosition(Lot);
			if (Index == 0)
			{
				if (Village.Kit == EVillageKit::Castle)
				{
					Landmark = Id == TEXT("KeepMarket") ? TEXT("Medieval_Tavern_Blue") : TEXT("Desert_Arch_Ruins_A");
					LandmarkWidth = 680.;
				}
				else if (Id == TEXT("Whitevein")) { Landmark = TEXT("Mine_Construction_Site"); LandmarkWidth = 850.; }
				else if (Id == TEXT("LastAsh")) { Landmark = TEXT("Ruined_Stone_Courtyard"); LandmarkWidth = 810.; }
			}
			if (Landmark && Index == 0)
			{
				LandmarkLot = Local;
				LandmarkYaw = Yaw - Village.Yaw;
			}
			else PlaceVillageHouse(*Plaza, Village, Index, Lot, Yaw);
		}
		FVector BarrelFeet(0, 105, 0);
		FQuat BarrelTilt = FQuat::Identity;
		if (Id == TEXT("Whitevein"))
		{
			const FTransform& PlazaTransform = Plaza->GetActorTransform();
			const FVector BarrelAnchor = PlazaTransform.TransformPosition(BarrelFeet);
			const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornWhiteveinBarrelFooting), true, Plaza);
			FHitResult Footing;
			if (World.LineTraceSingleByObjectType(Footing, BarrelAnchor + FVector(0, 0, 150), BarrelAnchor - FVector(0, 0, 150),
				FCollisionObjectQueryParams(ECC_WorldStatic), Query)
				&& Footing.GetActor() && Footing.GetActor()->ActorHasTag(TEXT("ScalebornReferenceTerrain"))
				&& Footing.GetActor()->ActorHasTag(Region) && Footing.ImpactNormal.Z >= .9)
			{
				BarrelFeet = PlazaTransform.InverseTransformPosition(Footing.ImpactPoint - Footing.ImpactNormal);
				const FVector LocalNormal = PlazaTransform.InverseTransformVectorNoScale(Footing.ImpactNormal);
				BarrelTilt = FQuat::FindBetweenNormals(FVector::UpVector, LocalNormal);
			}
		}
		GroundMesh(*Plaza, TEXT("/Game/Viking_Village/Meshes/Props/WoodBarrel_01a/SM_WoodBarrel_01a"),
			BarrelFeet, 0, FVector(.90), true, BarrelTilt);
		Plaza->AddSign(Village.Name, {0,100,215});
		if (Village.Layout == EVillageLayout::Harbor || Village.Layout == EVillageLayout::Fjord || Id == TEXT("Keelwick"))
			GroundMesh(*Plaza, TEXT("/Game/Viking_Village/Meshes/Props/VikingBoat/SM_VikingBoat_01a"), {-470,-245,0}, 28, FVector(.56));
		if (Village.Layout == EVillageLayout::Ring)
			GroundMesh(*Plaza, TEXT("/Game/Demonic_Village/Meshes/Well/SM_Well"), {255,-230,0}, 0, FVector(.80));
		if (Village.Layout == EVillageLayout::Walled)
		{
			for (double Side : {-1.0, 1.0})
			{
				FVector FenceGround;
				const FVector Desired = Ground + Facing.RotateVector(FVector(-355, Side * 560, 0));
				if (FindExpeditionGround(World, Region, Desired, 135, FenceGround, 290))
					GroundMesh(*Plaza, TEXT("/Game/Viking_Village/Meshes/ModularBuildings/ModularSet/SM_WoodFence_01a"),
						Plaza->GetTransform().InverseTransformPosition(FenceGround), 90, FVector(1.35));
			}
		}
		// The lot search needs the neighboring houses and fences in the collision scene.
		if (Landmark) GroundLandmark(*Plaza, Region, Landmark, LandmarkLot, LandmarkYaw, LandmarkWidth);
		if (!bAbandoned)
		{
			if (auto* NPC = SpawnExpeditionResident(World, Level, Id, Region, Ground + Facing.RotateVector(FVector(0,-99,0)),
				Facing, Village.Resident, Village.Clue)) Plaza->SetResidentActor(*NPC);
			FVector ServiceAt;
			if (FindExpeditionGround(World, Region, Ground + Facing.RotateVector(FVector(-390, 330, 0)), 110, ServiceAt, 350))
			{
				if (auto* Service = AScalebornExpeditionSite::Place(World, Level, ServiceAt, Facing, Id, ESite::Service, ServiceLabel(Village.Service)))
				{
					bool bTradeCrate = Village.Service == EVillageService::Supply;
					if (Village.Service == EVillageService::Smith
						&& !GroundLandmark(*Service, Region, TEXT("Blacksmith_Forge"), {-180,80,0}, 90, 330))
					{
						Service->Destroy();
						Service = AScalebornExpeditionSite::Place(World, Level, ServiceAt, Facing, Id, ESite::Service, TEXT("Resupply at the trade crate"));
						bTradeCrate = true;
					}
					if (Service)
					{
						if (bTradeCrate)
							GroundMesh(*Service, TEXT("/Game/Viking_Village/Meshes/Props/WoodCrate/SM_WoodCrate_01a"), {-120,80,0}, 22, FVector(.8));
						else if (Village.Service != EVillageService::Smith)
							GroundMesh(*Service, TEXT("/Game/Cave/Asset/FirePit/FirePit_A/SM_FirePit_A"), {0,0,0}, 0, FVector(.68));
						Service->AddLight({0,0,100}, FColor(255,150,78), 4200.f, 480.f);
					}
				}
			}
		}
		if (Village.Cache[0])
		{
			FVector CacheAt;
			if (FindExpeditionGround(World, Region, Ground + Facing.RotateVector(FVector(2970, 740, 0)), 85, CacheAt, 3500))
			{
				if (auto* Cache = AScalebornExpeditionSite::Place(World, Level, CacheAt, Facing, Id, ESite::Cache, Village.Cache))
					GroundMesh(*Cache, TEXT("/Game/Viking_Village/Meshes/Props/WoodCrate/SM_WoodCrate_01a"), {0,0,0}, 0, FVector(.68));
				if (bAbandoned)
				{
					FVector Watch;
					if (FindExpeditionGround(World, Region, CacheAt + Facing.RotateVector(FVector(-490,240,0)), 70, Watch, 850))
					{
						FActorSpawnParameters Spawn;
						Spawn.OverrideLevel = &Level;
						Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
						if (auto* Lurker = World.SpawnActor<AScalebornBeachSentry>(Watch + FVector(0,0,104), Facing, Spawn))
							Lurker->SetRole(EScalebornBeachRole::Charger);
					}
				}
			}
		}
		FVector RoadDirection = Facing.Vector();
		if (const auto* Cave = FindCave(Village.Cave))
		{
			FVector Entry;
			if (FindExpeditionGround(World, Region, Ground + FVector(Cave->Offset, 0), 305, Entry, 8200))
			{
				RoadDirection = (Entry - Ground).GetSafeNormal2D();
				const FRotator Mouth((Ground - Entry).GetSafeNormal2D().Rotation());
				if (auto* Entrance = AScalebornExpeditionSite::Place(World, Level, Entry, Mouth, Cave->Id, ESite::Entrance, Cave->Name))
				{
					GroundMesh(*Entrance, TEXT("/Game/Cave/Asset/Arch/A/SM_Arch_A"), {-100,0,0}, 90, FVector(.78), false);
					GroundMesh(*Entrance, TEXT("/Game/Cave/Asset/Boulder/B/SM_Boulder_B"), {-132,-190,0}, 32, FVector(.59));
					GroundMesh(*Entrance, TEXT("/Game/Cave/Asset/Boulder/C/SM_Boulder_C"), {-150,190,0}, 128, FVector(.51));
					if (FName(Cave->Id) == TEXT("SmugglerTunnels")) PlaceFjordsteadTunnelLantern(*Entrance, Region);
					if (IsRequired(*Cave))
					{
						Entrance->AddSign(Cave->Name, {-90,0,276});
						Entrance->AddLight({25,0,165}, FColor(255,199,117), 4400.f, 620.f);
						for (double Along : {.27, .49, .73})
						{
							FVector LampGround;
							const FVector Probe = FMath::Lerp(Ground, Entry, Along);
							if (!FindExpeditionGround(World, Region, Probe, 95, LampGround, 600)) continue;
							const FVector Local = Entrance->GetTransform().InverseTransformPosition(LampGround);
							GroundMesh(*Entrance, TEXT("/Game/Cave/Asset/FirePit/FirePit_B/SM_FirePit_B"), Local, 0, FVector(.5), false);
							Entrance->AddLight(Local + FVector(0,0,135), FColor(255,175,92), 5100.f, 660.f);
						}
					}
				}
			}
			else UE_LOG(LogTemp, Warning, TEXT("Scaleborn entrance placement failed for %s"), Cave->Name);
		}
		ScalebornCamps::Place(World, Level, Id, Ground, RoadDirection);
		Plaza->PrepareSettlementChange();
		if (Id == TEXT("GaleWatch") && Region == TEXT("NorthwestIsland")) PlaceGaleWatchCottage(*Plaza, Region);
	}
}

AScalebornExpeditionSite::AScalebornExpeditionSite()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("SiteRoot")));
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = .25f;
}

ACharacter* AScalebornExpeditionSite::GetResidentActor() const
{
	return LocalResident.Get();
}

void AScalebornExpeditionSite::SetResidentActor(ACharacter& Resident)
{
	LocalResident = &Resident;
}

void AScalebornExpeditionSite::PrepareSettlementChange()
{
	const auto* Change = FindSettlementChange(SiteId);
	if (!Change) return;
	const auto* Village = FindVillage(SiteId);
	if (!Village) return;

	const bool bSpring = Change->Feature == ESettlementFeature::Spring;
	const FVector SpringCandidates[] = {{425,85,0},{385,340,0},{-320,-360,0},{-610,-180,0},{680,-195,0},
		{1190,-145,0},{880,280,0},{445,420,0},{555,245,0},{-740,210,0}};
	const FVector BeaconCandidates[] = {{-580,-370,0},{-630,200,0},{410,480,0}};
	const FCollisionQueryParams FoundationQuery(SCENE_QUERY_STAT(SettlementFoundation), false, this);
	TOptional<FVector> FoundationFallback;
	for (const FVector Offset : bSpring ? MakeArrayView(SpringCandidates) : MakeArrayView(BeaconCandidates))
	{
		const FVector Desired = GetActorTransform().TransformPosition(Offset);
		FVector Ground;
		if (FindExpeditionGround(*GetWorld(), Village->Region, Desired, bSpring ? 150 : 90, Ground, 340)
			&& FVector::DistSquared2D(Ground, Desired) <= FMath::Square(270.0))
		{
			if (bSpring)
			{
				// Keep the basin rim level and above the ground at each corner of its foundation.
				double Highest = Ground.Z;
				double Lowest = Ground.Z;
				int32 SupportedCorners = 0;
				for (const FVector Corner : {FVector(-154,-107,0), FVector(-154,107,0), FVector(154,-107,0), FVector(154,107,0)})
				{
					const FVector Point = Ground + GetActorRotation().RotateVector(Corner * BasinScale);
					FHitResult Hit;
					if (GetWorld()->LineTraceSingleByObjectType(Hit, Point + FVector(0,0,160), Point - FVector(0,0,165),
						FCollisionObjectQueryParams(ECC_WorldStatic), FoundationQuery) && Hit.ImpactNormal.Z >= .65f)
					{
						Highest = FMath::Max(Highest, Hit.ImpactPoint.Z);
						Lowest = FMath::Min(Lowest, Hit.ImpactPoint.Z);
						++SupportedCorners;
					}
				}
				Ground.Z = Highest + 6.0;
				if (!FoundationFallback) FoundationFallback = Ground;
				if (GetWorld()->OverlapBlockingTestByChannel(Ground + FVector(0,0,88), GetActorQuat(), ECC_Pawn,
					FCollisionShape::MakeBox(FVector(164,118,56) * BasinScale))) continue;
				if (SupportedCorners < 4 || Highest - Lowest > 96.0) continue;
			}
			SettlementFeature = Ground;
			break;
		}
	}
	if (!SettlementFeature && FoundationFallback) SettlementFeature = *FoundationFallback + FVector(0,0,28);
	if (!SettlementFeature)
	{
		UE_LOG(LogTemp, Warning, TEXT("No ground for the settlement feature at %s"), Village->Name);
		return;
	}

	const FVector Local = GetActorTransform().InverseTransformPosition(*SettlementFeature);
	if (bSpring)
	{
		auto* Cube = ExpeditionAsset(TEXT("/Engine/BasicShapes/Cube"));
		auto* Stone = ExpeditionAsset<UMaterialInterface>(TEXT("/Game/Cave/Asset/StonePlate/C/MI_StonePlate_C"));
		if (Cube)
		{
			const auto Stonework = [&](FVector Center, FVector Size)
			{
				auto* Part = AddMesh(*Cube, FTransform(FRotator::ZeroRotator, Local + Center * BasinScale, Size * BasinScale / 100.0), true);
				if (Stone) Part->SetMaterial(0, Stone);
				return Part;
			};
			Stonework({0,0,-54}, {316,220,136})->ComponentTags.Add(TEXT("ScalebornSettlementFeatureBase"));
			for (const double Side : {-1.0, 1.0})
			{
				Stonework({0,Side * 97,23}, {316,26,55});
				Stonework({Side * 145,0,23}, {26,174,55});
			}
		}
	}
	else
	{
		if (auto* Brazier = GroundMesh(*this, TEXT("/Game/Cave/Asset/FirePit/FirePit_B/SM_FirePit_B"), Local, 0, FVector(.84)))
			Brazier->ComponentTags.Add(TEXT("ScalebornSettlementFeatureBase"));
	}
	if (const auto* Player = Cast<AScalebornPlayerController>(GetWorld()->GetFirstPlayerController())) RefreshSettlementChange(*Player);
}

void AScalebornExpeditionSite::RefreshSettlementChange(const AScalebornPlayerController& Player, FName Quest)
{
	if (Kind != ESite::Resident || !SettlementFeature) return;
	const auto* Change = FindSettlementChange(SiteId);
	if (!Change || (!Quest.IsNone() && Quest != Change->Quest)) return;
	const bool bRestored = IsSettlementRestored(*Change, Player);
	const auto* Village = FindVillage(SiteId);
	if (auto* Resident = Cast<AScalebornPopulationCharacter>(LocalResident.Get()))
	{
		Resident->SetResidentGreeting(bRestored ? Change->ResidentLine : Village->Clue);
	}
	if (!bRestored)
	{
		for (const auto& Actor : RestoredSettlementActors)
			if (Actor.IsValid()) Actor->Destroy();
		RestoredSettlementActors.Reset();
		return;
	}
	if (!RestoredSettlementActors.IsEmpty()) return;

	UWorld& World = *GetWorld();
	ULevel& Level = *GetLevel();
	const FRotator Facing = GetActorRotation();
	auto* Scene = Place(World, Level, *SettlementFeature, Facing, SiteId, ESite::Scenery, FString());
	if (!Scene) return;
	Scene->Tags.Add(TEXT("ScalebornSettlementRestored"));
	RestoredSettlementActors.Add(Scene);
	const auto LocalGround = [&](FVector Offset, double Footprint) -> TOptional<FVector>
	{
		const FVector Desired = Scene->GetActorTransform().TransformPosition(Offset);
		FVector Ground;
		if (FindExpeditionGround(World, Village->Region, Desired, Footprint, Ground, 290)
			&& FVector::DistSquared2D(Desired, Ground) <= FMath::Square(220.0)) return Ground;
		return {};
	};
	const auto ReturnResident = [&](FVector Offset, FName Id, const TCHAR* Name, const TCHAR* Greeting)
	{
		if (const auto Ground = LocalGround(Offset, 90))
		{
			const FRotator TowardSquare = (*SettlementFeature - *Ground).GetSafeNormal2D().Rotation();
			if (auto* Resident = SpawnExpeditionResident(World, Level, Id, Village->Region, *Ground, TowardSquare, Name, Greeting))
			{
				Resident->Tags.Add(TEXT("ScalebornReturningResident"));
				Resident->Tags.Add(SiteId);
				RestoredSettlementActors.Add(Resident);
				return true;
			}
		}
		return false;
	};
	const auto PlaceReturningResident = [&](TConstArrayView<FVector> Offsets, FName Id, const TCHAR* Name, const TCHAR* Greeting)
	{
		for (const FVector Offset : Offsets)
			if (ReturnResident(Offset, Id, Name, Greeting)) return;
		UE_LOG(LogTemp, Warning, TEXT("No walkable place for %s at %s"), Name, Village->Name);
	};
	if (Change->Feature == ESettlementFeature::Spring)
	{
		auto* Plane = ExpeditionAsset(TEXT("/Engine/BasicShapes/Plane"));
		auto* Water = ExpeditionAsset<UMaterialInterface>(TEXT("/Game/Scaleborn/Water/M_SB_SettlementSpring"));
		if (Plane && Water)
		{
			auto* Surface = Scene->AddMesh(*Plane, FTransform(FRotator::ZeroRotator, FVector(0,0,38), FVector(2.68,1.72,1) * BasinScale), false);
			Surface->SetMaterial(0, Water);
			Surface->ComponentTags.Add(TEXT("ScalebornSpringWater"));
		}
		if (const auto Ground = LocalGround({245,125,0}, 100))
		{
			const FVector At = Scene->GetActorTransform().InverseTransformPosition(*Ground);
			GroundMesh(*Scene, TEXT("/Game/Viking_Village/Meshes/Props/WoodBarrel_01a/SM_WoodBarrel_01a"), At, 14, FVector(.64), false);
			GroundMesh(*Scene, TEXT("/Game/Viking_Village/Meshes/Props/WickedBasket/SM_WickedBasket_01a"), At + FVector(80,-22,0), 36, FVector(.82), false);
		}
		const FVector WaterCarrierSpots[] = {{-170,260,0},{100,310,0},{-410,-290,0},{-520,-520,0},{-655,-110,0},{-480,450,0},{245,345,0}};
		PlaceReturningResident(WaterCarrierSpots, Change->ReturningResidentId, Change->ReturningResident, Change->ReturningGreeting);
		const FVector InnkeeperSpots[] = {{320,-75,0},{420,-180,0},{-325,425,0},{-670,185,0},{395,230,0}};
		PlaceReturningResident(InnkeeperSpots, TEXT("ThreeWells.Rana"), TEXT("Rana the Innkeeper"),
			TEXT("I put the big buckets out again. We have enough water for your dragon now."));
	}
	else
	{
		const double FlameHeight = 84;
		if (auto* Fire = ExpeditionAsset<UNiagaraSystem>(TEXT("/Game/Cave/VFX/Systems/NS_Braziers_Flame")))
		{
			auto* Flame = NewObject<UNiagaraComponent>(Scene);
			Flame->SetAsset(Fire);
			Flame->SetupAttachment(Scene->GetRootComponent());
			Flame->SetRelativeLocation({0,0,FlameHeight});
			Flame->ComponentTags.Add(TEXT("ScalebornTideBeaconFlame"));
			Scene->AddInstanceComponent(Flame);
			Flame->RegisterComponent();
			Flame->Activate();
		}
		auto* Sphere = ExpeditionAsset(TEXT("/Engine/BasicShapes/Sphere"));
		auto* FireGlow = ExpeditionAsset<UMaterialInterface>(TEXT("/Game/Scaleborn/FX/M_SB_FireJet"));
		if (Sphere && FireGlow)
		{
			auto* Embers = Scene->AddMesh(*Sphere, FTransform(FRotator::ZeroRotator, FVector(0,0,FlameHeight + 6), FVector(.48,.44,.24)), false);
			Embers->SetCastShadow(false);
			if (auto* Tint = Embers->CreateDynamicMaterialInstance(0, FireGlow))
			{
				Tint->SetVectorParameterValue(TEXT("HotColor"), FLinearColor(1.f, .32f, .035f));
				Tint->SetScalarParameterValue(TEXT("Glow"), 2.2f);
			}
		}
		Scene->AddLight({0,0,FlameHeight + 45}, FColor(255,149,63), 6000.f, 970.f);
		// The crates are scenery and can sit beside the brazier even when the outer table plot is occupied.
		FVector At(145,-125,0);
		const auto TableGround = LocalGround({300,-195,0}, 100);
		if (TableGround)
		{
			At = Scene->GetActorTransform().InverseTransformPosition(*TableGround);
			GroundMesh(*Scene, TEXT("/Game/Viking_Village/Meshes/Props/WoodTable/SM_WoodTable_01a"), At, 14, FVector(.78), false);
			At.Z += 60;
		}
		auto* Catch = GroundMesh(*Scene, TEXT("/Game/Viking_Village/Meshes/Props/FoodStorage/SM_FishWoodContainer_01a"), At, 22, FVector(.64), false);
		if (Catch) Catch->ComponentTags.Add(TEXT("ScalebornReturnedCatch"));
		const FVector DeckhandSpots[] = {{180,-345,0},{-230,-195,0},{0,250,0}};
		PlaceReturningResident(DeckhandSpots, Change->ReturningResidentId, Change->ReturningResident, Change->ReturningGreeting);
	}
}

AScalebornExpeditionSite* AScalebornExpeditionSite::Place(UWorld& World, ULevel& Level, FVector At, FRotator Facing,
	FName Id, ESite Type, const FString& Label)
{
	FActorSpawnParameters Spawn;
	Spawn.OverrideLevel = &Level;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto* Site = World.SpawnActor<AScalebornExpeditionSite>(At, Facing, Spawn);
	if (!Site) return nullptr;
	Site->SiteId = Id;
	Site->Kind = Type;
	Site->SiteLabel = Label;
	Site->Tags.Add(TEXT("ScalebornExpedition"));
	Site->Tags.Add(Id);
	const bool bTrack = Type == ESite::Resident || Type == ESite::Abandoned || Type == ESite::Entrance || Type == ESite::Hazard;
	Site->SetActorTickEnabled(bTrack);
	return Site;
}

UStaticMeshComponent* AScalebornExpeditionSite::AddMesh(UStaticMesh& Mesh, const FTransform& Local, bool bCollides)
{
	auto* Part = NewObject<UStaticMeshComponent>(this);
	Part->SetStaticMesh(&Mesh);
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetCollisionProfileName(bCollides ? FName(TEXT("BlockAll")) : FName(TEXT("NoCollision")));
	Part->SetCollisionEnabled(bCollides ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	Part->SetGenerateOverlapEvents(false);
	Part->SetCanEverAffectNavigation(bCollides);
	Part->SetupAttachment(GetRootComponent());
	Part->SetRelativeTransform(Local);
	AddInstanceComponent(Part);
	Part->RegisterComponent();
	return Part;
}

void AScalebornExpeditionSite::AddLight(FVector Local, FColor Color, float Intensity, float Radius)
{
	auto* Light = NewObject<UPointLightComponent>(this);
	Light->SetIntensity(Intensity);
	Light->SetAttenuationRadius(Radius);
	Light->SetLightColor(Color);
	Light->SetCastShadows(false);
	Light->SetupAttachment(GetRootComponent());
	Light->SetRelativeLocation(Local);
	AddInstanceComponent(Light);
	Light->RegisterComponent();
}

void AScalebornExpeditionSite::AddSign(const FString& Label, FVector Local)
{
	auto* Sign = NewObject<UTextRenderComponent>(this);
	Sign->SetText(FText::FromString(Label));
	Sign->SetHorizontalAlignment(EHTA_Center);
	Sign->SetWorldSize(24.f);
	Sign->SetTextRenderColor(FColor(234,218,171));
	Sign->SetupAttachment(GetRootComponent());
	Sign->SetRelativeLocation(Local);
	AddInstanceComponent(Sign);
	Sign->RegisterComponent();
}

void AScalebornExpeditionSite::ResetInteriors(ACharacter& Rider)
{
	for (TActorIterator<AScalebornExpeditionSite> Site(Rider.GetWorld()); Site; ++Site)
	{
		if (!Site->InteriorEntry) continue;
		const FVector Offset = *Site->InteriorEntry - Rider.GetActorLocation();
		const bool bInside = FMath::Abs(Offset.Z) < 950.0 && Offset.SizeSquared2D() < FMath::Square(9000.0);
		if (!bInside || Site->SendOutside(Rider)) Site->RetireInterior();
	}
}

void AScalebornExpeditionSite::RetireInterior()
{
	for (const auto& Actor : InteriorActors)
		if (Actor.IsValid()) Actor->Destroy();
	InteriorActors.Reset();
	InteriorEnemies.Reset();
	InteriorEntry.Reset();
}

AScalebornExpeditionPool::AScalebornExpeditionPool()
{
	PoolBounds = CreateDefaultSubobject<UBoxComponent>(TEXT("PoolBounds"));
	PoolBounds->InitBoxExtent(FVector(20));
	PoolBounds->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	PoolBounds->SetGenerateOverlapEvents(true);
	PoolBounds->SetCanEverAffectNavigation(false);
	SetRootComponent(PoolBounds);
	GetBrushComponent()->SetupAttachment(PoolBounds);
	GetBrushComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	bWaterVolume = true;
	bPhysicsOnContact = true;
	Priority = 20;
	FluidFriction = .8f;
	// The grotto's water plane is at the top of the box.
	Tags.Add(TEXT("ScalebornWaterOffset=0"));
}

void AScalebornExpeditionPool::SetPoolExtent(FVector Extent)
{
	PoolBounds->SetBoxExtent(Extent);
}

void AScalebornExpeditionPool::EndPlay(const EEndPlayReason::Type Reason)
{
	TArray<UPrimitiveComponent*> Occupants;
	if (Reason == EEndPlayReason::Destroyed || Reason == EEndPlayReason::RemovedFromWorld)
	{
		// The engine refreshes a physics volume's brush overlaps. This pool uses a box instead.
		PoolBounds->GetOverlappingComponents(Occupants);
		PoolBounds->SetGenerateOverlapEvents(false);
		PoolBounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	Super::EndPlay(Reason);

	for (UPrimitiveComponent* Component : Occupants)
		if (IsValid(Component) && Component->GetShouldUpdatePhysicsVolume()) Component->UpdatePhysicsVolume(true);
}

AScalebornWarCamp* ScalebornExpedition::PlaceRoadCamp(UWorld& World, FName Region)
{
	const auto* Coast = World.GetSubsystem<UScalebornReferenceCoast>();
	const auto* Village = FindVillage(ScalebornCamps::ApproachForRegion(Region));
	if (!Coast || !Coast->IsInstalled() || !Village) return nullptr;
	const FVector Center = ScalebornWorldLayout::RegionCenter(Region);
	FVector Ground;
	if (!FindExpeditionGround(World, Region, Center + FVector(Village->Offset,0), 510., Ground, 18000.)) return nullptr;
	FVector Along = FRotator(0,Village->Yaw,0).Vector();
	FVector Entrance;
	if (const auto* Cave = FindCave(Village->Cave); Cave &&
		FindExpeditionGround(World, Region, Ground + FVector(Cave->Offset,0), 305., Entrance, 8200.))
		Along = (Entrance - Ground).GetSafeNormal2D();
	return ScalebornCamps::Place(World, *World.PersistentLevel, Village->Id, Ground, Along);
}

void ScalebornExpedition::PlaceRegion(UWorld& World, ULevel& Level, FName Region)
{
	if (Region == TEXT("NortheastReach"))
		PlaceFjordsteadPierLights(World, Level);
	if (Region == TEXT("DragonCave"))
		ScalebornCamps::Place(World, Level, Region, ScalebornWorldLayout::RegionCenter(Region), FVector::ForwardVector);
	for (const FVillage& Village : Villages::All)
		if (Region == Village.Region) CreateVillage(World, Level, Village);
}

void ScalebornExpedition::RefreshSettlementChanges(const AScalebornPlayerController& Player, FName Quest)
{
	for (TActorIterator<AScalebornExpeditionSite> Site(Player.GetWorld()); Site; ++Site)
		Site->RefreshSettlementChange(Player, Quest);
}

void ScalebornExpedition::AppendMapMarkers(const AScalebornPlayerController& Player, TArray<FScalebornMapMarker>& Markers)
{
	ScalebornCamps::AppendMarkers(Player, Markers);
	for (const FVillage& Village : Villages::All)
		if (const auto Location = Player.GetExpeditionDiscovery(Village.Id); Location.IsSet())
			Markers.Add({EScalebornMapMarkerKind::Settlement, Village.Name, *Location});
	for (const FCave& Cave : Caves::All)
		if (const auto Location = Player.GetExpeditionDiscovery(Cave.Id); Location.IsSet())
			Markers.Add({EScalebornMapMarkerKind::Cave, Cave.Name, *Location});
}

FString ScalebornExpedition::Journal(const AScalebornPlayerController& Player)
{
	FString Journal;
	for (const FVillage& Village : Villages::All)
	{
		const int32 State = Player.GetExpeditionSteps(Village.Id);
		if (!(State & Started)) continue;
		const auto* Cave = FindCave(Village.Cave);
		const bool bComplete = (State & TurnedIn) || (Cave && (Player.GetExpeditionSteps(Cave->Id) & Complete));
		const TCHAR* Clue = Cave && (Player.GetExpeditionSteps(Cave->Id) & Complete) ? Cave->Reward : Village.Clue;
		if (!Journal.IsEmpty()) Journal += TEXT("\n\n");
		Journal += FString::Printf(TEXT("%s  %s\n%s"), Village.Name, bComplete ? TEXT("Complete") : TEXT("Active"), Clue);
		if (const auto* Change = FindSettlementChange(Village.Id); Change && IsSettlementRestored(*Change, Player))
			Journal += FString::Printf(TEXT("\n%s"), Change->JournalLine);
	}
	const int32 Ledger = Player.GetExpeditionSteps(TEXT("SmugglersLedger"));
	if ((Player.GetExpeditionSteps(TEXT("SmugglerTunnels")) & Complete) && !(Ledger & Complete))
	{
		Journal += Ledger & TurnedIn
			? TEXT("\n\nThe Smugglers' Ledger  Active\nBring the marked page to Mara at Tidemark.")
			: TEXT("\n\nThe Smugglers' Ledger  Active\nShow the ledger to Anwen at Keelwick.");
	}
	ScalebornCamps::AppendJournal(Player, Journal);
	return Journal;
}

FString AScalebornExpeditionSite::GetUsePrompt() const
{
	switch (Kind)
	{
	case ESite::CampRack:
		if (const auto* Camp = Cast<AScalebornWarCamp>(GetOwner())) return Camp->LootPrompt(Step);
		return {};
	case ESite::Service:
		if (const auto* World = GetWorld(); World && HasSpringInn(SiteId, Cast<AScalebornPlayerController>(World->GetFirstPlayerController())))
			return TEXT("E / Y  Rest at the spring inn");
		return TEXT("E / Y  ") + SiteLabel;
	case ESite::Resident:
	case ESite::Abandoned:
	case ESite::Mechanism:
		return TEXT("E / Y  ") + SiteLabel;
	case ESite::Entrance:
		return TEXT("E / Y  Enter ") + SiteLabel;
	case ESite::Exit:
		return TEXT("E / Y  Return outside");
	case ESite::Cache:
	case ESite::Reward:
		return TEXT("E / Y  Inspect ") + SiteLabel;
	default:
		return {};
	}
}

AScalebornExpeditionSite* AScalebornExpeditionSite::FindNearby(const ACharacter& Rider)
{
	const FVector Feet = Rider.GetActorLocation() - FVector::UpVector * Rider.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FRotator Look(0, Rider.GetControlRotation().Yaw, 0);
	double Best = FMath::Square(270.0);
	AScalebornExpeditionSite* Found = nullptr;
	for (TActorIterator<AScalebornExpeditionSite> It(Rider.GetWorld()); It; ++It)
	{
		if (It->Kind == ESite::Hazard || It->Kind == ESite::Scenery) continue;
		FVector Focus = It->GetActorLocation();
		if (const ACharacter* Resident = It->LocalResident.Get())
		{
			const FVector Contact = Resident->GetActorLocation() - FVector::UpVector * Resident->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			if (FVector::DistSquared2D(Contact, Feet) < FVector::DistSquared2D(Focus, Feet)) Focus = Contact;
		}
		const FVector Offset = Focus - Feet;
		const double Distance = Offset.SizeSquared();
		if (Distance >= Best || FMath::Abs(Offset.Z) > 150.0
			|| (Distance > FMath::Square(90.0) && FVector::DotProduct(Offset.GetSafeNormal2D(), Look.Vector()) < .25)) continue;
		Best = Distance;
		Found = *It;
	}
	return Found;
}

void AScalebornExpeditionSite::Discover(AScalebornPlayerController& Player) const
{
	if (Kind != ESite::Resident && Kind != ESite::Abandoned && Kind != ESite::Entrance) return;
	const FVector Location = GetActorLocation();
	if (!Player.DiscoverExpeditionSite(SiteId, Location)) return;
	const auto* Village = FindVillage(SiteId);
	ExpeditionNotice(Player, TEXT("Discovered"), Village ? Village->Name : *SiteLabel);
}

void AScalebornExpeditionSite::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	auto* Player = Cast<AScalebornPlayerController>(GetWorld()->GetFirstPlayerController());
	auto* Traveller = Player && !Player->IsControllingDragon() ? Cast<ACharacter>(Player->GetPawn()) : nullptr;
	if (!Traveller) return;
	const FVector Offset = Traveller->GetActorLocation() - GetActorLocation();
	if (Kind == ESite::Hazard)
	{
		const double Now = GetWorld()->GetTimeSeconds();
		const bool bVenting = FMath::Fmod(Now + Step * .42, 4.2) < 1.34;
		if (auto* Glow = FindComponentByClass<UPointLightComponent>()) Glow->SetIntensity(bVenting ? 10500.0f : 650.0f);
		if (bVenting && Now >= NextDamage && Offset.SizeSquared2D() < FMath::Square(365.0) && FMath::Abs(Offset.Z) < 230.0)
		{
			NextDamage = Now + .7;
			UGameplayStatics::ApplyDamage(Traveller, 20.f, nullptr, this, UDamageType::StaticClass());
		}
		return;
	}
	const double Radius = Kind == ESite::Entrance ? 475.0 : 1350.0;
	if (FMath::Abs(Offset.Z) < 660.0 && Offset.SizeSquared2D() < FMath::Square(Radius)) Discover(*Player);
}

bool AScalebornExpeditionSite::MoveRider(ACharacter& Rider, FVector Feet, FRotator Facing) const
{
	const auto* Capsule = Rider.GetCapsuleComponent();
	const FVector Destination = Feet + FVector::UpVector * (Capsule->GetScaledCapsuleHalfHeight() + 6.0);
	if (GetWorld()->OverlapBlockingTestByChannel(Destination, FQuat::Identity, ECC_Pawn,
		FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight()),
		FCollisionQueryParams(SCENE_QUERY_STAT(ExpeditionArrival), false, &Rider))) return false;
	Rider.GetCharacterMovement()->StopMovementImmediately();
	if (!Rider.TeleportTo(Destination, Facing, false, true)) return false;
	Rider.GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	if (auto* Controller = Rider.GetController()) Controller->SetControlRotation(Facing);
	return true;
}

bool AScalebornExpeditionSite::SendOutside(ACharacter& Rider) const
{
	const auto* Cave = FindCave(SiteId);
	const auto* Village = Cave ? FindVillage(Cave->Village) : nullptr;
	if (!Village) return false;
	const FVector Heading = GetActorForwardVector();
	for (const double Dist : {195.0, 390.0, 625.0})
	{
		FVector Ground;
		if (FindExpeditionGround(*GetWorld(), Village->Region, GetActorLocation() + Heading * Dist, 76, Ground, 620.0)
			&& MoveRider(Rider, Ground, Heading.Rotation())) return true;
	}
	return false;
}

namespace
{
	bool IsBranka(const AScalebornPopulationCharacter& Resident)
	{
		return Resident.GetPopulationId() == TEXT("Emberforge") && Resident.GetPopulationRegion() == TEXT("VolcanoLand");
	}

	const TCHAR* VolcanicApproachFact(const AScalebornPopulationCharacter& Resident)
	{
		if (!IsBranka(Resident)) return nullptr;
		const ULevel* Level = Resident.GetLevel();
		const UWorld* World = Resident.GetWorld();
		const auto* Coast = World ? World->GetSubsystem<UScalebornReferenceCoast>() : nullptr;
		if (Coast && Coast->HasVolcanicGravel() && Level && Level->Actors.ContainsByPredicate([](const AActor* Actor)
		{
			return IsValid(Actor) && Actor->ActorHasTag(TEXT("ScalebornVolcanicDressing"))
				&& Actor->ActorHasTag(TEXT("BurnedTree"));
		}))
			return TEXT("A short gravel path runs through the burned trees on the plateau outside the Roman Volcanic Temple.");
		return nullptr;
	}
}

FString ScalebornExpedition::AuthoredResidentAnswer(const AScalebornPopulationCharacter& Resident, EResidentQuestion Question)
{
	if (Question == EResidentQuestion::Hazards)
		return IsBranka(Resident) ? TEXT("The vents beneath Emberforge pulse. Keep clear of the plumes while they're active.")
			: TEXT("I don't have a warning I can vouch for.");
	if (Question == EResidentQuestion::Local)
		if (const TCHAR* Fact = VolcanicApproachFact(Resident)) return Fact;
	return Resident.GetResidentGreeting();
}

void ScalebornExpedition::AppendResidentFacts(const AScalebornPopulationCharacter& Resident,
	const AScalebornPlayerController& Player, TArray<FString>& Facts)
{
	const FName Id = Resident.GetPopulationId();
	const FVillage* Village = FindVillage(Id);
	const TCHAR* Voice = Village ? Village->ResidentVoice : TEXT("");
	if (!Village)
	{
		const auto* Return = MakeArrayView(SettlementChanges).FindByPredicate([Id](const FSettlementChange& Change)
		{
			return Id == Change.ReturningResidentId;
		});
		if (Return)
		{
			Village = FindVillage(Return->Village);
			Voice = Return->ReturningVoice;
		}
		else if (Id == TEXT("ThreeWells.Rana"))
		{
			Village = FindVillage(TEXT("ThreeWells"));
			Voice = TEXT("Rana runs the inn. She is hospitable and speaks in practical terms about resting and watering dragons.");
		}
	}
	if (!Village || Resident.GetPopulationRegion() != Village->Region) return;

	Facts.Add(FString::Printf(TEXT("Character: %s lives in %s. %s"), *Resident.GetPopulationName(), Village->Name, Voice));
	if (const TCHAR* Fact = VolcanicApproachFact(Resident)) Facts.Add(FString(TEXT("Local landmark: ")) + Fact);
	if (const auto* Change = FindSettlementChange(Village->Id); Change && IsSettlementRestored(*Change, Player))
		Facts.Add(FString(TEXT("Current settlement: ")) + Change->JournalLine);
	if (const auto* Cave = FindCave(Village->Cave); Cave && (Player.GetExpeditionSteps(Cave->Id) & Complete))
		Facts.Add(FString::Printf(TEXT("Verified progress: Scarlett has completed the local expedition to %s."), Cave->Name));
	else if (Village->Cache[0] && (Player.GetExpeditionSteps(Village->Id) & TurnedIn))
		Facts.Add(FString::Printf(TEXT("Verified progress: Scarlett returned %s to %s."), Village->Cache, Village->Name));
}

bool AScalebornExpeditionSite::Use(ACharacter& Rider)
{
	auto* Player = Cast<AScalebornPlayerController>(Rider.GetController());
	if (!Player || Player->IsControllingDragon() || !Rider.GetCharacterMovement()->IsMovingOnGround()) return false;
	if (Kind == ESite::CampRack)
	{
		auto* Camp = Cast<AScalebornWarCamp>(GetOwner());
		return Camp && Camp->Loot(Rider, Step);
	}
	const int32 State = Player->GetExpeditionSteps(SiteId);
	if (Kind == ESite::Service)
	{
		const auto* Village = FindVillage(SiteId);
		if (!Village) return false;
		if (Village->Service == EVillageService::Supply) return Player->OpenSettlementShop(FString(Village->Name) + TEXT(" Trading Post"));
		if (Village->Service == EVillageService::Hearth || Village->Service == EVillageService::Inn)
			Player->GetFabGameplay()->RestoreAtCamp();
		if (auto* Actions = Rider.FindComponentByClass<UScalebornRiderActionComponent>()) Actions->ResupplyFirearms();
		if (HasSpringInn(SiteId, Player))
		{
			const bool bDragonTended = TendNearbyDragon(Rider);
			ExpeditionNotice(*Player, TEXT("Three Wells Inn"), bDragonTended ? TEXT("Rested and resupplied. Your dragon drank at the trough and recovered its health.")
				: TEXT("Rested and resupplied. Land your dragon near the inn so we can water it."));
		}
		else Player->ClientMessage(Village->Service == EVillageService::Smith ? TEXT("Ammunition replenished") : TEXT("Rested and resupplied"));
		return true;
	}
	if (Kind == ESite::Resident || Kind == ESite::Abandoned)
	{
		const auto* Village = FindVillage(SiteId);
		if (!Village) return false;
		auto* Resident = Cast<AScalebornPopulationCharacter>(GetResidentActor());
		if (Resident) Resident->Talk(Rider);
		Discover(*Player);
		Player->SetExpeditionSteps(SiteId, State | Started);
		const auto* Cave = FindCave(Village->Cave);
		const TCHAR* NoticeTitle = Village->Resident[0] ? Village->Resident : Village->Name;
		const TCHAR* NoticeLine = Village->Clue;
		if (SiteId == TEXT("Keelwick") && (Player->GetExpeditionSteps(TEXT("SmugglerTunnels")) & Complete)
			&& !(Player->GetExpeditionSteps(TEXT("SmugglersLedger")) & TurnedIn))
		{
			Player->SetExpeditionSteps(TEXT("SmugglersLedger"), TurnedIn);
			NoticeLine = TEXT("This ledger names the tide houses. Take the marked page to Mara at Tidemark.");
		}
		else if (SiteId == TEXT("Tidemark") && Player->GetExpeditionSteps(TEXT("SmugglersLedger")) == TurnedIn)
		{
			Player->SetExpeditionSteps(TEXT("SmugglersLedger"), TurnedIn | Complete);
			NoticeLine = TEXT("These are the names of the families who kept the boats safe. I'll see that they get their share.");
		}
		else if (const auto* Change = FindSettlementChange(SiteId); Change && IsSettlementRestored(*Change, *Player))
		{
			NoticeLine = Change->ResidentLine;
		}
		else if ((State & TurnedIn) || (Cave && (Player->GetExpeditionSteps(Cave->Id) & Complete)))
		{
			NoticeTitle = Village->Name;
			NoticeLine = Cave ? Cave->Reward : TEXT("You brought it home. Thank you, Scarlett.");
		}
		ExpeditionNotice(*Player, NoticeTitle, NoticeLine);
		if (Resident) Player->OpenResidentDialogue(*Resident, NoticeLine);
		return true;
	}
	if (Kind == ESite::Cache)
	{
		if (!(State & Started)) Player->ClientMessage(TEXT("Someone nearby may know what this is."));
		else if (State & TurnedIn) Player->ClientMessage(TEXT("Already recovered"));
		else
		{
			Player->SetExpeditionSteps(SiteId, State | TurnedIn);
			Player->AwardTradeCredit();
			Player->ClientMessage(TEXT("Recovered ") + SiteLabel);
		}
		return true;
	}
	const auto* Cave = FindCave(SiteId);
	if (!Cave) return false;
	if (Kind == ESite::Entrance)
	{
		Discover(*Player);
		const int32 VillageState = Player->GetExpeditionSteps(Cave->Village);
		if (IsRequired(*Cave) && !(VillageState & Started))
		{
			const auto* Village = FindVillage(Cave->Village);
			ExpeditionNotice(*Player, Cave->Name, Village ? FString::Printf(TEXT("The seal is closed. Speak with %s in %s."), Village->Resident, Village->Name)
				: TEXT("The seal is closed."));
			return true;
		}
		Player->SetExpeditionSteps(Cave->Village, VillageState | Started);
		if ((!InteriorEntry && !BuildInterior()) || !MoveRider(Rider, *InteriorEntry, FRotator::ZeroRotator))
		{
			Player->ClientMessage(TEXT("The passage is blocked"));
			return true;
		}
		ExpeditionNotice(*Player, Cave->Name, Cave->Clue);
		return true;
	}
	if (Kind == ESite::Exit)
	{
		if (const auto* Entrance = ParentSite.Get())
		{
			if (!Entrance->SendOutside(Rider)) Player->ClientMessage(TEXT("The exit is obstructed"));
		}
		return true;
	}
	const int32 Mechanisms = Cave->Style == ECaveStyle::Cistern ? 3 : Cave->Style == ECaveStyle::Sanctuary ? 2 : 0;
	if (Kind == ESite::Mechanism)
	{
		const int32 Predecessors = (1 << Step) - 1;
		if (State & (1 << Step)) Player->ClientMessage(TEXT("This mechanism is already open"));
		else if ((State & Predecessors) != Predecessors) Player->ClientMessage(Cave->Clue);
		else
		{
			Player->SetExpeditionSteps(SiteId, State | (1 << Step));
			Player->ClientMessage(TEXT("Stone shifts deeper inside the cave"));
		}
		return true;
	}
	if (Kind != ESite::Reward) return false;
	if (State & Complete)
	{
		Player->ClientMessage(Cave->Reward);
		return true;
	}
	const int32 Required = (1 << Mechanisms) - 1;
	if ((State & Required) != Required)
	{
		Player->ClientMessage(Cave->Clue);
		return true;
	}
	if (const auto* Entrance = ParentSite.Get())
	{
		const bool bOpposed = Entrance->InteriorEnemies.ContainsByPredicate([](const TWeakObjectPtr<AActor>& Enemy)
		{
			if (const auto* Boss = Cast<AScalebornWorldBoss>(Enemy.Get())) return Boss->GetHealth() > 0.f;
			if (const auto* Guard = Cast<AScalebornBeachSentry>(Enemy.Get())) return Guard->GetHealth() > 0.f;
			return false;
		});
		if (bOpposed)
		{
			Player->ClientMessage(TEXT("Deal with the guardians before breaking the seal"));
			return true;
		}
	}
	Player->SetExpeditionSteps(SiteId, State | Complete);
	Player->AwardTradeCredit();
	ExpeditionNotice(*Player, Cave->Name, Cave->Reward);
	if (IsRequired(*Cave))
	{
		if (const auto* Entrance = ParentSite.Get())
			Entrance->SendOutside(Rider);
	}
	return true;
}

bool AScalebornExpeditionSite::BuildInterior()
{
	const auto* Cave = FindCave(SiteId);
	auto* Cube = ExpeditionAsset(TEXT("/Engine/BasicShapes/Cube"));
	if (!Cave || !Cube) return false;
	TArray<FIntPoint> Cells;
	FIntPoint End = FIntPoint::ZeroValue;
	TArray<FIntPoint> Switches;
	TArray<FIntPoint> Guards;
	FColor LightColor(218, 177, 112);
	switch (Cave->Style)
	{
	case ECaveStyle::Ice:
		Cells = {{0,0},{1,0},{2,0},{2,-1},{2,-2},{3,-2},{4,-2},{2,1},{3,1},{4,1},{4,0},{5,0},{5,1},{6,0}};
		End = {6,0}; Guards = {{4,1},{5,0}}; LightColor = FColor(103,192,255);
		break;
	case ECaveStyle::Lava:
		Cells = {{0,0},{1,0},{2,0},{3,0},{4,0},{5,0},{1,1},{1,2},{2,2},{3,2},{4,2},{4,1}};
		End = {5,0}; LightColor = FColor(255,122,64);
		break;
	case ECaveStyle::Sanctuary:
		Cells = {{0,0},{1,0},{2,0},{2,-1},{2,-2},{2,1},{2,2},{3,0},{4,0},{4,1},{5,0}};
		End = {5,0}; Switches = {{2,-2},{2,2}}; LightColor = FColor(119,227,176);
		break;
	case ECaveStyle::Grotto:
		Cells = {{0,0},{1,0},{2,0},{3,0},{4,0},{5,0},{1,-1},{1,-2},{2,-2},{3,-2},{4,-2},{4,-1},{5,1}};
		End = {5,1}; LightColor = FColor(71,183,209);
		break;
	case ECaveStyle::Tunnel:
		Cells = {{0,0},{1,0},{1,-1},{2,-1},{3,-1},{4,-1},{1,1},{2,1},{3,1},{4,1},{4,0},{5,0},{5,-1},{6,0}};
		End = {6,0}; Guards = {{2,1},{4,-1}}; LightColor = FColor(192,165,94);
		break;
	case ECaveStyle::Tide:
		Cells = {{0,0},{1,0},{1,1},{2,1},{3,1},{3,2}};
		End = {3,2}; LightColor = FColor(128,213,202);
		break;
	case ECaveStyle::Cistern:
		Cells = {{0,0},{1,0},{2,0},{2,1},{3,1},{4,1},{2,-1},{3,-1},{4,-1},{4,0},{5,0},{6,0},{6,1}};
		End = {6,1}; Switches = {{2,1},{4,-1},{4,1}}; Guards = {{3,-1},{5,0}}; LightColor = FColor(108,183,232);
		break;
	case ECaveStyle::Undercroft:
		Cells = {{0,0},{1,0},{2,0},{2,-1},{3,-1},{4,-1},{4,0},{4,1},{5,-1},{5,0},{5,1},{6,-1},{6,0},{6,1},{7,0}};
		End = {7,0}; Guards = {{2,0}}; LightColor = FColor(135,162,255);
		break;
	}

	UWorld& World = *GetWorld();
	ULevel& Level = *GetLevel();
	const FVector Origin(GetActorLocation().X, GetActorLocation().Y, FMath::Max(68000.0, GetActorLocation().Z + 14000.0));
	constexpr double CellWidth = 930.0;
	constexpr double RoomHeight = 585.0;
	const auto CellAt = [](FIntPoint Cell) { return FVector(Cell.X * CellWidth, Cell.Y * CellWidth, 0); };
	auto* Interior = Place(World, Level, Origin, FRotator::ZeroRotator, SiteId, ESite::Exit, TEXT("Exit"));
	if (!Interior) return false;
	InteriorActors.Add(Interior);
	Interior->SetParentSite(*this);
	Interior->SetActorLocation(Origin - FVector(322, 0, 0));
	const FVector BaseShift(322, 0, 0);
	const TCHAR* StonePath = Cave->Style == ECaveStyle::Sanctuary || Cave->Style == ECaveStyle::Undercroft
		? TEXT("/Game/Cave/Asset/Ground/SM_TempleFloor") : TEXT("/Game/Cave/Asset/RockWall/A/SM_RockWall_A");
	auto* Stone = ExpeditionAsset(StonePath);
	auto* WallMaterial = Stone ? Stone->GetMaterial(0) : nullptr;
	const auto Box = [&](FVector At, FVector Size, bool bCollision = true)
	{
		auto* Part = Interior->AddMesh(*Cube, FTransform(FRotator::ZeroRotator, BaseShift + At, Size / 100.0), false);
		if (WallMaterial) Part->SetMaterial(0, WallMaterial);
		if (bCollision)
		{
			auto* Collision = NewObject<UBoxComponent>(Interior);
			Collision->InitBoxExtent(Size * .5);
			Collision->SetCollisionProfileName(TEXT("BlockAll"));
			Collision->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			Collision->SetGenerateOverlapEvents(false);
			Collision->SetupAttachment(Interior->GetRootComponent());
			Collision->SetRelativeLocation(BaseShift + At);
			Interior->AddInstanceComponent(Collision);
			Collision->RegisterComponent();
		}
		return Part;
	};
	const FIntPoint Neighbors[] = {{1,0},{-1,0},{0,1},{0,-1}};
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const FIntPoint Cell = Cells[Index];
		const FVector Center = CellAt(Cell);
		const bool bPool = Cave->Style == ECaveStyle::Grotto && Cell.Y == -2;
		const double Floor = bPool ? -280.0 : 0.0;
		Box(Center + FVector(0,0,Floor - 38), {CellWidth,CellWidth,76});
		Box(Center + FVector(0,0,RoomHeight + 30), {CellWidth,CellWidth,60});
		for (FIntPoint SideOffset : Neighbors)
		{
			if (Cells.Contains(Cell + SideOffset)) continue;
			const FVector Border(SideOffset.X * CellWidth * .5, SideOffset.Y * CellWidth * .5, (RoomHeight + Floor) * .5);
			Box(Center + Border, FVector(SideOffset.X ? 90.0 : CellWidth, SideOffset.Y ? 90.0 : CellWidth, RoomHeight - Floor));
		}
		if (Index % 2 == 0 || Cell == End)
		{
			const FVector Edge = Center + FVector(80,(Index % 4 == 0 ? -1.0 : 1.0) * 290,0);
			GroundMesh(*Interior, TEXT("/Game/Cave/Asset/FirePit/FirePit_B/SM_FirePit_B"), BaseShift + Edge, 0, FVector(.64), false);
			Interior->AddLight(BaseShift + Edge + FVector(0,0,120), LightColor, 6500.f, 1020.f);
		}
		if (Index > 0 && Index % 3 != 0 && Cell != End && !bPool)
		{
			const FVector Edge = Center + FVector(-280, (Index % 2 ? 1.0 : -1.0) * 355, 0);
			GroundMesh(*Interior, TEXT("/Game/Cave/Asset/Rock/D/SM_Rock_D"), BaseShift + Edge, Index * 54, FVector(.53), false);
		}
	}
	// A low shelf gives the flooded branch a walkable transition at either end.
	if (Cave->Style == ECaveStyle::Grotto)
	{
		for (const FIntPoint PoolEntry : {FIntPoint(1,-2), FIntPoint(4,-2)})
		{
			const FVector Tile = CellAt(PoolEntry);
			for (int32 Index = 0; Index < 7; ++Index)
			{
				const double Height = 39.0 * (7 - Index);
				Box(Tile + FVector(0,420 - Index * 62, -280 + Height * .5), {390,63,Height});
			}
		}
		FActorSpawnParameters WaterSpawn;
		WaterSpawn.OverrideLevel = &Level;
		WaterSpawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (auto* Pool = World.SpawnActor<AScalebornExpeditionPool>(Origin + FVector(2.5 * CellWidth,-2.0 * CellWidth,-149),
			FRotator::ZeroRotator, WaterSpawn))
		{
			Pool->SetPoolExtent(FVector(2.0 * CellWidth - 45.0,CellWidth * .5 - 43.0,131));
			InteriorActors.Add(Pool);
		}
		if (auto* Water = ExpeditionAsset<UMaterialInterface>(TEXT("/Game/Scaleborn/Water/MI_SB_Ocean_Clear")))
		{
			for (int32 X = 1; X <= 4; ++X)
				Box(CellAt({X,-2}) + FVector(0,0,-18), {CellWidth,CellWidth,3}, false)->SetMaterial(0, Water);
		}
	}
	if (Cave->Style == ECaveStyle::Tide)
	{
		const FVector Ledge = CellAt({1,0});
		Box(Ledge + FVector(0,160,49), {CellWidth,300,98});
	}
	for (int32 Index = 0; Index < Switches.Num(); ++Index)
	{
		const TCHAR* Labels[] = {TEXT("Turn the spring wheel"), TEXT("Open the lower sluice"), TEXT("Open the upper sluice")};
		const FString Label = Cave->Style == ECaveStyle::Cistern ? Labels[Index]
			: Index == 0 ? TEXT("Turn the oldest stone") : TEXT("Turn the river stone");
		if (auto* Mechanism = Place(World, Level, Origin + CellAt(Switches[Index]), FRotator(0,90,0), SiteId, ESite::Mechanism, Label))
		{
			Mechanism->SetStep(Index);
			InteriorActors.Add(Mechanism);
			GroundMesh(*Mechanism, TEXT("/Game/Cave/Asset/Sculpt/A/SM_Sculpt_A"), {-58,90,0}, 35, FVector(.44), false);
			Mechanism->AddLight({0,0,165}, FColor(81,204,231), 6400.f, 380.f);
		}
	}
	if (Cave->Style == ECaveStyle::Lava)
	{
		for (int32 Index = 2; Index <= 4; ++Index)
		{
			if (auto* Vent = Place(World, Level, Origin + CellAt({Index,0}), FRotator::ZeroRotator, SiteId, ESite::Hazard, TEXT("Vent")))
			{
				Vent->SetStep(Index);
				InteriorActors.Add(Vent);
				Vent->AddLight({0,0,62}, FColor(255,71,22), 10500.f, 490.f);
			}
		}
	}

	const auto* Player = Cast<AScalebornPlayerController>(World.GetFirstPlayerController());
	const bool bCleared = Player && (Player->GetExpeditionSteps(SiteId) & Complete);
	FActorSpawnParameters Enemies;
	Enemies.OverrideLevel = &Level;
	Enemies.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (!bCleared)
	{
		for (int32 Index = 0; Index < Guards.Num(); ++Index)
		{
			const FVector Here = Origin + CellAt(Guards[Index]) + FVector(0,0,104);
			if (auto* Guard = World.SpawnActor<AScalebornBeachSentry>(Here, FRotator(0,180,0), Enemies))
			{
				Guard->Tags.Add(SiteId);
				Guard->SetRole(Index % 2 ? EScalebornBeachRole::Shield : EScalebornBeachRole::Sentry);
				InteriorEnemies.Add(Guard);
				InteriorActors.Add(Guard);
			}
		}
		if (Cave->Style == ECaveStyle::Undercroft && (!Player || !Player->IsOptionalBossDefeated(TEXT("Boss.RimeWarden"))))
		{
			const auto Profile = EScalebornBoss::Ironhide;
			const FVector Here = Origin + CellAt({5,0}) + FVector(0,0, AScalebornWorldBoss::GetCapsuleSize(Profile).Y + 8);
			if (auto* Warden = World.SpawnActor<AScalebornWorldBoss>(Here, FRotator(0,180,0), Enemies))
			{
				if (Warden->Configure(Profile, TEXT("Boss.RimeWarden"), INDEX_NONE))
				{
					Warden->SetBossDisplayName(TEXT("Rime Warden"));
					InteriorEnemies.Add(Warden);
					InteriorActors.Add(Warden);
				}
				else
				{
					Warden->Destroy();
					UE_LOG(LogTemp, Error, TEXT("Scaleborn could not load the Rime Warden's encounter assets"));
					RetireInterior();
					return false;
				}
			}
		}
	}
	const FVector RewardAt = Origin + CellAt(End) + FVector(210, 40, 0);
	if (auto* Reward = Place(World, Level, RewardAt, FRotator(0,180,0), SiteId, ESite::Reward, TEXT("the chamber seal")))
	{
		InteriorActors.Add(Reward);
		Reward->SetParentSite(*this);
		GroundMesh(*Reward, TEXT("/Game/Cave/Asset/Sculpt/B/SM_Sculpt_B"), {85,120,0}, 30, FVector(.62), false);
		Reward->AddLight({0,0,170}, LightColor, 9000.f, 728.f);
	}
	InteriorEntry = Origin;
	return true;
}
