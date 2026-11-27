"""Replay the saved Scarlett reviews with live Kawaii Physics and Chaos Cloth in the editor."""

import unreal


REVIEW_SEQUENCES = {
    "LV_ScarlettFlightReview": "/Game/Maps/Review/ScarlettFlight/LS_ScarlettDragonFlight",
    "LV_ScarlettWarriorBFlightReview": "/Game/Maps/Review/ScarlettWarriorBFlight/LS_ScarlettWarriorBDragonFlight",
    "LV_ScarlettWarriorBMountReview": "/Game/Maps/Review/ScarlettWarriorBMount/LS_ScarlettWarriorBMount",
    "LV_ScarlettWarriorBMountToHover": "/Game/Maps/Review/ScarlettWarriorBJourney/LS_ScarlettWarriorBMountToHover",
}


def replay(on_complete=None):
    editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    level_name = editor.get_editor_world().get_name()
    sequence_path = REVIEW_SEQUENCES.get(level_name)
    if not sequence_path:
        raise RuntimeError("Open a Scarlett review level before starting the replay")

    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    scene = {actor.get_actor_label(): actor for actor in actors.get_all_level_actors()}
    is_mount = level_name == "LV_ScarlettWarriorBMountReview"
    shot = "Mount review" if is_mount else "Flight"
    cape = scene.get(f"{shot} | Scarlett crimson cape")
    if not cape:
        raise RuntimeError("The review level has no Scarlett cape actor")

    warrior = scene.get(f"{shot} | Scarlett Warrior B")
    if warrior:
        leader_label = "Scarlett | live crimson cape" if is_mount else "Flight | Scarlett"
        leader = scene[leader_label].skeletal_mesh_component
        leader.set_update_animation_in_editor(True)
        for part in warrior.get_components_by_class(unreal.SkeletalMeshComponent):
            if part.get_skeletal_mesh_asset():
                part.set_leader_pose_component(leader, True, False)

    component = cape.skeletal_mesh_component
    if level_name == "LV_ScarlettWarriorBMountToHover":
        dragon = scene["Flight | Dragon"].skeletal_mesh_component
        leader = scene["Flight | Scarlett"].skeletal_mesh_component
        leader.add_tick_prerequisite_component(dragon)
        component.add_tick_prerequisite_component(leader)
    component.set_update_animation_in_editor(True)
    component.set_update_cloth_in_editor(True)
    cloth = component.get_clothing_simulation_interactor()
    if not cloth or not cloth.get_num_dynamic_particles():
        # The editor-only flags are transient. Register cloth with them enabled after opening the level.
        mesh = component.get_skeletal_mesh_asset()
        component.set_skeletal_mesh_asset(None)
        component.set_skeletal_mesh_asset(mesh)

    player = unreal.LevelSequenceEditorBlueprintLibrary
    sequence = unreal.load_asset(sequence_path)
    if not sequence:
        raise RuntimeError("The saved Scarlett sequence could not be loaded")
    if player.get_current_level_sequence() != sequence:
        player.open_level_sequence(sequence)
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    levels.editor_set_viewport_realtime(True)
    levels.editor_set_game_view(True)
    player.pause()
    player.set_lock_camera_cut_to_viewport(True)
    player.set_current_time(sequence.get_playback_start())
    component.force_cloth_next_update_teleport_and_reset()
    actors.clear_actor_selection_set()

    ticks = 0
    settle_ticks = 0
    second_angle = False
    mount_cut = (sequence.get_playback_start() + sequence.get_playback_end()) // 2

    def tick(_delta):
        nonlocal ticks, settle_ticks, second_angle
        if player.get_current_level_sequence() != sequence:
            unreal.unregister_slate_post_tick_callback(handle)
            if on_complete:
                on_complete(False)
            return
        ticks += 1
        if ticks == 20:
            player.play()
        if is_mount and player.is_playing() and not second_angle and player.get_current_time() >= mount_cut:
            component.reinitialize_anim_nodes()
            component.force_cloth_next_update_teleport_and_reset()
            second_angle = True
        if ticks <= 21 or player.is_playing():
            return
        if is_mount and player.get_current_time() >= sequence.get_playback_end():
            player.set_current_time(sequence.get_playback_end() - 1)
        settle_ticks += 1
        if settle_ticks == 25:
            unreal.unregister_slate_post_tick_callback(handle)
            if on_complete:
                on_complete(player.get_current_time() >= sequence.get_playback_end() - 2)

    handle = unreal.register_slate_post_tick_callback(tick)


if __name__ == "__main__":
    replay()
