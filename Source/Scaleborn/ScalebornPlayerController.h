#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "ScalebornPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
class UScalebornRiderActionComponent;
class UScalebornRiderAnimationComponent;
struct FScalebornDismountMomentum;
class ACharacter;
class UScalebornDragonActionComponent;
class UScalebornFabGameplay;
class UScalebornOathProgress;
class UScalebornInventoryComponent;
class UScalebornPauseMenu;
class AScalebornHyperSite;
struct FScalebornHomeSiteSave;
class UScalebornFabWeaponWheel;
class UItemInstance;
class SWidget;
class AScalebornPopulationCharacter;
class AVolumetricSuperStormActor;
class UCometforgeDialogueWidget;
class UCompassIndicatorComponent;
class USolidCompassComponent;
class UInteractionComponent;
class UVolumetricCloudComponent;
class UMaterialInterface;

/**
 * Player controller for Scarlett and her dragon. Mount and dismount animations finish before possession
 * changes. Each possession swaps in that pawn's Enhanced Input mapping contexts.
 */
UCLASS()
class SCALEBORN_API AScalebornPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AScalebornPlayerController();

	/** Switch between Scarlett and the nearest dragon in range. Bound to E; also a console command. */
	UFUNCTION(BlueprintCallable, Exec, Category = "Scaleborn")
	void ToggleDragon();

	UFUNCTION(BlueprintPure, Category = "Scaleborn")
	bool IsControllingDragon() const;

	UFUNCTION(BlueprintPure, Category = "Scaleborn")
	bool IsRiderAimingBow() const;

	bool ShouldShowRiderReticle() const;
	bool IsWeaponWheelOpen() const;
	bool IsGamepadGameplayAvailable() const;
	bool IsSaddleCombatActive() const { return bSaddleCombat && IsControllingDragon(); }
	bool IsGamepadActionDown(FKey DefaultKey, bool bAllowSaddle = false) const;
	bool WasGamepadActionPressed(FKey DefaultKey, bool bAllowSaddle = false) const;
	FString GamepadButtonLabel(FKey DefaultKey) const;
	bool IsDragonStalking() const { return bDragonStalking; }
	bool ConsumeDragonControl(FKey Key) const;
	UFUNCTION(BlueprintPure, Category = "Scaleborn|Controller")
	FName GetQuickSwapSlot(int32 Slot) const;

	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Controller")
	bool SetQuickSwapSlot(int32 Slot, FName Loadout);
	void RecordManualOathEquip();
	bool HasManuallyEquippedOath() const;
	bool DiscoverExpeditionSite(FName Id, FVector Location);
	TOptional<FVector> GetExpeditionDiscovery(FName Id) const;

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Expeditions")
	int32 GetExpeditionSteps(FName Id) const;

	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Equipment")
	bool EquipRecoveredGear(FName Id);

	void SetExpeditionSteps(FName Id, int32 Steps);
	int32 GetTradeCredits() const;
	void AwardTradeCredit();
	bool OpenSettlementShop(const FString& Name);
	bool BuySettlementSupply(bool bMedicine);
	FScalebornHomeSiteSave GetHomeSiteState(FName Site) const;
	void SetHomeSiteState(FName Site, const FScalebornHomeSiteSave& State);
	bool OpenHomeStorage(AScalebornHyperSite& Site);

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Homestead")
	int32 GetHomeSupplyCount(FName Item) const;

	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Homestead")
	bool ConsumeHomeSupply(FName Item);

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Homestead")
	int32 GetCannabisPuffsRemaining() const;
	bool ConsumeCannabisPuff();
	void MarkCannabisJointLit();

	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Homestead")
	bool TransferHomeSupply(FName Item, bool bDeposit);

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Expeditions")
	bool IsOathRouteUnlocked(FName GateId) const;
	UInteractionComponent* GetRiderInteraction() const;
	bool OpenResidentDialogue(const AScalebornPopulationCharacter& Resident, const FString& OpeningLine = FString());
	void SetNavigationWaypoint(TOptional<FVector> Point);
	void SetCompassVisible(bool bVisible);

	UFUNCTION(Exec, BlueprintCallable, Category = "Scaleborn|Weather")
	void ScalebornStorm(bool bEnabled);

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Aerial")
	FString GetAerialPrompt() const;
	UFUNCTION(BlueprintPure, Category = "Scaleborn|Interaction")
	FString GetTraversalPrompt() const;
	FString GetWeaponPackPrompt() const;

	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Rider Animations")
	void ToggleRiderAnimationBrowser();

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Rider Animations")
	bool IsRiderAnimationBrowserOpen() const { return RiderAnimationBrowser.IsValid(); }

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Rider Animations")
	TArray<FName> GetRiderAnimationCatalog() const;

	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Rider Animations")
	bool PlayRiderCatalogAnimation(FName Clip);

	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Rider Animations")
	void ReplayRiderCatalogAnimation();

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Rider Animations")
	FString GetRiderGameplayAnimationHint(FName Clip) const;

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Rider Animations")
	bool CanAssignRiderGameplayAnimation(FName Clip) const;

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Rider Animations")
	bool HasRiderGameplayAnimationBinding(FName Clip) const;

	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Rider Animations")
	bool SetRiderGameplayAnimationBinding(FName Clip);

	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Rider Animations")
	bool ClearRiderGameplayAnimationBinding(FName Clip);

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Aerial")
	bool IsRiderAerialDismount() const;

	bool IsAerialLandingRollBuffered() const;
	bool IsLowHoverDismount() const;
	void EndAerialDismount();
	void KnockRiderOff(ACharacter& Dragon, const FVector& AwayFromHit);

	bool HasRiderMovementInput() const;
	FVector2D GetRiderMovementInput() const;
	UScalebornDragonActionComponent* GetNearbyDragonActions() const;
	UFUNCTION(BlueprintPure, Category = "Scaleborn|Stats")
	UScalebornFabGameplay* GetFabGameplay() const { return FabGameplay; }

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Settings")
	bool IsKillCamEnabled() const { return bKillCamEnabled; }
	UFUNCTION(Exec, BlueprintCallable, Category = "Scaleborn|Settings")
	void ScalebornKillCam(bool bEnabled);
	void PlayBossKillCam(ACharacter& Boss, FName ImpactBone);
	void RespawnScarlett(ACharacter& Scarlett);
	void SetRiderSpawnTransform(const FTransform& Transform) { RiderSpawnTransform = Transform; }

	UFUNCTION(BlueprintCallable, Exec, Category = "Scaleborn|Save")
	bool ScalebornSave();

	UFUNCTION(BlueprintCallable, Exec, Category = "Scaleborn|Save")
	bool ScalebornLoad();
	UFUNCTION(BlueprintPure, Category = "Scaleborn|Save")
	bool CanLoadProgress() const;
	void QueueProgressSave();
	void MarkPlayerResourcesChanged();

	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Pause Menu")
	void TogglePauseMenu();

	/** Call from a boss's actual defeat event with that encounter's stable gate ID. */
	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Shattered Oath")
	bool MarkOathBossDefeated(FName GateId);

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Shattered Oath")
	bool IsOathBossDefeated(FName GateId) const;

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Shattered Oath")
	int32 GetOathShardCount() const;

	bool HasOathShard(int32 Index) const;
	bool ClaimOathShard(int32 Index, FName GateId);
	bool IsOptionalBossDefeated(FName BossId) const;
	void MarkOptionalBossDefeated(FName BossId);

	/** Controlled dragon takes off from the ground or the water (see UScalebornFlightAnimComponent). Bound to Space. */
	UFUNCTION(BlueprintCallable, Category = "Scaleborn")
	bool TakeOff();

	/** Testing: feed a key press/release through the real input pipeline (Enhanced Input and key bindings). */
	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Testing")
	void SimulateKey(FName KeyName, bool bPressed);

	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Testing")
	void SimulateMouseMotion(FVector2D Delta);

	/** Testing (console): hurt the flown or nearest dragon, from an angle around it (0 front, 90 right). */
	UFUNCTION(BlueprintCallable, Exec, Category = "Scaleborn|Testing")
	void DragonHit(float Amount, float FromAngle = 0.f);

	/** Testing (console): play one of the dragon's action clips by id, e.g. "DragonAction Roar_Rage". */
	UFUNCTION(BlueprintCallable, Exec, Category = "Scaleborn|Testing")
	void DragonAction(FName ClipId);

	/** How close Scarlett must be to a dragon (cm, centre to centre) to take control of it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Scaleborn")
	float DragonRange = 2000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Scaleborn")
	FName DragonTag = TEXT("ScalebornDragon");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Scaleborn")
	float CameraBlendTime = 0.6f;

	/** Buoyancy given to the possessed character (>1 floats it to the top of the water volume). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Scaleborn")
	float SwimBuoyancy = 1.3f;

	UPROPERTY(EditAnywhere, Category = "Scaleborn|Input")
	TArray<TSoftObjectPtr<UInputMappingContext>> RiderContexts;

	UPROPERTY(EditDefaultsOnly, Category = "Scaleborn|Input")
	TObjectPtr<UInputAction> RiderMoveAction;

	UPROPERTY(EditAnywhere, Category = "Scaleborn|Input")
	TArray<TSoftObjectPtr<UInputMappingContext>> DragonContexts;

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void PlayerTick(float DeltaTime) override;
	virtual void FlushPressedKeys() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// Gives the development-only resident fixture read access; no public gameplay API.
	friend struct FScalebornResidentStateObserver;
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
	friend struct FScalebornResidentCampaignExitProbe;
#endif
	friend class UScalebornPauseMenu;
	friend class UScalebornFabWeaponWheel;
	void ClosePauseMenu();
	bool HasProgressSave() const;
	bool HasCampaignSave(int32 Campaign) const;
	bool OpenCampaign(int32 Campaign);
	FString CampaignSaveSlot(int32 Campaign) const;
	void DispatchContextKey(FKey Key, bool bPressed);
	void BindContextKeys();
	void LoadContextKeys();
	FKey GetContextKey(FKey DefaultKey) const;
	bool SetContextKey(FKey DefaultKey, FKey RequestedKey);
	void ResetContextKeys();
	TMap<FKey, FKey> ContextKeys;
	TSet<FKey> BoundContextKeys;

	UPROPERTY(Transient)
	TObjectPtr<UScalebornPauseMenu> PauseMenu;
	bool bShowHudBeforePause = true;

	UPROPERTY(VisibleAnywhere, Category = "Scaleborn")
	TObjectPtr<UScalebornFabGameplay> FabGameplay;

	void OnJumpPressed();
	void OnRiderAttack();
	void OnRiderKick();
	void OnRiderToggleBlades();
	void OnRiderToggleAxe();
	void OnRiderTogglePolearm();
	void OnRiderToggleBow();
	void OnRiderCycleWeaponModel();
	void OnRiderGuardPressed();
	void OnRiderGuardReleased();
	void OnRiderEvade();
	void OnRiderDive();
	void OnRiderAerialFlourish();
	void OnRiderFish();
	UScalebornRiderActionComponent* GetRiderActions() const;
	void InstallFabRiderSystems(APawn& Pawn);
	void ClearFabRiderInput();
	void CancelFabInteraction();
	void ToggleDynamicRope();
	void SetDynamicRopePull(bool bPressed);
	void TickGamepad(float DeltaTime);
	void ResetGamepadHolds();
	void RecenterGamepadCamera();
	void LoadGamepadSettings();
	void SaveGamepadSettings();
	void RebindGamepadButton(FKey Action, FKey Key);
	FKey GetBoundGamepadButton(FKey DefaultKey) const;
	bool UseWheelAction(uint8 Mode, FName Action);
	UScalebornFabWeaponWheel* EnsureGamepadWheel(APawn& Pawn);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputMappingContext>> ActiveGameplayContexts;

	TOptional<double> SwapPressed;
	TOptional<double> TechniquePressed;
	TOptional<double> RecallPressed;
	TOptional<double> CrouchPressed;
	TOptional<double> ReloadPressed;
	mutable TMap<FKey, uint64> PendingDragonControls;
	TSet<FKey> HeldThroughMenu;
	TMap<FKey, FKey> GamepadBindings;
	float GamepadDeadZone = .22f;
	float GamepadLookSensitivity = 1.f;
	bool bInvertGamepadLook = false;
	bool bPlayStationPrompts = false;
	bool bToggleGamepadAim = false;
	bool bToggleGamepadSprint = true;
	bool bGamepadAimToggled = false;
	bool bGamepadWheelWasOpen = false;
	bool bLockGamepadTurnHeld = false;
	bool bSaddleCombat = false;
	bool bDragonStalking = false;
	bool bGamepadSprinting = false;
	bool bGamepadCrouching = false;
	bool bGamepadHeavyHeld = false;
	bool bGamepadGuardHeld = false;
	bool bGamepadJumpHeld = false;
	bool bGamepadCrawlTriggered = false;
	FName PinnedTechnique = TEXT("Grapple");
	FName FavoriteAerobatic = TEXT("AileronRoll");
	mutable double NextFishingPromptProbe = 0.0;
	mutable bool bFishingPromptAvailable = false;

	UPROPERTY(Transient)
	TObjectPtr<UCometforgeDialogueWidget> ResidentDialogue;
	UPROPERTY(Transient)
	TObjectPtr<USolidCompassComponent> Compass;
	UPROPERTY(Transient)
	TObjectPtr<UCompassIndicatorComponent> WaypointIndicator;
	UPROPERTY(Transient)
	TObjectPtr<AVolumetricSuperStormActor> WeatherStorm;
	UPROPERTY(Transient)
	TObjectPtr<UVolumetricCloudComponent> WeatherCloud;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> ClearCloudMaterial;
	UPROPERTY(Transient)
	TObjectPtr<AActor> SpawnedWeatherCloud;

	UFUNCTION()
	void ClearStorm();
	UScalebornRiderAnimationComponent* GetRiderAnimation() const;
	void CloseRiderAnimationBrowser();
	TSharedPtr<SWidget> RiderAnimationBrowser;
	FName LastRiderCatalogAnimation;
	bool bShowCursorBeforeAnimationBrowser = false;
	/** The dragon's action component (attacks, idles, reactions), added the first time it's needed. */
	class UScalebornDragonActionComponent* EnsureDragonActions(APawn* Dragon) const;
	void FinishRideSwitch(APawn* NewPawn, ACharacter* DepartedDragon, bool bCompleted);
	APawn* FindDragonNear(const APawn* From) const;
	void ApplyContexts(const TArray<TSoftObjectPtr<UInputMappingContext>>& Contexts);
	void SwitchTo(APawn* NewPawn);

	enum class EAerialLaunch : uint8 { None, LowHover, Flight, KnockedOff };
	void BeginAerialDismount(ACharacter& RiderCharacter, ACharacter& Dragon, bool bKnockedOff,
		const FScalebornDismountMomentum* Momentum = nullptr);
	bool WillLandWithin(const ACharacter& RiderCharacter, float Seconds) const;
	bool TryAerialRoll();
	bool TryAerialFlip();
	void UpdateDragonCatch(ACharacter& RiderCharacter, float DeltaTime);

	TWeakObjectPtr<ACharacter> AerialDragon;
	EAerialLaunch AerialLaunch = EAerialLaunch::None;
	double AerialStart = 0.0;
	TOptional<FVector> DismountFallVelocity;
	double LandingRollUntil = -1.0;
	float PreviousAirControl = 0.f;
	float PreviousAirSpeed = 0.f;
	bool bRiderIgnoredDragon = false;
	bool bDragonIgnoredRider = false;
	bool bCatchRequested = false;
	bool bPreviousDragonAirPhysics = false;
	bool bLandingRollWindow = false;
	bool bBracedForLanding = false;

	/** The non-dragon pawn this controller returns to (Scarlett). */
	UPROPERTY(Transient)
	TObjectPtr<APawn> Rider;

	UPROPERTY(Transient)
	TObjectPtr<UScalebornOathProgress> OathProgress;

	void LoadOathProgress();
	void SaveOathProgress();
	void InitializeInventoryProgress();
	bool ApplyProgress(UScalebornOathProgress& Loaded);
	bool WriteProgress(const FString& Slot);

	UFUNCTION()
	void OnScalebornInventoryUpdated();

	UFUNCTION()
	void OnScalebornItemChanged(UItemInstance* Item);

	TWeakObjectPtr<UScalebornInventoryComponent> TrackedInventory;
	TWeakObjectPtr<UScalebornRiderActionComponent> TrackedEquipment;
	FTimerHandle ProgressSaveTimer;
	bool bRestoringProgress = false;
	bool bProgressSaveBlocked = false;
	bool bProgressDirty = false;
	int32 ActiveCampaign = 1;
	FTransform RiderSpawnTransform;
	bool bSwitchingRide = false;
	bool bKillCamEnabled = true;
};
