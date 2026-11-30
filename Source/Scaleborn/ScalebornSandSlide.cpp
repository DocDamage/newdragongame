#include "ScalebornSandSlide.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "LandscapeHeightfieldCollisionComponent.h"
#include "LandscapeLayerInfoObject.h"
#include "LandscapeProxy.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "ScalebornSnow.h"

namespace
{
	const TCHAR* SlideLogicPath = TEXT("/Game/DynamicDesertSlide/BP/Slide/Comp_Slide.Comp_Slide_C");
	const TCHAR* ClipPaths[] = {
		TEXT("/Game/Scaleborn/Animations/SandSlide/AS_SB_SandSlide.AS_SB_SandSlide"),
		TEXT("/Game/Scaleborn/Animations/SandSlide/AS_SB_SandSlide_Left.AS_SB_SandSlide_Left"),
		TEXT("/Game/Scaleborn/Animations/SandSlide/AS_SB_SandSlide_Right.AS_SB_SandSlide_Right"),
	};
	const FName SlideSlot(TEXT("DefaultSlot"));

	UClass* LoadSlideLogicClass()
	{
		static TSoftClassPtr<UActorComponent> Class{FSoftObjectPath(SlideLogicPath)};
		return Class.LoadSynchronous();
	}
}

UScalebornSandSlideComponent::UScalebornSandSlideComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UScalebornSandSlideComponent::BeginPlay()
{
	Super::BeginPlay();
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	UClass* LogicClass = LoadSlideLogicClass();
	if (!Character || !LogicClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("ScalebornSandSlide: %s"), Character ? TEXT("Comp_Slide not found (DynamicDesertSlide pack missing)") : TEXT("owner is not a Character"));
		SetComponentTickEnabled(false);
		return;
	}
	SlideLogic = Character->FindComponentByClass(LogicClass);
	if (!SlideLogic)
	{
		SlideLogic = NewObject<UActorComponent>(Character, LogicClass, TEXT("SandSlideLogic"));
		Character->AddInstanceComponent(SlideLogic);
		SlideLogic->RegisterComponent(); // runs Comp_Slide's BeginPlay, which caches the owner's walk speed
	}
	for (const TCHAR* Path : ClipPaths)
	{
		Clips.Add(LoadObject<UAnimSequence>(nullptr, Path));
	}
	LastYaw = Character->GetActorRotation().Yaw;
}

void UScalebornSandSlideComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (Character && Character->GetCharacterMovement() && SavedWalkableAngle > 0.f)
	{
		Character->GetCharacterMovement()->SetWalkableFloorAngle(SavedWalkableAngle);
	}
	StopClip();
	Super::EndPlay(Reason);
}

void UScalebornSandSlideComponent::UpdateSnowGround(ACharacter* Character)
{
	// Comp_Slide slides on the physical materials in its GroundPhysMat list. Snowed terrain reports PM_SB_Snow over the
	// whole Southeast Coast mesh, so it is only listed while the character stands where the snow actually lies.
	UPhysicalMaterial* Snow = UScalebornSnowLibrary::GetSnowPhysMaterial();
	if (!SlideLogic || !Snow)
	{
		return;
	}
	if (!GroundListProp)
	{
		for (TFieldIterator<FArrayProperty> It(SlideLogic->GetClass()); It; ++It)
		{
			if (It->GetName().Replace(TEXT(" "), TEXT("")).Contains(TEXT("GroundPhysMat")) && CastField<FObjectPropertyBase>(It->Inner))
			{
				GroundListProp = *It;
				break;
			}
		}
		if (!GroundListProp)
		{
			return;
		}
	}
	const bool bWant = UScalebornSnowLibrary::GetSnowAmount(this, Character->GetActorLocation()) > 0.5f;
	if (bWant == bSnowListed)
	{
		return;
	}
	bSnowListed = bWant;
	FScriptArrayHelper List(GroundListProp, GroundListProp->ContainerPtrToValuePtr<void>(SlideLogic));
	const FObjectPropertyBase* Inner = CastField<FObjectPropertyBase>(GroundListProp->Inner);
	int32 Found = INDEX_NONE;
	for (int32 i = 0; i < List.Num(); ++i)
	{
		if (Inner->GetObjectPropertyValue(List.GetRawPtr(i)) == Snow)
		{
			Found = i;
			break;
		}
	}
	if (bWant && Found == INDEX_NONE)
	{
		Inner->SetObjectPropertyValue(List.GetRawPtr(List.AddValue()), Snow);
	}
	else if (!bWant && Found != INDEX_NONE)
	{
		List.RemoveValues(Found, 1);
	}
}

void UScalebornSandSlideComponent::UpdateSprayMaterial(bool bSnow)
{
	// The pack's slide smoke is sand coloured; on snow, swap its material for a white snow spray.
	const FObjectPropertyBase* Prop = SlideLogic ? FindFProperty<FObjectPropertyBase>(SlideLogic->GetClass(), TEXT("ParticleComp")) : nullptr;
	UPrimitiveComponent* Particles = Prop ? Cast<UPrimitiveComponent>(Prop->GetObjectPropertyValue_InContainer(SlideLogic)) : nullptr;
	if (!Particles)
	{
		return;
	}
	static TWeakObjectPtr<UMaterialInterface> Spray;
	if (!Spray.IsValid())
	{
		Spray = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Scaleborn/Environment/Snow/M_SB_SnowSpray.M_SB_SnowSpray"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (Particles == SprayParticles.Get() && bSnow == bSprayApplied)
	{
		return;
	}
	SprayParticles = Particles;
	bSprayApplied = bSnow;
	// nullptr puts each emitter back on its own material.
	for (int32 Index = 0; Index < FMath::Max(1, Particles->GetNumMaterials()); ++Index)
	{
		Particles->SetMaterial(Index, bSnow ? Spray.Get() : nullptr);
	}
}

bool UScalebornSandSlideComponent::ReadSliding() const
{
	if (!SlideLogic)
	{
		return false;
	}
	const FBoolProperty* Prop = FindFProperty<FBoolProperty>(SlideLogic->GetClass(), TEXT("Sliding"));
	return Prop && Prop->GetPropertyValue_InContainer(SlideLogic);
}

void UScalebornSandSlideComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || DeltaTime <= 0.f)
	{
		return;
	}
	// Yaw rate of the travel direction. Skip near-frozen frames (time dilation): dividing by them makes noise huge.
	const FVector Velocity = Character->GetVelocity();
	const float Yaw = Velocity.Size2D() > 50.f ? Velocity.Rotation().Yaw : Character->GetActorRotation().Yaw;
	if (DeltaTime > 0.002f)
	{
		const float YawRate = FMath::Clamp(FMath::FindDeltaAngleDegrees(LastYaw, Yaw) / DeltaTime, -360.f, 360.f);
		SmoothedYawRate = FMath::FInterpTo(SmoothedYawRate, YawRate, DeltaTime, 6.f);
		LastYaw = Yaw;
	}
	SinceClipChange += DeltaTime;

	UpdateSnowGround(Character);
	const bool bNowSliding = ReadSliding();
	UpdateSprayMaterial(bNowSliding && bSnowListed);
	if (bNowSliding != bSliding)
	{
		bSliding = bNowSliding;
		// Steep dune faces past the normal walkable angle would drop her into a fall mid-slide: keep her on the sand.
		if (UCharacterMovementComponent* Move = Character->GetCharacterMovement())
		{
			if (bSliding)
			{
				SavedWalkableAngle = Move->GetWalkableFloorAngle();
				Move->SetWalkableFloorAngle(FMath::Max(SavedWalkableAngle, SlideWalkableAngle));
			}
			else if (SavedWalkableAngle > 0.f)
			{
				Move->SetWalkableFloorAngle(SavedWalkableAngle);
				SavedWalkableAngle = 0.f;
			}
		}
		if (!bSliding)
		{
			StopClip();
		}
	}
	if (bSliding)
	{
		// Lean in at LeanYawRate, straighten again below half of it; hold each lean at least MinLeanTime.
		int32 Want = ActiveClip == INDEX_NONE ? 0 : ActiveClip;
		const float Release = LeanYawRate * 0.5f;
		if (Want == 0)
		{
			Want = SmoothedYawRate < -LeanYawRate ? 1 : SmoothedYawRate > LeanYawRate ? 2 : 0;
		}
		else if ((Want == 1 && SmoothedYawRate > -Release) || (Want == 2 && SmoothedYawRate < Release))
		{
			Want = 0;
		}
		UAnimInstance* Anim = Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr;
		const bool bLost = !ActiveMontage || !Anim || !Anim->Montage_IsPlaying(ActiveMontage);
		// Airborne off a dune lip, the rider's own fall/landing clips own the slot: only (re)start on the ground.
		const UCharacterMovementComponent* Move = Character->GetCharacterMovement();
		const bool bGrounded = Move && Move->IsMovingOnGround();
		if (bGrounded && (bLost || (Want != ActiveClip && SinceClipChange >= MinLeanTime)))
		{
			PlayClip(Want);
		}
	}
}

void UScalebornSandSlideComponent::PlayClip(int32 Index)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	UAnimInstance* Anim = Character && Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr;
	UAnimSequence* Clip = Clips.IsValidIndex(Index) ? Clips[Index].Get() : nullptr;
	if (!Anim || !Clip)
	{
		return;
	}
	// Carry the loop phase across lean changes so the legs don't restart.
	float StartAt = 0.f;
	if (ActiveMontage && Anim->Montage_IsPlaying(ActiveMontage))
	{
		StartAt = FMath::Fmod(Anim->Montage_GetPosition(ActiveMontage), Clip->GetPlayLength());
	}
	ActiveMontage = Anim->PlaySlotAnimationAsDynamicMontage(Clip, SlideSlot, BlendTime, BlendTime, 1.f, 100000, -1.f, StartAt);
	ActiveClip = Index;
	SinceClipChange = 0.f;
}

void UScalebornSandSlideComponent::StopClip()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	UAnimInstance* Anim = Character && Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr;
	if (Anim && ActiveMontage && Anim->Montage_IsPlaying(ActiveMontage))
	{
		Anim->Montage_Stop(BlendTime + 0.1f, ActiveMontage);
	}
	ActiveMontage = nullptr;
	ActiveClip = INDEX_NONE;
}

bool UScalebornSandSlideSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && (World->WorldType == EWorldType::Game || World->WorldType == EWorldType::PIE);
}

TStatId UScalebornSandSlideSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UScalebornSandSlideSubsystem, STATGROUP_Tickables);
}

void UScalebornSandSlideSubsystem::Tick(float DeltaTime)
{
	UWorld* World = GetWorld();
	if (!World || !World->HasBegunPlay() || World->GetTimeSeconds() < NextScan)
	{
		return;
	}
	NextScan = World->GetTimeSeconds() + 0.5;
	APlayerController* PC = World->GetFirstPlayerController();
	ACharacter* Character = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	// On-foot characters only: the dragon is tagged, and characters that already carry the pack's own slide (its demo
	// mannequin) are left to their own anim blueprint.
	if (!Character || Character->ActorHasTag(TEXT("ScalebornDragon")) || Character->FindComponentByClass<UScalebornSandSlideComponent>())
	{
		return;
	}
	if (UClass* LogicClass = LoadSlideLogicClass(); LogicClass && Character->FindComponentByClass(LogicClass))
	{
		return;
	}
	UScalebornSandSlideComponent* Slide = NewObject<UScalebornSandSlideComponent>(Character, TEXT("ScalebornSandSlide"));
	Character->AddInstanceComponent(Slide);
	Slide->RegisterComponent();
}

void UScalebornSandSlideLibrary::RefreshLandscapePhysMaterials(ALandscapeProxy* Landscape)
{
#if WITH_EDITOR
	if (Landscape)
	{
		Landscape->ChangedPhysMaterial();
	}
#endif
}

FString UScalebornSandSlideLibrary::DescribeLandscapeCollision(ALandscapeProxy* Landscape, int32 MaxComponents)
{
	FString Out;
	if (!Landscape)
	{
		return Out;
	}
	TArray<ULandscapeHeightfieldCollisionComponent*> Comps;
	Landscape->GetComponents(Comps);
	int32 WithDominant = 0, Shown = 0;
	TMap<FString, int32> LayerCounts, CookedCounts;
	for (ULandscapeHeightfieldCollisionComponent* Comp : Comps)
	{
#if WITH_EDITORONLY_DATA
		WithDominant += Comp->DominantLayerData.GetBulkDataSize() > 0 ? 1 : 0;
		for (ULandscapeLayerInfoObject* Info : Comp->ComponentLayerInfos)
		{
			LayerCounts.FindOrAdd(Info ? FString::Printf(TEXT("%s(%s)"), *Info->GetLayerName().ToString(), Info->GetPhysicalMaterial() ? *Info->GetPhysicalMaterial()->GetName() : TEXT("-")) : TEXT("null"))++;
		}
#endif
		for (UPhysicalMaterial* Mat : Comp->CookedPhysicalMaterials)
		{
			CookedCounts.FindOrAdd(Mat ? Mat->GetName() : TEXT("null"))++;
		}
	}
	Out += FString::Printf(TEXT("components=%d with_dominant_layer=%d | layers:"), Comps.Num(), WithDominant);
	for (const TPair<FString, int32>& P : LayerCounts) Out += FString::Printf(TEXT(" %s=%d"), *P.Key, P.Value);
	Out += TEXT(" | cooked:");
	for (const TPair<FString, int32>& P : CookedCounts) Out += FString::Printf(TEXT(" %s=%d"), *P.Key, P.Value);
	return Out;
}
