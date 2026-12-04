#include "ScalebornSandSlide.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DecalComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "LandscapeHeightfieldCollisionComponent.h"
#include "LandscapeLayerInfoObject.h"
#include "LandscapeProxy.h"
#include "Materials/MaterialInterface.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "ScalebornGroundSurface.h"
#include "ScalebornSandRenderPatch.h"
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
	const TCHAR* SnowSprayPath = TEXT("/Game/Scaleborn/Environment/Snow/M_SB_SnowSpray.M_SB_SnowSpray");
	const TCHAR* AshSprayPath = TEXT("/Game/Scaleborn/World/ReferenceCoast/SurfacePilot/M_SB_AshSpray.M_SB_AshSpray");
	const TCHAR* AshGroundPath = TEXT("/Game/Scaleborn/World/ReferenceCoast/SurfacePilot/PM_SB_Ash.PM_SB_Ash");
	const TCHAR* VolcanicSandPath = TEXT("/Game/Scaleborn/World/ReferenceCoast/SurfacePilot/PM_SB_VolcanicSand.PM_SB_VolcanicSand");
	const TCHAR* VolcanicSandSprayPath = TEXT("/Game/Scaleborn/World/ReferenceCoast/SurfacePilot/M_SB_VolcanicSandSpray.M_SB_VolcanicSandSpray");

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
	for (TFieldIterator<FArrayProperty> It(SlideLogic->GetClass()); It; ++It)
	{
		const auto* Inner = CastField<FObjectPropertyBase>(It->Inner);
		if (Inner && Inner->PropertyClass == UPhysicalMaterial::StaticClass()
			&& It->GetName().Replace(TEXT(" "), TEXT("")).Contains(TEXT("GroundPhysMat")))
		{
			GroundListProp = *It;
			break;
		}
	}
	SetGroundListed(LoadObject<UPhysicalMaterial>(nullptr, AshGroundPath, nullptr, LOAD_NoWarn | LOAD_Quiet), true);
	SetGroundListed(LoadObject<UPhysicalMaterial>(nullptr, VolcanicSandPath, nullptr, LOAD_NoWarn | LOAD_Quiet), true);
	SnowGround = UScalebornSnowLibrary::GetSnowPhysMaterial();
	SnowSpray = LoadObject<UMaterialInterface>(nullptr, SnowSprayPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	AshSpray = LoadObject<UMaterialInterface>(nullptr, AshSprayPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	VolcanicSandSpray = LoadObject<UMaterialInterface>(nullptr, VolcanicSandSprayPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	InitializeContactMarks();
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS && WITH_SCALEBORN_FOOTSTEP_LITE
	RenderedTrackPatch = FScalebornSandRenderPatch::Create(*Character);
#endif
	LastYaw = Character->GetActorRotation().Yaw;
}

void UScalebornSandSlideComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	DisconnectFootstepMarks();
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS && WITH_SCALEBORN_FOOTSTEP_LITE
	if (RenderedTrackPatch) RenderedTrackPatch->Destroy();
	RenderedTrackPatch.Reset();
#endif
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (Character && Character->GetCharacterMovement() && SavedWalkableAngle > 0.f)
	{
		Character->GetCharacterMovement()->SetWalkableFloorAngle(SavedWalkableAngle);
	}
	UpdateSprayMaterial(nullptr);
	ActiveSnowFloor.Reset();
	StopClip();
	for (UDecalComponent* Mark : ContactMarks)
	{
		if (IsValid(Mark)) Mark->DestroyComponent();
	}
	ContactMarks.Reset();
	Super::EndPlay(Reason);
}

void UScalebornSandSlideComponent::SetGroundListed(UPhysicalMaterial* Material, bool bListed)
{
	if (!Material || !SlideLogic || !GroundListProp) return;
	FScriptArrayHelper List(GroundListProp, GroundListProp->ContainerPtrToValuePtr<void>(SlideLogic));
	const auto* Inner = CastFieldChecked<FObjectPropertyBase>(GroundListProp->Inner);
	for (int32 i = 0; i < List.Num(); ++i)
	{
		if (Inner->GetObjectPropertyValue(List.GetRawPtr(i)) == Material)
		{
			if (!bListed) List.RemoveValues(i, 1);
			return;
		}
	}
	if (bListed) Inner->SetObjectPropertyValue(List.GetRawPtr(List.AddValue()), Material);
}

void UScalebornSandSlideComponent::UpdateSnowGround(ACharacter* Character)
{
	// Snow's physical override represents an entire component. Restrict it to covered ground using the snow material mask.
	if (!SnowGround || !GroundListProp) return;
	const UCharacterMovementComponent* Move = Character->GetCharacterMovement();
	const bool bWant = Move && Move->CurrentFloor.IsWalkableFloor()
		&& UScalebornSnowLibrary::GetSnowAmount(this, Move->CurrentFloor.HitResult.ImpactPoint) > 0.5f;
	if (bWant != bSnowListed)
	{
		bSnowListed = bWant;
		SetGroundListed(SnowGround, bWant);
	}
}

void UScalebornSandSlideComponent::UpdateSprayMaterial(UMaterialInterface* Material)
{
	const FObjectPropertyBase* Prop = SlideLogic ? FindFProperty<FObjectPropertyBase>(SlideLogic->GetClass(), TEXT("ParticleComp")) : nullptr;
	UPrimitiveComponent* Particles = Prop ? Cast<UPrimitiveComponent>(Prop->GetObjectPropertyValue_InContainer(SlideLogic)) : nullptr;
	if (!IsValid(Particles))
	{
		return;
	}
	const int32 MaterialCount = Particles->GetNumMaterials();
	if (Particles != SprayParticles.Get() || MaterialCount != OriginalSprayMaterials.Num())
	{
		SprayParticles = Particles;
		AppliedSpray.Reset();
		OriginalSprayMaterials.Reset();
		for (int32 Index = 0; Index < MaterialCount; ++Index)
		{
			OriginalSprayMaterials.Add(Particles->GetMaterial(Index));
		}
	}
	if (Material == AppliedSpray.Get())
	{
		return;
	}
	// Cascade retains its current emitter material after a null override. Restore the authored
	// material explicitly so the renderer and the live emitter agree on the material in use.
	for (int32 Index = 0; Index < OriginalSprayMaterials.Num(); ++Index)
	{
		if (UMaterialInterface* Original = OriginalSprayMaterials[Index])
		{
			Particles->SetMaterial(Index, Material ? Material : Original);
		}
	}
	AppliedSpray = Material;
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
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS && WITH_SCALEBORN_FOOTSTEP_LITE
	if (RenderedTrackPatch) RenderedTrackPatch->Tick();
#endif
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
	UCharacterMovementComponent* Move = Character->GetCharacterMovement();
	const bool bNowSliding = ReadSliding() && Move && Move->IsMovingOnGround();
	UMaterialInterface* Spray = nullptr;
	EScalebornGroundSurface Surface = EScalebornGroundSurface::Unknown;
	FHitResult Ground;
	if (bNowSliding && UScalebornGroundSurfaceLibrary::TraceCharacterGround(Character, Ground))
	{
		Surface = UScalebornGroundSurfaceLibrary::ClassifyGroundHit(this, Ground);
		if (Surface == EScalebornGroundSurface::Ash) Spray = AshSpray;
		else if (Surface == EScalebornGroundSurface::Snow) Spray = SnowSpray;
		else if (Surface == EScalebornGroundSurface::VolcanicSand) Spray = VolcanicSandSpray;
	}
	UpdateSprayMaterial(Spray);
	ActiveSnowFloor = (bNowSliding && Surface == EScalebornGroundSurface::Snow) ? Ground.GetComponent() : nullptr;
	if (bNowSliding != bSliding)
	{
		bSliding = bNowSliding;
		// Steep dune faces past the normal walkable angle would drop her into a fall mid-slide: keep her on the sand.
		if (Move)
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
		if (bLost || (Want != ActiveClip && SinceClipChange >= MinLeanTime))
		{
			PlayClip(Want);
		}
	}
	UpdateContactMarks(*Character, Surface, Ground);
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

void UScalebornSnowSlideCameraModifier::ModifyCamera(float DeltaTime, FVector ViewLocation, FRotator ViewRotation,
	float FOV, FVector& NewViewLocation, FRotator& NewViewRotation, float& NewFOV)
{
	NewViewLocation = ViewLocation;
	NewViewRotation = ViewRotation;
	NewFOV = FOV;

	AActor* Target = GetViewTarget();
	if (Target != LastViewTarget.Get())
	{
		CurrentLift = 0.0;
		LastViewTarget = Target;
	}

	const APlayerController* PC = CameraOwner ? CameraOwner->GetOwningPlayerController() : nullptr;
	ACharacter* Rider = Cast<ACharacter>(Target);
	if (!PC || !PC->IsLocalController() || !Rider || PC->GetPawn() != Rider || Rider->GetAttachParentActor())
	{
		CurrentLift = 0.0;
		return;
	}

	const UScalebornSandSlideComponent* Slide = Rider->FindComponentByClass<UScalebornSandSlideComponent>();
	UPrimitiveComponent* SnowFloor = Slide ? Slide->GetActiveSnowSlideFloor().Get() : nullptr;

	double TargetLift = 0.0;
	if (SnowFloor)
	{
		double Aspect = 16.0 / 9.0;
		const float CachedAspect = CameraOwner->GetCameraCacheView().AspectRatio;
		if (CachedAspect > 0.1f)
		{
			Aspect = CachedAspect;
		}
		else if (GEngine && GEngine->GameViewport)
		{
			FVector2D ViewportSize;
			GEngine->GameViewport->GetViewportSize(ViewportSize);
			if (ViewportSize.X > 1.0 && ViewportSize.Y > 1.0) Aspect = ViewportSize.X / ViewportSize.Y;
		}
		const double NearDist = CameraOwner->GetCameraCacheView().GetFinalPerspectiveNearClipPlane();
		const double HalfVertTan = FMath::Tan(FMath::DegreesToRadians(FOV * 0.5)) / Aspect;
		const FVector Forward = ViewRotation.Vector();
		const FVector Up = FRotationMatrix(ViewRotation).GetUnitAxis(EAxis::Z);

		FCollisionQueryParams FloorQuery(SCENE_QUERY_STAT(ScalebornSnowSlideCameraFloor), true, Rider);
		constexpr double MinClearanceCm = 6.0;
		constexpr double MaxLiftCm = 36.0;
		for (const double Dist : {NearDist, 50.0, 100.0})
		{
			const FVector SamplePt = ViewLocation + Forward * Dist - Up * (Dist * HalfVertTan);
			FHitResult Hit;
			if (SnowFloor->LineTraceComponent(Hit, SamplePt + FVector(0.0, 0.0, 200.0),
					SamplePt - FVector(0.0, 0.0, 200.0), FloorQuery)
				&& !Hit.bStartPenetrating)
			{
				TargetLift = FMath::Max(TargetLift, MinClearanceCm - (SamplePt.Z - Hit.ImpactPoint.Z));
			}
		}
		TargetLift = FMath::Clamp(TargetLift, 0.0, MaxLiftCm);
	}

	CurrentLift = FMath::FInterpTo(CurrentLift, TargetLift, DeltaTime, SnowFloor ? 10.f : 8.f);
	if (CurrentLift < 0.05)
	{
		CurrentLift = 0.0;
		return;
	}

	// Check the applied offset, including the remaining lift while blending out.
	if (UWorld* World = Rider->GetWorld())
	{
		FCollisionQueryParams CeilingQuery(SCENE_QUERY_STAT(ScalebornSnowSlideCameraCeiling), false, Rider);
		FHitResult CeilingHit;
		constexpr double OverheadMargin = 6.0;
		const double CheckDistance = CurrentLift + OverheadMargin;
		if (World->SweepSingleByChannel(CeilingHit, ViewLocation, ViewLocation + FVector(0.0, 0.0, CheckDistance),
				FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(12.f), CeilingQuery))
		{
			CurrentLift = FMath::Max(0.0, CeilingHit.Time * CheckDistance - OverheadMargin);
		}
	}
	NewViewLocation.Z += CurrentLift;
}
