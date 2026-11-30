"""Copy selected native Fab meshes and clips into the existing world-boss layout."""

import unreal


ENCOUNTERS = {
    "Briarbreaker": ("Grux", dict(
        Idle="Idle", Move="Jog_Fwd", Attack="PrimaryAttack_RA", Special="PrimaryAttack_FourStrikes",
        Hit="HitReact_Front", Phase="Ultimate_Roar", Death="Death_A", Challenge="Emote_Master_BattleCry_T3",
        FollowUp="PrimaryAttack_LA", Rush="PrimaryAttack_RA_Fast", Desperation="PrimaryAttack_FourStrikes")),
    "Tollkeeper": ("Sevarog", dict(
        Idle="Idle", Move="Jog_Fwd", Attack="Swing1_Medium", Special="Soul_Siphon",
        Hit="Hitreact_Front", Phase="Emote_Pull_MC_T1", Death="Death_front", Challenge="Emote_Pointing_MC_T3",
        FollowUp="Swing2_Medium", Desperation="Swing3_Slow")),
    "Marksman": ("Revenant", dict(
        Idle="Idle", Move="Jog_Fwd", Attack="Primary_Fire_Med", Special="Q_Ability",
        Hit="HitReact_Front", Phase="Emote_Reload", Death="Death_Backward", Challenge="Emote_I_See_You",
        FollowUp="Fire_Fast_Var_A", Desperation="R_Ability", Recover="Reload_Recovery")),
    "Ironhide": ("Boris", dict(
        Idle="Idle", Move="Jog_Fwd", Attack="Primary_A", Special="Ultimate",
        Hit="HitReact_Front", Phase="E_Inject_Ability", Death="Death", Challenge="Emote_Roar",
        FollowUp="Primary_B", Rush="Q_Tracker_Ability_Success", Desperation="Primary_D")),
    "Tideback": ("Rampage", dict(
        Idle="Idle", Move="Run_Fwd", Attack="Attack_Melee_A", Special="Ability_RMB_Smash",
        Hit="HitReact_Front", Phase="Ability_Enrage_Start", Death="Death_A", Challenge="Emote_Master_Roar_T3",
        FollowUp="Attack_Melee_B", Desperation="Ability_GroundSmash_End")),
}


def copy_asset(source, target, kind):
    library = unreal.EditorAssetLibrary
    asset = library.load_asset(target)
    if not asset:
        original = library.load_asset(source)
        assert isinstance(original, kind), source
        asset = library.duplicate_asset(source, target)
    assert isinstance(asset, kind), target
    return asset


for name, (hero, clips) in ENCOUNTERS.items():
    source = f"/Game/Paragon{hero}/Characters/Heroes/{hero}"
    target = f"/Game/Scaleborn/Bosses/{name}"
    mesh = copy_asset(f"{source}/Meshes/{hero}", f"{target}/SK_{name}", unreal.SkeletalMesh)
    skeleton = mesh.get_editor_property("skeleton")
    for action, clip in clips.items():
        sequence = copy_asset(f"{source}/Animations/{clip}", f"{target}/A_{name}_{action}", unreal.AnimSequence)
        assert sequence.get_editor_property("skeleton") == skeleton, sequence.get_path_name()
        if unreal.AnimationLibrary.get_additive_animation_type(sequence) != unreal.AdditiveAnimationType.AAT_NONE:
            unreal.AnimationLibrary.set_additive_animation_type(sequence, unreal.AdditiveAnimationType.AAT_NONE)
        assert unreal.AnimationLibrary.get_additive_animation_type(sequence) == unreal.AdditiveAnimationType.AAT_NONE
        sequence.set_editor_property("enable_root_motion", False)
        sequence.set_editor_property("force_root_lock", True)
        assert unreal.EditorAssetLibrary.save_loaded_asset(sequence)
    assert unreal.EditorAssetLibrary.save_loaded_asset(mesh)
    unreal.log(f"SCALEBORN PARAGON ENCOUNTER {name} {len(clips)} clips")
