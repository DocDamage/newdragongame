#pragma once
// Development-only two-round companion for the isolated packaged Arena replay.
// The caller must complete the live route, gate, and rail checks first.
#include "CoreMinimal.h"
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS && !WITH_EDITOR
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/PlatformProperties.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "ScalebornOathShard.h"
#include "ScalebornInventory.h"
#include "ScalebornCampaignSlots.h"
#include "ScalebornPlayerSnapshot.h"
#include "ScalebornRiderInteractable.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ScalebornArenaTrial.h"
#include "ScalebornBeachSentry.h"
#include "ScalebornFabGameplay.h"
#include "ScalebornPlayerController.h"
#include "ScalebornRiderActionComponent.h"
#include "ScalebornRiderAnimationComponent.h"
#include "UObject/UnrealType.h"

namespace ScalebornArenaRoundOneDraft
{
enum class EFixtureMode : uint8 { Candidate, Installed };

inline bool TryGetFixtureRoot(FString& Root, EFixtureMode& Mode)
{
  FString User;
  const TCHAR* Cmd = FCommandLine::Get();
  const bool bCandidate = FParse::Param(Cmd, TEXT("ScalebornArenaCandidate"));
  const bool bInstalled = FParse::Param(Cmd, TEXT("ScalebornArenaInstalled"));
  if (!FPlatformProperties::RequiresCookedData() || FParse::Param(Cmd, TEXT("nullrhi")) ||
      bCandidate == bInstalled || !FParse::Value(Cmd, TEXT("ScalebornFixtureRoot="), Root) ||
      !FParse::Value(Cmd, TEXT("UserDir="), User))
    return false;
  FPaths::NormalizeDirectoryName(Root);
  FPaths::NormalizeDirectoryName(User);
  FString Saved = FPaths::ProjectSavedDir();
  FPaths::NormalizeDirectoryName(Saved);
  const FString Prefix = bInstalled ? TEXT("ScalebornPackagedArenaInstalled-") : TEXT("ScalebornPackagedArenaCandidate-");
  const FString Leaf = FPaths::GetCleanFilename(Root);
  if (!Leaf.StartsWith(Prefix) || Leaf.Len() != Prefix.Len() + 8)
    return false;
  for (TCHAR C : Leaf.Right(8))
    if (!FChar::IsHexDigit(C))
      return false;
  Mode = bInstalled ? EFixtureMode::Installed : EFixtureMode::Candidate;
  return FPaths::IsSamePath(FPaths::GetPath(Root), TEXT("F:/ScalebornWork/Temp")) &&
         FPaths::IsSamePath(Root, User) && FPaths::IsSamePath(Saved, Root / TEXT("Saved"));
}

// Caller owns the report and must terminate the companion before world teardown.
// No health/damage/round manipulation, save path override, spawning, or teleport.
struct FRunner
{
  enum class EState : uint8
  {
    None,
    EquipPress,
    EquipRelease,
    WaitReady,
    ReloadRelease,
    ReloadWait,
    ReloadReposition,
    RollRelease,
    RollWait,
    Aim,
    FireRelease,
    ShotWait,
    MoveWait,
    Reinforcements,
    RoundOneSave,
    WaitClear,
    RoundTwoSave,
    RewardWalk,
    RewardPrompt,
    HearthRelease,
    HearthWait,
    HearthSave,
    ExitEntry,
    ExitApproach,
    Reenter,
    Done,
    Failed,
    ObserveReinforcements
  };
  EState State = EState::None;
  TWeakObjectPtr<UWorld> World;
  TWeakObjectPtr<AScalebornPlayerController> Player;
  TWeakObjectPtr<ACharacter> Rider;
  TWeakObjectPtr<AScalebornArenaTrial> Trial;
  TWeakObjectPtr<AActor> Entry, Approach, Gate;
  TWeakObjectPtr<AScalebornRiderInteractable> Reward;
  TWeakObjectPtr<UStaticMeshComponent> Terrain;
  TWeakObjectPtr<UScalebornRiderActionComponent> Actions;
  TArray<TWeakObjectPtr<AScalebornBeachSentry>> Opening;
  TWeakObjectPtr<AScalebornBeachSentry> Target;
  TSharedPtr<FJsonObject> Report;
  TArray<TSharedPtr<FJsonValue>> Attempts;
  FName Held = NAME_None;
  double Deadline = 0, StateTime = 0;
  int32 BeforeAmmo = 0, Shots = 0, Hits = 0, EquipTries = 0;
  bool bEquipProven = false;
  TArray<TSharedPtr<FJsonValue>> EquipObservations;
  TArray<TSharedPtr<FJsonValue>> ReloadObservations;
  double ReloadStarted = 0., ReloadLastInput = 0., ReloadLastSample = 0.;
  int32 ReloadTries = 0, ReloadSession = 0;
  FVector ReloadMoveStart=FVector::ZeroVector;
  float ReloadGateSide=0.f;
  TArray<float> BeforeHealth;
  TArray<bool> ConfirmedDead;
  FString SaveSlot;
  bool bOriginalDamage = true, bRollPressed = false, bRoundTwo = false;
  double InitialCurrency = 0, RoundOneCurrency = 0, FinalCurrency = 0;
  float Wounded = 0;
  int32 AmmoBeforeHearth = 0;
  TSet<FName> Motions;
  TArray<TSharedPtr<FJsonValue>> ReinforcementMotionSamples;
  double MotionLastSample = 0.;
  bool bMotionSamplesTruncated = false;
  void RecordReinforcements(const TCHAR* Event, double Now)
  {
    if (!World.IsValid() || !Rider.IsValid() || !Actions.IsValid() || !Report.IsValid()) return;
    auto Row=MakeShared<FJsonObject>();
    Row->SetStringField(TEXT("event"),Event);
    Row->SetNumberField(TEXT("time_s"),Now);
    Row->SetBoolField(TEXT("round_two"),bRoundTwo);
    Row->SetNumberField(TEXT("rider_health"),Player->GetFabGameplay()->GetHealth());
    Row->SetBoolField(TEXT("rider_sneaking"),Actions->IsSneaking());
    Row->SetBoolField(TEXT("rider_grounded"),Rider->GetCharacterMovement()->IsMovingOnGround());
    Row->SetStringField(TEXT("rider_location_cm"),Rider->GetActorLocation().ToString());
    TArray<TSharedPtr<FJsonValue>> Actors;
    for (const auto& Weak : Opening)
    {
      const AScalebornBeachSentry* Guard=Weak.Get(); if (!Guard) continue;
      auto A=MakeShared<FJsonObject>();
      A->SetStringField(TEXT("actor"),Guard->GetPathName());
      A->SetNumberField(TEXT("role"),static_cast<int32>(Guard->GetBeachRole()));
      A->SetNumberField(TEXT("health"),Guard->GetHealth());
      A->SetStringField(TEXT("clip"),Guard->GetActiveAnimation().ToString());
      A->SetStringField(TEXT("location_cm"),Guard->GetActorLocation().ToString());
      A->SetStringField(TEXT("velocity_cm_s"),Guard->GetVelocity().ToString());
      const double Distance=FVector::Distance(Guard->GetActorLocation(),Rider->GetActorLocation());
      A->SetNumberField(TEXT("distance_3d_cm"),Distance);
      A->SetBoolField(TEXT("inside_normal_detection_range"),Distance <= (Actions->IsSneaking()?315.:645.));
      FCollisionQueryParams Q(SCENE_QUERY_STAT(ArenaSentryThreatWitness),false,Guard);
      Q.AddIgnoredActor(Rider.Get()); FHitResult Sight;
      const bool Blocked=World->LineTraceSingleByObjectType(Sight, Guard->GetActorLocation()+FVector(0,0,33),
          Rider->GetActorLocation()+FVector(0,0,25), FCollisionObjectQueryParams(ECC_WorldStatic), Q);
      A->SetBoolField(TEXT("world_static_sight_clear"),!Blocked);
      A->SetStringField(TEXT("sight_blocker"),GetPathNameSafe(Sight.GetActor()));
      Actors.Add(MakeShared<FJsonValueObject>(A));
    }
    Row->SetArrayField(TEXT("guards"),Actors);
    if (ReinforcementMotionSamples.Num()<512) ReinforcementMotionSamples.Add(MakeShared<FJsonValueObject>(Row));
    else bMotionSamplesTruncated=true;
    Report->SetBoolField(TEXT("reinforcement_samples_truncated"),bMotionSamplesTruncated);
    Report->SetArrayField(TEXT("reinforcement_motion_samples"),ReinforcementMotionSamples);
  }
  void RecordReload(const TCHAR* Event, double Now)
  {
    if (!Report.IsValid() || !Actions.IsValid() || !Player.IsValid() || !Rider.IsValid()) return;
    FScalebornFirearmSnapshot Ammo;
    Actions->CaptureFirearms(Ammo);
    const auto* Animation = Rider->FindComponentByClass<UScalebornRiderAnimationComponent>();
    auto Row = MakeShared<FJsonObject>();
    Row->SetStringField(TEXT("event"), Event);
    Row->SetNumberField(TEXT("elapsed_s"), Now - ReloadStarted);
    Row->SetNumberField(TEXT("attempt"), ReloadTries);
    Row->SetNumberField(TEXT("session"), ReloadSession);
    Row->SetNumberField(TEXT("fixture_state"), static_cast<int32>(State));
    Row->SetBoolField(TEXT("progress_ready"), Player->CanLoadProgress());
    Row->SetBoolField(TEXT("equipment_ready"), Actions->CanUseFabEquipment());
    Row->SetBoolField(TEXT("grounded"), Rider->GetCharacterMovement() && Rider->GetCharacterMovement()->IsMovingOnGround());
    Row->SetNumberField(TEXT("equipped_weapon"), static_cast<int32>(Actions->GetEquippedWeapon()));
    Row->SetNumberField(TEXT("loaded"), Actions->GetLoadedRounds());
    Row->SetNumberField(TEXT("rifle_reserve"), Ammo.RifleReserve);
    Row->SetNumberField(TEXT("rider_health"), Player->GetFabGameplay()->GetHealth());
    Row->SetStringField(TEXT("rider_location_cm"), Rider->GetActorLocation().ToString());
    Row->SetStringField(TEXT("floor_component"), GetPathNameSafe(Rider->GetCharacterMovement()->CurrentFloor.HitResult.GetComponent()));
    Row->SetStringField(TEXT("active_rider_animation"), Animation ? Animation->GetActiveRiderAnimation().ToString() : TEXT("unavailable"));
    Row->SetStringField(TEXT("active_catalog_animation"), Actions->GetActiveCatalogAnimation().ToString());
    if (ReloadObservations.Num() < 512) ReloadObservations.Add(MakeShared<FJsonValueObject>(Row));
    Report->SetArrayField(TEXT("reload_observations"), ReloadObservations);
  }
  void Set(EState S)
  {
    State = S;
    StateTime = FPlatformTime::Seconds();
  }
  void Release()
  {
    if (Player.IsValid())
    {
      if (!Held.IsNone())
        Player->SimulateKey(Held, false);
      if (bRollPressed)
        Player->SimulateKey(EKeys::Q.GetFName(), false);
    }
    Held = NAME_None;
    bRollPressed = false;
  }
  void Abort()
  {
    Release();
    if (Rider.IsValid())
      Rider->SetCanBeDamaged(bOriginalDamage);
  }
  void Hold(FName K)
  {
    Release();
    Player->SimulateKey(K, true);
    Held = K;
  }
  bool Fail(const TCHAR *Why)
  {
    Abort();
    if (Report.IsValid())
    {
      Report->SetStringField(TEXT("combat_failure"), Why);
      Report->SetNumberField(TEXT("combat_failure_state"), (int32)State);
      Report->SetBoolField(TEXT("combat_failure_round_two"), bRoundTwo);
      Report->SetArrayField(TEXT("combat_failure_attempts"), Attempts);
    }
    State = EState::Failed;
    return false;
  }
  bool HasCombatMotion() const
  {
    for (const FName N : Motions)
    {
      const FString S = N.ToString();
      if (!S.IsEmpty() && !S.Contains(TEXT("Idle")) && !S.Contains(TEXT("Patrol")) &&
          !S.Contains(TEXT("Walk")) && !S.Contains(TEXT("Death")) && !S.Contains(TEXT("Hit")) &&
          S != TEXT("None"))
        return true;
    }
    return false;
  }
  bool Start(UWorld *W, AScalebornPlayerController *P, ACharacter *R, AScalebornArenaTrial *T,
             UStaticMeshComponent *Ground, AActor *InEntry, AActor *InApproach, AActor *InGate,
             const FString &Root, EFixtureMode Mode, bool bRouteProof, const TSharedPtr<FJsonObject> &Out)
  {
    Report = Out;
    FString FixtureRoot;
    EFixtureMode RequestedMode = EFixtureMode::Candidate;
    if (!Report.IsValid() || !bRouteProof || !W || W->WorldType != EWorldType::Game || !P || !R ||
        P->GetPawn() != R || !T || !Ground || !InEntry || !InApproach || !InGate ||
        InGate->GetLevel() != T->GetLevel() || InEntry->GetLevel() != T->GetLevel() ||
        InApproach->GetLevel() != T->GetLevel() || !TryGetFixtureRoot(FixtureRoot, RequestedMode) ||
        RequestedMode != Mode || !FPaths::IsSamePath(Root, FixtureRoot))
      return Fail(TEXT("fixture_or_route_guard"));
    if (T->GetRound() != 1 || T->IsCleared() ||
        FVector::DistSquared(R->GetActorLocation(), T->GetActorLocation()) > FMath::Square(1750.0))
      return Fail(TEXT("initial_trial_state"));
    auto *A = R->FindComponentByClass<UScalebornRiderActionComponent>();
    if (!A || !P->GetFabGameplay() || !R->GetCharacterMovement() ||
        !R->GetCharacterMovement()->IsMovingOnGround())
      return Fail(TEXT("missing_rider_bindings"));
    const FArrayProperty *Array = FindFProperty<FArrayProperty>(T->GetClass(), TEXT("OpeningGuards"));
    const FObjectPropertyBase *Inner = Array ? CastField<FObjectPropertyBase>(Array->Inner) : nullptr;
    if (!Inner)
      return Fail(TEXT("opening_reference_property"));
    FScriptArrayHelper Values(Array, Array->ContainerPtrToValuePtr<void>(T));
    if (Values.Num() != 3)
      return Fail(TEXT("opening_count"));
    const EScalebornBeachRole Roles[] = {EScalebornBeachRole::Shield, EScalebornBeachRole::Charger,
                                         EScalebornBeachRole::Archer};
    const float Health[] = {145.f, 160.f, 90.f};
    for (int32 I = 0; I < 3; ++I)
    {
      auto *G = Cast<AScalebornBeachSentry>(Inner->GetObjectPropertyValue(Values.GetRawPtr(I)));
      if (!G || G->GetLevel() != T->GetLevel() || G->GetBeachRole() != Roles[I] ||
          !FMath::IsNearlyEqual(G->GetHealth(), Health[I], .01f))
        return Fail(TEXT("opening_identity_or_health"));
      Opening.Add(G);
    }
    for (TActorIterator<AActor> It(W); It; ++It)
      if (It->ActorHasTag(TEXT("ScalebornSoutheastArenaReinforcement")) ||
          It->ActorHasTag(TEXT("ScalebornSoutheastArenaReward")))
        return Fail(TEXT("unexpected_initial_spawn"));
    World = W;
    Player = P;
    Rider = R;
    Trial = T;
    Terrain = Ground;
    Actions = A;
    Entry = InEntry;
    Approach = InApproach;
    Gate = InGate;
    ConfirmedDead.Init(false, Opening.Num());
    bOriginalDamage = R->CanBeDamaged();
    FScalebornPlayerSnapshot Initial;
    P->GetFabGameplay()->CapturePlayerStats(Initial);
    if (!Initial.bHasLeveling)
      return Fail(TEXT("leveling_unavailable"));
    InitialCurrency = Initial.UpgradeCurrency;
    // Claim is nonmutating when no selection is pending; bind the actual subsystem campaign.
    auto *Slots = UScalebornCampaignSlots::Find(W);
    if (!Slots || Slots->HasPendingCampaign())
      return Fail(TEXT("campaign_selection_pending"));
    bool bChanged = false;
    const int32 Campaign = Slots->ClaimCampaign(bChanged);
    if (bChanged || Campaign < 1 || Campaign > UScalebornCampaignSlots::Count)
      return Fail(TEXT("campaign_identity_invalid"));
    SaveSlot = TEXT("ScalebornShatteredOath");
    if (Campaign != 1)
      SaveSlot += FString::Printf(TEXT("_Campaign%d"), Campaign);
    Report->SetNumberField(TEXT("subsystem_campaign"), Campaign);
    Report->SetStringField(TEXT("observed_save_slot"), SaveSlot);
    // The seed matches the selected slot; controller identity still requires a fresh profile host guard.
    if (!P->CanLoadProgress() || !P->ScalebornSave())
      return Fail(TEXT("isolated_seed_save_failed"));
    const auto *Seed = Cast<UScalebornOathProgress>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0));
    if (!Seed || Seed->ProgressVersion != UScalebornOathProgress::CurrentVersion ||
        !FMath::IsNearlyEqual(Seed->PlayerState.UpgradeCurrency, InitialCurrency, .01))
      return Fail(TEXT("unexpected_campaign_slot"));
    Report->SetNumberField(TEXT("currency_initial"), InitialCurrency);
    Report->SetBoolField(TEXT("damageable_before_combat"), bOriginalDamage);
    R->SetCanBeDamaged(true);
    Deadline = FPlatformTime::Seconds() + 150.;
    Report->SetStringField(TEXT("combat_scope"),
                           TEXT("actual-player input-driven; no forced damage; no cold persistence claim"));
    Set(EState::EquipPress);
    return true;
  }
  bool Tick()
  {
    if (State == EState::Done)
      return false;
    if (State == EState::Failed || State == EState::None)
      return false;
    if (!World.IsValid() || !Player.IsValid() || !Rider.IsValid() || !Trial.IsValid() || !Actions.IsValid() ||
        !Terrain.IsValid() || Player->GetPawn() != Rider.Get() || !Player->GetFabGameplay() ||
        Player->GetFabGameplay()->GetHealth() <= 0.f)
      return Fail(TEXT("lost_live_actor_or_health"));
    const double Now = FPlatformTime::Seconds();
    for (const auto &G : Opening)
      if (G.IsValid())
        Motions.Add(G->GetActiveAnimation());
    if (bRoundTwo && Now-MotionLastSample >= .25)
    {
      RecordReinforcements(TEXT("sample"),Now);
      MotionLastSample=Now;
    }
    if (Now > Deadline)
      return Fail(TEXT("round_timeout"));
    auto *Move = Rider->GetCharacterMovement();
    if (!Move)
      return Fail(TEXT("lost_movement"));
    if (State == EState::EquipPress)
    {
      if (Actions->GetEquippedWeapon() == EScalebornRiderWeapon::Rifle)
      {
        bEquipProven = true;
        Report->SetArrayField(TEXT("equip_observations"), EquipObservations);
        Set(EState::WaitReady);
        return true;
      }
      if (Now - StateTime > 15.)
        return Fail(TEXT("equip_ready_timeout"));
      if (!Player->CanLoadProgress())
        return true;
      const FObjectPropertyBase *RifleProperty =
          FindFProperty<FObjectPropertyBase>(Actions->GetClass(), TEXT("RifleMesh"));
      if (!RifleProperty)
        return Fail(TEXT("rifle_mesh_property_missing"));
      const UObject *RifleAsset = RifleProperty->GetObjectPropertyValue_InContainer(Actions.Get());
      FScalebornFirearmSnapshot Ammo;
      Actions->CaptureFirearms(Ammo);
      const auto *Inventory = Rider->FindComponentByClass<UScalebornInventoryComponent>();
      Report->SetBoolField(TEXT("inventory_component_present"), Inventory != nullptr);
      if (Inventory)
        Report->SetBoolField(TEXT("inventory_owns_rifle"), Inventory->Owns(TEXT("Rifle")));
      Report->SetBoolField(TEXT("rifle_mesh_loaded"), RifleAsset != nullptr);
      Report->SetStringField(TEXT("rifle_mesh_path"), GetPathNameSafe(RifleAsset));
      Report->SetNumberField(TEXT("rifle_rounds_before_equip"), Ammo.Rifle);
      Report->SetNumberField(TEXT("rifle_reserve_before_equip"), Ammo.RifleReserve);
      Report->SetBoolField(TEXT("equipment_ready_before_equip"), Actions->CanUseFabEquipment());
      Report->SetStringField(TEXT("rider_animation_before_equip"),
                             Actions->GetActiveCatalogAnimation().ToString());
      if (!RifleAsset)
        return Fail(TEXT("rifle_mesh_not_loaded"));
      if (EquipTries >= 3)
        return Fail(TEXT("rifle_equip_attempts_exhausted"));
      auto Observation = MakeShared<FJsonObject>();
      Observation->SetNumberField(TEXT("attempt"), ++EquipTries);
      Observation->SetNumberField(TEXT("weapon_before"), (int32)Actions->GetEquippedWeapon());
      Observation->SetBoolField(TEXT("ready_before"), Player->CanLoadProgress());
      Observation->SetBoolField(TEXT("grounded_before"), Move->IsMovingOnGround());
      EquipObservations.Add(MakeShared<FJsonValueObject>(Observation));
      Report->SetArrayField(TEXT("equip_observations"), EquipObservations);
      Hold(EKeys::Period.GetFName());
      Set(EState::EquipRelease);
      return true;
    }
    if (State == EState::EquipRelease)
    {
      if (Now - StateTime < .15)
        return true;
      Release();
      Set(EState::WaitReady);
      return true;
    }
    if (State == EState::ReloadRelease)
    {
      RecordReload(TEXT("release_R"), Now);
      Release();
      Set(EState::ReloadWait);
      return true;
    }
    if (State == EState::RollRelease)
    {
      if (bRollPressed)
      {
        Player->SimulateKey(EKeys::Q.GetFName(), false);
        bRollPressed = false;
      }
      Set(EState::RollWait);
      return true;
    }
    if (State == EState::ReloadReposition)
    {
      if (!Gate.IsValid() || !Entry.IsValid() || !Approach.IsValid() || !Move->IsMovingOnGround() || !Move->CurrentFloor.HitResult.bBlockingHit)
        return Fail(TEXT("reload_reposition_lost_ground_or_anchor"));
      const FVector Pos=Rider->GetActorLocation();
      const FVector Axis=(Entry->GetActorLocation()-Approach->GetActorLocation()).GetSafeNormal2D();
      const float Side=FVector::DotProduct(Pos-Gate->GetActorLocation(),Axis);
      if (Axis.IsNearlyZero() || Side*ReloadGateSide<=0.f || FVector::Dist2D(Pos,Trial->GetActorLocation())>1850.)
        return Fail(TEXT("reload_reposition_arena_bounds"));
      if (Now-ReloadLastSample>=.20) { RecordReload(TEXT("reposition_sample"),Now); ReloadLastSample=Now; }
      if (Now-ReloadStarted>45.) return Fail(TEXT("reload_budget_timeout"));
      double Nearest=TNumericLimits<double>::Max();
      AScalebornBeachSentry* Threat=nullptr;
      for (const auto& Weak : Opening) if (auto* G=Weak.Get(); G && G->GetHealth()>0.f)
      { const double D=FVector::Dist2D(Pos,G->GetActorLocation()); if(D<Nearest) { Nearest=D; Threat=G; } }
      if (!Threat) { Release(); Move->StopMovementImmediately(); Set(EState::WaitReady); return true; }
      const double Moved=FVector::Dist2D(Pos,ReloadMoveStart);
      if ((Nearest>=400. && Moved>=80.) || Moved>=350. || Now-StateTime>=3.)
      {
        Release(); Move->StopMovementImmediately();
        if (!Player->CanLoadProgress() || !Actions->CanUseFabEquipment()) return true;
        ++ReloadTries; ReloadLastInput=Now; RecordReload(TEXT("press_R_after_reposition"),Now);
        Hold(EKeys::R.GetFName()); Set(EState::ReloadRelease); return true;
      }
      if (!Player->CanLoadProgress() || !Actions->CanUseFabEquipment()) { Release(); return true; }
      const FVector ToCenter=Trial->GetActorLocation()-Pos;
      if (FVector::Dist2D(Pos,Trial->GetActorLocation())>1100.)
      { Player->SetControlRotation(ToCenter.GetSafeNormal2D().Rotation()); if(Held!=EKeys::W.GetFName()) Hold(EKeys::W.GetFName()); }
      else
      { Player->SetControlRotation((Threat->GetActorLocation()-Pos).GetSafeNormal2D().Rotation()); if(Held!=EKeys::S.GetFName()) Hold(EKeys::S.GetFName()); }
      return true;
    }
    if (State == EState::ReloadWait)
    {
      if (Now - ReloadLastSample >= .20)
      {
        RecordReload(TEXT("sample"), Now);
        ReloadLastSample = Now;
      }
      if (Actions->GetLoadedRounds() > 0 && Player->CanLoadProgress())
      {
        RecordReload(TEXT("reload_observed"), Now);
        Set(EState::WaitReady);
        return true;
      }
      if (Now - ReloadStarted > 45.)
      {
        RecordReload(TEXT("reload_budget_timeout"), Now);
        return Fail(TEXT("reload_budget_timeout"));
      }
      if (Actions->GetLoadedRounds() == 0 && Player->CanLoadProgress() &&
          Actions->CanUseFabEquipment() && Now - ReloadLastInput >= 1.5)
      {
        if (ReloadTries >= 3)
        {
          RecordReload(TEXT("reload_attempts_exhausted"), Now);
          return Fail(TEXT("reload_attempts_exhausted"));
        }
        if (!Gate.IsValid() || !Entry.IsValid() || !Approach.IsValid()) return Fail(TEXT("reload_reposition_anchor_lost"));
        ReloadMoveStart=Rider->GetActorLocation();
        const FVector Axis=(Entry->GetActorLocation()-Approach->GetActorLocation()).GetSafeNormal2D();
        ReloadGateSide=FVector::DotProduct(ReloadMoveStart-Gate->GetActorLocation(),Axis);
        RecordReload(TEXT("reposition_before_retry"),Now);
        Set(EState::ReloadReposition);
      }
      return true;
    }
    if (State == EState::RollWait)
    {
      if (Now - StateTime > 12.)
        return Fail(TEXT("roll_timeout"));
      if (State == EState::RollWait && Now - StateTime < .26)
        return true;
      if (State == EState::RollWait && !Held.IsNone())
      {
        Release();
        Move->StopMovementImmediately();
      }
      if (Player->CanLoadProgress() && (State != EState::ReloadWait || Actions->GetLoadedRounds() > 0))
        Set(EState::WaitReady);
      return true;
    }
    if (State == EState::WaitReady)
    {
      if (Now - StateTime > 15.)
        return Fail(TEXT("action_ready_timeout"));
      if (!Player->CanLoadProgress())
        return true;
      if (Actions->GetEquippedWeapon() != EScalebornRiderWeapon::Rifle)
      {
        if (bEquipProven)
          return Fail(TEXT("rifle_lost_after_equip"));
        if (Now - StateTime < 1.0)
          return true;
        auto Observation = MakeShared<FJsonObject>();
        Observation->SetNumberField(TEXT("after_attempt"), EquipTries);
        Observation->SetNumberField(TEXT("weapon_after"), (int32)Actions->GetEquippedWeapon());
        Observation->SetBoolField(TEXT("ready_after"), Player->CanLoadProgress());
        EquipObservations.Add(MakeShared<FJsonValueObject>(Observation));
        Report->SetArrayField(TEXT("equip_observations"), EquipObservations);
        if (EquipTries >= 3)
          return Fail(TEXT("rifle_equip_attempts_exhausted"));
        Set(EState::EquipPress);
        return true;
      }
      bEquipProven = true;
      Report->SetArrayField(TEXT("equip_observations"), EquipObservations);
      TArray<AScalebornBeachSentry *> Alive;
      for (int32 I = 0; I < Opening.Num(); ++I)
      {
        const auto &G = Opening[I];
        if (!G.IsValid())
        {
          if (!ConfirmedDead[I])
            return Fail(TEXT("guard_disappeared_before_death_observed"));
          continue;
        }
        if (G->GetHealth() <= 0.f)
          ConfirmedDead[I] = true;
        else
        {
          if (ConfirmedDead[I])
            return Fail(TEXT("guard_health_revived"));
          Alive.Add(G.Get());
        }
      }
      if (Alive.IsEmpty())
      {
        if (!HasCombatMotion())
          return Fail(TEXT("missing_enemy_combat_motion"));
        Deadline = Now + 30.;
        Set(bRoundTwo ? EState::WaitClear : EState::Reinforcements);
        return true;
      }
      if (Trial->GetRound() != (bRoundTwo ? 2 : 1) || Trial->IsCleared())
        return Fail(TEXT("premature_round_transition"));
      if (Actions->GetLoadedRounds() == 0)
      {
        ReloadStarted = ReloadLastInput = Now;
        ReloadLastSample = 0.;
        ReloadTries = 0;
        ++ReloadSession;
        if (!Gate.IsValid() || !Entry.IsValid() || !Approach.IsValid()) return Fail(TEXT("reload_reposition_anchor_lost"));
        ReloadMoveStart=Rider->GetActorLocation();
        const FVector Axis=(Entry->GetActorLocation()-Approach->GetActorLocation()).GetSafeNormal2D();
        ReloadGateSide=FVector::DotProduct(ReloadMoveStart-Gate->GetActorLocation(),Axis);
        RecordReload(TEXT("reposition_before_initial_reload"), Now);
        Set(EState::ReloadReposition);
        return true;
      }
      Alive.Sort(
          [&](const AScalebornBeachSentry &L, const AScalebornBeachSentry &R)
          {
            return FVector::DistSquared(L.GetActorLocation(), Rider->GetActorLocation()) <
                   FVector::DistSquared(R.GetActorLocation(), Rider->GetActorLocation());
          });
      Target = Alive[0];
      const FVector Delta = Target->GetActorLocation() - Rider->GetActorLocation();
      if (Delta.Size2D() < 360.)
      {
        Player->SetControlRotation(Delta.GetSafeNormal2D().Rotation());
        Hold(EKeys::S.GetFName());
        Player->SimulateKey(EKeys::Q.GetFName(), true);
        bRollPressed = true;
        Set(EState::RollRelease);
        return true;
      }
      Set(EState::Aim);
      return true;
    }
    if (State == EState::Aim)
    {
      if (!Target.IsValid() || Target->GetHealth() <= 0.f)
      {
        Set(EState::WaitReady);
        return true;
      }
      if (!Player->PlayerCameraManager)
        return Fail(TEXT("camera_missing"));
      Player->SetControlRotation(
          (Target->GetActorLocation() + FVector(0, 0, 17) - Player->PlayerCameraManager->GetCameraLocation())
              .Rotation());
      if (Now - StateTime < .25)
        return true;
      BeforeAmmo = Actions->GetLoadedRounds();
      BeforeHealth.Reset();
      for (const auto &G : Opening)
        BeforeHealth.Add(G.IsValid() ? G->GetHealth() : 0.f);
      Hold(EKeys::LeftMouseButton.GetFName());
      Set(EState::FireRelease);
      return true;
    }
    if (State == EState::FireRelease)
    {
      Release();
      Set(EState::ShotWait);
      return true;
    }
    if (State == EState::ShotWait)
    {
      if (Now - StateTime > 12.)
        return Fail(TEXT("shot_timeout"));
      if (Target.IsValid() && Player->PlayerCameraManager)
        Player->SetControlRotation((Target->GetActorLocation() + FVector(0, 0, 17) -
                                    Player->PlayerCameraManager->GetCameraLocation())
                                       .Rotation());
      if (Now - StateTime < .78 || !Player->CanLoadProgress())
        return true;
      const int32 Fired = FMath::Max(0, BeforeAmmo - Actions->GetLoadedRounds());
      bool bHit = false;
      for (int32 I = 0; I < Opening.Num(); ++I)
      {
        if (!Opening[I].IsValid())
        {
          if (!ConfirmedDead[I])
            return Fail(TEXT("guard_disappeared_before_death_observed"));
          continue;
        }
        const float HP = Opening[I]->GetHealth();
        if (HP <= 0.f)
          ConfirmedDead[I] = true;
        bHit |= HP < BeforeHealth[I];
      }
      Shots += Fired;
      Hits += Fired > 0 && bHit ? 1 : 0;
      auto J = MakeShared<FJsonObject>();
      J->SetStringField(TEXT("target"), GetPathNameSafe(Target.Get()));
      J->SetNumberField(TEXT("rounds_fired"), Fired);
      J->SetBoolField(TEXT("health_decreased"), bHit);
      J->SetNumberField(TEXT("rider_health"), Player->GetFabGameplay()->GetHealth());
      Attempts.Add(MakeShared<FJsonValueObject>(J));
      if (Attempts.Num() >= 45)
        return Fail(TEXT("shot_attempt_limit"));
      if (!bHit && Target.IsValid())
      {
        const FVector D = Target->GetActorLocation() - Rider->GetActorLocation();
        Player->SetControlRotation(D.GetSafeNormal2D().Rotation());
        Hold(D.Size2D() >= 730. ? EKeys::W.GetFName() : EKeys::D.GetFName());
        Set(EState::MoveWait);
      }
      else
        Set(EState::WaitReady);
      return true;
    }
    if (State == EState::MoveWait)
    {
      if (Now - StateTime >= .28)
      {
        Release();
        Move->StopMovementImmediately();
        Set(EState::WaitReady);
      }
      return true;
    }
    if (State == EState::Reinforcements)
    {
      if (Now - StateTime > 28.)
        return Fail(TEXT("reinforcement_timeout"));
      const FVector ToTrial = Trial->GetActorLocation() - Rider->GetActorLocation();
      if (ToTrial.Size2D() > 900.)
      {
        if (!Move->IsMovingOnGround())
          return Fail(TEXT("reinforcement_approach_not_grounded"));
        Player->SetControlRotation(ToTrial.GetSafeNormal2D().Rotation());
        if (Held != EKeys::W.GetFName())
          Hold(EKeys::W.GetFName());
        return true;
      }
      if (!Held.IsNone())
      {
        Release();
        Move->StopMovementImmediately();
      }
      TArray<AScalebornBeachSentry *> Guards;
      for (TActorIterator<AScalebornBeachSentry> It(World.Get()); It; ++It)
        if (It->ActorHasTag(TEXT("ScalebornSoutheastArenaReinforcement")))
          Guards.Add(*It);
      if (Trial->GetRound() != 2 || Guards.Num() != 2)
        return true;
      bool bShield = false, bCharger = false;
      for (auto *G : Guards)
      {
        if (G->GetLevel() != Trial->GetLevel() || !G->GetCharacterMovement() ||
            !G->GetCharacterMovement()->IsMovingOnGround() ||
            G->GetCharacterMovement()->CurrentFloor.HitResult.GetComponent() != Terrain.Get())
          return Fail(TEXT("reinforcement_identity_or_support"));
        bShield |= G->GetBeachRole() == EScalebornBeachRole::Shield &&
                   FMath::IsNearlyEqual(G->GetHealth(), 145.f, .01f);
        bCharger |= G->GetBeachRole() == EScalebornBeachRole::Charger &&
                    FMath::IsNearlyEqual(G->GetHealth(), 160.f, .01f);
      }
      for (TActorIterator<AActor> It(World.Get()); It; ++It)
        if (It->ActorHasTag(TEXT("ScalebornSoutheastArenaReward")))
          return Fail(TEXT("premature_reward"));
      if (!bShield || !bCharger || Shots <= 0 || Hits <= 0 || Trial->IsCleared())
        return Fail(TEXT("reinforcement_or_real_shots"));
      Release();
      Report->SetNumberField(TEXT("round_one_shots"), Shots);
      Report->SetNumberField(TEXT("round_one_hits"), Hits);
      Report->SetArrayField(TEXT("round_one_attempts"), Attempts);
      Report->SetBoolField(TEXT("two_grounded_reinforcements"), true);
      Opening.Reset();
      for (auto *G : Guards)
        Opening.Add(G);
      ConfirmedDead.Init(false, Opening.Num());
      RecordReinforcements(TEXT("reinforcements_before_save"),Now);
      FScalebornPlayerSnapshot Snap;
      Player->GetFabGameplay()->CapturePlayerStats(Snap);
      RoundOneCurrency = Snap.UpgradeCurrency;
      if (!Snap.bHasLeveling || !FMath::IsNearlyEqual(RoundOneCurrency, InitialCurrency + 150., .01))
        return Fail(TEXT("round_one_currency"));
      Report->SetNumberField(TEXT("currency_after_round_one"), RoundOneCurrency);
      Set(EState::RoundOneSave);
      return true;
    }
    if (State == EState::RoundOneSave || State == EState::RoundTwoSave)
    {
      if (Now - StateTime > 15.)
        return Fail(TEXT("queued_save_timeout"));
      const auto *Saved = Cast<UScalebornOathProgress>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0));
      const double Expected = State == EState::RoundOneSave ? RoundOneCurrency : FinalCurrency;
      if (!Saved || Saved->ProgressVersion != UScalebornOathProgress::CurrentVersion ||
          !Saved->PlayerState.bHasLeveling ||
          !FMath::IsNearlyEqual(Saved->PlayerState.UpgradeCurrency, Expected, .01))
        return true;
      Report->SetBoolField(State == EState::RoundOneSave ? TEXT("round_one_saved_currency_observed")
                                                         : TEXT("round_two_saved_currency_observed"),
                           true);
      if (State == EState::RoundOneSave)
      {
        bRoundTwo = true;
        Shots = Hits = 0;
        Attempts.Reset();
        Motions.Reset();
        Deadline = Now + 150.;
        RecordReinforcements(TEXT("round_two_after_save"),Now);
        Set(EState::ObserveReinforcements);
      }
      else
      {
        Deadline = Now + 180.;
        Set(EState::RewardWalk);
      }
      return true;
    }
    if (State == EState::ObserveReinforcements)
    {
      // Use ordinary grounded movement toward the live sentries; never force AI or animation.
      if (!Move->IsMovingOnGround()) return Fail(TEXT("reinforcement_exposure_not_grounded"));
      if (HasCombatMotion() || Now-StateTime >= 8.)
      {
        Release(); Move->StopMovementImmediately();
        RecordReinforcements(HasCombatMotion()?TEXT("motion_observed"):TEXT("exposure_timeout"),Now);
        Set(EState::WaitReady); return true;
      }
      AScalebornBeachSentry* Nearest=nullptr; double Distance=TNumericLimits<double>::Max();
      for (const auto& Weak : Opening) if (auto* G=Weak.Get(); G && G->GetHealth()>0.f)
      {
        const double D=FVector::Dist2D(G->GetActorLocation(),Rider->GetActorLocation());
        if (D<Distance) { Distance=D; Nearest=G; }
      }
      if (!Nearest) return Fail(TEXT("reinforcement_exposure_no_living_guard"));
      if (Distance>520.)
      {
        Player->SetControlRotation((Nearest->GetActorLocation()-Rider->GetActorLocation()).GetSafeNormal2D().Rotation());
        if (Held!=EKeys::W.GetFName()) Hold(EKeys::W.GetFName());
      }
      else if (!Held.IsNone()) { Release(); Move->StopMovementImmediately(); }
      return true;
    }
    if (State == EState::WaitClear)
    {
      if (Now - StateTime > 28.)
        return Fail(TEXT("clear_timeout"));
      const FVector Delta = Trial->GetActorLocation() - Rider->GetActorLocation();
      if (Delta.Size2D() > 900.)
      {
        if (!Move->IsMovingOnGround())
          return Fail(TEXT("clear_approach_not_grounded"));
        Player->SetControlRotation(Delta.GetSafeNormal2D().Rotation());
        if (Held != EKeys::W.GetFName())
          Hold(EKeys::W.GetFName());
        return true;
      }
      if (!Held.IsNone())
      {
        Release();
        Move->StopMovementImmediately();
      }
      TArray<AScalebornRiderInteractable *> Rewards;
      for (TActorIterator<AScalebornRiderInteractable> It(World.Get()); It; ++It)
        if (It->ActorHasTag(TEXT("ScalebornSoutheastArenaReward")))
          Rewards.Add(*It);
      if (!Trial->IsCleared() || Rewards.Num() != 1)
        return true;
      if (Shots <= 0 || Hits <= 0 || Rewards[0]->GetLevel() != Trial->GetLevel() || !Rewards[0]->IsHearth())
        return Fail(TEXT("second_round_or_reward_identity"));
      const FObjectPropertyBase *P =
          FindFProperty<FObjectPropertyBase>(Trial->GetClass(), TEXT("RewardPost"));
      const AActor *Post = P ? Cast<AActor>(P->GetObjectPropertyValue_InContainer(Trial.Get())) : nullptr;
      if (!Post || FVector::Dist(Rewards[0]->GetActorLocation(), Post->GetActorLocation()) > .05)
        return Fail(TEXT("reward_post_mismatch"));
      Reward = Rewards[0];
      FScalebornPlayerSnapshot Snap;
      Player->GetFabGameplay()->CapturePlayerStats(Snap);
      FinalCurrency = Snap.UpgradeCurrency;
      if (!Snap.bHasLeveling || !FMath::IsNearlyEqual(FinalCurrency, InitialCurrency + 300., .01))
        return Fail(TEXT("final_currency"));
      Report->SetNumberField(TEXT("round_two_shots"), Shots);
      Report->SetNumberField(TEXT("round_two_hits"), Hits);
      Report->SetArrayField(TEXT("round_two_attempts"), Attempts);
      Report->SetNumberField(TEXT("currency_after_clear"), FinalCurrency);
      Report->SetStringField(TEXT("reward_actor"), Reward->GetPathName());
      Set(EState::RoundTwoSave);
      return true;
    }
    if (State == EState::RewardWalk || State == EState::ExitEntry || State == EState::ExitApproach ||
        State == EState::Reenter)
    {
      if (Now - StateTime > 28.)
        return Fail(TEXT("return_walk_timeout"));
      if (!Entry.IsValid() || !Approach.IsValid() || !Gate.IsValid() || !Reward.IsValid() ||
          !Move->IsMovingOnGround() || Move->CurrentFloor.HitResult.GetComponent() != Terrain.Get())
        return Fail(TEXT("return_actor_or_floor"));
      AActor *Destination = State == EState::RewardWalk
                                ? static_cast<AActor *>(Reward.Get())
                                : (State == EState::ExitApproach ? Approach.Get() : Entry.Get());
      const FVector Delta = Destination->GetActorLocation() - Rider->GetActorLocation();
      const double Range = State == EState::RewardWalk ? 101. : (State == EState::ExitApproach ? 160. : 120.);
      if (Delta.Size2D() > Range)
      {
        Player->SetControlRotation(Delta.GetSafeNormal2D().Rotation());
        if (Held != EKeys::W.GetFName())
          Hold(EKeys::W.GetFName());
        return true;
      }
      Release();
      Move->StopMovementImmediately();
      if (State == EState::RewardWalk)
      {
        Player->SetControlRotation(Delta.GetSafeNormal2D().Rotation());
        Set(EState::RewardPrompt);
      }
      else if (State == EState::ExitEntry)
        Set(EState::ExitApproach);
      else if (State == EState::ExitApproach)
      {
        const FVector Axis = (Entry->GetActorLocation() - Approach->GetActorLocation()).GetSafeNormal2D();
        const float Side = FVector::DotProduct(Rider->GetActorLocation() - Gate->GetActorLocation(), Axis);
        if (Axis.IsNearlyZero() || Side >= -Rider->GetCapsuleComponent()->GetScaledCapsuleRadius())
          return Fail(TEXT("exit_gate_plane_not_crossed"));
        Report->SetNumberField(TEXT("exit_gate_side_cm"), Side);
        Set(EState::Reenter);
      }
      else
      {
        const FVector Axis = (Entry->GetActorLocation() - Approach->GetActorLocation()).GetSafeNormal2D();
        const float Side = FVector::DotProduct(Rider->GetActorLocation() - Gate->GetActorLocation(), Axis);
        if (Axis.IsNearlyZero() || Side <= Rider->GetCapsuleComponent()->GetScaledCapsuleRadius())
          return Fail(TEXT("reentry_gate_plane_not_crossed"));
        Report->SetNumberField(TEXT("reentry_gate_side_cm"), Side);
        if (!Trial->IsCleared())
          return Fail(TEXT("same_world_clear_lost"));
        int32 Count = 0;
        for (TActorIterator<AScalebornRiderInteractable> It(World.Get()); It; ++It)
          if (It->ActorHasTag(TEXT("ScalebornSoutheastArenaReward")))
          {
            ++Count;
            if (*It != Reward.Get())
              return Fail(TEXT("reward_identity_changed"));
          }
        if (Count != 1)
          return Fail(TEXT("reward_duplicate_or_missing"));
        Abort();
        FScalebornPlayerSnapshot Final;
        Player->GetFabGameplay()->CapturePlayerStats(Final);
        if (!FMath::IsNearlyEqual(Final.UpgradeCurrency, FinalCurrency, .01))
          return Fail(TEXT("return_currency_changed"));
        Report->SetBoolField(TEXT("same_world_grounded_reentry"), true);
        Report->SetStringField(TEXT("scope"),
                               TEXT("same loaded world; durable clear and cold restore not asserted"));
        State = EState::Done;
        return false;
      }
      return true;
    }
    if (State == EState::RewardPrompt)
    {
      if (Now - StateTime > 10.)
        return Fail(TEXT("hearth_prompt_timeout"));
      if (!Player->GetTraversalPrompt().Contains(TEXT("Rest by the hearth")))
        return true;
      for (TActorIterator<AScalebornRiderInteractable> It(World.Get()); It; ++It)
        if (*It != Reward.Get() &&
            FVector::DistSquared(It->GetUsePoint(), Rider->GetActorLocation()) < FMath::Square(173.0))
          return Fail(TEXT("ambiguous_nearby_interactable"));
      Wounded = Player->GetFabGameplay()->GetHealth();
      AmmoBeforeHearth = Actions->GetLoadedRounds();
      if (Wounded >= Player->GetFabGameplay()->GetMaxHealth() || AmmoBeforeHearth >= 5)
        return Fail(TEXT("hearth_not_observably_needed"));
      Hold(EKeys::E.GetFName());
      Set(EState::HearthRelease);
      return true;
    }
    if (State == EState::HearthRelease)
    {
      Release();
      Set(EState::HearthWait);
      return true;
    }
    if (State == EState::HearthWait)
    {
      if (Now - StateTime > 95.)
        return Fail(TEXT("hearth_restore_timeout"));
      if (Player->GetFabGameplay()->GetHealth() < Player->GetFabGameplay()->GetMaxHealth() ||
          Actions->GetLoadedRounds() != 5 || !Player->CanLoadProgress())
        return true;
      FScalebornPlayerSnapshot Snap;
      Player->GetFabGameplay()->CapturePlayerStats(Snap);
      if (!FMath::IsNearlyEqual(Snap.UpgradeCurrency, FinalCurrency, .01))
        return Fail(TEXT("hearth_currency_changed"));
      Report->SetNumberField(TEXT("health_before_hearth"), Wounded);
      Report->SetNumberField(TEXT("health_after_hearth"), Snap.Health);
      Report->SetNumberField(TEXT("ammo_before_hearth"), AmmoBeforeHearth);
      Report->SetNumberField(TEXT("ammo_after_hearth"), Actions->GetLoadedRounds());
      Report->SetBoolField(TEXT("hearth_prompt_and_E_restoration_observed"), true);
      Deadline = Now + 120.;
      Set(EState::HearthSave);
      return true;
    }
    if (State == EState::HearthSave)
    {
      if (Now - StateTime > 15.)
        return Fail(TEXT("hearth_queued_save_timeout"));
      const auto *Saved = Cast<UScalebornOathProgress>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0));
      if (!Saved || Saved->ProgressVersion != UScalebornOathProgress::CurrentVersion ||
          !Saved->PlayerState.bHasLeveling ||
          !FMath::IsNearlyEqual(Saved->PlayerState.UpgradeCurrency, FinalCurrency, .01) ||
          !FMath::IsNearlyEqual(Saved->PlayerState.Health, Player->GetFabGameplay()->GetHealth(), .05f) ||
          Saved->PlayerState.Firearms.Rifle != 5)
        return true;
      Report->SetBoolField(TEXT("hearth_saved_restoration_observed"), true);
      Set(EState::ExitEntry);
      return true;
    }
    return Fail(TEXT("invalid_state"));
  }
};
} // namespace ScalebornArenaRoundOneDraft
#endif
