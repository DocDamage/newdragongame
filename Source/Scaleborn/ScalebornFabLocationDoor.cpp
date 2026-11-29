#include "ScalebornFabLocationDoor.h"

#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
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
#include "TimerManager.h"

namespace
{
	const FName ArrivalTag(TEXT("ScalebornLocationArrival"));
	const FName ExitTag(TEXT("ScalebornLocationExit"));
	const TCHAR* HomeMap = TEXT("/Game/Scaleborn/World/Locations/LV_ScarlettHome");
	const TCHAR* TempleMap = TEXT("/Game/Scaleborn/World/Locations/LV_RomanVolcanicTemple");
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
	UE_LOG(LogTemp, Warning, TEXT("No walkable entrance site for Scarlett's home"));
}

void AScalebornFabLocationDoor::PlaceTemple(UWorld& World, ULevel& Region)
{
	for (const FVector& Candidate : {FVector(561650, 275250, 15950), FVector(561300, 274650, 15950),
		FVector(561950, 275520, 15850), FVector(562650, 275730, 15850), FVector(561620, 274150, 15400)})
	{
		if (Place(World, &Region, ELocation::Temple, Candidate, FVector(558500, 271900, 15500))) return;
	}
	UE_LOG(LogTemp, Warning, TEXT("No walkable entrance site for the Roman Volcanic Temple"));
}

bool AScalebornFabLocationDoor::Place(UWorld& World, ULevel* Level, ELocation Site, FVector Near, const FVector& Toward)
{
	const bool bHome = Site == ELocation::Home;
	const FVector Approach = (Toward - Near).GetSafeNormal2D();
	FVector Ground, Landing;
	if (!TraceSite(World, Near, bHome ? 380.0 : 1900.0, Ground)
		|| !TraceSite(World, Ground + Approach * 155.0, 120.0, Landing)
		|| FMath::Abs(Landing.Z - Ground.Z) > 50.0) return false;
	const FVector LandingCapsule = Landing + FVector(0, 0, 100);
	if (World.OverlapBlockingTestByChannel(LandingCapsule, FQuat::Identity, ECC_Pawn,
		FCollisionShape::MakeCapsule(46.0, 88.0))) return false;

	if (!FPackageName::DoesPackageExist(bHome ? HomeMap : TempleMap)) return false;

	FActorSpawnParameters Spawn;
	Spawn.OverrideLevel = Level;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FRotator Facing = Approach.Rotation();
	auto* Door = World.SpawnActor<AScalebornFabLocationDoor>(Ground, Facing, Spawn);
	if (!Door) return false;
	Door->Location = Site;
	Door->Tags.Add(bHome ? TEXT("ScalebornHomeEntrance") : TEXT("ScalebornTempleEntrance"));
	Door->ExteriorArrival = FTransform(Facing, Landing);

	const TCHAR* MeshPath = bHome
		? TEXT("/Game/Alchemy_Hut/Meshes/SM_Wall_Plaster_Door_01.SM_Wall_Plaster_Door_01")
		: TEXT("/Game/Volcanic_temple/Meshes/SM_Brick_Wall_3_m_Door.SM_Brick_Wall_3_m_Door");
	if (auto* Mesh = LoadObject<UStaticMesh>(nullptr, MeshPath))
	{
		const FBox Bounds = Mesh->GetBoundingBox();
		auto* Arch = NewObject<UStaticMeshComponent>(Door, TEXT("EntranceArch"));
		Arch->SetupAttachment(Door->GetRootComponent());
		Arch->SetStaticMesh(Mesh);
		Arch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Arch->SetRelativeLocation(FVector(-Bounds.GetCenter().X, -Bounds.GetCenter().Y, -Bounds.Min.Z));
		Door->AddInstanceComponent(Arch);
		Arch->RegisterComponent();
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
	if (Location == ELocation::Home)
		return bExit ? TEXT("E - Return to Pirate Beach") : TEXT("E - Enter Scarlett's home");
	return bExit ? TEXT("E - Return to VolcanoLand") : TEXT("E - Enter the Roman Volcanic Temple");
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

	const FString Map = Location == ELocation::Home ? HomeMap : TempleMap;
	const FVector Offset(0, 0, Location == ELocation::Home ? 24000.0 : -22000.0);
	bool bStarted = false;
	Interior = ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr(this,
		TSoftObjectPtr<UWorld>(FSoftObjectPath(Map + TEXT(".") + FPaths::GetCleanFilename(Map))),
		FTransform(GetActorLocation() + Offset), bStarted);
	if (bStarted && Interior.IsValid())
	{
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
			if (Location != ELocation::Temple) continue;
			if (Actor->ActorHasTag(TEXT("ScalebornTempleSeal"))) TempleSeal = Actor;
			if (Actor->ActorHasTag(TEXT("ScalebornTempleHyperSite"))) TempleLock = Cast<AScalebornHyperSite>(Actor);
			if (auto* Guard = Cast<AScalebornBeachSentry>(Actor))
			{
				if (Actor->ActorHasTag(TEXT("ScalebornTempleShield"))) Guard->SetRole(EScalebornBeachRole::Shield);
				if (Actor->ActorHasTag(TEXT("ScalebornTempleArcher"))) Guard->SetRole(EScalebornBeachRole::Archer);
				TempleGuards.Add(Guard);
			}
		}
	}
	if (!InteriorArrival.IsValid() || !ExitMarker)
	{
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
	if (TempleSeal.IsValid() && TempleLock.IsValid())
		TempleLock->SetTempleSeal(*TempleSeal);
	if (TempleSeal.IsValid() && !TempleGuards.IsEmpty())
		GetWorldTimerManager().SetTimer(TempleGuardWatch, this, &AScalebornFabLocationDoor::UpdateTempleSeal, .25f, true);
	if (ACharacter* Rider = WaitingRider.Get(); Rider && Rider->IsPlayerControlled() && CanUse(*Rider) && !GoInside(*Rider))
		ShowLocationMessage(*Rider, TEXT("The entry is blocked"));
	WaitingRider.Reset();
}

void AScalebornFabLocationDoor::OnInteriorTimeout()
{
	if (ACharacter* Rider = WaitingRider.Get()) ShowLocationMessage(*Rider, TEXT("The location could not be opened"));
	WaitingRider.Reset();
	InteriorArrival.Reset();
	GetWorldTimerManager().ClearTimer(TempleGuardWatch);
	TempleGuards.Reset();
	TempleSeal.Reset();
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

void AScalebornFabLocationDoor::UpdateTempleSeal()
{
	for (const auto& Guard : TempleGuards)
		if (Guard.IsValid() && Guard->GetHealth() > 0.f) return;
	if (auto* Lock = TempleLock.Get()) Lock->EnableTempleLock();
	GetWorldTimerManager().ClearTimer(TempleGuardWatch);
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
