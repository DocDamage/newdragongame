"""Import the selected Paragon Manny FBXs and bake the gameplay library."""

import os
import runpy
import sys
from pathlib import Path
from zipfile import ZipFile

import unreal


combat = runpy.run_path(str(Path(__file__).with_name("build_motifect_combat.py")))
library = combat["library_tools"]
source_folder = f"{library['OUTPUT']}/Fab/ParagonSource"
output_folder = f"{library['OUTPUT']}/Fab/Paragon"
paragon_library = f"{library['OUTPUT']}/Fab/DA_ScarlettParagonAnimations"
prefix = "Fab/Paragon/"

# Archive member, inclusive 30 FPS frames, and whether to use ground root motion.
CLIPS = (
    ("CountessQuick", "CountessManny/Attack/Primary_Attack_A_Fast_V1.FBX", 0, 18, True),
    ("CountessBackhand", "CountessManny/Attack/Primary_Attack_B_Normal.FBX", 0, 23, True),
    ("CrowdSpin", "CountessManny/Ability/Ability_RMB.FBX", 0, None, False),
    ("SwordSweepHeavy", "KwangManny/Ability/Ability_R.FBX", 0, None, False),
    ("DashSlash", "KallariManny/Attack/Attack_Melee_C_Dash.FBX", 0, None, False),
    ("CountessAir", "CountessManny/Attack/Attack_Melee_Air.FBX", 0, 20, False),
    ("CrunchCross", "CrunchManny/Ability/Ability_DashingCross.FBX", 2, 21, True),
    ("CrunchUppercut", "CrunchManny/Ability/Ability_Uppercut.FBX", 2, 20, True),
    ("AerialFlourish", "KallariManny/Emote/Emote_FlippingAround_T3.FBX", 18, 61, False),
    ("KnockOffBack", "SerathManny/Knockback_Bwd.FBX", 0, 18, False),
    ("KnockOffFront", "SerathManny/Knockback_Fwd.FBX", 0, 18, False),
    ("KnockOffUp", "KallariManny/Knock_Up.FBX", 0, 20, False),
    ("SprintPivot", "CountessManny/Sprint/Sprint_Fwd_Pivot180.FBX", 19, 49, False),
    ("PlantedSwordRecall", "KwangManny/Recall_SwordInWorld.FBX", 12, 48, False),
)


# Gameplay alias and exact archive member. Character movement drives translation.
ADDITIONAL_CLIPS = (
    ("HitFront", "CountessManny/HitReact/Hitreact_Fwd"),
    ("HitBack", "CountessManny/HitReact/Hitreact_Bwd"),
    ("HitLeft", "CountessManny/HitReact/Hitreact_Left"),
    ("HitRight", "CountessManny/HitReact/Hitreact_Right"),
    ("GuardBreak", "KallariManny/Attack/Attack_GuardBreak_A"),
    ("GuardBreakFinisher", "KallariManny/Attack/Attack_GuardBreak_C"),
    ("Dive", "SerathManny/RMB_Dive"),
    ("DiveLand", "SerathManny/RMB_Land"),
    ("BackEvadeStart", "KallariManny/Evade/Evade_Bwd_Start"),
    ("BackEvadeMid", "KallariManny/Evade/Evade_Bwd_Mid"),
    ("BackEvadeEnd", "KallariManny/Evade/Evade_Bwd_End"),
    ("PowerDraw", "SparrowManny/RMB_Drawback"),
    ("PowerHold", "SparrowManny/RMB_Loop"),
    ("PowerFire", "SparrowManny/RMB_Fire"),
    ("Meditate", "SerathManny/Emote_Meditate"),
    ("Waiting", "FengMaoManny/Emote/Emote_Waiting"),
    ("QuietSignal", "KallariManny/Emote/Emote_Taunt_Shhh_T1"),
    ("SneakForward", "KallariManny/WalkSneaky_Fwd"),
    ("SneakBack", "KallariManny/WalkSneaky_Bwd"),
    ("SneakLeft", "KallariManny/WalkSneaky_Left"),
    ("SneakRight", "KallariManny/WalkSneaky_Right"),
    ("SprintStart", "CountessManny/Sprint/Sprint_Fwd_Start"),
    ("SprintLoop", "CountessManny/Sprint/Sprint_Fwd"),
    ("SprintStop", "CountessManny/Sprint/Sprint_Fwd_Stop"),
    ("TurnLeft", "CountessManny/TurninPlace/Turn_Left_90"),
    ("TurnRight", "CountessManny/TurninPlace/Turn_Right_90"),
    ("StaggerStart", "FengMaoManny/Stunned_Start"),
    ("StaggerLoop", "FengMaoManny/Stunned_Loop"),
    ("StaggerEnd", "FengMaoManny/Stunned_End"),
    ("GroundCastStart", "gideonManny/Attack/RMB_Intro"),
    ("GroundCastHold", "gideonManny/Attack/RMB_Targeting_Pose"),
    ("GroundCastFire", "gideonManny/Attack/RMB_Cast"),
    ("HoverStart", "SerathManny/Ability/Q_Ability_Intro"),
    ("HoverLoop", "SerathManny/Ability/Q_Ability_Hover_Loop"),
    ("HoverLand", "SerathManny/Ability/Q_Ability_Land"),
    ("SwordAim", "KwangManny/Ability/Ability_Q_Targeting"),
    ("SwordThrow", "KwangManny/Ability/Ability_Q_Throw"),
    ("SwordCatch", "KwangManny/Ability/Ability_Q_Catch"),
    ("GrappleStart", "RiktorManny/Ability/Ability_Hook_Start"),
    ("GrappleCast", "RiktorManny/Ability/Ability_Hook_Cast"),
    ("GrapplePull", "RiktorManny/Ability/Ability_Hook_Pull"),
    ("RecallStart", "KallariManny/Recall_Start"),
    ("RecallLoop", "KallariManny/Recall_Loop"),
    ("RecallEnd", "KallariManny/Recall_End"),
    ("SentryIdle", "minionsManny/NonCombat_Idle"),
    ("SentryPatrol", "minionsManny/NonCombat_JogFwd"),
    ("SentryAlert", "minionsManny/Aggro_Transition_A"),
    ("SentryChase", "minionsManny/Combat_JogFwd"),
    ("SentryAttack", "minionsManny/Melee_Combo_A"),
    ("SentryHitFront", "minionsManny/HitReact_Front"),
    ("SentryHitBack", "minionsManny/HitReact_Back"),
    ("SentryDeathFront", "minionsManny/Death_Front_A"),
    ("SentryDeathBack", "minionsManny/Death_Back_A"),
    ("ShieldDeploy", "steelmanny/Ability/Steel_Ability_ShieldBlock_Deploy"),
    ("ShieldIdle", "steelmanny/Ability/Steel_Ability_Shield_Idle"),
    ("ShieldForward", "steelmanny/Ability/Steel_Ability_Shield_Walk_Fwd"),
    ("ShieldBack", "steelmanny/Ability/Steel_Ability_Shield_Walk_Bwd"),
    ("ShieldLeft", "steelmanny/Ability/Steel_Ability_Shield_Walk_Left"),
    ("ShieldRight", "steelmanny/Ability/Steel_Ability_Shield_Walk_Right"),
    ("HardLandBrace", "CrunchManny/Jump/Jump_PreLand"),
    ("HardLand", "CrunchManny/Jump/Jump_Land"),
    ("ShieldDive", "steelmanny/Ability/Steel_Ability_ShieldDive"),
    ("ShieldDiveRecover", "steelmanny/Ability/Steel_Ability_ShieldDive_Recover"),
    ("Parry", "GreystoneManny/Deflect_InPlace"),
    ("DaggerFlourish", "KallariManny/Emote/Emote_Master_DaggerFlourish_T3"),
    ("BowBalance", "SparrowManny/Emote_BowBalance_T1"),
    ("Salute", "SerathManny/Emote_ForHonor"),
    ("Celebrate", "SerathManny/Emote_Celebration"),
    ("SentryHitLeft", "minionsManny/HitReact_Left_A"),
    ("SentryHitRight", "minionsManny/HitReact_Right_A"),
    ("SentryDeathLeft", "minionsManny/Death_Left_A"),
    ("SentryDeathRight", "minionsManny/Death_Right_A"),
    ("SentryAttackAlternate", "minionsManny/Attack_B_SetA"),
    ("SentryAttackHeavy", "minionsManny/Attack_C_SetA"),
    ("SentryPoint", "GreystoneManny/Emote/Emote_Taunt_SwordPoint_T1"),
    ("SprintUphill", "CountessManny/Sprint/Sprint_Fwd_Uphill"),
    ("SprintDownhill", "CountessManny/Sprint/Sprint_Fwd_Downhill"),
    ("TurnBackLeft", "CountessManny/TurninPlace/Turn_Left_180"),
    ("TurnBackRight", "CountessManny/TurninPlace/Turn_Right_180"),
    ("BowQuick", "SparrowManny/Attack/Primary_Fire_Fast"),
    ("BowVolley", "SparrowManny/Ability/R_Ability_Fast_Fire"),
    ("HeavyRecover", "CountessManny/Attack/Primary_Attack_A_Slow_Recovery"),
    ("HeavyRecoverMoving", "CountessManny/Attack/Primary_Attack_A_Slow_InMotion_Recovery"),
    ("AirGrappleKick", "YinManny/Q_Pull_Kick"),
    ("DeckBowIdle", "SparrowManny/Travel_Mode_Idle_BowDown"),
    ("PortalStart", "gideonManny/Attack/PortalBlast_Start"),
    ("PortalLoop", "gideonManny/Attack/PortalBlast_Loop"),
    ("PortalFinish", "gideonManny/Attack/PortalBlast"),
    ("PortalCastFast", "gideonManny/Attack/portal_blast_fast"),
    ("PortalCancel", "SerathManny/Ability/Q_Ability_Targeting_Cancel"),
    ("GroundDown", "steelmanny/Steel_Knockdown_Enter"),
    ("GroundDownIdle", "steelmanny/Steel_Knockdown_Idle"),
    ("GroundCounter", "steelmanny/Steel_Knockdown_Counter"),
    ("SwordPlant", "KwangManny/Ability/Ability_R_Intro_SwordInWorld"),
    ("PlantedSwordStance", "KwangManny/Ability/Ability_Q_SwordInWorld_Pose"),
    ("WardPrepare", "MurielManny/ConsecratedGround_Prepare"),
    ("WardHold", "MurielManny/ConsecratedGround_Loop"),
    ("WardCast", "MurielManny/ConsecratedGround_Cast"),
    ("CharmPrepare", "DrongoManny/Ability/Ability_Grenade_Prep"),
    ("CharmHold", "DrongoManny/Ability/Ability_Grenade_Hold"),
    ("CharmThrow", "DrongoManny/Ability/Ability_Grenade_Throw"),
    ("PolearmFirst", "FengMaoManny/Attack/Primary_A"),
    ("PolearmSecond", "FengMaoManny/Attack/Primary_B"),
    ("PolearmSweep", "FengMaoManny/Attack/Primary_C"),
    ("PolearmLunge", "FengMaoManny/Ability/Dash_Attack"),
    ("PolearmAir", "FengMaoManny/Attack/Attack_Air_120fps"),
    ("PolearmShove", "wukongManny/RMB_Push"),
    ("PolearmDown", "wukongManny/RMB_Push_Down"),
    ("ChargeReady", "CrunchManny/Ability/Ability_DashingCross_Start"),
    ("ChargeRun", "CrunchManny/Ability/Ability_DashingCross"),
    ("ChargeMiss", "CrunchManny/Ability/Ability_Dashing_Recovery"),
    ("ChargeHit", "CrunchManny/Ability/Ability_Dashing_Recovery_Hit"),
    ("CrewWave", "DekkerManny/Emotes/Emote_FriendlyWave_M1"),
    ("CrewDrum", "NarbashManny/Emote_DrumSolo"),
    ("OverheadRaise", "steelmanny/Ability/Steel_Ability_Shield_Transition_Overhead"),
    ("OverheadHold", "steelmanny/Ability/Steel_Ability_Shield_Idle_Overhead"),
    ("OverheadMove", "steelmanny/Jog/Steel_Ability_Shield_Jog_Overhead"),
    ("ShadowMark", "KallariManny/Ability/Ability_MarkedForDeath_Start"),
    ("ShadowTarget", "KallariManny/Ability/Ability_MarkedForDeath_Targeting"),
    ("ShadowCancel", "KallariManny/Ability/Ability_MarkedForDeath_Cancel"),
    ("ShadowStart", "KallariManny/Shadowstrike_Start"),
    ("ShadowMid", "KallariManny/Shadowstrike_Mid"),
    ("ShadowEnd", "KallariManny/Shadowstrike_End"),
    ("AirBrakeCast", "SerathManny/Ability/E_Ability_Wing_Flap"),
    ("DeckArcherEntrance", "DekkerManny/LevelStart"),
    ("DeckArcherEntranceAlt", "DekkerManny/LevelStart_Alt"),
    ("DeckChargerEntrance", "FengMaoManny/SelectScreen_Start"),
    ("DeckChargerEntranceHold", "FengMaoManny/SelectScreen_Loop"),
    ("DialogueOfferFlower", "FeyManny/Emote_GiveFlower_M1"),
    ("DialogueDismiss", "PhaseManny/Emote/Emote_TalkToHand"),
    ("DialogueShrug", "WraithManny/Emote_IDK"),
)

REVENANT_BACK_JOG = (
    ("", "Jog_Bwd"),
    ("Start", "Jog_Bwd_Start"),
    ("Stop", "Jog_Bwd_Stop"),
    ("CircleLeft", "Jog_Bwd_CircleLeft"),
    ("CircleRight", "Jog_Bwd_CircleRight"),
    ("Uphill", "Jog_Bwd_Uphill"),
    ("Downhill", "Jog_Bwd_Downhill"),
    ("Pivot", "Jog_Bwd_Pivot_180"),
    ("ToForwardLeft", "Jog_BwdToFwd_Spin_ccw_EGC"),
    ("ToForwardRight", "Jog_BwdToFwd_Spin_cw_EGC"),
    ("FromForwardLeft", "Jog_FwdToBwd_Spin_ccw_EGC"),
    ("FromForwardRight", "Jog_FwdToBwd_Spin_cw_EGC"),
)

JOG_CLIPS = tuple(
    (f"JogBack{stance}{name}", f"RevenantManny/Jog/{source_prefix}{member}")
    for stance, source_prefix in (("", "NonCombat_"), ("Armed", ""))
    for name, member in REVENANT_BACK_JOG
) + (
    ("JogBackArmedFromForwardLeftAlt", "RevenantManny/Jog/Jog_Fwd_to_Bwd_Spin_CCW"),
    ("JogBackArmedFromForwardRightAlt", "RevenantManny/Jog/Jog_Fwd_to_Bwd_Spin_CW"),
)

AURORA_MOVING_ATTACKS = tuple(
    (f"MovingBlade{label}{step}", f"AuroraManny/Attacks/Primary_Attack_{source}{step}_InMotion")
    for label, source, steps in (("", "", "ABC"), ("Fast", "Fast_", "ABCD"), ("Heavy", "Slow_", "ABCD"))
    for step in steps
) + (
    ("MovingBladeRecoverA", "AuroraManny/Attacks/Primary_Attack_Slow_A_Recovery_InMotion"),
    ("MovingBladeRecoverB", "AuroraManny/Attacks/Primary_Attack_Slow_B_Recovery_InMotion"),
)

# Source locomotion transitions include lead-in strides and idle holds for previewing.
JOG_TRANSITION_FRAMES = {
    "Start": (0, 21), "Stop": (0, 33), "Pivot": (11, 33),
    "ToForwardLeft": (42, 68), "ToForwardRight": (36, 60),
    "FromForwardLeft": (19, 44), "FromForwardRight": (49, 75),
    "FromForwardLeftAlt": (35, 61), "FromForwardRightAlt": (42, 71),
}
MOVING_ATTACK_FRAMES = {"MovingBladeFastD": (0, 21), "MovingBladeHeavyD": (0, 31)}

ALL_CLIPS = CLIPS + tuple((name, f"{member}.FBX", 0, None, False) for name, member in ADDITIONAL_CLIPS)
ALL_CLIPS += tuple(
    (name, f"{member}.FBX", *JOG_TRANSITION_FRAMES.get(name.removeprefix("JogBack").removeprefix("Armed"), (0, None)), False)
    for name, member in JOG_CLIPS
)
ALL_CLIPS += tuple((name, f"{member}.FBX", *MOVING_ATTACK_FRAMES.get(name, (0, None)), False)
                   for name, member in AURORA_MOVING_ATTACKS)


def import_clip(file, skeleton):
    task = unreal.AssetImportTask()
    task.set_editor_properties(dict(filename=str(file), destination_path=source_folder,
                                    destination_name=file.stem, automated=True, replace_existing=False, save=True))
    options = unreal.FbxImportUI()
    options.set_editor_properties(dict(
        automated_import_should_detect_type=False, mesh_type_to_import=unreal.FBXImportType.FBXIT_ANIMATION,
        import_as_skeletal=True, import_mesh=False, import_animations=True,
        import_materials=False, import_textures=False, skeleton=skeleton,
    ))
    options.anim_sequence_import_data.set_editor_property("use_default_sample_rate", True)
    task.set_editor_property("options", options)
    library["asset_tools"].import_asset_tasks([task])
    clip = next((item for item in task.get_objects() if isinstance(item, unreal.AnimSequence)), None)
    if not clip or clip.get_editor_property("skeleton") != skeleton:
        raise RuntimeError(f"Could not import {file.name} on Scarlett's skeleton")


def main():
    mesh = library["require_asset"](library["RIDER_MESH"])
    skeleton = mesh.get_editor_property("skeleton")
    assets = library["assets"]
    missing = [(name, member) for name, member, _, _, _ in ALL_CLIPS if not assets.does_asset_exist(f"{source_folder}/{name}")]
    if missing:
        project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
        default_archive = project.parent / "paragonanimationsretargetedtomanny.zip"
        archive = Path(os.environ.get("SCALEBORN_PARAGON_ARCHIVE", str(default_archive)))
        folder = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / "ParagonFBX"
        folder.mkdir(parents=True, exist_ok=True)
        unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")
        with ZipFile(archive) as bundle:
            absent = [member for _, member in missing
                      if f"ParagonAnimationsRetargetedToManny/{member}" not in bundle.NameToInfo]
            if absent:
                raise RuntimeError(f"Missing Paragon animation files: {absent}")
            for name, member in missing:
                file = folder / f"{name}.fbx"
                file.write_bytes(bundle.read(f"ParagonAnimationsRetargetedToManny/{member}"))
                import_clip(file, skeleton)

    clips = {}
    for name, _, start, end, root_motion in ALL_CLIPS:
        baked = f"{output_folder}/{name}"
        if ("--only-missing" in sys.argv or os.environ.get("SCALEBORN_PARAGON_ONLY_MISSING") == "1") and assets.does_asset_exist(baked):
            existing = library["require_asset"](baked)
            if end is None or abs(existing.get_play_length() - (end - start) / 30) < 0.001:
                clips[prefix + name] = existing
                continue
        if end is None:
            source = library["require_asset"](f"{source_folder}/{name}")
            end = round(source.get_play_length() * 30)
        clips[prefix + name] = combat["make_segment"](
            name, source_folder, name, start, end, 0.0, mesh,
            output=output_folder, root_motion=root_motion, should_retarget=False, animated_feet=True,
        )
    combat["register_segments"](clips, paragon_library)
    for name, clip in clips.items():
        unreal.log(f"PARAGON GAMEPLAY CLIP {name} {clip.get_play_length():.3f}s")


if __name__ == "__main__":
    main()
