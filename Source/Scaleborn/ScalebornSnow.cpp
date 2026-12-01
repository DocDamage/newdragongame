#include "ScalebornSnow.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/DecalComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "ScalebornSandSlide.h"
#include "ScalebornWorldLayout.h"

namespace ScalebornSnow
{
	const TCHAR* Folder = TEXT("/Game/Scaleborn/Environment/Snow/");
	const FName TerrainMesh(TEXT("SM_SoutheastCoastTerrain"));
	const FName SnowedTag(TEXT("ScalebornSnowed"));
	const FName LayerTag(TEXT("ScalebornSnowLayer"));

	template <typename T>
	T* LoadSnowAsset(const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("%s%s.%s"), Folder, Name, Name);
		return LoadObject<T>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	struct FMask
	{
		FVector2D Origin = FVector2D(-172000.0, 192000.0);
		FVector2D Dir = FVector2D(-0.912, 0.410);
		float Line = 0.f, Width = 1500.f, NoiseAmp = 1100.f, Radius = 30000.f;
		bool bLoaded = false;
	};

	/** The mask's parameters, read once from MPC_SB_Snow (the materials read the same collection). */
	const FMask& Mask()
	{
		static FMask Cached;
		if (!Cached.bLoaded)
		{
			Cached.bLoaded = true;
			if (const UMaterialParameterCollection* MPC = LoadSnowAsset<UMaterialParameterCollection>(TEXT("MPC_SB_Snow")))
			{
				if (const FCollectionVectorParameter* Region = MPC->GetVectorParameterByName(TEXT("Region")))
				{
					Cached.Origin = FVector2D(Region->DefaultValue.R, Region->DefaultValue.G);
					Cached.Dir = FVector2D(Region->DefaultValue.B, Region->DefaultValue.A).GetSafeNormal();
				}
				if (const FCollectionVectorParameter* Shape = MPC->GetVectorParameterByName(TEXT("Shape")))
				{
					Cached.Line = Shape->DefaultValue.R;
					Cached.Width = Shape->DefaultValue.G;
					Cached.NoiseAmp = Shape->DefaultValue.B;
					Cached.Radius = Shape->DefaultValue.A;
				}
			}
		}
		return Cached;
	}

	FVector2D LayoutOrigin(FVector2D LegacyOrigin)
	{
		return FVector2D(ScalebornWorldLayout::MoveLegacyPosition(TEXT("SoutheastCoast"), FVector(LegacyOrigin, 0)));
	}

	constexpr double SouthwestRadius = 177000.0;
	constexpr double CoveRadius = 8650.0;
	constexpr double SoutheastHighlandsRadius = 53000.0;
	const FVector2D CoveOffset(-15733, 120896);

	double SnowRadius(double Distance, double Radius, double Inner)
	{
		return 1.0 - FMath::SmoothStep(Radius * Inner, Radius, Distance);
	}
}

void UScalebornSnowLibrary::ApplyWorldLayout(UWorld& World)
{
	using namespace ScalebornSnow;
	if (auto* Collection = LoadSnowAsset<UMaterialParameterCollection>(TEXT("MPC_SB_Snow")))
	{
		const FMask& M = Mask();
		const FVector2D Origin = LayoutOrigin(M.Origin);
		UKismetMaterialLibrary::SetVectorParameterValue(&World, Collection, TEXT("Region"),
			FLinearColor(Origin.X, Origin.Y, M.Dir.X, M.Dir.Y));
		const FVector2D Southwest(ScalebornWorldLayout::RegionCenter(TEXT("SouthwestIsland")));
		const FVector2D Cove = Southwest + CoveOffset;
		UKismetMaterialLibrary::SetVectorParameterValue(&World, Collection, TEXT("Southwest"),
			FLinearColor(Southwest.X, Southwest.Y, SouthwestRadius, 1));
		UKismetMaterialLibrary::SetVectorParameterValue(&World, Collection, TEXT("SouthwestCove"),
			FLinearColor(Cove.X, Cove.Y, CoveRadius, 1));
	}
}

float UScalebornSnowLibrary::GetSnowAmount(const UObject* WorldContext, FVector Location)
{
	using namespace ScalebornSnow;
	if (Location.Z > 56000.0) return 0.f;
	const FMask& M = Mask();
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const bool bWorldLayout = World && World->GetMapName().EndsWith(TEXT("LV_PirateBeach"));
	const FVector2D Origin = bWorldLayout ? LayoutOrigin(M.Origin) : M.Origin;
	const FVector2D Local = FVector2D(Location) - Origin;
	const double Along = FVector2D::DotProduct(Local, M.Dir);
	const double Across = FVector2D::DotProduct(Local, FVector2D(-M.Dir.Y, M.Dir.X));
	// Keep in step with the Custom node in Scripts/build_snow_materials.py (SNOW_MASK_HLSL).
	const double Noise = M.NoiseAmp * (0.6 * FMath::Sin(Across / 2300.0) + 0.4 * FMath::Sin(Across / 870.0 + 1.3)
		+ 0.3 * FMath::Sin((Across + Along) / 1300.0));
	const double Snow = FMath::SmoothStep<double>(M.Line - M.Width, M.Line + M.Width, Along + Noise);
	const double Fade = 1.0 - FMath::SmoothStep<double>(M.Radius * 0.87, M.Radius, Local.Size());
	const double Highlands = FMath::SmoothStep(2150.0, 5400.0, Location.Z + Noise * .25)
		* SnowRadius(Local.Size(), SoutheastHighlandsRadius, .68);
	const double SeaExposure = FMath::Lerp(.48, 1.0, FMath::SmoothStep(40.0, 1150.0, Location.Z));
	double Amount = FMath::Max(Snow * Fade * SeaExposure, Highlands);
	if (bWorldLayout)
	{
		const FVector2D Southwest(ScalebornWorldLayout::RegionCenter(TEXT("SouthwestIsland")));
		const FVector2D SwLocal = FVector2D(Location) - Southwest;
		const double Drift = 980.0 * FMath::Sin(SwLocal.X / 11700.0) * FMath::Cos(SwLocal.Y / 9900.0);
		const double Elevation = FMath::SmoothStep(550.0, 3400.0, Location.Z + Drift);
		Amount = FMath::Max(Amount, Elevation * SnowRadius(SwLocal.Size(), SouthwestRadius, .88));
		Amount = FMath::Max(Amount, SnowRadius((SwLocal - CoveOffset).Size(), CoveRadius, .68));
	}
	return static_cast<float>(Amount);
}

UPhysicalMaterial* UScalebornSnowLibrary::GetSnowPhysMaterial()
{
	// Loaded as a plain object so the module needs no PhysicsCore link dependency for UPhysicalMaterial::StaticClass.
	static TWeakObjectPtr<UObject> Cached;
	if (!Cached.IsValid())
	{
		UObject* Loaded = ScalebornSnow::LoadSnowAsset<UObject>(TEXT("PM_SB_Snow"));
		if (Loaded && Loaded->GetClass()->GetFName() == TEXT("PhysicalMaterial"))
		{
			Cached = Loaded;
		}
	}
	return static_cast<UPhysicalMaterial*>(Cached.Get());
}

// ---------------------------------------------------------------------------------------------------------------

UScalebornSnowTracksComponent::UScalebornSnowTracksComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UScalebornSnowTracksComponent::BeginPlay()
{
	Super::BeginPlay();
	Feet[0].Bone = TEXT("foot_l");
	Feet[1].Bone = TEXT("foot_r");
	if (UMaterialInterface* Base = ScalebornSnow::LoadSnowAsset<UMaterialInterface>(TEXT("M_SB_SnowFootprint")))
	{
		for (int32 Kind = 0; Kind < 3; ++Kind)
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, this);
			MID->SetScalarParameterValue(TEXT("Mirror"), Kind == 1 ? 1.f : 0.f);
			MID->SetScalarParameterValue(TEXT("Groove"), Kind == 2 ? 1.f : 0.f);
			Materials.Add(MID);
		}
	}
	else
	{
		SetComponentTickEnabled(false);
	}
}

void UScalebornSnowTracksComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || DeltaTime <= 0.002f || !Character->GetMesh())
	{
		return;
	}
	Tracks.RemoveAll([](const TObjectPtr<UDecalComponent>& Decal) { return !IsValid(Decal); });
	const FVector At = Character->GetActorLocation();
	if (UScalebornSnowLibrary::GetSnowAmount(this, At) < 0.3f)
	{
		Feet[0].bValid = Feet[1].bValid = false;
		return;
	}
	const FVector Forward = Character->GetVelocity().Size2D() > 30.f ? Character->GetVelocity().GetSafeNormal2D()
		: Character->GetActorForwardVector().GetSafeNormal2D();

	const UScalebornSandSlideComponent* Slide = Character->FindComponentByClass<UScalebornSandSlideComponent>();
	if (Slide && Slide->IsSliding())
	{
		// One continuous groove while sliding instead of footprints.
		if (FVector::Dist2D(At, LastGroove) > GrooveSize.Z * 0.7f)
		{
			LastGroove = At;
			Stamp(At, Forward, 2);
		}
		Feet[0].bValid = Feet[1].bValid = false;
		return;
	}
	const UCharacterMovementComponent* Move = Character->GetCharacterMovement();
	if (!Move || !Move->IsMovingOnGround())
	{
		Feet[0].bLifted = Feet[1].bLifted = true;
		return;
	}
	TickFoot(Feet[0], 0, DeltaTime, Forward);
	TickFoot(Feet[1], 1, DeltaTime, Forward);
}

void UScalebornSnowTracksComponent::TickFoot(FFoot& Foot, int32 Side, float DeltaTime, const FVector& Forward)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	const FVector Pos = Character->GetMesh()->GetSocketLocation(Foot.Bone);
	const float Speed = Foot.bValid ? FVector::Dist(Pos, Foot.Last) / DeltaTime : 0.f;
	Foot.Last = Pos;
	const bool bWasValid = Foot.bValid;
	Foot.bValid = true;

	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ScalebornSnowFoot), false, Character);
	Params.bReturnPhysicalMaterial = true;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Pos + FVector(0, 0, 40), Pos - FVector(0, 0, 90), ECC_Visibility, Params))
	{
		Foot.bLifted = true;
		return;
	}
	const float Height = Pos.Z - Hit.ImpactPoint.Z;
	if (Height > 22.f || Speed > 260.f)
	{
		Foot.bLifted = true;
		return;
	}
	if (!bWasValid || !Foot.bLifted || Height > 15.f || Speed > 150.f)
	{
		return;
	}
	Foot.bLifted = false;
	if (Hit.PhysMaterial.Get() != UScalebornSnowLibrary::GetSnowPhysMaterial()
		|| UScalebornSnowLibrary::GetSnowAmount(this, Hit.ImpactPoint) < 0.45f)
	{
		return;
	}
	// The ankle sits a little behind the print's centre.
	Stamp(Hit.ImpactPoint + Forward * 5.f, Forward, Side);
}

void UScalebornSnowTracksComponent::Stamp(const FVector& At, const FVector& Forward, int32 Kind)
{
	if (!Materials.IsValidIndex(Kind))
	{
		return;
	}
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ScalebornSnowStamp), false, GetOwner());
	Params.bReturnPhysicalMaterial = true;
	FVector Normal = FVector::UpVector;
	FVector Point = At;
	if (GetWorld()->LineTraceSingleByChannel(Hit, At + FVector(0, 0, 60), At - FVector(0, 0, 160), ECC_Visibility, Params))
	{
		if (Hit.PhysMaterial.Get() != UScalebornSnowLibrary::GetSnowPhysMaterial())
		{
			return;
		}
		Normal = Hit.ImpactNormal;
		Point = Hit.ImpactPoint;
	}
	// Decals project along their X axis; Z runs along the print (heel to toe).
	const FRotator Rotation = FRotationMatrix::MakeFromXZ(-Normal, Forward).Rotator();
	UDecalComponent* Decal = UGameplayStatics::SpawnDecalAtLocation(GetWorld(), Materials[Kind],
		Kind == 2 ? GrooveSize : FootprintSize, Point, Rotation, 0.f);
	if (!Decal)
	{
		return;
	}
	Decal->SetFadeScreenSize(0.0004f);
	Decal->SetFadeOut(TrackLife, FadeTime, false);
	Decal->SetLifeSpan(TrackLife + FadeTime + 1.f);
	Decal->SortOrder = Kind == 2 ? 0 : 1;
	Tracks.Add(Decal);
	while (Tracks.Num() > MaxTracks)
	{
		if (UDecalComponent* Old = Tracks[0])
		{
			Old->DestroyComponent();
		}
		Tracks.RemoveAt(0);
	}
}

// ---------------------------------------------------------------------------------------------------------------

bool UScalebornSnowSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && (World->WorldType == EWorldType::Game || World->WorldType == EWorldType::PIE);
}

TStatId UScalebornSnowSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UScalebornSnowSubsystem, STATGROUP_Tickables);
}

void UScalebornSnowSubsystem::Tick(float DeltaTime)
{
	UWorld* World = GetWorld();
	if (!World || !World->HasBegunPlay() || World->GetTimeSeconds() < NextScan)
	{
		return;
	}
	NextScan = World->GetTimeSeconds() + 0.5;
	SnowLevelActors();

	APlayerController* PC = World->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	UpdateSnowfall(Pawn);
	ACharacter* Character = Cast<ACharacter>(Pawn);
	if (Character && !Character->ActorHasTag(TEXT("ScalebornDragon")) && !Character->FindComponentByClass<UScalebornSnowTracksComponent>())
	{
		UScalebornSnowTracksComponent* Tracks = NewObject<UScalebornSnowTracksComponent>(Character, TEXT("ScalebornSnowTracks"));
		Character->AddInstanceComponent(Tracks);
		Tracks->RegisterComponent();
	}
}

void UScalebornSnowSubsystem::SnowLevelActors()
{
	using namespace ScalebornSnow;
	UWorld* World = GetWorld();
	const bool bWorldLayout = World->GetMapName().EndsWith(TEXT("LV_PirateBeach"));
	UMaterialInterface* Ground = LoadSnowAsset<UMaterialInterface>(TEXT("MI_SB_SnowGround"));
	UMaterialInterface* Cap = LoadSnowAsset<UMaterialInterface>(TEXT("MI_SB_SnowCap"));
	if (!Ground || !Cap)
	{
		UE_LOG(LogTemp, Warning, TEXT("ScalebornSnow: snow materials missing (run Scripts/build_snow_materials.py)"));
		return;
	}

	auto AddLayer = [&](UStaticMeshComponent* Source, UMaterialInterface* Material)
	{
		AActor* Owner = Source->GetOwner();
		UStaticMeshComponent* Layer = NewObject<UStaticMeshComponent>(Owner);
		Layer->ComponentTags.Add(LayerTag);
		Layer->SetMobility(EComponentMobility::Movable);
		Layer->SetStaticMesh(Source->GetStaticMesh());
		Layer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Layer->SetCanEverAffectNavigation(false);
		Layer->SetGenerateOverlapEvents(false);
		Layer->bReceivesDecals = true;
		for (int32 Slot = 0; Slot < Layer->GetNumMaterials(); ++Slot)
		{
			Layer->SetMaterial(Slot, Material);
		}
		Layer->SetupAttachment(Source);
		Owner->AddInstanceComponent(Layer);
		Layer->RegisterComponent();
		Layer->SetWorldTransform(Source->GetComponentTransform());
		++SnowedMeshes;
	};

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (Actor->ActorHasTag(SnowedTag) || Actor->IsHidden()) continue;
		const bool bReferenceTerrain = Actor->ActorHasTag(TEXT("ScalebornReferenceTerrain"));
		const bool bSouthernTerrain = bReferenceTerrain && (Actor->ActorHasTag(TEXT("MedievalKingdom"))
			|| Actor->ActorHasTag(TEXT("SouthwestIsland")));
		if (bReferenceTerrain && !bSouthernTerrain) continue;

		TInlineComponentArray<UStaticMeshComponent*> Meshes(Actor);
		const auto IsTerrain = [bSouthernTerrain, bWorldLayout](const UStaticMeshComponent* Part)
		{
			return Part->GetStaticMesh() && (bSouthernTerrain
				|| (!bWorldLayout && Part->GetStaticMesh()->GetFName() == TerrainMesh)
				|| FName(TEXT("SM_SouthwestIsland")) == Part->GetStaticMesh()->GetFName());
		};
		const bool bTerrain = Meshes.ContainsByPredicate(IsTerrain);
		Actor->Tags.AddUnique(SnowedTag);
		if (!bTerrain && !Meshes.ContainsByPredicate([this](const UStaticMeshComponent* Part)
			{ return UScalebornSnowLibrary::GetSnowAmount(this, Part->Bounds.Origin) >= .2f; })) continue;
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			if (!Mesh->GetStaticMesh() || Mesh->ComponentHasTag(LayerTag) || !Mesh->IsVisible() || Mesh->bHiddenInGame)
			{
				continue;
			}
			if (IsTerrain(Mesh))
			{
				AddLayer(Mesh, Ground);
				Mesh->SetPhysMaterialOverride(UScalebornSnowLibrary::GetSnowPhysMaterial());
				bTerrainSnowed = true;
				continue;
			}
			const FBoxSphereBounds Bounds = Mesh->Bounds;
			if (Bounds.BoxExtent.GetMax() > 4000.f || Bounds.BoxExtent.GetMax() < 15.f
				|| UScalebornSnowLibrary::GetSnowAmount(this, Bounds.Origin) < 0.2f)
			{
				continue;
			}
			bool bOpaque = Mesh->GetNumMaterials() > 0;
			for (int32 Slot = 0; Slot < Mesh->GetNumMaterials() && bOpaque; ++Slot)
			{
				const UMaterialInterface* Material = Mesh->GetMaterial(Slot);
				bOpaque = Material && Material->GetBlendMode() == BLEND_Opaque;
			}
			if (bOpaque)
			{
				AddLayer(Mesh, Cap);
			}
		}
	}
}

void UScalebornSnowSubsystem::UpdateSnowfall(APawn* Pawn)
{
	const bool bSnowing = Pawn && UScalebornSnowLibrary::GetSnowAmount(this, Pawn->GetActorLocation()) > 0.25f;
	if (bSnowing && (!Snowfall || Snowfall->GetAttachParent() != Pawn->GetRootComponent()))
	{
		if (Snowfall)
		{
			Snowfall->DestroyComponent();
		}
		UNiagaraSystem* System = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/ElvenWatchtower/Particles/NS_SoftSnowing.NS_SoftSnowing"),
			nullptr, LOAD_NoWarn | LOAD_Quiet);
		Snowfall = System ? UNiagaraFunctionLibrary::SpawnSystemAttached(System, Pawn->GetRootComponent(), NAME_None,
			FVector(0, 0, 900), FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, false) : nullptr;
		if (Snowfall)
		{
			Snowfall->SetAbsolute(false, true, false);
		}
	}
	else if (Snowfall)
	{
		if (bSnowing && !Snowfall->IsActive())
		{
			Snowfall->Activate();
		}
		else if (!bSnowing && Snowfall->IsActive())
		{
			Snowfall->Deactivate();
		}
	}
}
