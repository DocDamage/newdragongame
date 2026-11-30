#include "ScalebornExecutable.h"

#include "Animation/Skeleton.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"

FName IScalebornExecutable::ExecutionSkeletonKey(const ACharacter& Character)
{
	const USkeletalMesh* Mesh = Character.GetMesh()->GetSkeletalMeshAsset();
	const USkeleton* Skeleton = Mesh ? Mesh->GetSkeleton() : nullptr;
	return Skeleton ? Skeleton->GetFName() : NAME_None;
}

FVector IScalebornExecutable::GetExecutionImpactPoint(const ACharacter& Victim, FName Bone)
{
	const USkeletalMeshComponent* Mesh = Victim.GetMesh();
	if (Mesh && !Bone.IsNone() && Mesh->DoesSocketExist(Bone)) return Mesh->GetSocketLocation(Bone);
	if (Mesh && Mesh->DoesSocketExist(TEXT("Chest"))) return Mesh->GetSocketLocation(TEXT("Chest"));
	return Victim.GetActorLocation() + FVector(0, 0, 34);
}

bool IScalebornExecutable::IsFatalExecutionDamage(const TWeakObjectPtr<ACharacter>& Attacker,
	const FDamageEvent& Event, const AActor* Causer)
{
	return Attacker.IsValid() && Attacker.Get() == Causer && Event.DamageTypeClass == UScalebornExecutionDamage::StaticClass();
}

bool IScalebornExecutable::RagdollExecutionVictim(ACharacter& Victim, const FVector& Direction)
{
	USkeletalMeshComponent* Mesh = Victim.GetMesh();
	if (!Mesh->GetPhysicsAsset()) return false;

	Victim.GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Victim.SetActorEnableCollision(true);
	Mesh->Stop();
	Mesh->SetCollisionProfileName(TEXT("Ragdoll"));
	Mesh->SetAllBodiesSimulatePhysics(true);
	if (!Mesh->IsAnySimulatingPhysics())
	{
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return false;
	}
	Mesh->WakeAllRigidBodies();
	Mesh->AddImpulseToAllBodiesBelow(Direction.GetSafeNormal2D() * 210.f + FVector(0, 0, 60), NAME_None, true, true);
	return true;
}

void IScalebornExecutable::ApplyFatalExecutionDamage(ACharacter& Victim, ACharacter& Attacker, float Health)
{
	UGameplayStatics::ApplyDamage(&Victim, Health, Attacker.GetController(), &Attacker, UScalebornExecutionDamage::StaticClass());
}
