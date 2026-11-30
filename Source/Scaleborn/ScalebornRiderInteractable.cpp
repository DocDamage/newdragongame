#include "ScalebornRiderInteractable.h"

#include "GameFramework/Pawn.h"
#include "ScalebornRiderActionComponent.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

AScalebornRiderInteractable::AScalebornRiderInteractable()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("InteractionRoot")));
	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	Pivot->SetupAttachment(GetRootComponent());
	Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MovingPart"));
	Visual->SetupAttachment(Pivot);
	Visual->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Base = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Stand"));
	Base->SetupAttachment(GetRootComponent());
	Base->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AScalebornRiderInteractable::Configure(EScalebornInteraction Type, AScalebornRiderInteractable* Target)
{
	Interaction = Type;
	LinkedDoor = Target;
	RefreshVisual();
}

void AScalebornRiderInteractable::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RefreshVisual();
}

void AScalebornRiderInteractable::RefreshVisual()
{
	Base->SetVisibility(Interaction == EScalebornInteraction::Lever || Interaction == EScalebornInteraction::Crop);
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	Base->SetStaticMesh(Cube);
	Pivot->SetRelativeTransform(FTransform::Identity);
	Visual->SetRelativeTransform(FTransform::Identity);
	Visual->SetCollisionEnabled(Interaction == EScalebornInteraction::Door ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	if (IsHearth())
	{
		Visual->SetStaticMesh(nullptr);
		return;
	}
	if (IsCow() || IsWheelbarrow())
	{
		RefreshFarmVisual();
		return;
	}
	if (Interaction == EScalebornInteraction::Door)
	{
		Visual->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LevelPrototyping/Interactable/Door/Meshes/SM_Door.SM_Door")));
	}
	else if (IsCrate())
	{
		Visual->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/JustBStudios/PostApo/Meshes/SM_Box_01.SM_Box_01")));
		Visual->SetCollisionProfileName(TEXT("PhysicsActor"));
		if (const UStaticMesh* CrateMesh = Visual->GetStaticMesh())
		{
			Visual->SetRelativeLocation(FVector(0.0, 0.0, -CrateMesh->GetBoundingBox().Min.Z));
		}
	}
	else if (Interaction == EScalebornInteraction::Lever)
	{
		Base->SetRelativeTransform(FTransform(FVector(0.0, 0.0, 43.0)));
		Base->SetRelativeScale3D(FVector(0.26, 0.28, 0.86));
		Pivot->SetRelativeLocation(FVector(0.0, 0.0, 87.0));
		Visual->SetStaticMesh(Cube);
		Visual->SetRelativeLocation(FVector(0.0, 0.0, 16.0));
		Visual->SetRelativeScale3D(FVector(0.075, 0.075, 0.32));
	}
	else
	{
		Base->SetRelativeLocation(FVector(0.0, 0.0, 6.0));
		Base->SetRelativeScale3D(FVector(0.55, 0.55, 0.12));
		Visual->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Foliage_Meshingun/Foliage_01_General/Mesh/Weed/SM_Wheat_01a.SM_Wheat_01a")));
		UpdateCrop();
	}
}

FVector AScalebornRiderInteractable::GetUsePoint() const
{
	if (IsCow()) return GetActorTransform().TransformPosition(FVector(-43.0, 56.0, 62.0));
	if (IsWheelbarrow()) return GetActorLocation() - GetActorForwardVector() * 75.0 + FVector::UpVector * 73.0;
	if (IsCrate()) return Visual->Bounds.Origin;
	if (Interaction == EScalebornInteraction::Crop) return GetActorLocation() + FVector(0.0, 0.0, 25.0);
	if (IsHearth()) return GetActorLocation() + FVector(0.0, 0.0, 100.0);
	return Interaction == EScalebornInteraction::Lever ? Pivot->GetComponentLocation()
		: FVector(Visual->Bounds.Origin.X, Visual->Bounds.Origin.Y, GetActorLocation().Z + 95.0);
}

FString AScalebornRiderInteractable::GetUsePrompt() const
{
	if (IsHearth()) return TEXT("E / Y Rest by the hearth");
	if (Interaction == EScalebornInteraction::Lever) return TEXT("E / Y Pull lever");
	if (IsCow()) return CanMilk() ? TEXT("E / Y Milk cow") : FString();
	if (IsWheelbarrow()) return TEXT("E / Y Push wheelbarrow");
	if (IsCrate()) return TEXT("E / Y Carry crate");
	if (Interaction == EScalebornInteraction::Crop)
	{
		return CropStage == 0 ? TEXT("E / Y Plant seeds") : CropStage == 1 ? TEXT("E / Y Water seedlings") : TEXT("E / Y Harvest crop");
	}
	return bActivated ? TEXT("E / Y Close door") : TEXT("E / Y Open door");
}

FName AScalebornRiderInteractable::GetUseClip() const
{
	if (IsHearth()) return FName(TEXT("Fab/Camp/RestByFire"));
	if (Interaction == EScalebornInteraction::Lever) return FName(TEXT("Fab/Interaction/ReachLever"));
	if (IsCow()) return FName(TEXT("Mixamo/Farming/Cow_Milking"));
	if (IsCrate()) return FName(TEXT("Mixamo/Farming/Holding_Idle"));
	if (Interaction == EScalebornInteraction::Crop)
	{
		return FName(CropStage == 0 ? TEXT("Mixamo/Farming/Dig_And_Plant_Seeds")
			: CropStage == 1 ? TEXT("Mixamo/Farming/Watering") : TEXT("Mixamo/Farming/Pull_Plant"));
	}
	return FName(TEXT("Fab/Interaction/OpenDoor"));
}

void AScalebornRiderInteractable::ApplyUse()
{
	if (IsHearth()) return;
	if (IsCow())
	{
		MilkReadyTime = GetWorld()->GetTimeSeconds() + 35.0;
		return;
	}
	bActivated = !bActivated;
	if (Interaction == EScalebornInteraction::Crop)
	{
		CropStage = (CropStage + 1) % 3;
		UpdateCrop();
		return;
	}
	SetActorTickEnabled(true);
	if (Interaction == EScalebornInteraction::Lever && LinkedDoor && LinkedDoor->Interaction == EScalebornInteraction::Door)
	{
		LinkedDoor->bActivated = bActivated;
		LinkedDoor->SetActorTickEnabled(true);
	}
}

void AScalebornRiderInteractable::UpdateCrop()
{
	const bool bHarvestReady = CropStage == 2;
	Visual->SetVisibility(CropStage > 0);
	Visual->SetRelativeScale3D(FVector(bHarvestReady ? 1.2 : 0.35));
}

void AScalebornRiderInteractable::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (IsWheelbarrow())
	{
		TickBarrow(DeltaTime);
		return;
	}
	const FRotator Destination = Interaction == EScalebornInteraction::Lever
		? FRotator(bActivated ? 44.f : -36.f, 0.f, 0.f) : FRotator(0.f, bActivated ? 100.f : 0.f, 0.f);
	Pivot->SetRelativeRotation(FMath::RInterpConstantTo(Pivot->GetRelativeRotation(), Destination, DeltaTime, 180.f));
	if (Pivot->GetRelativeRotation().Equals(Destination, 0.2f))
	{
		Pivot->SetRelativeRotation(Destination);
		SetActorTickEnabled(false);
	}
}

void AScalebornRiderInteractable::AttachCrate(AActor& Carrier, USceneComponent& Mesh)
{
	Visual->SetSimulatePhysics(false);
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Visual->AttachToComponent(Pivot, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	Visual->SetRelativeTransform(FTransform::Identity);
	SetOwner(&Carrier);
	AttachToComponent(&Mesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("hand_l"));
	GetRootComponent()->SetRelativeTransform(FTransform(FRotator(15.f, 0.f, 0.f), FVector(15.0, 0.0, -10.0), FVector(0.8)));
}

void AScalebornRiderInteractable::ReleaseCrate(const FVector& Velocity)
{
	const FVector Forward = GetOwner() ? GetOwner()->GetActorForwardVector() : GetActorForwardVector();
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	AddActorWorldOffset(Forward * 60.0);
	SetOwner(nullptr);
	Visual->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Visual->SetSimulatePhysics(true);
	Visual->SetPhysicsLinearVelocity(Velocity);
}

bool AScalebornRiderInteractable::CanInteract_Implementation(APawn* InteractorPawn) const
{
	const auto* Actions = InteractorPawn ? InteractorPawn->FindComponentByClass<UScalebornRiderActionComponent>() : nullptr;
	return Actions && Actions->CanUseWorldInteractable(*this);
}

void AScalebornRiderInteractable::OnInteract_Implementation(APawn* InteractorPawn)
{
	if (auto* Actions = InteractorPawn ? InteractorPawn->FindComponentByClass<UScalebornRiderActionComponent>() : nullptr)
	{
		Actions->UseWorldInteractable(*this);
	}
}

void AScalebornRiderInteractable::GetInteractionWidgetInfo_Implementation(APawn*, FText& OutActionText) const
{
	OutActionText = FText::FromString(GetUsePrompt());
}
