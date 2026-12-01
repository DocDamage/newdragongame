#include "ScalebornFabLocationDoor.h"

#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Level.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/PackageName.h"
#include "ScalebornBeachSentry.h"
#include "ScalebornHyperSite.h"
#include "ScalebornReferenceCoast.h"
#include "TimerManager.h"

namespace
{
	const FName ArrivalTag(TEXT("ScalebornLocationArrival"));
	const FName ExitTag(TEXT("ScalebornLocationExit"));
	constexpr double DoorRange = 250.0;

	bool TraceSite(UWorld& World, const FVector& At, double Range, FVector& Ground)
	{
		FHitResult Hit;
		if (!World.LineTraceSingleByObjectType(Hit, At + FVector(0, 0, Range), At - FVector(0, 0, Range),
			FCollisionObjectQueryParams(ECC_WorldStatic)) || Hit.ImpactNormal.Z < .76f || !Hit.GetActor()
			|| Hit.GetActor()->GetClass()->GetName().Contains(TEXT("Water"))) return false;
		Ground = Hit.ImpactPoint;
		return true;
	}

	void ShowLocationMessage(ACharacter& Rider, const TCHAR* Message)
	{
		if (auto* Player = Cast<APlayerController>(Rider.GetController()))
			Player->ClientMessage(Message);
	}
}

struct AScalebornFabLocationDoor::FSite
{
	const TCHAR* Map;
	const TCHAR* ArchMesh;
	const TCHAR* Name;
	const TCHAR* Region;
	FName EntranceTag;
	double HeightOffset;
};

const AScalebornFabLocationDoor::FSite& AScalebornFabLocationDoor::GetSite(ELocation Location)
{
	static const FSite Sites[] = {
		{ TEXT("/Game/Scaleborn/World/Locations/LV_ScarlettHome"), TEXT("/Game/Alchemy_Hut/Meshes/SM_Wall_Plaster_Door_01.SM_Wall_Plaster_Door_01"),
			TEXT("Scarlett's home"), TEXT("Pirate Beach"), TEXT("ScalebornHomeEntrance"), 24000.0 },
		{ TEXT("/Game/Scaleborn/World/Locations/LV_RomanVolcanicTemple"), TEXT("/Game/Volcanic_temple/Meshes/SM_Brick_Wall_3_m_Door.SM_Brick_Wall_3_m_Door"),
			TEXT("the Roman Volcanic Temple"), TEXT("VolcanoLand"), TEXT("ScalebornTempleEntrance"), -22000.0 },
		{ TEXT("/Game/Scaleborn/World/Locations/LV_DwarvenCitadel"), TEXT("/Game/DwarvenCitadel/Meshes/SM_ST_MainGate_Arch_A_01.SM_ST_MainGate_Arch_A_01"),
			TEXT("the Dwarven Citadel"), TEXT("Dragon Cave"), TEXT("ScalebornCitadelEntrance"), 31000.0 },
		{ TEXT("/Game/Scaleborn/World/Locations/LV_ElvenWinterWatchtower"), TEXT("/Game/ElvenWatchtower/Meshes/SM_Wall_Gate.SM_Wall_Gate"),
			TEXT("the Elven Winter Watchtower"), TEXT("the Medieval Kingdom"), TEXT("ScalebornWatchtowerEntrance"), 46000.0 },
		{ TEXT("/Game/Scaleborn/World/Locations/LV_NortheastHiddenTomb"), nullptr,
			TEXT("the Hidden Tomb"), TEXT("Northeast Reach"), TEXT("ScalebornHiddenTombEntrance"), 110000.0 },
		{ TEXT("/Game/Scaleborn/World/Locations/LV_NortheastCryptForge"), nullptr,
			TEXT("CryptForge"), TEXT("Northeast Reach"), TEXT("ScalebornCryptForgeEntrance"), 145000.0 }
	};
	return Sites[static_cast<uint8>(Location)];
}

AScalebornFabLocationDoor::AScalebornFabLocationDoor()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("DoorAnchor")));
}

void AScalebornFabLocationDoor::PlaceHome(UWorld& World, const ACharacter& Rider)
{
	for (TActorIterator<AScalebornFabLocationDoor> It(&World); It; ++It)
		if (!It->bExit && It->Location == ELocation::Home) return;

	const FVector Start = Rider.GetActorLocation();
	const FVector Forward = Rider.GetActorForwardVector().GetSafeNormal2D();
	const FVector Right = Rider.GetActorRightVector().GetSafeNormal2D();
	for (const FVector& Offset : { 1520.0 * Forward + 1120.0 * Right, 1350.0 * Forward - 1260.0 * Right,
		-1550.0 * Forward + 980.0 * Right, 1150.0 * Forward + 710.0 * Right, -1250.0 * Forward - 1070.0 * Right })
	{
		if (Place(World, nullptr, ELocation::Home, Start + Offset, Start)) return;
	}
	if (const auto* Coast = World.GetSubsystem<UScalebornReferenceCoast>(); Coast && Coast->IsInstalled())
	{
		for (double Radius : {1800.0, 2600.0, 3900.0, 5600.0})
			for (int32 Step = 0; Step < 12; ++Step)
			{
				const FVector Probe = Start + FRotator(0, Step * 30.0, 0).Vector() * Radius;
				FVector Ground;
				if (Coast->FindLand(TEXT("PirateBeach"), Probe, 450.0, Ground, 900.0)
					&& Place(World, nullptr, ELocation::Home, Ground, Start)) return;
			}
	}
	UE_LOG(LogTemp, Warning, TEXT("No walkable entrance site for Scarlett's home"));
}

void AScalebornFabLocationDoor::PlaceTemple(UWorld& World, ULevel& Region, const FTransform& Placement)
{
	const FVector Origin = Placement.GetLocation();
	const FVector Approach = Origin + FVector(-3500, -3100, 7700);
	for (const FVector& Offset : {FVector(-350, 250, 8150), FVector(-700, -350, 8150),
		FVector(-50, 520, 8050), FVector(650, 730, 8050), FVector(-380, -850, 7600)})
	{
		if (Place(World, &Region, ELocation::Temple, Origin + Offset, Approach)) return;
	}
	UE_LOG(LogTemp, Warning, TEXT("No walkable entrance site for the Roman Volcanic Temple"));
}

void AScalebornFabLocationDoor::PlaceRegional(UWorld& World, ULevel& Region, FName RegionName, const FTransform& Placement)
{
	if (RegionName == TEXT("VolcanoLand"))
	{
		PlaceTemple(World, Region, Placement);
		return;
	}
	if (RegionName == TEXT("NortheastReach"))
	{
		for (ELocation Site : { ELocation::HiddenTomb, ELocation::CryptForge })
		{
			const FSite& Details = GetSite(Site);
			const AActor* Entrance = nullptr;
			for (const AActor* Actor : Region.Actors)
			{
				if (IsValid(Actor) && Actor->ActorHasTag(Details.EntranceTag))
				{
					Entrance = Actor;
					break;
				}
			}
			if (!Entrance || !Place(World, &Region, Site, Entrance->GetActorLocation(),
				Entrance->GetActorLocation() + Entrance->GetActorForwardVector() * 400.0))
			{
				UE_LOG(LogTemp, Warning, TEXT("No walkable entrance site for %s"), Details.Name);
			}
		}
		return;
	}
	const bool bCave = RegionName == TEXT("DragonCave");
	if (!bCave && RegionName != TEXT("MedievalKingdom")) return;

	static const FVector CaveApproaches[] = {
		{-3300, 1800, 160}, {-3400, 1250, 160}, {-2700, 1400, 400}, {-3500, -550, 280}, {-2100, -1200, 180},
		{-4200, 0, 200}, {-2400, 2400, 180}, {-1000, -800, 150}
	};
	static const FVector KeepApproaches[] = {
		{5100, 3300, 480}, {4800, 2550, 440}, {3700, 3150, 410}, {4100, 1000, 370}, {2500, 3600, 460},
		{3380, -2800, 380}, {1600, 3100, 440}, {2700, 1450, 390}
	};
	const auto Options = bCave ? MakeArrayView(CaveApproaches) : MakeArrayView(KeepApproaches);
	const FVector Route = Placement.TransformPosition(bCave ? FVector(-6300, -300, 100) : FVector(7800, 1050, 360));
	const ELocation Site = bCave ? ELocation::Citadel : ELocation::Watchtower;
	for (const FVector& Candidate : Options)
	{
		if (Place(World, &Region, Site, Placement.TransformPosition(Candidate), Route)) return;
	}
	UE_LOG(LogTemp, Warning, TEXT("No walkable entrance site for %s"), GetSite(Site).Name);
}

bool AScalebornFabLocationDoor::Place(UWorld& World, ULevel* Level, ELocation Site, FVector Near, const FVector& Toward)
{
	const bool bHome = Site == ELocation::Home;
	const FSite& Details = GetSite(Site);
	const FVector Approach = (Toward - Near).GetSafeNormal2D();
	FVector Ground, Landing;
	if (!TraceSite(World, Near, bHome ? 1100.0 : 1900.0, Ground))
	{
		const FName Regions[] = { TEXT("PirateBeach"), TEXT("VolcanoLand"), TEXT("DragonCave"), TEXT("MedievalKingdom"),
			TEXT("NortheastReach"), TEXT("NortheastReach") };
		Near = UScalebornReferenceCoast::GroundSite(World, Regions[static_cast<uint8>(Site)], Near, 420.0);
		if (!TraceSite(World, Near, 450.0, Ground)) return false;
	}
	if (!TraceSite(World, Ground + Approach * 155.0, 120.0, Landing)
		|| FMath::Abs(Landing.Z - Ground.Z) > 50.0) return false;
	const FVector LandingCapsule = Landing + FVector(0, 0, 100);
	if (World.OverlapBlockingTestByChannel(LandingCapsule, FQuat::Identity, ECC_Pawn,
		FCollisionShape::MakeCapsule(46.0, 88.0))) return false;

	if (!FPackageName::DoesPackageExist(Details.Map)) return false;

	FActorSpawnParameters Spawn;
	Spawn.OverrideLevel = Level;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FRotator Facing = Approach.Rotation();
	auto* Door = World.SpawnActor<AScalebornFabLocationDoor>(Ground, Facing, Spawn);
	if (!Door) return false;
	Door->Location = Site;
	Door->Tags.Add(Details.EntranceTag);
	Door->ExteriorArrival = FTransform(Facing, Landing);

	if (auto* Mesh = Details.ArchMesh ? LoadObject<UStaticMesh>(nullptr, Details.ArchMesh) : nullptr)
	{
		const FBox Bounds = Mesh->GetBoundingBox();
		auto* Arch = NewObject<UStaticMeshComponent>(Door, TEXT("EntranceArch"));
		Arch->SetupAttachment(Door->GetRootComponent());
		Arch->SetStaticMesh(Mesh);
		Arch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Arch->SetRelativeLocation(FVector(-Bounds.GetCenter().X, -Bounds.GetCenter().Y, -Bounds.Min.Z));
		Door->AddInstanceComponent(Arch);
		Arch->RegisterComponent();
		if (Site == ELocation::Citadel || Site == ELocation::Watchtower)
		{
			auto* Sign = NewObject<UTextRenderComponent>(Door, TEXT("LocationSign"));
			Sign->SetupAttachment(Door->GetRootComponent());
			Sign->SetText(FText::FromString(Site == ELocation::Citadel ? TEXT("Dwarven Citadel") : TEXT("Elven Winter Watchtower")));
			Sign->SetHorizontalAlignment(EHorizTextAligment::EHTA_Center);
			Sign->SetWorldSize(27.f);
			Sign->SetTextRenderColor(FColor(232, 216, 182));
			Sign->SetRelativeLocation(FVector(Bounds.GetExtent().X + 14, 0, Bounds.GetSize().Z - 42));
			Door->AddInstanceComponent(Sign);
			Sign->RegisterComponent();
		}
	}
	return true;
}

bool AScalebornFabLocationDoor::CanUse(const ACharacter& Rider) const
{
	return Rider.GetCharacterMovement()->IsMovingOnGround()
		&& FVector::DistSquared(Rider.GetActorLocation(), GetActorLocation()) < FMath::Square(DoorRange);
}

AScalebornFabLocationDoor* AScalebornFabLocationDoor::FindNearby(const ACharacter& Rider)
{
	AScalebornFabLocationDoor* Closest = nullptr;
	double BestDistance = FMath::Square(DoorRange);
	for (TActorIterator<AScalebornFabLocationDoor> It(Rider.GetWorld()); It; ++It)
	{
		if (!It->CanUse(Rider)) continue;
		const double Distance = FVector::DistSquared(Rider.GetActorLocation(), It->GetActorLocation());
		if (Distance >= BestDistance) continue;
		BestDistance = Distance;
		Closest = *It;
	}
	return Closest;
}

FString AScalebornFabLocationDoor::GetUsePrompt() const
{
	if (WaitingRider.IsValid()) return TEXT("Opening the door...");
	const FSite& Site = GetSite(Location);
	return bExit ? FString::Printf(TEXT("E - Return to %s"), Site.Region) : FString::Printf(TEXT("E - Enter %s"), Site.Name);
}

bool AScalebornFabLocationDoor::MoveRider(ACharacter& Rider, const FTransform& Destination) const
{
	const FVector Center = Destination.GetLocation() + FVector::UpVector *
		(Rider.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 4.0);
	if (!Rider.TeleportTo(Center, Destination.Rotator())) return false;
	Rider.GetCharacterMovement()->StopMovementImmediately();
	if (AController* Controller = Rider.GetController()) Controller->SetControlRotation(Destination.Rotator());
	return true;
}

bool AScalebornFabLocationDoor::GoInside(ACharacter& Rider) const
{
	const auto* Arrival = InteriorArrival.Get();
	return Arrival && MoveRider(Rider, Arrival->GetActorTransform());
}

bool AScalebornFabLocationDoor::Use(ACharacter& Rider)
{
	if (!CanUse(Rider)) return false;
	if (bExit)
	{
		const auto* Door = ExteriorDoor.Get();
		if (!Door || !MoveRider(Rider, Door->ExteriorArrival)) ShowLocationMessage(Rider, TEXT("The way out is blocked"));
		return true;
	}
	if (Interior.IsValid() && Interior->IsLevelVisible())
	{
		if (!GoInside(Rider)) ShowLocationMessage(Rider, TEXT("The entry is blocked"));
		return true;
	}
	WaitingRider = &Rider;
	if (Interior.IsValid()) return true;

	const FSite& Site = GetSite(Location);
	const FString Map = Site.Map;
	const FVector Offset(0, 0, Site.HeightOffset);
	bool bStarted = false;
	Interior = ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr(this,
		TSoftObjectPtr<UWorld>(FSoftObjectPath(Map + TEXT(".") + FPaths::GetCleanFilename(Map))),
		FTransform(GetActorLocation() + Offset), bStarted);
	if (bStarted && Interior.IsValid())
	{
		UE_LOG(LogTemp, Log, TEXT("Streaming Fab location %s"), Site.Name);
		Interior->OnLevelShown.AddDynamic(this, &AScalebornFabLocationDoor::OnInteriorShown);
		GetWorldTimerManager().SetTimer(LoadTimeout, this, &AScalebornFabLocationDoor::OnInteriorTimeout, 60.f, false);
	}
	else OnInteriorTimeout();
	return true;
}

void AScalebornFabLocationDoor::OnInteriorShown()
{
	GetWorldTimerManager().ClearTimer(LoadTimeout);
	ULevel* Level = Interior.IsValid() ? Interior->GetLoadedLevel() : nullptr;
	AActor* ExitMarker = nullptr;
	if (Level)
	{
		for (AActor* Actor : Level->Actors)
		{
			if (!IsValid(Actor)) continue;
			if (Actor->ActorHasTag(ArrivalTag)) InteriorArrival = Actor;
			if (Actor->ActorHasTag(ExitTag)) ExitMarker = Actor;
			if (Location == ELocation::Temple && Actor->ActorHasTag(TEXT("ScalebornTempleHyperSite")))
				TempleLock = Cast<AScalebornHyperSite>(Actor);
			if (Actor->ActorHasTag(TEXT("ScalebornTempleSeal")) || Actor->ActorHasTag(TEXT("ScalebornEncounterGate")))
				EncounterGate = Actor;
			if (auto* Guard = Cast<AScalebornBeachSentry>(Actor); Guard
				&& (Location == ELocation::Temple || Actor->ActorHasTag(TEXT("ScalebornLocationGuard"))))
			{
				if (Actor->ActorHasTag(TEXT("ScalebornTempleShield")) || Actor->ActorHasTag(TEXT("ScalebornLocationShield")))
					Guard->SetRole(EScalebornBeachRole::Shield);
				else if (Actor->ActorHasTag(TEXT("ScalebornTempleArcher")) || Actor->ActorHasTag(TEXT("ScalebornLocationArcher")))
					Guard->SetRole(EScalebornBeachRole::Archer);
				else if (Actor->ActorHasTag(TEXT("ScalebornLocationCharger")))
					Guard->SetRole(EScalebornBeachRole::Charger);
				EncounterGuards.Add(Guard);
			}
		}
	}
	if (!InteriorArrival.IsValid() || !ExitMarker)
	{
		UE_LOG(LogTemp, Warning, TEXT("Fab location %s is missing its arrival or exit marker"), GetSite(Location).Name);
		OnInteriorTimeout();
		return;
	}
	FActorSpawnParameters Spawn;
	Spawn.OverrideLevel = Level;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto* Exit = GetWorld()->SpawnActor<AScalebornFabLocationDoor>(
		ExitMarker->GetActorLocation(), ExitMarker->GetActorRotation(), Spawn);
	if (!Exit)
	{
		OnInteriorTimeout();
		return;
	}
	Exit->bExit = true;
	Exit->Location = Location;
	Exit->ExteriorDoor = this;
	if (Location == ELocation::Home)
	{
		if (auto* Rider = WaitingRider.Get())
			AScalebornHyperSite::PrepareHomestead(*Level, *Rider, FTransform(GetActorLocation() + FVector(0,0,GetSite(Location).HeightOffset)));
	}
	if (EncounterGate.IsValid() && TempleLock.IsValid())
		TempleLock->SetTempleSeal(*EncounterGate);
	if (EncounterGate.IsValid() && !EncounterGuards.IsEmpty())
		GetWorldTimerManager().SetTimer(EncounterWatch, this, &AScalebornFabLocationDoor::UpdateEncounterGate, .25f, true);
	if (ACharacter* Rider = WaitingRider.Get(); Rider && Rider->IsPlayerControlled() && CanUse(*Rider) && !GoInside(*Rider))
		ShowLocationMessage(*Rider, TEXT("The entry is blocked"));
	WaitingRider.Reset();
}

void AScalebornFabLocationDoor::OnInteriorTimeout()
{
	if (ACharacter* Rider = WaitingRider.Get()) ShowLocationMessage(*Rider, TEXT("The location could not be opened"));
	WaitingRider.Reset();
	InteriorArrival.Reset();
	GetWorldTimerManager().ClearTimer(EncounterWatch);
	EncounterGuards.Reset();
	EncounterGate.Reset();
	TempleLock.Reset();
	if (ULevelStreamingDynamic* Stream = Interior.Get())
	{
		Stream->OnLevelShown.RemoveDynamic(this, &AScalebornFabLocationDoor::OnInteriorShown);
		Stream->SetShouldBeVisible(false);
		Stream->SetShouldBeLoaded(false);
		Stream->SetIsRequestingUnloadAndRemoval(true);
	}
	Interior.Reset();
}

void AScalebornFabLocationDoor::UpdateEncounterGate()
{
	for (const auto& Guard : EncounterGuards)
		if (Guard.IsValid() && Guard->GetHealth() > 0.f) return;
	if (auto* Lock = TempleLock.Get())
	{
		Lock->EnableTempleLock();
	}
	else if (Location != ELocation::Temple)
	{
		if (AActor* Gate = EncounterGate.Get())
		{
			Gate->SetActorEnableCollision(false);
			Gate->SetActorHiddenInGame(true);
		}
	}
	GetWorldTimerManager().ClearTimer(EncounterWatch);
}

void AScalebornFabLocationDoor::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Reason == EEndPlayReason::RemovedFromWorld || Reason == EEndPlayReason::Destroyed)
	{
		GetWorldTimerManager().ClearTimer(LoadTimeout);
		WaitingRider.Reset();
		OnInteriorTimeout();
	}
	Super::EndPlay(Reason);
}
