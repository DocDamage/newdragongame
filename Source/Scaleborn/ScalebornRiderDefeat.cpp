#include "ScalebornRiderActionComponent.h"

#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ScalebornRiderAnimationComponent.h"

float UScalebornRiderActionComponent::BeginDefeat(const AActor* Source)
{
	if (bDefeated) return 1.f;
	Animation->InterruptRideForDefeat();
	const EScalebornRiderWeapon Weapon = EquippedWeapon;
	const EScalebornBladeStyle Blades = BladeStyle;
	const FVector Hit = Source ? Rider->GetActorTransform().InverseTransformPositionNoScale(Source->GetActorLocation()) : FVector::ForwardVector;
	const TCHAR* Direction = FMath::Abs(Hit.Y) > FMath::Abs(Hit.X)
		? Hit.Y < 0.0 ? TEXT("Left") : TEXT("Right") : Hit.X < 0.0 ? TEXT("Back") : TEXT("Forward");
	const TCHAR* AssetSide = FCString::Stricmp(Direction, TEXT("Forward")) == 0 ? TEXT("Front") : Direction;
	const FName DirectionalDefault(FString::Printf(TEXT("Mannequin/Death/MM_Death_%s_01"), AssetSide));
	const FName GearRole(Weapon == EScalebornRiderWeapon::None && !HasDrawnBlades()
		? FString::Printf(TEXT("Unarmed death %s"), Direction)
		: FString::Printf(TEXT("%s death"), GetGameplayEquipment()));
	FName Default = DirectionalDefault;
	if (Weapon == EScalebornRiderWeapon::GreatSword)
		Default = TEXT("Mixamo/Great_Sword/Two_Handed_Sword_Death");
	else if (Weapon == EScalebornRiderWeapon::SwordShield)
		Default = TEXT("Mixamo/Sword_And_Shield/Sword_And_Shield_Death");
	else if (Weapon == EScalebornRiderWeapon::Bow)
		Default = Hit.X < 0.0 ? TEXT("Mixamo/Pro_Longbow/Standing_Death_Backward_01") : TEXT("Mixamo/Pro_Longbow/Standing_Death_Forward_01");
	const FName Defeat = Animation->IsSeated() ? ResolveGameplayAnimation(TEXT("Riding/Bow_Arrow/Death/AS_Death_1"))
		: GetAssignedGameplayAnimation(GearRole, ResolveGameplayAnimation(Default));

	ResetActions();
	if (Weapon != EScalebornRiderWeapon::None) SetEquippedWeapon(Weapon);
	else SetBladeStyle(Blades);
	bDefeated = true;
	Rider->SetCanBeDamaged(false);
	Rider->StopJumping();
	Rider->GetCharacterMovement()->StopMovementImmediately();
	Rider->GetCharacterMovement()->DisableMovement();
	const FName Clip = Animation->PlayRiderAnimation(Defeat, false, 1.f, false, true) ? Defeat : DirectionalDefault;
	if (Clip != Defeat) Animation->PlayRiderAnimation(Clip, false, 1.f, false, true);
	ShowMessage(TEXT("Scarlett fell. Returning to the start point..."));
	return FMath::Max(0.8f, Animation->GetClipLength(Clip) - 0.05f);
}

void UScalebornRiderActionComponent::EndDefeat()
{
	Animation->ResetAfterDefeat();
	ResetActions();
	bDefeated = false;
	Rider->SetCanBeDamaged(true);
}
