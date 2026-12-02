#include "ScalebornGameMode.h"
#include "ScalebornArchiveArchitecture.h"

#include "Components/PointLightComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "ScalebornBeachSentry.h"
#include "ScalebornExpedition.h"
#include "ScalebornFabLocationDoor.h"
#include "ScalebornFabRegions.h"
#include "ScalebornPopulation.h"
#include "ScalebornHUD.h"
#include "ScalebornPlayerController.h"
#include "ScalebornPracticeTarget.h"
#include "ScalebornSwingRope.h"
#include "ScalebornSiegeSites.h"
#include "ScalebornRiderInteractable.h"
#include "ScalebornReferenceCoast.h"
#include "ScalebornWater.h"
#include "ScalebornWorldLayout.h"
#include "TimerManager.h"

namespace
{
	void PlaceRiderOnReferenceBeach(UWorld& World, ACharacter& Rider)
	{
		const auto* Coast = World.GetSubsystem<UScalebornReferenceCoast>();
		if (!Coast || !Coast->IsInstalled()) return;
		const UCapsuleComponent* Capsule = Rider.GetCapsuleComponent();
		const double Radius = Capsule->GetScaledCapsuleRadius();
		const double HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
		const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornCoastStart), false, &Rider);
		UCharacterMovementComponent* Movement = Rider.GetCharacterMovement();
		const FVector BeachStart = ScalebornWorldLayout::RegionCenter(TEXT("PirateBeach"));
		for (const FVector& Offset : {FVector::ZeroVector, FVector(440, 0, 0), FVector(-440, 0, 0),
			FVector(0, 440, 0), FVector(0, -440, 0)})
		{
			FVector Site;
			if (!Coast->FindLand(TEXT("PirateBeach"), BeachStart + Offset, Radius + 120.0, Site, 2000.0)) continue;
			const FVector Center = Site + FVector::UpVector * (HalfHeight + 12.0);
			FHitResult Floor;
			if (World.OverlapBlockingTestByChannel(Center, FQuat::Identity, ECC_Pawn, Shape, Query)
				|| !World.SweepSingleByChannel(Floor, Center, Center - FVector::UpVector * 50.0, FQuat::Identity, ECC_Pawn, Shape, Query)
				|| !Movement->IsWalkable(Floor)) continue;
			Rider.SetActorLocation(Center, false, nullptr, ETeleportType::TeleportPhysics);
			Movement->StopMovementImmediately();
			Movement->SetMovementMode(MOVE_Falling);
			if (auto* Player = Cast<AScalebornPlayerController>(Rider.GetController()))
				Player->SetRiderSpawnTransform(Rider.GetActorTransform());
			return;
		}
	}

	bool FindBeachGround(UWorld& World, FVector Site, FVector& Ground)
	{
		Site = UScalebornReferenceCoast::GroundSite(World, TEXT("PirateBeach"), Site);
		FHitResult Hit;
		if (!World.LineTraceSingleByObjectType(Hit, Site + FVector(0, 0, 140), Site - FVector(0, 0, 500),
			FCollisionObjectQueryParams(ECC_WorldStatic)) || Hit.ImpactNormal.Z < 0.75f)
		{
			return false;
		}
		Ground = Hit.ImpactPoint;
		return true;
	}

	bool FindBeachBarrowSite(UWorld& World, const FVector& Origin, const FVector& Forward, const FVector& Right, FVector& Site)
	{
		const FCollisionObjectQueryParams Terrain(ECC_WorldStatic);
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornBarrowSite), false);
		const FVector Clearance = FVector::UpVector * 68.0;
		for (const FVector& Candidate : {Origin + Forward * 680.0 - Right * 211.0, Origin + Forward * 405.0 + Right * 45.0,
			Origin + Forward * 235.0 + Right * 530.0, Origin + Forward * 640.0 - Right * 390.0,
			Origin - Forward * 175.0 - Right * 325.0})
		{
			FVector Ground;
			if (!FindBeachGround(World, Candidate, Ground)) continue;
			const auto ClearLane = [&](const FVector& Offset)
			{
				FVector End;
				if (!FindBeachGround(World, Ground + Offset, End) || FMath::Abs(End.Z - Ground.Z) > 60.0) return false;
				FHitResult Hit;
				return !World.SweepSingleByObjectType(Hit, Ground + Clearance, End + Clearance, FQuat::Identity,
					Terrain, FCollisionShape::MakeSphere(33.0), Query);
			};
			if (ClearLane(Forward * 185.0) && ClearLane(-Forward * 160.0)
				&& ClearLane(Forward * 65.0 + Right * 135.0) && ClearLane(Forward * 65.0 - Right * 135.0))
			{
				Site = Ground;
				return true;
			}
		}
		return false;
	}

	void PlaceBeachInteractions(UWorld& World, const FVector& Origin, const FVector& Forward, const FVector& Right)
	{
		if (TActorIterator<AScalebornRiderInteractable>(&World)) return;
		const auto Place = [&](const FVector& Site, EScalebornInteraction Kind, AScalebornRiderInteractable* LinkedDoor = nullptr)
		{
			FVector Ground;
			if (!FindBeachGround(World, Site, Ground)) return static_cast<AScalebornRiderInteractable*>(nullptr);
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			auto* Actor = World.SpawnActor<AScalebornRiderInteractable>(Ground, Forward.Rotation(), Params);
			if (Actor) Actor->Configure(Kind, LinkedDoor);
			return Actor;
		};
		const FVector DoorSite = Origin + Forward * 455.0 - Right * 275.0;
		AScalebornRiderInteractable* Door = Place(DoorSite, EScalebornInteraction::Door);
		if (Door) Place(DoorSite - Forward * 110.0 - Right * 100.0, EScalebornInteraction::Lever, Door);
		Place(Origin + Forward * 290.0 - Right * 170.0, EScalebornInteraction::Crop);
		Place(Origin + Forward * 580.0 - Right * 85.0, EScalebornInteraction::Crate);
		Place(Origin + Forward * 235.0 - Right * 495.0, EScalebornInteraction::Cow);
		FVector BarrowSite;
		if (!FindBeachBarrowSite(World, Origin, Forward, Right, BarrowSite)) return;
		if (auto* Barrow = Place(BarrowSite, EScalebornInteraction::Wheelbarrow))
		{
			if (auto* Cargo = Place(BarrowSite, EScalebornInteraction::Crate))
			{
				Barrow->LoadBarrow(*Cargo);
			}
		}
	}

	void PlacePracticeSwing(UWorld& World, const FVector& Origin, const FVector& Forward, const FVector& Right)
	{
		if (TActorIterator<AScalebornSwingRope>(&World))
		{
			return;
		}
		for (const FVector Site : {Origin + Forward * 510.0 + Right * 330.0, Origin + Forward * 400.0 + Right * 530.0,
			Origin - Forward * 330.0 + Right * 420.0})
		{
			FVector Ground, Left, RightPost;
			if (!FindBeachGround(World, Site, Ground) || !FindBeachGround(World, Site - Right * 167.0, Left)
				|| !FindBeachGround(World, Site + Right * 167.0, RightPost))
			{
				continue;
			}
			const FVector Anchor = Ground + FVector::UpVector * 633.0;
			if (AScalebornSwingRope* Rope = World.SpawnActor<AScalebornSwingRope>(Anchor, Forward.Rotation()))
			{
				Rope->Tags.Add(TEXT("ScalebornPracticeRope"));
				Rope->AddPracticeSupport(Left, RightPost);
			}
			return;
		}
	}
}

AScalebornGameMode::AScalebornGameMode()
{
	PlayerControllerClass = AScalebornPlayerController::StaticClass();
	HUDClass = AScalebornHUD::StaticClass();
}

void AScalebornGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	if (GetWorld()->GetMapName().EndsWith(TEXT("LV_PirateBeach")))
	{
		auto* Coast = GetWorld()->GetSubsystem<UScalebornReferenceCoast>();
		if (Coast && Coast->Install()) Coast->PrepareLevel(*GetWorld()->PersistentLevel, TEXT("PirateBeach"));
	}
}

void AScalebornGameMode::StartPlay()
{
	Super::StartPlay();
	if (GetWorld()->GetMapName().EndsWith(TEXT("LV_PirateBeach")))
	{
		if (const auto* Coast = GetWorld()->GetSubsystem<UScalebornReferenceCoast>(); Coast && Coast->IsInstalled())
		{
			ScalebornWater::InstallReferenceOceanCoverage(*GetWorld());
			GetWorldTimerManager().SetTimer(CoastStartTimer, this, &AScalebornGameMode::PositionCoastStart, .12f, true);
		}
		GetWorld()->SpawnActor<AScalebornFabRegions>();
		ScalebornSiegeSites::PlaceBeach(*GetWorld());
		ScalebornPopulation::PlaceRegion(*GetWorld(), *GetWorld()->PersistentLevel, TEXT("PirateBeach"));
		ScalebornArchiveArchitecture::PlaceRegion(*GetWorld(), *GetWorld()->PersistentLevel, TEXT("PirateBeach"));
		ScalebornExpedition::PlaceRegion(*GetWorld(), *GetWorld()->PersistentLevel, TEXT("PirateBeach"));
	}
}

void AScalebornGameMode::PositionCoastStart()
{
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (ACharacter* Rider = Player ? Cast<ACharacter>(Player->GetPawn()) : nullptr)
	{
		PlaceRiderOnReferenceBeach(*GetWorld(), *Rider);
		PlaceBeachStartFixtures(*Rider);
		GetWorldTimerManager().ClearTimer(CoastStartTimer);
	}
}

void AScalebornGameMode::RestartPlayer(AController* NewPlayer)
{
	Super::RestartPlayer(NewPlayer);
	ACharacter* Player = NewPlayer ? Cast<ACharacter>(NewPlayer->GetPawn()) : nullptr;
	UWorld* World = GetWorld();
	if (!Player || !World->GetMapName().EndsWith(TEXT("LV_PirateBeach")))
	{
		return;
	}
	if (const auto* Coast = World->GetSubsystem<UScalebornReferenceCoast>(); Coast && Coast->IsInstalled() && !World->HasBegunPlay())
		return;
	PlaceRiderOnReferenceBeach(*World, *Player);
	PlaceBeachStartFixtures(*Player);
}

void AScalebornGameMode::PlaceBeachStartFixtures(ACharacter& Rider)
{
	UWorld* World = GetWorld();
	const FVector Origin = Rider.GetActorLocation();
	const FVector Forward = Rider.GetActorForwardVector();
	const FVector Right = Rider.GetActorRightVector();
	PlacePracticeSwing(*World, Origin, Forward, Right);
	PlaceBeachInteractions(*World, Origin, Forward, Right);
	AScalebornFabLocationDoor::PlaceHome(*World, Rider);
	FVector Ground;
	if (!TActorIterator<AScalebornPracticeTarget>(World)
		&& FindBeachGround(*World, Origin + Forward * 335.0 + Right * 280.0, Ground))
	{
		World->SpawnActor<AScalebornPracticeTarget>(Ground + FVector(0, 0, 2), FRotator::ZeroRotator);
	}

	bool bHasBeachPatrol = false;
	for (TActorIterator<AScalebornBeachSentry> It(World); It; ++It)
	{
		bHasBeachPatrol |= !It->ActorHasTag(TEXT("ScalebornSiegeGunner"));
	}
	if (!bHasBeachPatrol)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
		const FVector Sites[] = { Origin - Forward * 220.0 + Right * 950.0, Origin - Forward * 550.0 - Right * 935.0 };
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Sites); ++Index)
		{
			if (FindBeachGround(*World, Sites[Index], Ground))
			{
				const FRotator Facing = (Origin - Ground).GetSafeNormal2D().Rotation();
				if (auto* Sentry = World->SpawnActor<AScalebornBeachSentry>(Ground + FVector(0, 0, 94), Facing, Spawn))
				{
					Sentry->SetShield(Index == 1);
				}
			}
		}
		const auto SpawnRole = [&](const FVector& Site, EScalebornBeachRole NewRole)
		{
			FVector Floor;
			if (!FindBeachGround(*World, Site, Floor))
			{
				return false;
			}
			const FRotator Facing = (Origin - Floor).GetSafeNormal2D().Rotation();
			if (auto* Actor = World->SpawnActor<AScalebornBeachSentry>(Floor + FVector(0, 0, 96), Facing, Spawn))
			{
				Actor->SetRole(NewRole);
				return true;
			}
			return false;
		};
		// The exposed small wreck deck is accessible from the north-east lip by an aerial pull-up.
		SpawnRole(FVector(-20510.0, -17809.0, 325.0), EScalebornBeachRole::Archer);
		if (!SpawnRole(Origin - Forward * 1180.0 - Right * 420.0, EScalebornBeachRole::Charger))
		{
			SpawnRole(Origin + Forward * 1130.0 + Right * 510.0, EScalebornBeachRole::Charger);
		}
		SpawnRole(Origin + Forward * 240.0 - Right * 365.0, EScalebornBeachRole::Lookout);
		SpawnRole(Origin - Forward * 180.0 - Right * 425.0, EScalebornBeachRole::Drummer);
	}

	const FName CampfireTag(TEXT("ScalebornCampfire"));
	bool bHasCamp = false;
	for (TActorIterator<AStaticMeshActor> Actor(World); Actor; ++Actor)
	{
		bHasCamp |= Actor->ActorHasTag(CampfireTag);
	}
	if (!bHasCamp && FindBeachGround(*World, Origin + Forward * 43.0 - Right * 445.0, Ground))
	{
		UStaticMesh* Brazier = LoadObject<UStaticMesh>(nullptr,
			TEXT("/Game/PIrateIsland/StaticMeshes/Props/TorchKit/SM_Torch_02a.SM_Torch_02a"));
		if (Brazier)
		{
			if (auto* Fire = World->SpawnActor<AStaticMeshActor>(Ground, FRotator::ZeroRotator))
			{
				Fire->Tags.Add(CampfireTag);
				UStaticMeshComponent* Mesh = Fire->GetStaticMeshComponent();
				Mesh->SetMobility(EComponentMobility::Movable);
				Mesh->SetStaticMesh(Brazier);
				Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Fire->SetActorScale3D(FVector(0.5, 0.5, 0.34));
				UPointLightComponent* Light = NewObject<UPointLightComponent>(Fire, TEXT("CampGlow"));
				Light->SetupAttachment(Mesh);
				Light->SetRelativeLocation(FVector(0, 0, 120));
				Light->SetLightColor(FLinearColor(1.f, 0.42f, 0.16f));
				Light->SetIntensity(2800.f);
				Light->SetAttenuationRadius(330.f);
				Fire->AddInstanceComponent(Light);
				Light->RegisterComponent();
			}
		}
	}

	for (TActorIterator<AStaticMeshActor> Actor(World); Actor; ++Actor)
	{
		if (Actor->ActorHasTag(TEXT("ScalebornGrappleAnchor")))
		{
			return;
		}
	}
	if (FindBeachGround(*World, Origin + Forward * 460.0 - Right * 535.0, Ground))
	{
		UStaticMesh* Post = LoadObject<UStaticMesh>(nullptr,
			TEXT("/Game/PIrateIsland/StaticMeshes/WoodPlanks/SM_WoodPost3m_04.SM_WoodPost3m_04"));
		if (Post)
		{
			if (auto* Anchor = World->SpawnActor<AStaticMeshActor>(Ground, FRotator::ZeroRotator))
			{
				Anchor->Tags.Add(TEXT("ScalebornGrappleAnchor"));
				UStaticMeshComponent* Mesh = Anchor->GetStaticMeshComponent();
				Mesh->SetMobility(EComponentMobility::Movable);
				Mesh->SetStaticMesh(Post);
				Mesh->SetCollisionProfileName(TEXT("BlockAll"));
				const FBoxSphereBounds Bounds = Post->GetBounds();
				Anchor->AddActorWorldOffset(FVector(0, 0, Bounds.BoxExtent.Z - Bounds.Origin.Z));
				UStaticMeshComponent* Marker = NewObject<UStaticMeshComponent>(Anchor, TEXT("GrappleMarker"));
				Marker->SetupAttachment(Mesh);
				Marker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Marker->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
				Marker->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr,
					TEXT("/Game/LevelPrototyping/Interactable/JumpPad/Assets/Materials/M_SimpleGlow.M_SimpleGlow")));
				Marker->SetRelativeLocation(Bounds.Origin + FVector(0, 0, Bounds.BoxExtent.Z * 0.58));
				Marker->SetRelativeScale3D(FVector(0.31));
				Anchor->AddInstanceComponent(Marker);
				Marker->RegisterComponent();
			}
		}
	}

	// Mark a second grapple point on the same wreck as the archer.
	if (FindBeachGround(*World, FVector(-20495.0, -17945.0, 345.0), Ground))
	{
		UStaticMesh* Mast = LoadObject<UStaticMesh>(nullptr,
			TEXT("/Game/PIrateIsland/StaticMeshes/WoodPlanks/SM_WoodPost3m_04.SM_WoodPost3m_04"));
		if (Mast)
		{
			if (auto* Anchor = World->SpawnActor<AStaticMeshActor>(Ground, FRotator::ZeroRotator))
			{
				Anchor->Tags.Add(TEXT("ScalebornGrappleAnchor"));
				UStaticMeshComponent* Mesh = Anchor->GetStaticMeshComponent();
				Mesh->SetMobility(EComponentMobility::Movable);
				Mesh->SetStaticMesh(Mast);
				Mesh->SetCollisionProfileName(TEXT("BlockAll"));
				const FBoxSphereBounds Bounds = Mast->GetBounds();
				Anchor->AddActorWorldOffset(FVector(0, 0, Bounds.BoxExtent.Z - Bounds.Origin.Z));
			}
		}
	}
}
