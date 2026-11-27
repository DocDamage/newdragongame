#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ScalebornFlightAnimComponent.generated.h"

class UAnimSequence;
class UAnimMontage;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;
class APhysicsVolume;
class UNiagaraComponent;

/**
 * Flight for the FAB dragon.
 *  - Wing beats: in Flying mode the pack's anim blueprint holds a near-static glide pose, so this plays
 *    leg-tucked copies of the pack's flapping clips (hover / fly / fast fly, picked by speed) in DefaultSlot.
 *  - Take-off: TryTakeOff() lifts off from the ground (the pack's take-off clip, then flight) or from the water
 *    (a nose-up flapping climb that spins twice about the body to shake the water off, legs tucked throughout).
 *  - Flight controls: hold Space to climb, Left Ctrl / C to dive. Flying down into the sea flares and splashes
 *    down into a swim; over land it flares and plays the pack's landing clip.
 *  - Fire breath: hold G (gamepad right face button) while flying. Plays the pack's hover fire clips (legs
 *    tucked) and drives the pack's FireBreath effect from the mouth. The flame damages what it touches and sets it
 *    alight (UScalebornBurningComponent): small things burn whole, big surfaces burn where the flame struck.
 *  - Water spray: a burst of droplets and mist where the dragon breaks the surface, then droplets flung off its
 *    wings, body and tail by the roll, and a few drips after. Simulated here and drawn as instanced spheres.
 * Clips under /Game/Scaleborn/Dragon are built by Scripts/make_tucked_flight_clips.py.
 */
UCLASS(ClassGroup = (Scaleborn), meta = (BlueprintSpawnableComponent))
class SCALEBORN_API UScalebornFlightAnimComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UScalebornFlightAnimComponent();

	/** Start a take-off if the dragon is on the ground or in the water. Returns false otherwise. */
	UFUNCTION(BlueprintCallable, Category = "Flight")
	bool TryTakeOff();

	UFUNCTION(BlueprintPure, Category = "Flight")
	bool IsTakingOff() const { return Phase != EPhase::None; }

	/** Which flapping clip is playing: -1 none, 0 hover, 1 fly, 2 fast, 3 take-off clip, 4 ground landing. */
	UFUNCTION(BlueprintPure, Category = "Flight")
	int32 GetActiveClip() const { return ActiveClip; }

	/** Current barrel-roll angle in degrees (0 when not rolling). */
	UFUNCTION(BlueprintPure, Category = "Flight")
	float GetRollAngle() const { return RollAngle; }

	// --- clips
	UPROPERTY(EditAnywhere, Category = "Flight|Clips") TSoftObjectPtr<UAnimSequence> HoverAnim;
	UPROPERTY(EditAnywhere, Category = "Flight|Clips") TSoftObjectPtr<UAnimSequence> FlyAnim;
	UPROPERTY(EditAnywhere, Category = "Flight|Clips") TSoftObjectPtr<UAnimSequence> FastFlyAnim;
	/** Strong wing beats used while climbing out of the water. */
	UPROPERTY(EditAnywhere, Category = "Flight|Clips") TSoftObjectPtr<UAnimSequence> WaterTakeOffAnim;
	/** The pack's ground take-off (push off with the legs, first wing beat). */
	UPROPERTY(EditAnywhere, Category = "Flight|Clips") TSoftObjectPtr<UAnimSequence> LandTakeOffAnim;
	/** The pack's ground landing: starts hovering GroundLandLift up, drops onto the feet about 1 s in. */
	UPROPERTY(EditAnywhere, Category = "Flight|Clips") TSoftObjectPtr<UAnimSequence> GroundLandAnim;
	/** Braking wing beats with all four legs reaching down for the ground (built by make_tucked_flight_clips.py). */
	UPROPERTY(EditAnywhere, Category = "Flight|Clips") TSoftObjectPtr<UAnimSequence> LandReachAnim;

	// --- landing on the ground like a bird
	/** Height above the ground where the flare starts: rear up, brake, legs reach down. */
	UPROPERTY(EditAnywhere, Category = "Flight|Ground Landing") float GroundFlareHeight = 900.f;
	/** How far the body rears up, nose to the sky, in the flare (degrees). */
	UPROPERTY(EditAnywhere, Category = "Flight|Ground Landing") float GroundFlarePitch = 40.f;
	/** Sink rate the braking wing beats bring it down to by touchdown. */
	UPROPERTY(EditAnywhere, Category = "Flight|Ground Landing") float GroundTouchSinkSpeed = 220.f;
	/** Time in GroundLandAnim where its feet meet the ground; the landing plays from there (knees absorb). */
	UPROPERTY(EditAnywhere, Category = "Flight|Ground Landing") float GroundTouchClipTime = 0.97f;

	// --- fire breath in flight (hold G / gamepad right face button)
	UPROPERTY(EditAnywhere, Category = "Flight|Fire") TSoftObjectPtr<UAnimSequence> FireStartAnim;
	UPROPERTY(EditAnywhere, Category = "Flight|Fire") TSoftObjectPtr<UAnimSequence> FireLoopAnim;
	UPROPERTY(EditAnywhere, Category = "Flight|Fire") TSoftObjectPtr<UAnimSequence> FireEndAnim;
	/** Seconds into the start clip when the jaws open and the flame lights. */
	UPROPERTY(EditAnywhere, Category = "Flight|Fire") float FireIgniteTime = 0.45f;
	/** Flame origin: this far past the tongue tip, along the tongue (where the open mouth points). */
	UPROPERTY(EditAnywhere, Category = "Flight|Fire") float MouthForward = 30.f;
	/** Flying speed (cm/s) the dragon slows to while breathing fire, so it doesn't overtake its own flame. */
	UPROPERTY(EditAnywhere, Category = "Flight|Fire") float FireMaxSpeed = 1200.f;
	UPROPERTY(EditAnywhere, Category = "Flight|Fire") float MouthDown = 0.f;
	/** The pack's flame is sized for a close-up; scaled up so it reads as a jet of fire. */
	UPROPERTY(EditAnywhere, Category = "Flight|Fire") float FireScale = 2.f;
	/** Turns the pack's flame effect so it shoots along the head's line. */
	UPROPERTY(EditAnywhere, Category = "Flight|Fire") FRotator FireRotationOffset = FRotator::ZeroRotator;

	/** The flame jet: glowing blobs streamed from the mouth (the pack's effect alone is faint at flying range). */
	UPROPERTY(EditAnywhere, Category = "Flight|Fire") TSoftObjectPtr<UMaterialInterface> FireJetMaterial;
	/** Flame blobs per second. */
	UPROPERTY(EditAnywhere, Category = "Flight|Fire") float FireJetRate = 360.f;
	/** Speed the flame leaves the mouth at (on top of the dragon's own speed). */
	UPROPERTY(EditAnywhere, Category = "Flight|Fire") float FireJetSpeed = 2600.f;
	/** How long a blob burns; with the speed and air drag this sets the flame's reach (about 11 m). */
	UPROPERTY(EditAnywhere, Category = "Flight|Fire") float FireJetLife = 0.7f;
	/** Half-angle of the flame cone, in degrees. */
	UPROPERTY(EditAnywhere, Category = "Flight|Fire") float FireJetSpread = 7.f;

	// --- what the fire does
	/** Damage per second to anything in the flame (UScalebornFireDamage, through Unreal's damage events). */
	UPROPERTY(EditAnywhere, Category = "Flight|Fire Damage") float FireDamagePerSecond = 25.f;
	/** Seconds something keeps burning after the flame last touched it (burning deals its own damage). */
	UPROPERTY(EditAnywhere, Category = "Flight|Fire Damage") float BurnTime = 6.f;
	/** How far the flame reaches and how wide it hits. */
	UPROPERTY(EditAnywhere, Category = "Flight|Fire Damage") float FireReach = 1100.f;
	UPROPERTY(EditAnywhere, Category = "Flight|Fire Damage") float FireHitRadius = 90.f;
	/** Things bigger than this (radius, cm) catch fire where the flame hits instead of burning whole. */
	UPROPERTY(EditAnywhere, Category = "Flight|Fire Damage") float MaxIgniteRadius = 500.f;
	UPROPERTY(EditAnywhere, Category = "Flight|Fire Damage") float FireHitInterval = 0.1f;

	UFUNCTION(BlueprintPure, Category = "Flight|Fire")
	bool IsBreathingFire() const { return FireState != EFire::Off; }

	/** Number of flame blobs alive (for tests). */
	UFUNCTION(BlueprintPure, Category = "Flight|Fire")
	int32 GetFlameCount() const { return Flames.Num(); }

	UFUNCTION(BlueprintPure, Category = "Flight|Fire")
	bool IsFlameOn() const;

	// --- landing on the ground (fly down over land)
	/** Height of the feet above the ground at the start of GroundLandAnim (measured from the clip). */
	UPROPERTY(EditAnywhere, Category = "Flight|Ground Landing") float GroundLandLift = 190.f;
	UPROPERTY(EditAnywhere, Category = "Flight|Ground Landing") float GroundTraceLength = 5000.f;

	UPROPERTY(EditAnywhere, Category = "Flight") float FlySpeed = 500.f;
	UPROPERTY(EditAnywhere, Category = "Flight") float FastSpeed = 1900.f;
	UPROPERTY(EditAnywhere, Category = "Flight") FName SlotName = TEXT("DefaultSlot");
	UPROPERTY(EditAnywhere, Category = "Flight") float BlendTime = 0.3f;

	// --- ground take-off
	/** Seconds into the take-off clip when the legs leave the ground. */
	/** Seconds into the take-off clip when the climb takes over: the top of its leap (crouch 0-0.5 s, push and
	 *  feet off the ground at 0.63 s, body 2 m up by 1.1 s). Until then the dragon stays on the ground. */
	UPROPERTY(EditAnywhere, Category = "Flight|Land") float LandLiftDelay = 1.05f;
	/** Upward speed the leap still has at the hand-over (matches the clip's rise there). */
	UPROPERTY(EditAnywhere, Category = "Flight|Land") float LandLeapSpeed = 350.f;
	/** Extra climb from the wing beats, peaking mid-climb. */
	UPROPERTY(EditAnywhere, Category = "Flight|Land") float LandClimbSpeed = 700.f;
	UPROPERTY(EditAnywhere, Category = "Flight|Land") float LandClimbTime = 1.0f;
	/** A launch goes up and forward. */
	UPROPERTY(EditAnywhere, Category = "Flight|Land") float LandForwardSpeed = 350.f;

	// --- water take-off
	UPROPERTY(EditAnywhere, Category = "Flight|Water") float WaterClimbSpeed = 1050.f;
	/** Length of the climb out of the water; the barrel roll spans it. */
	UPROPERTY(EditAnywhere, Category = "Flight|Water") float WaterClimbTime = 1.5f;
	/** Total spin on the way out of the water (two full turns). */
	UPROPERTY(EditAnywhere, Category = "Flight|Water") float RollDegrees = 720.f;
	/** How far the nose points up to the sky during the climb (90 = straight up). */
	UPROPERTY(EditAnywhere, Category = "Flight|Water") float PitchUpDegrees = 75.f;

	// --- landing in the water (fly down into the sea: Left Ctrl / C / right shoulder descends)
	/** Height above the water where the dragon starts rearing back to land. */
	UPROPERTY(EditAnywhere, Category = "Flight|Water Landing") float FlareHeight = 700.f;
	UPROPERTY(EditAnywhere, Category = "Flight|Water Landing") float FlarePitch = 28.f;
	/** Downward speed it hits the water with (it ducks under, then floats up). */
	UPROPERTY(EditAnywhere, Category = "Flight|Water Landing") float LandSinkSpeed = -350.f;
	UPROPERTY(EditAnywhere, Category = "Flight|Water Landing") float WaterLandTime = 0.6f;
	/** While swimming, the body's centre is held this far below the water surface (back and wings stay above it). */
	UPROPERTY(EditAnywhere, Category = "Flight|Water Landing") float FloatDepth = 45.f;
	/** Seconds the water keeps damping the body's bob after a splash-down. */
	UPROPERTY(EditAnywhere, Category = "Flight|Water Landing") float WaterSettleTime = 2.f;
	UPROPERTY(EditAnywhere, Category = "Flight|Water Landing") int32 LandSplashDrops = 1500;
	UPROPERTY(EditAnywhere, Category = "Flight|Water Landing") float LandSplashTime = 0.3f;

	/** Current nose-up angle of the body in degrees. */
	UFUNCTION(BlueprintPure, Category = "Flight")
	float GetPitchAngle() const { return PitchAngle; }

	// --- water spray
	UPROPERTY(EditAnywhere, Category = "Flight|Spray") TSoftObjectPtr<UStaticMesh> SprayMesh;
	/** Translucent water; PerInstanceCustomData[0] is each droplet's opacity. */
	UPROPERTY(EditAnywhere, Category = "Flight|Spray") TSoftObjectPtr<UMaterialInterface> SprayMaterial;
	/** Droplets thrown up where the dragon breaks the surface, spread over BreachTime. */
	UPROPERTY(EditAnywhere, Category = "Flight|Spray") int32 BreachDrops = 1100;
	UPROPERTY(EditAnywhere, Category = "Flight|Spray") float BreachTime = 0.5f;
	/** Droplets per second flung off the body at full roll speed. */
	UPROPERTY(EditAnywhere, Category = "Flight|Spray") float ShakeOffRate = 2000.f;
	/** Seconds of dripping after the roll ends. */
	UPROPERTY(EditAnywhere, Category = "Flight|Spray") float DripTime = 1.2f;
	UPROPERTY(EditAnywhere, Category = "Flight|Spray") float DropSizeMin = 0.04f;
	UPROPERTY(EditAnywhere, Category = "Flight|Spray") float DropSizeMax = 0.13f;
	/** The visible sea sits this far below the top of the swim volume. */
	UPROPERTY(EditAnywhere, Category = "Flight|Spray") float SurfaceBelowVolumeTop = 22.f;
	UPROPERTY(EditAnywhere, Category = "Flight|Spray") int32 MaxDrops = 4000;

	/** Number of spray particles alive (for tests). */
	UFUNCTION(BlueprintPure, Category = "Flight|Spray")
	int32 GetSprayCount() const { return Drops.Num(); }

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	enum class EPhase : uint8 { None, LandWindup, LandClimb, WaterClimb, WaterLand, GroundLand };
	enum class EFire : uint8 { Off, Starting, Looping, Ending };

	bool TickFire(float DeltaTime);
	void BeginFireEnd();
	void StopFire();
	void SetFlame(bool bOn);
	void UpdateFlame(float DeltaTime);
	void TickFlames(float DeltaTime);
	void TickFireHits(float DeltaTime);
	FVector MouthPos = FVector::ZeroVector;
	FVector MouthDir = FVector::ForwardVector;
	float FireHitClock = 0.f;
	struct FFlame
	{
		FVector Pos;
		FVector Vel;
		float Age = 0.f;
		float Life = 0.7f;
	};
	TArray<FFlame> Flames;
	float FlameCarry = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> FireJet;
	EFire FireState = EFire::Off;
	bool bFlameOn = false;
	float SavedMaxFlySpeed = -1.f;
	float FireReleaseTime = 0.f;
	static constexpr float FireReleaseGrace = 0.1f;
	float FireTime = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> FireFX;

	bool GroundBelow(const FVector& Location, float& OutGroundZ) const;
	void StartGroundLanding(float GroundZ);

	void TickVerticalInput();
	void TickFloat(float DeltaTime);
	bool TickFlightOverWater(float DeltaTime);
	bool WaterSurfaceBelow(const FVector& Location, float& OutSurfaceZ) const;
	void StartWaterLanding(float WaterZ);

	void TickFlapping();
	void PlayClip(int32 Clip, const TSoftObjectPtr<UAnimSequence>& Seq, int32 Loops, float StartAt = 0.f);
	bool bGroundFlare = false;
	void StopClip();
	void ApplyRoll(float Degrees, float PitchDegrees);
	void FinishTakeOff();

	struct FDrop
	{
		FVector Pos;
		FVector Vel;
		float Age = 0.f;
		float Life = 1.f;
		float Size = 0.1f;
		bool bMist = false;
	};
	void EmitBreach(float DeltaTime);
	void EmitShakeOff(float DeltaTime, float RollRate, float Strength);
	void AddDrop(const FVector& Pos, const FVector& Vel, bool bMist);
	void TickSpray(float DeltaTime);

	EPhase Phase = EPhase::None;
	float PhaseTime = 0.f;
	float RollAngle = 0.f;
	float PitchAngle = 0.f;
	int32 ActiveClip = -1;
	FTransform MeshBaseRelative;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> ActiveMontage;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Spray;

	TArray<FDrop> Drops;
	TArray<FName> FlingBones;
	float SurfaceZ = 0.f;
	float BreachLeft = 0.f;
	float DripLeft = 0.f;
	float EmitCarry = 0.f;
	float BreachCarry = 0.f;
	float BreachRate = 0.f;
	bool bLandingSplash = false;
	float LandPitchStart = 0.f;
	TArray<TWeakObjectPtr<APhysicsVolume>> WaterVolumes;
	float PrevRoll = 0.f;
};
