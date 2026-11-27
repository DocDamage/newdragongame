#include "ScalebornBurningComponent.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

namespace
{
	// Ground patches, so a flame sweeping over the same spot feeds one fire instead of stacking new ones.
	TArray<TWeakObjectPtr<UScalebornBurningComponent>> GPatches;

	float Smooth(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }

	bool IsPartOf(const AActor* Actor, const AActor* Root)
	{
		for (const AActor* A = Actor; A; A = A->GetAttachParentActor())
		{
			if (A == Root)
			{
				return true;
			}
		}
		return false;
	}
}

UScalebornBurningComponent::UScalebornBurningComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetMobility(EComponentMobility::Movable);
	FlameMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Sphere.Sphere")));
	// The dragon's flame-jet material (Scripts/make_fire_jet_material.py): hot core cooling to violet.
	FlameMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Scaleborn/FX/M_SB_FireJet.M_SB_FireJet")));
}

UScalebornBurningComponent* UScalebornBurningComponent::Ignite(AActor* Target, AActor* Source, AController* Instigator, float Duration)
{
	if (!IsValid(Target) || !Target->GetWorld())
	{
		return nullptr;
	}
	UScalebornBurningComponent* Burn = Target->FindComponentByClass<UScalebornBurningComponent>();
	if (!Burn)
	{
		Burn = NewObject<UScalebornBurningComponent>(Target);
		Burn->DamageSource = Source;
		Burn->DamageInstigator = Instigator;
		if (USceneComponent* Root = Target->GetRootComponent())
		{
			Burn->SetupAttachment(Root);
		}
		Target->AddInstanceComponent(Burn);
		Burn->RegisterComponent();
	}
	Burn->Feed(Duration);
	return Burn;
}

UScalebornBurningComponent* UScalebornBurningComponent::IgnitePatch(UWorld* World, const FVector& Location, AActor* Source, AController* Instigator, float Duration)
{
	if (!World)
	{
		return nullptr;
	}
	for (int32 i = GPatches.Num() - 1; i >= 0; --i)
	{
		UScalebornBurningComponent* Patch = GPatches[i].Get();
		if (!Patch)
		{
			GPatches.RemoveAtSwap(i);
			continue;
		}
		if (Patch->GetWorld() == World && FVector::Dist(Patch->PatchCentre, Location) < Patch->PatchRadius * 1.2f)
		{
			Patch->Feed(Duration);
			return Patch;
		}
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AActor* Holder = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform(Location), Params);
	if (!Holder)
	{
		return nullptr;
	}
	USceneComponent* Root = NewObject<USceneComponent>(Holder, TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	Holder->SetRootComponent(Root);
	Root->RegisterComponent();
	Root->SetWorldLocation(Location);

	UScalebornBurningComponent* Patch = NewObject<UScalebornBurningComponent>(Holder);
	Patch->bPatch = true;
	Patch->PatchCentre = Location;
	Patch->DamageSource = Source;
	Patch->DamageInstigator = Instigator;
	Patch->SetupAttachment(Root);
	Holder->AddInstanceComponent(Patch);
	Patch->RegisterComponent();
	Patch->Feed(Duration);
	GPatches.Add(Patch);
	return Patch;
}

void UScalebornBurningComponent::Feed(float Duration)
{
	TimeLeft = FMath::Max(TimeLeft, Duration);
}

void UScalebornBurningComponent::BeginPlay()
{
	Super::BeginPlay();
	AActor* Owner = GetOwner();

	FlameInstances = NewObject<UInstancedStaticMeshComponent>(Owner);
	FlameInstances->SetStaticMesh(FlameMesh.LoadSynchronous());
	FlameInstances->SetMaterial(0, FlameMaterial.LoadSynchronous());
	FlameInstances->NumCustomDataFloats = 2;
	FlameInstances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FlameInstances->SetCastShadow(false);
	FlameInstances->SetCanEverAffectNavigation(false);
	FlameInstances->SetMobility(EComponentMobility::Movable);
	FlameInstances->SetupAttachment(this);
	FlameInstances->SetUsingAbsoluteLocation(true);
	FlameInstances->SetUsingAbsoluteRotation(true);
	FlameInstances->SetUsingAbsoluteScale(true);
	FlameInstances->RegisterComponent();
	FlameInstances->SetWorldTransform(FTransform::Identity);

	Glow = NewObject<UPointLightComponent>(Owner);
	Glow->SetMobility(EComponentMobility::Movable);
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(0.f);
	Glow->SetLightColor(GlowColor);
	Glow->SetAttenuationRadius(900.f);
	Glow->SetCastShadows(false);
	Glow->SetupAttachment(this);
	Glow->SetUsingAbsoluteLocation(true);
	Glow->RegisterComponent();
}

FBox UScalebornBurningComponent::BurnArea() const
{
	if (bPatch)
	{
		return FBox(PatchCentre - FVector(PatchRadius, PatchRadius, 0.f), PatchCentre + FVector(PatchRadius, PatchRadius, 120.f));
	}
	// The owner's visible shape, leaving out the fire's own flames and glow.
	FBox Box(ForceInit);
	TInlineComponentArray<UPrimitiveComponent*> Parts(GetOwner());
	for (const UPrimitiveComponent* Part : Parts)
	{
		if (Part && Part != FlameInstances && Part->IsRegistered() && Part->IsVisible())
		{
			Box += Part->Bounds.GetBox();
		}
	}
	return Box.IsValid ? Box : FBox(GetComponentLocation() - FVector(50.f), GetComponentLocation() + FVector(50.f));
}

void UScalebornBurningComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	TimeLeft -= DeltaTime;
	const FBox Area = BurnArea();
	const FVector Size = Area.GetSize();
	const float Footprint = FMath::Max(0.25f, Size.X * Size.Y / 10000.f);   // m²
	const float Strength = FMath::Clamp(TimeLeft / 1.5f, 0.f, 1.f);         // dies down over its last 1.5 s

	// New flames over the burning area: licking up from the ground for a patch, all over the body for an object.
	if (Strength > 0.f)
	{
		float Count = FMath::Clamp(Footprint * 40.f, 80.f, 300.f) * Strength * DeltaTime + EmitCarry;
		const float BaseSize = FMath::Clamp(FMath::Sqrt(Footprint) * 0.3f, 0.5f, 1.3f);
		for (; Count >= 1.f; Count -= 1.f)
		{
			FFlame& F = Flames.AddDefaulted_GetRef();
			const FVector Inner = Size * 0.42f;
			const float Height = bPatch ? FMath::FRandRange(0.f, 25.f) : Size.Z * FMath::FRandRange(0.35f, 0.95f);
			F.Pos = FVector(Area.GetCenter().X + FMath::FRandRange(-Inner.X, Inner.X), Area.GetCenter().Y + FMath::FRandRange(-Inner.Y, Inner.Y), Area.Min.Z + Height);
			F.Vel = FVector(FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(180.f, 420.f));
			F.Life = FMath::FRandRange(0.5f, 1.0f);
			F.Size = BaseSize * FMath::FRandRange(0.6f, 1.2f);
		}
		EmitCarry = Count;
	}

	for (int32 i = Flames.Num() - 1; i >= 0; --i)
	{
		FFlame& F = Flames[i];
		F.Age += DeltaTime;
		F.Vel.Z += 80.f * DeltaTime;
		F.Vel *= FMath::Max(0.f, 1.f - 1.2f * DeltaTime);
		F.Pos += F.Vel * DeltaTime;
		if (F.Age >= F.Life)
		{
			Flames.RemoveAtSwap(i, EAllowShrinking::No);
		}
	}

	if (FlameInstances)
	{
		TArray<FTransform> Xf;
		Xf.Reserve(Flames.Num());
		for (const FFlame& F : Flames)
		{
			// Flame tongues: tall, swelling then thinning as they rise.
			const float T = F.Age / F.Life;
			const float S = F.Size * (0.6f + 0.7f * T) * (1.f - 0.5f * T * T);
			Xf.Emplace(FQuat::Identity, F.Pos, FVector(S, S, S * 2.4f));
		}
		FlameInstances->ClearInstances();
		if (Xf.Num() > 0)
		{
			FlameInstances->AddInstances(Xf, false, true);
			for (int32 i = 0; i < Flames.Num(); ++i)
			{
				const float T = Flames[i].Age / Flames[i].Life;
				FlameInstances->SetCustomDataValue(i, 0, 0.7f * FMath::Clamp(T / 0.1f, 0.f, 1.f) * (1.f - Smooth((T - 0.4f) / 0.6f)), false);
				FlameInstances->SetCustomDataValue(i, 1, 1.f - T, false);
			}
			FlameInstances->MarkRenderStateDirty();
		}
	}

	if (Glow)
	{
		FlickerClock += DeltaTime;
		const float Flicker = 0.75f + 0.15f * FMath::Sin(FlickerClock * 23.f) + 0.1f * FMath::Sin(FlickerClock * 41.f + 1.3f);
		Glow->SetWorldLocation(FVector(Area.GetCenter().X, Area.GetCenter().Y, Area.Min.Z + Size.Z * 0.6f + 60.f));
		Glow->SetIntensity(FMath::Clamp(Footprint, 1.f, 12.f) * 120.f * Strength * Flicker);
	}

	if (TimeLeft > 0.f)
	{
		DamageClock += DeltaTime;
		if (DamageClock >= 0.25f)
		{
			DamageClock -= 0.25f;
			DealDamage();
		}
	}
	else if (Flames.IsEmpty())
	{
		// Burnt out.
		if (FlameInstances) { FlameInstances->DestroyComponent(); }
		if (Glow) { Glow->DestroyComponent(); }
		if (bPatch)
		{
			GetOwner()->Destroy();
		}
		else
		{
			DestroyComponent();
		}
	}
}

void UScalebornBurningComponent::DealDamage()
{
	const float Amount = BurnDamagePerSecond * 0.25f;
	if (!bPatch)
	{
		UGameplayStatics::ApplyDamage(GetOwner(), Amount, DamageInstigator, DamageSource, UScalebornFireDamage::StaticClass());
		return;
	}
	// A ground fire burns whatever stands in it, and sets characters walking through alight.
	TArray<FOverlapResult> Hits;
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	GetWorld()->OverlapMultiByObjectType(Hits, PatchCentre + FVector(0.f, 0.f, 60.f), FQuat::Identity, Objects, FCollisionShape::MakeSphere(PatchRadius));
	TSet<AActor*> Done;
	for (const FOverlapResult& Hit : Hits)
	{
		AActor* Actor = Hit.GetActor();
		if (!Actor || Actor == GetOwner() || Done.Contains(Actor) || (DamageSource && IsPartOf(Actor, DamageSource)))
		{
			continue;
		}
		Done.Add(Actor);
		UGameplayStatics::ApplyDamage(Actor, Amount, DamageInstigator, DamageSource, UScalebornFireDamage::StaticClass());
		if (Cast<APawn>(Actor))
		{
			Ignite(Actor, DamageSource, DamageInstigator, 3.f);
		}
	}
}
