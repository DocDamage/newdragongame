#include "ScalebornKillCamComponent.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraShakeBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/MaterialInterface.h"
#include "ScalebornExecutable.h"
#include "ScalebornPlayerController.h"

namespace
{
	constexpr float ReturnBlend = .4f;
	constexpr float ReleaseRamp = .22f;
	constexpr float FlashTime = .21f;
	const TCHAR* GloryKillMaterial = TEXT("/Game/Hyper/ResourcePack/Effects/Camera/ComboFinisher/M_GloryKill.M_GloryKill");

	FVector SocketOr(const USceneComponent* Component, FName Socket, const FVector& Fallback)
	{
		return Component && !Socket.IsNone() && Component->DoesSocketExist(Socket) ? Component->GetSocketLocation(Socket) : Fallback;
	}

	FVector StrikePoint(const ACharacter& Attacker, const USceneComponent* Weapon, FName Socket)
	{
		if (Weapon && Weapon->DoesSocketExist(Socket)) return Weapon->GetSocketLocation(Socket);
		if (Socket == TEXT("katana_tip"))
		{
			if (const auto* Blade = Cast<UStaticMeshComponent>(Weapon); Blade && Blade->GetStaticMesh())
			{
				const FBox Bounds = Blade->GetStaticMesh()->GetBoundingBox();
				FVector Tip = Bounds.GetCenter();
				const FVector Size = Bounds.GetSize();
				const int32 Axis = Size.X >= Size.Y && Size.X >= Size.Z ? 0 : Size.Y >= Size.Z ? 1 : 2;
				Tip[Axis] = FMath::Abs(Bounds.Min[Axis]) > FMath::Abs(Bounds.Max[Axis]) ? Bounds.Min[Axis] : Bounds.Max[Axis];
				return Blade->GetComponentTransform().TransformPosition(Tip);
			}
		}
		return SocketOr(Attacker.GetMesh(), Socket, SocketOr(Attacker.GetMesh(), TEXT("hand_r"), Attacker.GetActorLocation()));
	}
}

UScalebornKillCamComponent::UScalebornKillCamComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

bool UScalebornKillCamComponent::StartShot(APlayerController& Player, ACharacter& Target, const FScalebornExecutionCameraShot& Settings)
{
	if (const auto* ScalebornPlayer = Cast<AScalebornPlayerController>(&Player);
		!ScalebornPlayer || !Player.IsLocalController() || !ScalebornPlayer->IsKillCamEnabled() || !Player.GetPawn())
		return false;
	EndShot();
	Controller = &Player;
	ControlledPawn = Player.GetPawn();
	PreviousView = Player.GetViewTarget();
	Victim = &Target;
	Shot = Settings;
	StartingDilation = DilationApplied = GetWorld()->GetWorldSettings()->TimeDilation;
	LastRealTime = GetWorld()->GetRealTimeSeconds();
	Phase = EPhase::Tracking;
	SetComponentTickEnabled(true);
	return true;
}

void UScalebornKillCamComponent::StartExecutionShot(ACharacter& Target, const FScalebornExecution& Execution, USceneComponent* Blade)
{
	auto* Player = Cast<APlayerController>(CastChecked<ACharacter>(GetOwner())->GetController());
	if (!Player || !StartShot(*Player, Target, Execution.CameraShot)) return;
	Weapon = Blade;
	TrackSocket = Execution.TrackSocket;
	ImpactBone = Execution.VictimImpactBone;
	Duration = Execution.Duration;
	FirstImpact = Execution.ImpactTimes[0] * Duration;
	UpdateCamera(0.f, true);
}

void UScalebornKillCamComponent::StartBossShot(APlayerController& Player, ACharacter& Target, FName Bone)
{
	// An unrelated boss death must not interrupt a paired shot.
	if (IsShotActive()) return;
	FScalebornExecutionCameraShot Settings;
	Settings.StartDistance = FMath::Max(325.f, Target.GetSimpleCollisionRadius() * 2.2f);
	Settings.EndDistance = Settings.StartDistance * .72f;
	Settings.PostProcess = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(GloryKillMaterial));
	if (!StartShot(Player, Target, Settings)) return;
	bBoss = true;
	TrackSocket = TEXT("hand_r");
	ImpactBone = Bone;
	Duration = .85f;
	Progress = 1.f;
	UpdateCamera(0.f, true);
	PlayImpact(true);
}

void UScalebornKillCamComponent::UpdateExecutionProgress(float NormalizedProgress)
{
	if (Phase == EPhase::Tracking && !bBoss) Progress = FMath::Clamp(NormalizedProgress, 0.f, 1.f);
}

void UScalebornKillCamComponent::PlayImpact(bool bFatal)
{
	if (Phase != EPhase::Tracking) return;
	HitStop = FMath::Max(HitStop, FMath::Clamp(Shot.HitStopLength, 0.f, .25f) * (bFatal ? 1.f : .45f));
	Flash = FlashTime;
	FlashStrength = bFatal ? 1.f : .42f;
	if (APlayerController* Player = Controller.Get())
	{
		if (UClass* Shake = Shot.Shake.LoadSynchronous()) Player->ClientStartCameraShake(Shake, FlashStrength);
	}
	if (HitStop > 0.f) ApplyDilation(bFatal ? .02f : .08f);
}

bool UScalebornKillCamComponent::IsUsingExecutionView() const
{
	return Camera && Controller.IsValid() && Controller->GetViewTarget() == Camera;
}

bool UScalebornKillCamComponent::UpdateCamera(float RealDelta, bool bInitial)
{
	auto* Attacker = Cast<ACharacter>(GetOwner());
	ACharacter* Target = Victim.Get();
	APlayerController* Player = Controller.Get();
	if (!Attacker || !Target || !Player) return false;

	const FVector TargetBone = IScalebornExecutable::GetExecutionImpactPoint(*Target, ImpactBone);
	const FVector AttackerAt = Attacker->GetActorLocation();
	const FVector TargetAt = Target->GetActorLocation();
	FVector Axis = (TargetAt - AttackerAt).GetSafeNormal2D();
	if (Axis.IsNearlyZero()) Axis = Attacker->GetActorForwardVector().GetSafeNormal2D();
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Axis);
	const float FollowStart = FMath::Max(0.f, FirstImpact - .25f);
	const float Follow = FMath::SmoothStep(FollowStart, FMath::Max(FollowStart + .01f, FirstImpact), Progress * Duration);
	const float Release = Phase == EPhase::Release ? FMath::Clamp(PhaseTime / ReleaseRamp, 0.f, 1.f) : 0.f;
	const float Close = Follow * (1.f - Release);
	const float Distance = FMath::Lerp(Shot.StartDistance, Shot.EndDistance, Close);
	const FVector WideAim = bBoss ? TargetBone : (AttackerAt + TargetAt) * .5 + FVector(0, 0, 30);
	const FVector StrikeOffset = (StrikePoint(*Attacker, Weapon.Get(), TrackSocket) - TargetBone).GetClampedToMaxSize(130.f);
	const FVector FollowAim = bBoss ? TargetBone : TargetBone + StrikeOffset * .32;
	const FVector Aim = FMath::Lerp(WideAim, FollowAim, Close);

	FCollisionQueryParams Query(SCENE_QUERY_STAT(ExecutionCamera), false, Attacker);
	Query.AddIgnoredActor(Target);
	Query.AddIgnoredActor(Camera);
	TArray<AActor*> Attached;
	Attacker->GetAttachedActors(Attached, true, true);
	Query.AddIgnoredActors(Attached);
	FCollisionObjectQueryParams Obstacles(ECC_WorldStatic);
	Obstacles.AddObjectTypesToQuery(ECC_WorldDynamic);
	const FCollisionShape Sphere = FCollisionShape::MakeSphere(14.f);
	const double Preferred = Shot.bOrbitLeft ? -1.0 : 1.0;
	auto FindAngle = [&](double Sign, FVector& Location)
	{
		const FVector Direction = (Side * Sign - Axis * .55 + FVector::UpVector * FMath::Lerp(.45f, .20f, Close)).GetSafeNormal();
		Location = Aim + Direction * Distance;
		FHitResult Hit;
		if (GetWorld()->SweepSingleByObjectType(Hit, Aim, Location, FQuat::Identity, Obstacles, Sphere, Query))
		{
			if (Hit.bStartPenetrating || Hit.Distance < FMath::Max(72.f, Distance * .55f)) return false;
			Location = Hit.Location + Hit.Normal * 3.0;
		}
		return !GetWorld()->LineTraceTestByObjectType(Location, TargetBone, Obstacles, Query);
	};

	FVector Desired;
	if (!FindAngle(Preferred, Desired) && !FindAngle(-Preferred, Desired))
	{
		RestoreView(.12f);
		return false;
	}
	if (!Camera)
	{
		FActorSpawnParameters Spawn;
		Spawn.Owner = Attacker;
		Spawn.ObjectFlags = RF_Transient;
		Camera = GetWorld()->SpawnActor<ACameraActor>(Desired, (Aim - Desired).Rotation(), Spawn);
		if (!Camera) return false;
	}
	const bool bSnap = !IsUsingExecutionView();
	FVector Location = Camera->GetActorLocation();
	if (bInitial || bSnap)
	{
		CameraVelocity = AimVelocity = FVector::ZeroVector;
		Location = Desired;
		SmoothedAim = Aim;
	}
	else
	{
		FMath::CriticallyDampedSmoothing(Location, CameraVelocity, Desired, FVector::ZeroVector, RealDelta, .13f);
		FMath::CriticallyDampedSmoothing(SmoothedAim, AimVelocity, Aim, FVector::ZeroVector, RealDelta, .095f);
		FHitResult Hit;
		if (GetWorld()->SweepSingleByObjectType(Hit, Aim, Location, FQuat::Identity, Obstacles, Sphere, Query))
		{
			Location = Desired;
			CameraVelocity = FVector::ZeroVector;
		}
	}
	Camera->SetActorLocationAndRotation(Location, (SmoothedAim - Location).Rotation());
	UCameraComponent* Lens = Camera->GetCameraComponent();
	Lens->SetFieldOfView(FMath::Lerp(Shot.FOV + 6.f, Shot.FOV, Close));
	const float FlashAlpha = FMath::Clamp(Flash / FlashTime, 0.f, 1.f) * FlashStrength;
	if (FlashAlpha > 0.f)
	{
		if (UMaterialInterface* Material = Shot.PostProcess.LoadSynchronous())
			Lens->PostProcessSettings.AddBlendable(Material, FlashAlpha);
	}
	Lens->PostProcessBlendWeight = FlashAlpha;
	if (bSnap) Player->SetViewTargetWithBlend(Camera, .15f, VTBlend_Cubic);
	return true;
}

void UScalebornKillCamComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	auto* Player = Cast<AScalebornPlayerController>(Controller.Get());
	if (!Player || Player->GetPawn() != ControlledPawn.Get() || !Player->IsKillCamEnabled())
	{
		EndShot();
		return;
	}
	if (Phase == EPhase::Tracking && !Victim.IsValid())
	{
		EndShot();
		return;
	}
	const double Now = GetWorld()->GetRealTimeSeconds();
	const float RealDelta = FMath::Max(0.f, static_cast<float>(Now - LastRealTime));
	LastRealTime = Now;
	PhaseTime += RealDelta;
	HitStop = FMath::Max(0.f, HitStop - RealDelta);
	Flash = FMath::Max(0.f, Flash - RealDelta);
	if (Phase == EPhase::Tracking)
	{
		if (HitStop <= 0.f)
		{
			const float Blend = FMath::Clamp(PhaseTime / .27f, 0.f, 1.f);
			ApplyDilation(FMath::Lerp(1.f, FMath::Clamp(Shot.SlowMotionScale, .1f, 1.f), Blend));
		}
		UpdateCamera(RealDelta);
		if (bBoss && PhaseTime >= Duration) EndShot(true);
	}
	else if (Phase == EPhase::Release)
	{
		ApplyDilation(FMath::Lerp(ReleaseDilation, 1.f, FMath::Clamp(PhaseTime / ReleaseRamp, 0.f, 1.f)));
		if (IsUsingExecutionView() && Victim.IsValid()) UpdateCamera(RealDelta);
		if (PhaseTime >= ReleaseRamp)
		{
			RestoreDilation();
			RestoreView(ReturnBlend);
			Phase = EPhase::BlendBack;
			PhaseTime = 0.f;
		}
	}
	else if (Phase == EPhase::BlendBack && PhaseTime >= ReturnBlend / FMath::Max(StartingDilation, .01f))
	{
		ResetShot();
	}
}

void UScalebornKillCamComponent::ApplyDilation(float Scale)
{
	AWorldSettings* WorldSettings = GetWorld()->GetWorldSettings();
	DilationApplied = WorldSettings->SetTimeDilation(StartingDilation * Scale);
}

void UScalebornKillCamComponent::RestoreDilation()
{
	if (UWorld* World = GetWorld())
	{
		AWorldSettings* Settings = World->GetWorldSettings();
		if (FMath::IsNearlyEqual(Settings->TimeDilation, DilationApplied))
			Settings->SetTimeDilation(StartingDilation);
	}
}

void UScalebornKillCamComponent::RestoreView(float BlendTime)
{
	if (!IsUsingExecutionView()) return;
	APlayerController* Player = Controller.Get();
	AActor* Restore = Player->GetPawn() == ControlledPawn.Get() ? PreviousView.Get() : nullptr;
	if (!Restore) Restore = Player->GetPawn();
	Player->SetViewTargetWithBlend(Restore ? Restore : Player, BlendTime, VTBlend_Cubic);
}

void UScalebornKillCamComponent::EndShot(bool bBlendBack)
{
	if (Phase == EPhase::Idle) return;
	if (bBlendBack)
	{
		if (Phase != EPhase::Tracking) return;
		ReleaseDilation = DilationApplied / FMath::Max(StartingDilation, .01f);
		PhaseTime = 0.f;
		Phase = EPhase::Release;
		return;
	}
	RestoreDilation();
	RestoreView(0.f);
	ResetShot();
}

void UScalebornKillCamComponent::ResetShot()
{
	if (Camera) Camera->Destroy();
	Camera = nullptr;
	Controller.Reset();
	ControlledPawn.Reset();
	PreviousView.Reset();
	Victim.Reset();
	Weapon.Reset();
	Phase = EPhase::Idle;
	PhaseTime = Progress = HitStop = Flash = 0.f;
	bBoss = false;
	SetComponentTickEnabled(false);
}

void UScalebornKillCamComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	EndShot();
	Super::EndPlay(Reason);
}
