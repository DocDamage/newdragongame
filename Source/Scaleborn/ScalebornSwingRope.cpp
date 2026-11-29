#include "ScalebornSwingRope.h"

#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AScalebornSwingRope::AScalebornSwingRope()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Anchor")));
	Strand = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Rope"));
	Strand->SetupAttachment(RootComponent);
	Strand->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Strand->SetCanEverAffectNavigation(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> RopeMaterial(
		TEXT("/Game/PIrateIsland/Materials/Instances/Woods/MI_RopeAged_01a.MI_RopeAged_01a"));
	Strand->SetStaticMesh(Cylinder.Object);
	if (RopeMaterial.Succeeded())
	{
		Strand->SetMaterial(0, RopeMaterial.Object);
	}
}

void AScalebornSwingRope::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	DrawRope(GetGrip());
}

FVector AScalebornSwingRope::GetGrip() const
{
	return GetActorLocation() - FVector::UpVector * RopeLength;
}

bool AScalebornSwingRope::Claim(ACharacter& Rider)
{
	if (IsInUse())
	{
		return false;
	}
	Holder = &Rider;
	SetActorTickEnabled(true);
	return true;
}

void AScalebornSwingRope::Release(const ACharacter& Rider)
{
	if (Holder.Get() == &Rider)
	{
		Holder.Reset();
	}
}

void AScalebornSwingRope::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const ACharacter* Rider = Holder.Get();
	if (!Rider)
	{
		const FVector Rest = GetGrip();
		const FVector Current = Strand->GetComponentLocation() * 2.0 - GetActorLocation();
		const FVector Back = FMath::VInterpTo(Current, Rest, DeltaTime, 5.0);
		DrawRope(Back);
		if (Back.Equals(Rest, 1.0))
		{
			DrawRope(Rest);
			SetActorTickEnabled(false);
		}
		return;
	}
	const USkeletalMeshComponent* Mesh = Rider->GetMesh();
	DrawRope((Mesh->GetSocketLocation(TEXT("hand_l")) + Mesh->GetSocketLocation(TEXT("hand_r"))) * 0.5);
}

void AScalebornSwingRope::DrawRope(const FVector& Grip)
{
	const FVector Line = Grip - GetActorLocation();
	Strand->SetWorldLocationAndRotation(GetActorLocation() + Line * 0.5, FRotationMatrix::MakeFromZ(Line).Rotator());
	Strand->SetWorldScale3D(FVector(0.065, 0.065, Line.Size() / 100.0));
}

void AScalebornSwingRope::AddPracticeSupport(const FVector& LeftGround, const FVector& RightGround)
{
	UStaticMesh* Timber = LoadObject<UStaticMesh>(nullptr,
		TEXT("/Game/PIrateIsland/StaticMeshes/WoodPlanks/SM_WoodPost3m_04.SM_WoodPost3m_04"));
	if (!Timber)
	{
		return;
	}
	const FVector Up = GetActorLocation() + FVector(0, 0, 13);
	const FVector LeftTop(LeftGround.X, LeftGround.Y, Up.Z);
	const FVector RightTop(RightGround.X, RightGround.Y, Up.Z);
	const auto AddTimber = [this, Timber](FName Name, const FVector& From, const FVector& To)
	{
		UStaticMeshComponent* Post = NewObject<UStaticMeshComponent>(this, Name);
		Post->SetStaticMesh(Timber);
		Post->SetCollisionProfileName(TEXT("BlockAll"));
		Post->SetupAttachment(RootComponent);
		AddInstanceComponent(Post);
		Post->RegisterComponent();
		const FBox Bounds = Timber->GetBoundingBox();
		const FQuat Rotation = FRotationMatrix::MakeFromZ(To - From).ToQuat();
		const FVector Scale(0.85, 0.85, (To - From).Size() / FMath::Max(Bounds.GetSize().Z, 1.0));
		Post->SetWorldTransform(FTransform(Rotation, (From + To) * 0.5 - Rotation.RotateVector(Bounds.GetCenter() * Scale), Scale));
	};
	AddTimber(TEXT("RopeLeftPost"), LeftGround, LeftTop);
	AddTimber(TEXT("RopeRightPost"), RightGround, RightTop);
	AddTimber(TEXT("RopeCrossbeam"), LeftTop, RightTop);
}
