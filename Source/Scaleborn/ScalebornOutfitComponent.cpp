#include "ScalebornOutfitComponent.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ScalebornRiderAnimationComponent.h"
#include "ScalebornRiderActionComponent.h"

#if WITH_SCALEBORN_FOOTSTEP_LITE
#include "FSLFootstepComponent.h"
#endif

UScalebornOutfitComponent::UScalebornOutfitComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	DriverMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Characters/Scarlett/Scarlett.Scarlett")));
	OutfitClass = TSoftClassPtr<AActor>(FSoftObjectPath(TEXT("/Game/XANDRA/Characters/F3/Fantasy/Warriors/BP_Scarlett_Warrior_B.BP_Scarlett_Warrior_B_C")));
	// BP_Scarlett_Warrior_B's body mesh sits 97 cm below its capsule, yawed 270: undo that so it lines up with the driver.
	OutfitOffset = FTransform(FRotator(0.f, 90.f, 0.f), FVector(0.f, 0.f, 97.f));
	CapeMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/ScalebornPhysicsReview/SK_ScarlettCapeWarriorB.SK_ScarlettCapeWarriorB")));
	// Codex's spine_05 attach transform, re-centred between the clavicles for a standing pose (see Scripts/place_on_beach.py).
	CapeOffset = FTransform(FRotator(-88.9f, -110.5f, 55.6f), FVector(-52.12f, 22.21f, 4.47f));
}

void UScalebornOutfitComponent::BeginPlay()
{
	Super::BeginPlay();

	ACharacter* Character = Cast<ACharacter>(GetOwner());
	USkeletalMeshComponent* Driver = Character ? Character->GetMesh() : nullptr;
	if (!Driver)
	{
		UE_LOG(LogTemp, Warning, TEXT("ScalebornOutfit: owner %s has no character mesh"), *GetNameSafe(GetOwner()));
		return;
	}

	if (USkeletalMesh* Mesh = DriverMesh.LoadSynchronous())
	{
		Driver->SetSkeletalMeshAsset(Mesh);
	}
	// The driver only provides the pose; the outfit renders. Keep it animating while invisible.
	Driver->SetVisibility(false, false);
	Driver->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	if (UClass* Cls = OutfitClass.LoadSynchronous())
	{
		// Deferred spawn so auto-possession can be switched off first: the FAB character blueprint is set to
		// auto-possess player 0 and would otherwise take the controls away from this character.
		OutfitActor = GetWorld()->SpawnActorDeferred<AActor>(Cls, Driver->GetComponentTransform(), Character, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (APawn* OutfitPawn = Cast<APawn>(OutfitActor))
		{
			OutfitPawn->AutoPossessPlayer = EAutoReceiveInput::Disabled;
			OutfitPawn->AutoPossessAI = EAutoPossessAI::Disabled;
		}
		if (OutfitActor)
		{
			OutfitActor->FinishSpawning(Driver->GetComponentTransform());
			// The outfit blueprint is a Character in its own right: no collision, no movement, no gravity.
			OutfitActor->SetActorEnableCollision(false);
			if (ACharacter* OutfitCharacter = Cast<ACharacter>(OutfitActor))
			{
				OutfitCharacter->GetCharacterMovement()->DisableMovement();
				OutfitCharacter->GetCharacterMovement()->SetComponentTickEnabled(false);
			}
			OutfitActor->AttachToComponent(Driver, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
			OutfitActor->SetActorRelativeTransform(OutfitOffset);

			TInlineComponentArray<USkeletalMeshComponent*> Parts(OutfitActor);
			for (USkeletalMeshComponent* Part : Parts)
			{
				Part->SetLeaderPoseComponent(Driver, true);
			}
		}
	}

	if (USkeletalMesh* Mesh = CapeMesh.LoadSynchronous())
	{
		Cape = NewObject<USkeletalMeshComponent>(Character, TEXT("ScarlettCape"));
		Cape->SetSkeletalMeshAsset(Mesh);
		Cape->SetAnimationMode(EAnimationMode::AnimationSingleNode);   // reference pose; cloth does the draping
		Cape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Cape->SetupAttachment(Driver, CapeSocket);
		Cape->SetRelativeTransform(CapeOffset);
		Cape->RegisterComponent();
		Character->AddInstanceComponent(Cape);
	}

	if (!Character->FindComponentByClass<UScalebornRiderAnimationComponent>())
	{
		UScalebornRiderAnimationComponent* RiderAnimation = NewObject<UScalebornRiderAnimationComponent>(Character, TEXT("RiderAnimation"));
		Character->AddInstanceComponent(RiderAnimation);
		RiderAnimation->RegisterComponent();
	}
	if (!Character->FindComponentByClass<UScalebornRiderActionComponent>())
	{
		UScalebornRiderActionComponent* RiderActions = NewObject<UScalebornRiderActionComponent>(Character, TEXT("RiderActions"));
		Character->AddInstanceComponent(RiderActions);
		RiderActions->RegisterComponent();
	}
#if WITH_SCALEBORN_FOOTSTEP_LITE
	if (!Character->FindComponentByClass<UFSLFootstepComponent>())
	{
		UFSLFootstepComponent* Footsteps = NewObject<UFSLFootstepComponent>(Character, TEXT("ScarlettFootsteps"));
		Footsteps->SetMesh(Driver);
		Footsteps->AddTickPrerequisiteComponent(Driver);
		Character->AddInstanceComponent(Footsteps);
		Footsteps->RegisterComponent();
	}
#endif
}

void UScalebornOutfitComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (OutfitActor)
	{
		OutfitActor->Destroy();
		OutfitActor = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}
