#include "ScalebornFabGameplay.h"

#include "ScalebornFlightAnimComponent.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Blueprint/UserWidget.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InputComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "PhysicsEngine/PhysicsHandleComponent.h"
#include "ScalebornHUD.h"
#include "ScalebornPlayerController.h"
#include "TimerManager.h"
#include "ScalebornRiderActionComponent.h"
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"

namespace
{
	constexpr double LockRange = 2100.0;
	constexpr double ForceRange = 1700.0;

	FString PropertyKey(const FString& Name)
	{
		FString Key = Name.ToLower();
		Key.ReplaceInline(TEXT(" "), TEXT(""));
		Key.ReplaceInline(TEXT("_"), TEXT(""));
		return Key;
	}

	template <class T>
	T* FabProperty(const UStruct* Owner, const TCHAR* Key)
	{
		for (TFieldIterator<T> It(Owner); It; ++It)
		{
			if (PropertyKey(It->GetName()) == Key)
			{
				return *It;
			}
		}
		return nullptr;
	}

	UFunction* FabFunction(UObject* Object, const TCHAR* Key)
	{
		if (Object)
		{
			for (TFieldIterator<UFunction> It(Object->GetClass()); It; ++It)
			{
				if (PropertyKey(It->GetName()) == Key)
					return *It;
			}
		}
		return nullptr;
	}

	bool CallFab(UObject* Object, const TCHAR* Key, TFunctionRef<void(UFunction*, void*)> SetParams)
	{
		if (UFunction* Function = FabFunction(Object, Key))
		{
			FStructOnScope Params(Function);
			SetParams(Function, Params.GetStructMemory());
			Object->ProcessEvent(Function, Params.GetStructMemory());
			return true;
		}
		return false;
	}

	bool CallFab(UObject* Object, const TCHAR* Key)
	{
		return CallFab(Object, Key, [](UFunction*, void*) {});
	}

	FNumericProperty* Numeric(FProperty* Property)
	{
		if (FEnumProperty* Enum = CastField<FEnumProperty>(Property))
			return Enum->GetUnderlyingProperty();
		return CastField<FNumericProperty>(Property);
	}

	const UEnum* PropertyEnum(const FProperty* Property)
	{
		if (const FEnumProperty* Enum = CastField<FEnumProperty>(Property))
			return Enum->GetEnum();
		if (const FByteProperty* Byte = CastField<FByteProperty>(Property))
			return Byte->Enum;
		return nullptr;
	}

	double ReadNumber(FProperty* Property, const void* Value)
	{
		const FNumericProperty* Number = Numeric(Property);
		if (!Number || !Value)
			return 0;
		return Number->IsFloatingPoint() ? Number->GetFloatingPointPropertyValue(Value)
			: static_cast<double>(Number->GetSignedIntPropertyValue(Value));
	}

	double ReadNumber(UObject* Object, const TCHAR* Key)
	{
		FProperty* Field = Object ? FabProperty<FProperty>(Object->GetClass(), Key) : nullptr;
		return Field ? ReadNumber(Field, Field->ContainerPtrToValuePtr<void>(Object)) : 0.0;
	}

	void WriteNumber(FProperty* Property, void* Container, double Value)
	{
		if (const FNumericProperty* Number = Numeric(Property))
		{
			void* Place = Property->ContainerPtrToValuePtr<void>(Container);
			if (Number->IsFloatingPoint())
				Number->SetFloatingPointPropertyValue(Place, Value);
			else
				Number->SetIntPropertyValue(Place, static_cast<int64>(Value));
		}
	}

	void SetObject(UObject* Owner, const TCHAR* Key, UObject* Value)
	{
		if (FObjectPropertyBase* Field = Owner ? FabProperty<FObjectPropertyBase>(Owner->GetClass(), Key) : nullptr;
			Field && (!Value || Value->IsA(Field->PropertyClass)))
		{
			Field->SetObjectPropertyValue_InContainer(Owner, Value);
		}
	}

	UObject* GetObject(UObject* Owner, const TCHAR* Key)
	{
		if (FObjectPropertyBase* Field = Owner ? FabProperty<FObjectPropertyBase>(Owner->GetClass(), Key) : nullptr)
			return Field->GetObjectPropertyValue_InContainer(Owner);
		return nullptr;
	}

	void ForEachStat(UObject* Object, const TCHAR* Key, TFunctionRef<void(int64, FName, const FString&, double)> Visit)
	{
		FMapProperty* Field = Object ? FabProperty<FMapProperty>(Object->GetClass(), Key) : nullptr;
		const UEnum* Enum = Field ? PropertyEnum(Field->KeyProp) : nullptr;
		if (!Enum)
			return;
		FScriptMapHelper Map(Field, Field->ContainerPtrToValuePtr<void>(Object));
		for (FScriptMapHelper::FIterator It(Map); It; ++It)
		{
			const int64 Index = static_cast<int64>(ReadNumber(Field->KeyProp, Map.GetKeyPtr(It.GetInternalIndex())));
			Visit(Index, Enum->GetNameByValue(Index), Enum->GetDisplayNameTextByValue(Index).ToString(),
				ReadNumber(Field->ValueProp, Map.GetValuePtr(It.GetInternalIndex())));
		}
	}

	void InitializeBaseAttributes(UObject* Stats)
	{
		FMapProperty* Field = Stats ? FabProperty<FMapProperty>(Stats->GetClass(), TEXT("baseattributes")) : nullptr;
		const UEnum* Enum = Field ? PropertyEnum(Field->KeyProp) : nullptr;
		if (!Enum || !Numeric(Field->ValueProp))
			return;
		FScriptMapHelper Map(Field, Field->ContainerPtrToValuePtr<void>(Stats));
		if (Map.Num() > 0)
			return;
		for (int32 I = 0; I < Enum->NumEnums() - 1; ++I)
		{
			if (Enum->GetDisplayNameTextByIndex(I).ToString().Equals(TEXT("None"), ESearchCase::IgnoreCase))
				continue;
			const int32 Slot = Map.AddDefaultValue_Invalid_NeedsRehash();
			Numeric(Field->KeyProp)->SetIntPropertyValue(Map.GetKeyPtr(Slot), Enum->GetValueByIndex(I));
			FNumericProperty* Value = Numeric(Field->ValueProp);
			if (Value->IsFloatingPoint())
				Value->SetFloatingPointPropertyValue(Map.GetValuePtr(Slot), 10.0);
			else
				Value->SetIntPropertyValue(Map.GetValuePtr(Slot), static_cast<int64>(10));
		}
		Map.Rehash();
	}

	UActorComponent* AttachFab(APawn& Pawn, const TCHAR* ClassPath)
	{
		if (UClass* Class = LoadClass<UActorComponent>(nullptr, ClassPath))
		{
			UActorComponent* Value = NewObject<UActorComponent>(&Pawn, Class);
			Pawn.AddInstanceComponent(Value);
			Value->RegisterComponent();
			return Value;
		}
		return nullptr;
	}

	UUserWidget* MakeWidget(APlayerController* Player, const TCHAR* ClassPath)
	{
		if (Player && Player->IsLocalController())
		{
			if (UClass* Class = LoadClass<UUserWidget>(nullptr, ClassPath))
			{
				return CreateWidget(Player, Class);
			}
		}
		return nullptr;
	}

	FVector TargetPoint(const AActor& Target)
	{
		return Target.GetActorLocation() + FVector(0, 0, 44);
	}

	float DamageScaleAt(double Attribute)
	{
		return 1.f + FMath::Clamp(static_cast<float>(Attribute - 10.0) * .02f, 0.f, .50f);
	}
}

UScalebornFabGameplay::UScalebornFabGameplay()
{
	PrimaryComponentTick.bCanEverTick = true;
}

APlayerController* UScalebornFabGameplay::Player() const
{
	return Cast<APlayerController>(GetOwner());
}

bool UScalebornFabGameplay::RiderIsControlled() const
{
	return Health > 0.f && Rider.IsValid() && Player() && Player()->GetPawn() == Rider.Get();
}

void UScalebornFabGameplay::SetRider(APawn* Pawn)
{
	if (!Pawn || Rider == Pawn)
		return;
	if (Rider.IsValid())
	{
		EndForce();
		SetLockedTarget(nullptr);
		Rider->OnTakeAnyDamage.RemoveDynamic(this, &UScalebornFabGameplay::OnRiderDamage);
	}
	if (UAnimInstance* Animation = HandyAnimation.Get())
	{
		Animation->OnMontageEnded.RemoveDynamic(this, &UScalebornFabGameplay::OnHandyMontageEnded);
	}
	HandyActionManager = nullptr;
	HandyAnimation.Reset();
	HandyMontage.Reset();
	Rider = Pawn;
	Stats = nullptr;
	Leveling = nullptr;
	TargetSystem = nullptr;
	Psychokinesis = nullptr;
	InstalledForceActor.Reset();
	bPackComponentsInitialized = false;
	Pawn->OnTakeAnyDamage.AddUniqueDynamic(this, &UScalebornFabGameplay::OnRiderDamage);
}

void UScalebornFabGameplay::EnsurePackComponents()
{
	if (!Rider.IsValid() || bPackComponentsInitialized)
		return;
	bPackComponentsInitialized = true;
	Leveling = AttachFab(*Rider, TEXT("/Game/SoulslikeStatsSystem/SoulslikeSystems/Components/BPC_Leveling.BPC_Leveling_C"));
	Stats = AttachFab(*Rider, TEXT("/Game/SoulslikeStatsSystem/SoulslikeSystems/Components/BPC_stats.BPC_stats_C"));
	InitializeBaseAttributes(Stats);
	TargetSystem = AttachFab(*Rider, TEXT("/Game/ALTSSystem/Blueprints/AC_TargetSystem.AC_TargetSystem_C"));
	if (TargetSystem)
	{
		SetObject(TargetSystem, TEXT("character"), Rider.Get());
		// The vendor's demo tick casts to its demo character. The controller supplies camera updates and native targets.
		TargetSystem->SetComponentTickEnabled(false);
	}
	Psychokinesis = AttachFab(*Rider, TEXT("/Game/Psychokinesis_Pack/Blueprints/Telekinesis/BP_Telekinesis_Component.BP_Telekinesis_Component_C"));
	HandyActionManager = AttachFab(*Rider, TEXT("/Game/HandyActionBase/Blueprint/BPC_HandyActionManager.BPC_HandyActionManager_C"));
	RefreshStats(true);
	CapturePlayerStats(InitialPlayerStats);
}

void UScalebornFabGameplay::OnRiderCombatAnimation(UAnimInstance& Animation, UAnimMontage& Montage)
{
	if (!HandyActionManager)
		return;

	if (HandyAnimation.Get() != &Animation)
	{
		if (UAnimInstance* Previous = HandyAnimation.Get())
		{
			Previous->OnMontageEnded.RemoveDynamic(this, &UScalebornFabGameplay::OnHandyMontageEnded);
		}
		Animation.OnMontageEnded.AddUniqueDynamic(this, &UScalebornFabGameplay::OnHandyMontageEnded);
		HandyAnimation = &Animation;
	}
	HandyMontage = &Montage;
	CallFab(HandyActionManager, TEXT("onanimstart"));
}

void UScalebornFabGameplay::OnHandyMontageEnded(UAnimMontage* Montage, bool)
{
	if (HandyMontage.Get() == Montage)
	{
		CallFab(HandyActionManager, TEXT("onanimcomplete"));
		HandyMontage.Reset();
	}
}

void UScalebornFabGameplay::BindInput(UInputComponent& Input)
{
	Input.BindKey(EKeys::MiddleMouseButton, IE_Pressed, this, &UScalebornFabGameplay::ToggleLock);
	Input.BindKey(EKeys::Tab, IE_Pressed, this, &UScalebornFabGameplay::ToggleStats);
	Input.BindKey(EKeys::PageUp, IE_Pressed, this, &UScalebornFabGameplay::PreviousAttribute);
	Input.BindKey(EKeys::PageDown, IE_Pressed, this, &UScalebornFabGameplay::NextAttribute);
	Input.BindKey(EKeys::Enter, IE_Pressed, this, &UScalebornFabGameplay::UpgradeAttribute).bConsumeInput = false;
}

bool UScalebornFabGameplay::CanSeeTarget(const AActor& Target) const
{
	const APlayerController* PC = Player();
	FVector Eye;
	FRotator View;
	PC->GetPlayerViewPoint(Eye, View);
	FHitResult Hit;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornLock), false, Rider.Get());
	return !GetWorld()->LineTraceSingleByChannel(Hit, Eye, TargetPoint(Target), ECC_Visibility, Query) || Hit.GetActor() == &Target;
}

void UScalebornFabGameplay::ToggleLock()
{
	if (LockedTarget.IsValid())
		SetLockedTarget(nullptr);
	else
		ChooseTarget(0);
}

void UScalebornFabGameplay::CycleLockTarget(int32 Direction)
{
	if (LockedTarget.IsValid()) ChooseTarget(Direction);
}

void UScalebornFabGameplay::ChooseTarget(int32 Direction)
{
	if (!RiderIsControlled() || !Player())
		return;
	const FVector Origin = Rider->GetActorLocation();
	FVector Eye;
	FRotator View;
	Player()->GetPlayerViewPoint(Eye, View);
	const float Center = LockedTarget.IsValid() && Direction != 0
		? (LockedTarget->GetActorLocation() - Origin).Rotation().Yaw : View.Yaw;
	AActor* Best = nullptr;
	double BestScore = TNumericLimits<double>::Max();
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor& Target = **It;
		const FVector Offset = Target.GetActorLocation() - Origin;
		if (!Target.ActorHasTag(TEXT("ScalebornDamageable")) || !Target.CanBeDamaged()
			|| Offset.SizeSquared() > FMath::Square(LockRange) || &Target == LockedTarget.Get())
			continue;
		const FVector ToTarget = TargetPoint(Target) - Eye;
		const float Angle = FMath::FindDeltaAngleDegrees(Center, Direction == 0 ? ToTarget.Rotation().Yaw : Offset.Rotation().Yaw);
		if ((Direction == 0 && FMath::Abs(Angle) > 75.f) || (Direction != 0 && Direction * Angle < 4.f))
			continue;
		const double ScreenAngle = Direction == 0
			? FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(ToTarget.GetSafeNormal(), View.Vector()), -1.0, 1.0)))
			: FMath::Abs(Angle);
		const double Score = ScreenAngle * 28.0 + Offset.Size() * 0.24;
		if (Score < BestScore && CanSeeTarget(Target))
		{
			BestScore = Score;
			Best = &Target;
		}
	}
	if (Best)
		SetLockedTarget(Best);
}

void UScalebornFabGameplay::SetLockedTarget(AActor* Target)
{
	LockedTarget = Target;
	SetObject(TargetSystem, TEXT("currentenemy"), Target);
	SetObject(TargetSystem, TEXT("enemy"), Target);
	if (TargetSystem)
	{
		if (FBoolProperty* State = FabProperty<FBoolProperty>(TargetSystem->GetClass(), TEXT("lock")))
			State->SetPropertyValue_InContainer(TargetSystem, Target != nullptr);
	}
	OccludedSeconds = 0.f;
	if (Target && !TargetMarker)
	{
		TargetMarker = MakeWidget(Player(), TEXT("/Game/ALTSSystem/Widget/WB_LockonTarget.WB_LockonTarget_C"));
		if (TargetMarker)
		{
			TargetMarker->AddToPlayerScreen(5);
			TargetMarker->SetAlignmentInViewport(FVector2D(0.5));
			TargetMarker->SetDesiredSizeInViewport(FVector2D(38));
		}
	}
	if (TargetMarker)
		TargetMarker->SetVisibility(Target ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UScalebornFabGameplay::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	EnsurePackComponents();
	if (Psychokinesis && !InstalledForceActor.IsValid())
	{
		InstalledForceActor = Cast<AActor>(GetObject(Psychokinesis, TEXT("bptelekinesis")));
		if (InstalledForceActor.IsValid())
			InstalledForceActor->SetActorTickEnabled(false);
	}
	const AActor* Target = LockedTarget.Get();
	if (Target && RiderIsControlled() && Target->CanBeDamaged()
		&& FVector::DistSquared(Target->GetActorLocation(), Rider->GetActorLocation()) < FMath::Square(LockRange * 1.2))
	{
		OccludedSeconds = CanSeeTarget(*Target) ? 0.f : OccludedSeconds + DeltaTime;
		if (OccludedSeconds > 0.65f)
			SetLockedTarget(nullptr);
		else
		{
			APlayerController* PC = Player();
			const FRotator Facing = (TargetPoint(*Target) - Rider->GetPawnViewLocation()).Rotation();
			PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), Facing, DeltaTime, 8.f));
			FVector2D Screen;
			if (TargetMarker && PC->ProjectWorldLocationToScreen(TargetPoint(*Target), Screen, true))
				TargetMarker->SetPositionInViewport(Screen);
		}
	}
	else if (LockedTarget.IsStale() || LockedTarget.IsValid() || (TargetMarker && TargetMarker->GetVisibility() != ESlateVisibility::Collapsed))
	{
		SetLockedTarget(nullptr);
	}
	if (LastDamageTimer > 0.f && (LastDamageTimer -= DeltaTime) <= 0.f && DamageIndicator)
		DamageIndicator->SetVisibility(ESlateVisibility::Collapsed);
	if (ForceHandle.IsValid() && ForceProp.IsValid())
	{
		FVector View;
		FRotator Facing;
		Player()->GetPlayerViewPoint(View, Facing);
		ForceHandle->SetTargetLocation(Rider->GetActorLocation() + Facing.Vector() * 420.0 + FVector(0, 0, 70));
		if (!RiderIsControlled())
			EndForce();
	}
}

void UScalebornFabGameplay::OnRiderDamage(AActor* Damaged, float Damage, const UDamageType* Type, AController* Instigator, AActor* Causer)
{
	if (Damage <= 0.f || !Damaged || Health <= 0.f)
		return;
	const AActor* Source = Instigator && Instigator->GetPawn() && Instigator->GetPawn() != Damaged ? Instigator->GetPawn() : Causer;
	UScalebornRiderActionComponent* Actions = Damaged->FindComponentByClass<UScalebornRiderActionComponent>();
	const float Taken = Actions ? Actions->ModifyIncomingDamage(Damage, Source) : Damage;
	if (Taken <= 0.f) return;
	const bool bBlocked = Taken < Damage;
	Health = FMath::Max(0.f, Health - Taken);
	if (auto* Controller = Cast<AScalebornPlayerController>(Player())) Controller->MarkPlayerResourcesChanged();
	if (!bBlocked) SpawnBlood(*Damaged, Source);
	if (Health <= 0.f && Actions && Rider.Get() == Damaged)
	{
		EndForce();
		SetLockedTarget(nullptr);
		LastDamageTimer = 0.f;
		if (DamageIndicator) DamageIndicator->SetVisibility(ESlateVisibility::Collapsed);
		const float Duration = Actions->BeginDefeat(Source);
		GetWorld()->GetTimerManager().SetTimer(RiderRespawnTimer, this, &UScalebornFabGameplay::RespawnRider, Duration, false);
		return;
	}
	if (Actions) Actions->ReactToIncomingDamage(Taken, Type, Source, Causer, bBlocked);
	if (!Player() || !Player()->IsLocalController() || !Source || Source == Damaged)
		return;
	if (!DamageIndicator)
	{
		DamageIndicator = MakeWidget(Player(), TEXT("/Game/Screen_Damage_Indicator/UI/WBP_DamageIndicator.WBP_DamageIndicator_C"));
		if (DamageIndicator)
			DamageIndicator->AddToPlayerScreen(10);
	}
	if (DamageIndicator)
	{
		LastDamageTimer = 1.2f;
		const float Angle = FMath::FindDeltaAngleDegrees(Player()->GetControlRotation().Yaw,
			(Source->GetActorLocation() - Damaged->GetActorLocation()).Rotation().Yaw);
		DamageIndicator->SetRenderTransformAngle(Angle);
		DamageIndicator->SetVisibility(ESlateVisibility::HitTestInvisible);
		CallFab(DamageIndicator, TEXT("playfading"));
	}
}

bool UScalebornFabGameplay::HasDamageIndicator() const
{
	return IsValid(DamageIndicator) && LastDamageTimer > 0.f;
}

void UScalebornFabGameplay::SpawnBlood(AActor& Victim, const AActor* Source, TOptional<FVector> Point)
{
	if (Victim.GetNetMode() == NM_DedicatedServer)
		return;
	if (UNiagaraSystem* System = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/Vefects/VFX_Free_Blood/VFX/Particles/Once/NS_Blood_Splat_Directional_01_Floor_Once.NS_Blood_Splat_Directional_01_Floor_Once")))
	{
		const FVector Away = Source ? Victim.GetActorLocation() - Source->GetActorLocation() : Victim.GetActorForwardVector();
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(&Victim, System, Point.Get(Victim.GetActorLocation() + FVector(0, 0, 35)),
			Away.GetSafeNormal2D().Rotation(), FVector(0.65));
	}
}

void UScalebornFabGameplay::BeginForce()
{
	if (!RiderIsControlled())
		return;
	ForceActor = InstalledForceActor;
	if (ForceActor.IsValid())
	{
		ForceActor->SetActorTickEnabled(true);
		CallFab(ForceActor.Get(), TEXT("engage"));
	}
	FVector Eye;
	FRotator Aim;
	Player()->GetPlayerViewPoint(Eye, Aim);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornForce), false, Rider.Get());
	FHitResult Hit;
	if (GetWorld()->SweepSingleByChannel(Hit, Eye, Eye + Aim.Vector() * ForceRange, FQuat::Identity,
		ECC_Visibility, FCollisionShape::MakeSphere(13), Query) && Hit.GetComponent() && Hit.GetComponent()->IsSimulatingPhysics())
	{
		ForceProp = Hit.GetComponent();
		if (ForceActor.IsValid())
		{
			FArrayProperty* Targets = FabProperty<FArrayProperty>(ForceActor->GetClass(), TEXT("grabbedtargets"));
			if (Targets && FScriptArrayHelper(Targets, Targets->ContainerPtrToValuePtr<void>(ForceActor.Get())).Num() > 0)
				return;
			CallFab(ForceActor.Get(), TEXT("stop"));
			ForceActor->SetActorTickEnabled(false);
			ForceActor.Reset();
		}
		UPhysicsHandleComponent* Handle = NewObject<UPhysicsHandleComponent>(Rider.Get());
		Rider->AddInstanceComponent(Handle);
		Handle->RegisterComponent();
		Handle->GrabComponentAtLocationWithRotation(ForceProp.Get(), Hit.BoneName, Hit.ImpactPoint, Hit.GetComponent()->GetComponentRotation());
		ForceHandle = Handle;
	}
}

void UScalebornFabGameplay::EndForce(bool bReleaseImpulse)
{
	if (ForceActor.IsValid())
	{
		CallFab(ForceActor.Get(), TEXT("stop"));
		ForceActor->SetActorTickEnabled(false);
	}
	ForceActor.Reset();
	if (UPhysicsHandleComponent* Handle = ForceHandle.Get())
	{
		Handle->ReleaseComponent();
		Handle->DestroyComponent();
	}
	ForceHandle.Reset();
	if (bReleaseImpulse && ForceProp.IsValid() && RiderIsControlled())
		ForceProp->AddImpulse(Player()->GetControlRotation().Vector() * 1120.f + FVector(0, 0, 160), NAME_None, true);
	ForceProp.Reset();
}

void UScalebornFabGameplay::RefreshStats(bool bFill)
{
	CallFab(Stats, TEXT("recalcderivedstatsfrombaseattributes"));
	CallFab(Stats, TEXT("totalderivedstats"));
	const float PreviousMax = MaxHealth;
	MaxHealth = 250.f;
	ForEachStat(Stats, TEXT("totalderived"), [this](int64, FName Id, const FString&, double Value)
	{
		if (Id == TEXT("E_derivedStats::NewEnumerator1") && Value >= 10.0 && FMath::IsFinite(Value))
			MaxHealth = Value;
	});
	Attributes.Reset();
	MeleeDamageScale = RangedDamageScale = MagicDamageScale = 1.f;
	ForEachStat(Stats, TEXT("baseattributes"), [this](int64 Key, FName Id, const FString& Label, double Value)
	{
		const TCHAR* Effect = nullptr;
		float* Modifier = nullptr;
		if (Id == TEXT("E_attributeType::NewEnumerator4")) { Modifier = &MeleeDamageScale; Effect = TEXT("Melee"); }
		else if (Id == TEXT("E_attributeType::NewEnumerator5")) { Modifier = &RangedDamageScale; Effect = TEXT("Ranged"); }
		else if (Id == TEXT("E_attributeType::NewEnumerator7")) { Modifier = &MagicDamageScale; Effect = TEXT("Casting"); }
		const bool bVigor = Id == TEXT("E_attributeType::NewEnumerator1");
		FString Result = FString::Printf(TEXT("%s   %d"), *Label, FMath::RoundToInt32(Value));
		bool bCanUpgrade = bVigor;
		if (Modifier)
		{
			*Modifier = DamageScaleAt(Value);
			const float Next = DamageScaleAt(Value + 1.0);
			bCanUpgrade = Next > *Modifier;
			Result += FString::Printf(TEXT("   %s +%.0f%%"), Effect, (*Modifier - 1.f) * 100.f);
			if (bCanUpgrade) Result += FString::Printf(TEXT(" to +%.0f%%"), (Next - 1.f) * 100.f);
		}
		else if (bVigor) Result += FString::Printf(TEXT("   Max health %.0f"), MaxHealth);
		else Result += TEXT("   Unavailable");
		Attributes.Add({Key, MoveTemp(Result), bCanUpgrade});
	});
	Attributes.Sort([](const auto& A, const auto& B) { return A.Key < B.Key; });
	SelectedAttribute = FMath::Clamp(SelectedAttribute, 0, FMath::Max(0, Attributes.Num() - 1));
	Health = bFill ? MaxHealth : FMath::Clamp(Health + MaxHealth - PreviousMax, 0.f, MaxHealth);
}

float UScalebornFabGameplay::ScaleRiderDamage(const AController* Controller, EScalebornRiderDamage Channel, float Damage)
{
	const auto* PlayerController = Cast<AScalebornPlayerController>(Controller);
	const auto* Gameplay = PlayerController ? PlayerController->GetFabGameplay() : nullptr;
	if (!Gameplay) return Damage;
	switch (Channel)
	{
	case EScalebornRiderDamage::Melee: return Damage * Gameplay->MeleeDamageScale;
	case EScalebornRiderDamage::Ranged: return Damage * Gameplay->RangedDamageScale;
	case EScalebornRiderDamage::Magic: return Damage * Gameplay->MagicDamageScale;
	}
	return Damage;
}

void UScalebornFabGameplay::CapturePlayerStats(FScalebornPlayerSnapshot& Out) const
{
	Out.Health = Health > 0.f ? Health : MaxHealth;
	// Preserve the loaded values when optional vendor content cannot be instantiated locally.
	if (Leveling)
	{
		Out.bHasLeveling = true;
		Out.Level = ReadNumber(Leveling, TEXT("level"));
		Out.UpgradeCurrency = ReadNumber(Leveling, TEXT("upgradecurrency"));
		Out.UpgradeCost = ReadNumber(Leveling, TEXT("neededupgradecurrnecy"));
	}
	const auto* Field = Stats ? FabProperty<FMapProperty>(Stats->GetClass(), TEXT("baseattributes")) : nullptr;
	if (Field && PropertyEnum(Field->KeyProp))
	{
		ForEachStat(Stats, TEXT("baseattributes"), [&Out](int64, FName Name, const FString&, double Value)
		{
			if (!Name.IsNone()) Out.BaseAttributes.Add(Name, Value);
		});
	}
}

void UScalebornFabGameplay::RestorePlayerStats(const FScalebornPlayerSnapshot* Saved)
{
	EnsurePackComponents();
	const FScalebornPlayerSnapshot& Values = Saved ? *Saved : InitialPlayerStats;
	const FScalebornPlayerSnapshot& LevelValues = Values.bHasLeveling ? Values : InitialPlayerStats;
	if (Leveling && LevelValues.bHasLeveling)
	{
		const UClass* Class = Leveling->GetClass();
		WriteNumber(FabProperty<FProperty>(Class, TEXT("level")), Leveling, LevelValues.Level);
		WriteNumber(FabProperty<FProperty>(Class, TEXT("upgradecurrency")), Leveling, LevelValues.UpgradeCurrency);
		WriteNumber(FabProperty<FProperty>(Class, TEXT("neededupgradecurrnecy")), Leveling, LevelValues.UpgradeCost);
	}
	auto* Field = Stats ? FabProperty<FMapProperty>(Stats->GetClass(), TEXT("baseattributes")) : nullptr;
	const auto* Enum = Field ? PropertyEnum(Field->KeyProp) : nullptr;
	const auto* Number = Field ? Numeric(Field->ValueProp) : nullptr;
	if (Enum && Number)
	{
		FScriptMapHelper Map(Field, Field->ContainerPtrToValuePtr<void>(Stats));
		for (FScriptMapHelper::FIterator It(Map); It; ++It)
		{
			const int32 Index = It.GetInternalIndex();
			const FName Name = Enum->GetNameByValue(static_cast<int64>(ReadNumber(Field->KeyProp, Map.GetKeyPtr(Index))));
			const double* Value = Values.BaseAttributes.Find(Name);
			if (!Value) Value = InitialPlayerStats.BaseAttributes.Find(Name);
			if (!Value) continue;
			if (Number->IsFloatingPoint()) Number->SetFloatingPointPropertyValue(Map.GetValuePtr(Index), *Value);
			else Number->SetIntPropertyValue(Map.GetValuePtr(Index), static_cast<int64>(*Value));
		}
	}
	RefreshStats(true);
	if (Saved) Health = FMath::Clamp(Saved->Health, 1.f, MaxHealth);
	LastDamageTimer = 0.f;
	if (DamageIndicator) DamageIndicator->SetVisibility(ESlateVisibility::Collapsed);
	SetLockedTarget(nullptr);
	EndForce(false);
}

void UScalebornFabGameplay::RestoreAtCamp()
{
	RefreshStats(true);
	if (Rider.IsValid())
	{
		if (auto* Actions = Rider->FindComponentByClass<UScalebornRiderActionComponent>()) Actions->ResupplyFirearms();
	}
	if (auto* Controller = Cast<AScalebornPlayerController>(Player())) Controller->QueueProgressSave();
}

bool UScalebornFabGameplay::ConsumeHealing(float Amount, TFunctionRef<bool()> Spend)
{
	if (!RiderIsControlled() || !FMath::IsFinite(Amount) || Amount <= 0.f || Health >= MaxHealth) return false;
	const float Previous = Health;
	Health = FMath::Min(MaxHealth, Health + Amount);
	if (Spend()) return true;
	Health = Previous;
	return false;
}

void UScalebornFabGameplay::AwardDefeat()
{
	CallFab(Leveling, TEXT("increaseupgradecurrency"), [](UFunction* Fn, void* Params)
	{
		WriteNumber(FabProperty<FProperty>(Fn, TEXT("amounttoincreaseby")), Params, 50);
	});
	if (auto* Controller = Cast<AScalebornPlayerController>(Player())) Controller->QueueProgressSave();
}

void UScalebornFabGameplay::ToggleStats()
{
	const APlayerController* Controller = Cast<APlayerController>(GetOwner());
	const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
	const UScalebornFlightAnimComponent* Flight = Pawn ? Pawn->FindComponentByClass<UScalebornFlightAnimComponent>() : nullptr;
	if (Rider.IsValid() && !(Flight && Flight->IsUnderwater()))
	{
		bShowStats = !bShowStats;
	}
}
void UScalebornFabGameplay::NextAttribute() { if (bShowStats && Attributes.Num()) SelectedAttribute = (SelectedAttribute + 1) % Attributes.Num(); }
void UScalebornFabGameplay::PreviousAttribute() { if (bShowStats && Attributes.Num()) SelectedAttribute = (SelectedAttribute + Attributes.Num() - 1) % Attributes.Num(); }

void UScalebornFabGameplay::UpgradeAttribute()
{
	if (!bShowStats || !Attributes.IsValidIndex(SelectedAttribute) || !Attributes[SelectedAttribute].bCanUpgrade || !RiderIsControlled())
		return;
	const double Currency = ReadNumber(Leveling, TEXT("upgradecurrency"));
	const double Price = ReadNumber(Leveling, TEXT("neededupgradecurrnecy"));
	if (!Stats || !Leveling || !FMath::IsFinite(Price) || Price <= 0.0 || Currency < Price)
		return;
	const double PreviousLevel = ReadNumber(Leveling, TEXT("level"));
	const FString PreviousAttribute = Attributes[SelectedAttribute].Text;
	CallFab(Stats, TEXT("modifybaseattributes"), [this](UFunction* Fn, void* Params)
	{
		WriteNumber(FabProperty<FProperty>(Fn, TEXT("key")), Params, Attributes[SelectedAttribute].Key);
	});
	RefreshStats(false);
	if (Attributes.IsValidIndex(SelectedAttribute) && Attributes[SelectedAttribute].Text != PreviousAttribute)
	{
		if (ReadNumber(Leveling, TEXT("level")) == PreviousLevel)
			CallFab(Leveling, TEXT("increasecurrentlevel"));
		if (ReadNumber(Leveling, TEXT("upgradecurrency")) == Currency)
			WriteNumber(FabProperty<FProperty>(Leveling->GetClass(), TEXT("upgradecurrency")), Leveling, Currency - Price);
		if (auto* Controller = Cast<AScalebornPlayerController>(Player())) Controller->QueueProgressSave();
	}
}

void UScalebornFabGameplay::DrawStats(AScalebornHUD& HUD)
{
	if (!Rider.IsValid())
		return;
	HUD.DrawText(FString::Printf(TEXT("Health %.0f / %.0f"), Health, MaxHealth), FLinearColor(0.88f, 0.78f, 0.64f), 35, 34);
	if (!bShowStats)
		return;
	HUD.DrawRect(FLinearColor(0.04f, 0.035f, 0.043f, 0.92f), 24, 62, 365, 90 + 24 * Attributes.Num());
	const FString Title = FString::Printf(TEXT("Level %d    Currency %d / %d"), FMath::RoundToInt32(ReadNumber(Leveling, TEXT("level"))),
		FMath::RoundToInt32(ReadNumber(Leveling, TEXT("upgradecurrency"))), FMath::RoundToInt32(ReadNumber(Leveling, TEXT("neededupgradecurrnecy"))));
	HUD.DrawText(Title, FLinearColor::White, 38, 74);
	for (int32 Index = 0; Index < Attributes.Num(); ++Index)
	{
		HUD.DrawText(Attributes[Index].Text, Index == SelectedAttribute ? FLinearColor(1.0f, 0.76f, 0.32f) : FLinearColor::White,
			38, 101 + 24 * Index);
	}
	HUD.DrawText(TEXT("PgUp / PgDn select    Enter upgrade"), FLinearColor(0.8f, 0.76f, 0.69f), 38, 108 + 24 * Attributes.Num());
}

void UScalebornFabGameplay::RespawnRider()
{
	AScalebornPlayerController* Controller = Cast<AScalebornPlayerController>(Player());
	ACharacter* Scarlett = Cast<ACharacter>(Rider.Get());
	if (!Controller || !Scarlett) return;
	Health = MaxHealth;
	if (auto* Actions = Scarlett->FindComponentByClass<UScalebornRiderActionComponent>()) Actions->ResupplyFirearms();
	Controller->RespawnScarlett(*Scarlett);
	Controller->QueueProgressSave();
}
