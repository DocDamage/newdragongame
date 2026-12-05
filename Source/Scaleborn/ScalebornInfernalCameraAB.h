#pragma once

#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace ScalebornInfernalCameraAB
{
	enum class EMode : uint8 { Off, Stock, Shoulder75, Invalid };
	constexpr double ShoulderDeltaCm = 75.0;

	inline EMode Mode()
	{
		FString Value;
		const TCHAR* Cmd = FCommandLine::Get();
		if (!FParse::Value(Cmd, TEXT("ScalebornInfernalCameraAB="), Value))
			return FParse::Param(Cmd, TEXT("ScalebornInfernalCameraAB")) ? EMode::Invalid : EMode::Off;
		if (Value.Equals(TEXT("Stock"), ESearchCase::IgnoreCase)) return EMode::Stock;
		if (Value.Equals(TEXT("Shoulder75"), ESearchCase::IgnoreCase)) return EMode::Shoulder75;
		return EMode::Invalid;
	}

	inline const TCHAR* Name(EMode InMode)
	{
		return InMode == EMode::Shoulder75 ? TEXT("Shoulder75") : TEXT("Stock");
	}

	inline TArray<TSharedPtr<FJsonValue>> Vector(const FVector& Value)
	{
		return { MakeShared<FJsonValueNumber>(Value.X), MakeShared<FJsonValueNumber>(Value.Y), MakeShared<FJsonValueNumber>(Value.Z) };
	}

	inline TArray<TSharedPtr<FJsonValue>> Rotation(const FRotator& Value)
	{
		return Vector({Value.Pitch, Value.Yaw, Value.Roll});
	}

	inline UCameraComponent* FindCamera(APlayerController& Player, ACharacter& Rider)
	{
		if (!Player.IsLocalController() || Player.GetPawn() != &Rider || Player.GetViewTarget() != &Rider
			|| Rider.GetAttachParentActor() || !Player.PlayerCameraManager)
			return nullptr;

		UCameraComponent* ActiveCamera = nullptr;
		for (UCameraComponent* Camera : TInlineComponentArray<UCameraComponent*>(&Rider))
		{
			const auto* Boom = Cast<USpringArmComponent>(Camera->GetAttachParent());
			if (!Camera->IsActive() || !Boom || Boom->GetOwner() != &Rider
				|| Camera->GetAttachSocketName() != USpringArmComponent::SocketName)
				continue;
			if (ActiveCamera) return nullptr;
			ActiveCamera = Camera;
		}
		return ActiveCamera;
	}

	inline TSharedRef<FJsonObject> Observe(APlayerController& Player, ACharacter& Rider, UCameraComponent& Camera)
	{
		const auto* Boom = CastChecked<USpringArmComponent>(Camera.GetAttachParent());
		const auto* Manager = Player.PlayerCameraManager.Get();
		const FVector Desired = Boom->GetUnfixedCameraPosition();
		const FVector Resolved = Boom->GetSocketTransform(USpringArmComponent::SocketName).GetLocation();
		const FVector Origin = Boom->GetComponentLocation() + Boom->TargetOffset;
		const auto Row = MakeShared<FJsonObject>();
		Row->SetNumberField(TEXT("engine_frame"), double(GFrameCounter));
		Row->SetStringField(TEXT("pawn"), GetPathNameSafe(&Rider));
		Row->SetStringField(TEXT("view_target"), GetPathNameSafe(Player.GetViewTarget()));
		Row->SetStringField(TEXT("boom_component"), GetPathNameSafe(Boom));
		Row->SetStringField(TEXT("camera_component"), GetPathNameSafe(&Camera));
		Row->SetBoolField(TEXT("boom_uses_pawn_control_rotation"), Boom->bUsePawnControlRotation);
		Row->SetBoolField(TEXT("collision_enabled"), Boom->bDoCollisionTest);
		Row->SetBoolField(TEXT("collision_fix_applied"), Boom->IsCollisionFixApplied());
		Row->SetNumberField(TEXT("probe_channel"), int32(Boom->ProbeChannel.GetValue()));
		Row->SetNumberField(TEXT("probe_radius_cm"), Boom->ProbeSize);
		Row->SetNumberField(TEXT("target_arm_length_cm"), Boom->TargetArmLength);
		Row->SetNumberField(TEXT("rider_capsule_radius_cm"), Rider.GetCapsuleComponent()->GetScaledCapsuleRadius());
		Row->SetArrayField(TEXT("socket_offset_cm"), Vector(Boom->SocketOffset));
		Row->SetArrayField(TEXT("probe_origin_cm"), Vector(Origin));
		Row->SetArrayField(TEXT("boom_desired_cm"), Vector(Desired));
		Row->SetArrayField(TEXT("boom_resolved_socket_cm"), Vector(Resolved));
		Row->SetNumberField(TEXT("collision_displacement_cm"), FVector::Dist(Desired, Resolved));
		Row->SetArrayField(TEXT("camera_component_cm"), Vector(Camera.GetComponentLocation()));
		Row->SetArrayField(TEXT("manager_camera_cm"), Vector(Manager->GetCameraLocation()));
		Row->SetArrayField(TEXT("control_rot_deg"), Rotation(Player.GetControlRotation()));
		Row->SetArrayField(TEXT("manager_camera_rot_deg"), Rotation(Manager->GetCameraRotation()));
		Row->SetNumberField(TEXT("manager_fov_deg"), Manager->GetFOVAngle());
		Row->SetNumberField(TEXT("camera_component_fov_deg"), Camera.FieldOfView);
		Row->SetBoolField(TEXT("rider_grounded"), Rider.GetCharacterMovement()->IsMovingOnGround());
		Row->SetArrayField(TEXT("rider_velocity_cm_s"), Vector(Rider.GetVelocity()));
		Row->SetArrayField(TEXT("rider_last_move_input"), Vector(Rider.GetCharacterMovement()->GetLastInputVector()));
		Row->SetBoolField(TEXT("key_w_down"), Player.IsInputKeyDown(EKeys::W));
		Row->SetBoolField(TEXT("key_shift_down"), Player.IsInputKeyDown(EKeys::LeftShift));
		Row->SetBoolField(TEXT("key_fire_down"), Player.IsInputKeyDown(EKeys::LeftMouseButton));
		Row->SetBoolField(TEXT("key_aim_down"), Player.IsInputKeyDown(EKeys::RightMouseButton));

		const auto Probe = MakeShared<FJsonObject>();
		// Query this callback's world with the same radius/channel/ignored owner as the arm.
		// This is a repeat query, while IsCollisionFixApplied reports the arm's own update above.
		FHitResult Hit;
		const bool bHit = Boom->bDoCollisionTest && Boom->ProbeSize > 0.f && Origin != Desired
			&& Rider.GetWorld()->SweepSingleByChannel(Hit, Origin, Desired, FQuat::Identity, Boom->ProbeChannel.GetValue(),
				FCollisionShape::MakeSphere(Boom->ProbeSize), FCollisionQueryParams(SCENE_QUERY_STAT(InfernalCameraAB), false, &Rider));
		Probe->SetBoolField(TEXT("blocking_hit"), bHit);
		if (bHit)
		{
			Probe->SetStringField(TEXT("actor"), GetPathNameSafe(Hit.GetActor()));
			Probe->SetStringField(TEXT("component"), GetPathNameSafe(Hit.GetComponent()));
			Probe->SetBoolField(TEXT("start_penetrating"), Hit.bStartPenetrating);
			Probe->SetNumberField(TEXT("fraction"), Hit.Time);
			Probe->SetArrayField(TEXT("location_cm"), Vector(Hit.Location));
		}
		Row->SetObjectField(TEXT("repeat_probe"), Probe);
		return Row;
	}
}
