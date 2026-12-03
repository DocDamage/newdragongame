#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ScalebornFlightAnimComponent.generated.h"

class UAnimSequence;
class UCharacterMovementComponent;
class ACharacter;
class AController;
class UCapsuleComponent;
class UPrimitiveComponent;
class AScalebornFishGroup;
class AScalebornFishSchool;
class UAnimMontage;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;
class APhysicsVolume;
class UNiagaraComponent;
class USpringArmComponent;
class UCameraComponent;

/** Aerobatic figures the dragon can fly (see ScalebornFlightManeuvers.cpp). */
UENUM(BlueprintType)
enum class EScalebornTrick : uint8
{
	/** Inside loop: nose up, over the top inverted (slowest there), down the back and out level. */
	Loop,
	/** A quick full roll about the body's long axis, flying straight. */
	AileronRoll,
	/** A roll flown round a corkscrew path. */
	BarrelRoll,
	/** Half loop up, then a half roll upright: heading back the way it came, higher. */
	Immelmann,
	/** Half roll to inverted, then a half loop down: heading back, lower. Needs height. */
	SplitS,
	/** Pull to vertical, climb until nearly stopped, pivot over, dive back down and pull out heading back. */
	Hammerhead,
};

/**
 * Flight for the FAB dragon.
 *  - Wing beats: in Flying mode the pack's anim blueprint holds a near-static glide pose, so this plays
 *    leg-tucked copies of the pack's flapping clips (hover / fly / fast fly, picked by speed) in DefaultSlot.
 *  - Take-off: TryTakeOff() lifts off from the ground (the pack's take-off clip, then flight) or from the water
 *    (a nose-up flapping climb that spins twice about the body to shake the water off, legs tucked throughout).
 *  - Flight controls: hold Space to climb, Left Ctrl / C to dive. Flying down into the sea flares and splashes
 *    down into a swim; over land it flares and plays the pack's landing clip.
 *  - Turning: in flight the dragon turns at a weightier rate, banks into turns (the pack's bank clips on hard
 *    turns) and tips its nose with climbs and dives.
 *  - Aerobatics (TryTrick): loop, aileron roll, barrel roll, Immelmann, Split-S, hammerhead.
 *  - High dive: holding the dive key high up goes into a folded-wing stoop well past normal top speed; over land it
 *    pulls out on its own, into the sea it plunges under. Underwater it swims: dive key down, Space up.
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

	/** Fly an aerobatic figure. Keys while flying: B loop, 1 aileron roll, 2 barrel roll, 3 Immelmann, 4 Split-S,
	 *  5 hammerhead (gamepad: D-pad up loop, left aileron roll, right barrel roll). False if it can't right now. */
	UFUNCTION(BlueprintCallable, Category = "Flight")
	bool TryTrick(EScalebornTrick Trick);

	/** The loop (kept for anything already calling it). */
	UFUNCTION(BlueprintCallable, Category = "Flight")
	bool TryBackflip() { return TryTrick(EScalebornTrick::Loop); }

	UFUNCTION(BlueprintPure, Category = "Flight")
	bool IsDoingTrick() const { return Phase == EPhase::Trick; }

	UFUNCTION(BlueprintPure, Category = "Flight")
	bool IsBackflipping() const { return Phase == EPhase::Trick && ActiveTrick == EScalebornTrick::Loop; }

	UFUNCTION(BlueprintPure, Category = "Flight")
	EScalebornTrick GetActiveTrick() const { return ActiveTrick; }

	/** In a high-altitude stoop (hold the dive key high up). */
	UFUNCTION(BlueprintPure, Category = "Flight")
	bool IsDiving() const { return bDiving; }

	/** Swimming below the surface. */
	UFUNCTION(BlueprintPure, Category = "Flight")
	bool IsUnderwater() const { return bSubmerged; }

	/** Current bank angle in degrees: positive = banked right (right wing down). */
	UFUNCTION(BlueprintPure, Category = "Flight")
	float GetBankAngle() const { return BankAngle; }

	/** Which flapping clip is playing: -1 none, 0 hover, 1 fly, 2 fast, 3 take-off clip, 4 ground landing,
	 *  8 landing reach, 9 bank left, 10 bank right, 11 trick, 12 dive, 13 swim stroke, 14 underwater glide. */
	UFUNCTION(BlueprintPure, Category = "Flight")
	int32 GetActiveClip() const { return ActiveClip; }

	UFUNCTION(BlueprintPure, Category = "Dragon|Animation")
	FName GetActiveTraversalAnimation() const;

	bool IsTraversalAnimationPlaying() const;

	/** Current barrel-roll angle in degrees (0 when not rolling). */
	UFUNCTION(BlueprintPure, Category = "Flight")
	float GetRollAngle() const { return RollAngle; }

	// --- shared with UScalebornDragonActionComponent (it plays one-shot clips in the same slot)
	/** An action clip is taking the slot: forget the flapping clip (it is being replaced) and stop any fire breath. */
	void YieldSlotToAction();
	void CancelForDownedDragon();
	void CancelIncrementalShore(const TCHAR* Reason);
	/** Game-thread animation input from the committed vertical shore segment. */
	uint32 GetIncrementalShoreRiseProgress(float& OutProgress) const;
	/** Light or put out the mouth flame from outside the flight fire (fire on the ground, fireballs). */
	void SetBreathFlame(bool bOn);
	/** Held boost (faster, harder wing beats) and air-brake (rear up and shed speed) keys. */
	void SetFlightInputModifiers(bool bBoost, bool bBrake);

	/** Built by Scripts/make_dragon_action_clips.py. Hard turns replace the bank clips at speed. */
	UPROPERTY(EditAnywhere, Category = "Flight|Clips") TSoftObjectPtr<UAnimSequence> HardTurnLeftAnim;
	UPROPERTY(EditAnywhere, Category = "Flight|Clips") TSoftObjectPtr<UAnimSequence> HardTurnRightAnim;
	/** Hovering while drifting forward / back / left / right (leaning the way it drifts). */
	UPROPERTY(EditAnywhere, Category = "Flight|Clips") TSoftObjectPtr<UAnimSequence> HoverStrafeForwardAnim;
	UPROPERTY(EditAnywhere, Category = "Flight|Clips") TSoftObjectPtr<UAnimSequence> HoverStrafeBackAnim;
	UPROPERTY(EditAnywhere, Category = "Flight|Clips") TSoftObjectPtr<UAnimSequence> HoverStrafeLeftAnim;
	UPROPERTY(EditAnywhere, Category = "Flight|Clips") TSoftObjectPtr<UAnimSequence> HoverStrafeRightAnim;
	UPROPERTY(EditAnywhere, Category = "Flight|Clips") TSoftObjectPtr<UAnimSequence> BoostAnim;
	UPROPERTY(EditAnywhere, Category = "Flight|Clips") TSoftObjectPtr<UAnimSequence> AirBrakeAnim;
	/** Fire breath loop when flying fast (the hover fire clips when slow). */
	UPROPERTY(EditAnywhere, Category = "Flight|Fire") TSoftObjectPtr<UAnimSequence> FlyFireLoopAnim;
	UPROPERTY(EditAnywhere, Category = "Flight|Clips") TSoftObjectPtr<UAnimSequence> SwimStrokeAnim;
	UPROPERTY(EditAnywhere, Category = "Flight|Clips") TSoftObjectPtr<UAnimSequence> SwimGlideAnim;
	/** Paddling at the surface, wings folded, head up. */
	UPROPERTY(EditAnywhere, Category = "Flight|Clips") TSoftObjectPtr<UAnimSequence> SwimSurfaceAnim;
	/** Landings that come in fast (a short flare) or straight out of a stoop. */
	UPROPERTY(EditAnywhere, Category = "Flight|Ground Landing") TSoftObjectPtr<UAnimSequence> LandHardAnim;
	UPROPERTY(EditAnywhere, Category = "Flight|Ground Landing") TSoftObjectPtr<UAnimSequence> LandDiveAnim;
	/** A flare shorter than this (s) means it came in hard; a stoop ending this recently (s) makes a dive landing. */
	UPROPERTY(EditAnywhere, Category = "Flight|Ground Landing") float HardLandFlareTime = 0.45f;
	UPROPERTY(EditAnywhere, Category = "Flight|Ground Landing") float DiveLandWindow = 2.5f;
	UPROPERTY(EditAnywhere, Category = "Flight|Turning") float HardTurnBank = 32.f;
	UPROPERTY(EditAnywhere, Category = "Flight|Turning") float HardTurnMinSpeed = 1400.f;
	/** Drift speed (cm/s, relative to the facing) above which the hover leans into it. */
	UPROPERTY(EditAnywhere, Category = "Flight|Turning") float HoverStrafeSpeed = 140.f;
	UPROPERTY(EditAnywhere, Category = "Flight") float BoostSpeedScale = 1.5f;
	UPROPERTY(EditAnywhere, Category = "Flight") float BrakeSpeedScale = 0.3f;
	/** Taking off from a run at least this fast skips the crouch and keeps the run's speed. */
	UPROPERTY(EditAnywhere, Category = "Flight|Land") float RunTakeOffSpeed = 300.f;
	UPROPERTY(EditAnywhere, Category = "Flight|Land") float RunTakeOffStart = 0.45f;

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
	UPROPERTY(EditAnywhere, Category = "Flight|Clips") TSoftObjectPtr<UAnimSequence> BankLeftAnim;
	UPROPERTY(EditAnywhere, Category = "Flight|Clips") TSoftObjectPtr<UAnimSequence> BankRightAnim;

	// --- turning, banking and the backflip
	/** How fast the dragon swings round in flight (degrees/s); on the ground it keeps the pack's quicker turn. */
	UPROPERTY(EditAnywhere, Category = "Flight|Turning") float FlightTurnRate = 100.f;
	/** Bank angle per degree/s of turn at flying speed, and the most it banks. */
	UPROPERTY(EditAnywhere, Category = "Flight|Turning") float BankPerTurnRate = 0.45f;
	UPROPERTY(EditAnywhere, Category = "Flight|Turning") float MaxBank = 55.f;
	/** Past this bank the pack's banking wing beats play. */
	UPROPERTY(EditAnywhere, Category = "Flight|Turning") float BankClipAngle = 18.f;
	/** Most the nose tips down in a dive or up in a climb. */
	UPROPERTY(EditAnywhere, Category = "Flight|Turning") float MaxFlightPitch = 30.f;

	// --- aerobatics
	/** Radius of the loop and of the half loops in the Immelmann and Split-S (about the dragon's length). */
	UPROPERTY(EditAnywhere, Category = "Flight|Tricks") float LoopRadius = 1300.f;
	/** Tricks are flown at least this fast (a hover gets a burst of speed). */
	UPROPERTY(EditAnywhere, Category = "Flight|Tricks") float TrickMinSpeed = 1800.f;
	/** Wings folded in, the aileron roll spins quickly. */
	UPROPERTY(EditAnywhere, Category = "Flight|Tricks") float AileronRollTime = 0.9f;
	UPROPERTY(EditAnywhere, Category = "Flight|Tricks") float BarrelRollTime = 2.4f;
	UPROPERTY(EditAnywhere, Category = "Flight|Tricks") float HammerheadTime = 4.2f;
	/** Clearance below needed before a trick that loses height (Split-S, hammerhead). */
	UPROPERTY(EditAnywhere, Category = "Flight|Tricks") float TrickMinHeight = 3200.f;
	UPROPERTY(EditAnywhere, Category = "Flight|Clips") TSoftObjectPtr<UAnimSequence> DiveAnim;
	UPROPERTY(EditAnywhere, Category = "Flight|Clips") TSoftObjectPtr<UAnimSequence> GlideAnim;
	/** Wings folded tight against the body, legs tucked: for rolls and the water take-off spin. */
	UPROPERTY(EditAnywhere, Category = "Flight|Clips") TSoftObjectPtr<UAnimSequence> RollAnim;

	// --- high dive (hold the dive key high up)
	/** Height above ground or water needed to go into a stoop. */
	UPROPERTY(EditAnywhere, Category = "Flight|Dive") float DiveMinHeight = 2500.f;
	/** Angle below the horizon the stoop heads for, its top speed and how hard it accelerates. */
	UPROPERTY(EditAnywhere, Category = "Flight|Dive") float DiveAngle = 68.f;
	UPROPERTY(EditAnywhere, Category = "Flight|Dive") float DiveMaxSpeed = 6000.f;
	UPROPERTY(EditAnywhere, Category = "Flight|Dive") float DiveAcceleration = 2400.f;
	/** Over land the dragon pulls out on its own this many seconds of fall above the ground (never lower). */
	UPROPERTY(EditAnywhere, Category = "Flight|Dive") float PullOutLeadTime = 0.9f;
	UPROPERTY(EditAnywhere, Category = "Flight|Dive") float PullOutMinHeight = 1200.f;

	// --- plunging in and swimming underwater
	/** Hitting the sea faster than this (downwards) goes under instead of settling on the surface. */
	UPROPERTY(EditAnywhere, Category = "Flight|Underwater") float PlungeMinSpeed = 1100.f;
	UPROPERTY(EditAnywhere, Category = "Flight|Underwater") int32 PlungeSplashDrops = 2600;
	/** Swim speed underwater (the surface swim keeps the pack's slower paddle). */
	UPROPERTY(EditAnywhere, Category = "Flight|Underwater") float UnderwaterSwimSpeed = 1000.f;
	/** How fast the water slows a plunge down to swimming speed. */
	UPROPERTY(EditAnywhere, Category = "Flight|Underwater") float UnderwaterDrag = 1.6f;
	/** Below this depth (under the float line) Space swims up instead of taking off. */
	UPROPERTY(EditAnywhere, Category = "Flight|Underwater") float SurfaceTakeOffDepth = 120.f;
	// --- flight camera (ScalebornFlightCamera.cpp): drives the dragon's own camera boom and camera
	/** Extra boom length at full speed (fraction of the normal length) and in a stoop. */
	UPROPERTY(EditAnywhere, Category = "Flight|Camera") float CameraPullBackAtSpeed = 0.55f;
	UPROPERTY(EditAnywhere, Category = "Flight|Camera") float CameraPullBackInDive = 0.9f;
	/** Extra field of view (degrees) at full flying speed and in a stoop. */
	UPROPERTY(EditAnywhere, Category = "Flight|Camera") float CameraFovAtSpeed = 12.f;
	UPROPERTY(EditAnywhere, Category = "Flight|Camera") float CameraFovInDive = 24.f;
	/** How much of the dragon's bank the camera leans with. */
	UPROPERTY(EditAnywhere, Category = "Flight|Camera") float CameraLean = 0.35f;
	/** Shake (cm) at the stoop's top speed. */
	UPROPERTY(EditAnywhere, Category = "Flight|Camera") float CameraDiveShake = 14.f;
	/** Colour grading while the camera is under the sea. */
	UPROPERTY(EditAnywhere, Category = "Flight|Camera") FLinearColor UnderwaterTint = FLinearColor(0.45f, 0.75f, 1.f);

	// --- talons (ScalebornFlightTalons.cpp): T / gamepad left stick press grabs and drops
	/** Grab, or drop what is held. Works while flying. Returns true if something was grabbed or dropped. */
	UFUNCTION(BlueprintCallable, Category = "Flight|Talons")
	bool ToggleTalons();

	UFUNCTION(BlueprintPure, Category = "Flight|Talons")
	AActor* GetHeldActor() const { return HeldActor.Get(); }

	/** How far below and around the feet the talons can reach (cm), and the biggest thing they can lift (radius). */
	UPROPERTY(EditAnywhere, Category = "Flight|Talons") float GrabReach = 450.f;
	UPROPERTY(EditAnywhere, Category = "Flight|Talons") float GrabMaxRadius = 350.f;
	UPROPERTY(EditAnywhere, Category = "Flight|Clips") TSoftObjectPtr<UAnimSequence> CarryHoverAnim;
	UPROPERTY(EditAnywhere, Category = "Flight|Clips") TSoftObjectPtr<UAnimSequence> CarryFlyAnim;

	// --- effects (ScalebornFlightEffects.cpp)
	/** Soft coloured puffs: wingtip trails, dust, bubbles. PerInstanceCustomData [0] opacity, [1..3] colour. */
	UPROPERTY(EditAnywhere, Category = "Flight|Effects") TSoftObjectPtr<UMaterialInterface> PuffMaterial;
	/** Wingtip vapour trails above this speed (or in a hard bank / stoop). */
	UPROPERTY(EditAnywhere, Category = "Flight|Effects") float TrailSpeed = 2300.f;
	/** Skimming lower than this over the sea kicks up a spray wake. */
	UPROPERTY(EditAnywhere, Category = "Flight|Effects") float SkimHeight = 450.f;
	/** Wing downwash raises dust or spray below this height while hovering, flaring or taking off. */
	UPROPERTY(EditAnywhere, Category = "Flight|Effects") float DownwashHeight = 900.f;
	UPROPERTY(EditAnywhere, Category = "Flight|Effects") FLinearColor DustColor = FLinearColor(0.62f, 0.52f, 0.38f);
	UPROPERTY(EditAnywhere, Category = "Flight|Effects") int32 MaxPuffs = 3000;

	/** Water shallower than this is treated as ground: the dragon lands and stands in it rather than floating. */
	UPROPERTY(EditAnywhere, Category = "Flight|Underwater") float ShallowWaterDepth = 150.f;
	/** Swimming at the surface into water this shallow (capsule base to seabed), it stands up and wades. */
	UPROPERTY(EditAnywhere, Category = "Flight|Underwater") float WadeDepth = 80.f;
	/** Ground landing: start lowering the body so the feet meet the ground this far above it. */
	UPROPERTY(EditAnywhere, Category = "Flight|Ground Landing") float GroundDropRange = 500.f;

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
	virtual void OnUnregister() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	enum class EPhase : uint8 { None, RiderCheck, CliffWindup, CliffGlide, LandWindup, LandClimb, WaterClimb, WaterLand, GroundLand, Trick };

	float PrevYaw = 0.f;
	float BankAngle = 0.f;
	float GroundTurnRate = 300.f;
	bool bSavedOrientToMovement = true;

	// --- tricks, dive and underwater (ScalebornFlightManeuvers.cpp)
	void TickTrick(float DeltaTime);
	void EvalTrick(float U, FVector& OutFwd, FVector& OutUp, float& OutSpeedScale) const;
	float TrickDuration(EScalebornTrick Trick) const;
	void SetBodyFrame(const FVector& Fwd, const FVector& Up);
	bool HandleTrickKeys();
	bool HeightAboveSurface(float& OutHeight, bool& bOutOverWater) const;
	void TickDive(float DeltaTime);
	void EndDive();
	void StartPlunge(float WaterZ);
	void TickSwim(float DeltaTime);
	void TickAttitude(float DeltaTime, float TargetPitch, bool bBank, float MaxPitch);
	bool IsKeyHeld(const TArray<FKey>& Keys) const;
	bool IsDiveInputHeld() const;
	EScalebornTrick ActiveTrick = EScalebornTrick::Loop;
	float TrickTime = 1.f;
	float TrickSpeed = 0.f;
	FVector TrickF = FVector::ForwardVector;
	FVector TrickR = FVector::RightVector;
	bool bDiving = false;
	bool bPullingOut = false;
	float PullOutTime = 0.f;
	float FlyMaxSpeedBase = -1.f;
	bool bSubmerged = false;
	float SwimSpeedBase = -1.f;
	float BuoyancyBase = -1.f;
	/** Ground landing: how far the visible body is lowered below the capsule so the feet meet the ground. */
	float MeshDrop = 0.f;
	float LandDropStart = 0.f;

	// --- camera
	void TickCamera(float DeltaTime);
	UPROPERTY(Transient) TObjectPtr<USpringArmComponent> Boom;
	UPROPERTY(Transient) TObjectPtr<UCameraComponent> Cam;
	bool bCameraReady = false;
	float BaseArmLength = 0.f;
	float BaseFov = 90.f;
	bool bBaseLag = false;
	float BaseLagSpeed = 10.f;
	FVector BaseSocketOffset = FVector::ZeroVector;
	float CamPull = 0.f;
	float CamFov = 0.f;
	float CamLeanNow = 0.f;
	float CamShakeTime = 0.f;
	float CamUnderwater = 0.f;

	// --- talons
	void TickTalons(float DeltaTime);
	bool GrabNearest();
	void DropHeld(bool bThrow);
	TWeakObjectPtr<AActor> HeldActor;
	bool bHeldWasSimulating = false;
	FVector HeldOffset = FVector::ZeroVector;

	// --- effects
	struct FPuff
	{
		FVector Pos;
		FVector Vel;
		float Age = 0.f;
		float Life = 1.f;
		float Size = 0.2f;
		float Grow = 0.f;
		float Alpha = 0.5f;
		float Drag = 0.f;
		float Rise = 0.f;
		FLinearColor Color = FLinearColor::White;
		bool bBubble = false;
	};
	void TickEffects(float DeltaTime);
	void AddPuff(const FVector& Pos, const FVector& Vel, float Life, float Size, float Grow, float Alpha, const FLinearColor& Color,
		float Drag, float Rise, bool bBubble = false);
	void EmitDust(const FVector& Centre, float Radius, int32 Count, float Strength);
	void EmitBubbles(const FVector& Centre, float Radius, int32 Count);
	void TickPuffs(float DeltaTime);
	TArray<FPuff> Puffs;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> PuffISM;
	TArray<FName> WingTips;
	TArray<FVector> WingTipPrev;
	FVector BaseCamLocation = FVector::ZeroVector;
	FRotator BaseCamRotation = FRotator::ZeroRotator;
	float TrailCarry = 0.f;
	float WakeCarry = 0.f;
	float DustCarry = 0.f;
	float BubbleCarry = 0.f;
	bool bTakeOffDust = false;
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

	enum class ETraversalAnimation : int32
	{
		Resurface = 27, SwimToWade, WadeToSwim, SwimBrake, SwimPivotLeft, SwimPivotRight,
		CatchFishLeft, CatchFishRight, CliffLaunch, CheckRider, Count
	};
	static const TCHAR* TraversalAnimationName(ETraversalAnimation Animation);
	bool PlayTraversalAnimation(ETraversalAnimation Animation, float StartAt = 0.f, bool bPreviewInPlace = false);
	// True while the incremental transition exclusively owns movement.
	bool TickShoreTransition(UCharacterMovementComponent& Move, float DeltaTime);
	bool BeginIncrementalShore(ACharacter& Dragon, UCharacterMovementComponent& Move, float WaterZ);
	enum class EShoreAdvance : uint8 { Active, Complete, Aborted };
	EShoreAdvance AdvanceIncrementalShore(ACharacter& Dragon, UCharacterMovementComponent& Move, float DeltaTime);
	struct FIncrementalShore
	{
		uint32 Generation = 0;
		TWeakObjectPtr<UCharacterMovementComponent> Movement;
		TWeakObjectPtr<UCapsuleComponent> Capsule;
		TWeakObjectPtr<UPrimitiveComponent> Bank;
		TWeakObjectPtr<APhysicsVolume> SourceWater;
		TWeakObjectPtr<AController> Controller;
		TWeakObjectPtr<ACharacter> Rider;
		TWeakObjectPtr<UAnimMontage> WadeLeadMontage;
		FTransform BankTransform;
		uint64 LastStepFrame = 0;
		FVector Raised = FVector::ZeroVector;
		FVector Target = FVector::ZeroVector;
		FVector LastCenter = FVector::ZeroVector;
		FVector EntryVelocity = FVector::ZeroVector;
		double StartZ = 0.0;
		double CapsuleRadius = 0.0;
		double CapsuleHalfHeight = 0.0;
		bool bRaised = false;
		bool bCommittingWalk = false;
		bool bWadeLeadAttempted = false;
	};
	void UpdateIncrementalWadeLead(ACharacter& Dragon, bool bFinal);
	void StopIncrementalWadeLead(uint32 Generation, UAnimMontage* Montage, const TCHAR* Reason);
	FIncrementalShore IncrementalShore;
	uint32 LastShoreGeneration = 0;
	double ShoreRetryAt = 0.0;
	bool CanUseWadingFloor(const UCharacterMovementComponent& Move, double BaseZ, double SeabedZ) const;
	void TickUnderwaterActions(ACharacter& Dragon, UCharacterMovementComponent& Move, float DeltaTime);
	bool BeginFishCatch(ACharacter& Dragon);
	void TickFishCatch(ACharacter& Dragon, UCharacterMovementComponent& Move, float DeltaTime);
	void BeginGroundTakeOff(UCharacterMovementComponent& Move, bool bCliff);
	bool CanLaunchFromCliff(const ACharacter& Dragon) const;
	bool BeginRiderCheck(ACharacter& Dragon);

	bool bPreviouslySwimming = false;
	bool bWading = false;
	double LastWalkAt = -1.0;
	bool bSwimBrakeHeld = false;
	bool bSwimPivotUsed = false;
	bool bCliffTakeOff = false;
	bool bFishStrikePending = false;
	TWeakObjectPtr<AScalebornFishGroup> HuntGroup;
	TWeakObjectPtr<AScalebornFishSchool> HuntSchool;
	int32 HuntFishIndex = INDEX_NONE;

	void TickFlapping();
	void PlayClip(int32 Clip, const TSoftObjectPtr<UAnimSequence>& Seq, int32 Loops, float StartAt = 0.f, float Rate = 1.f, float BlendOverride = -1.f);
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

	bool ActionOwnsSlot() const;
	void TickSpeedModifiers(float DeltaTime);
	bool bBoostHeld = false;
	bool bBrakeHeld = false;
	bool bSpeedModded = false;
	float FlareTime = 0.f;
	float SinceDive = 100.f;
	bool bRunTakeOff = false;
	float RunTakeOffCarry = 0.f;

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
	float PrevRoll = 0.f;
};
