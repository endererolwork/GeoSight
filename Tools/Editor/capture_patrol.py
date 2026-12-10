# Copyright (c) 2026 Ender Erol. MIT License.
"""Simulates the level, drives the patrol along scenario B's least-visible route and takes screenshots.

Run it in an editor with a window (Cesium selects no tiles with -nullrhi):

    UnrealEditor.exe GeoSight.uproject -ExecutePythonScript="<repo>/Tools/Editor/capture_patrol.py"
        -unattended -nosplash -nopause

Python cannot start Play with a player in UE 5.3, so this uses Simulate: the world ticks and the comparer
compares by itself once the terrain has loaded, but there is no Play-mode panel; the patrol's numbers are
read from its Last Run properties instead. Steps (a Slate tick callback, so the world keeps running):
  1. simulate and wait until the comparer has compared on loaded terrain,
  0. give B one extra tower in the middle of the area and place the patrol (editor world, not saved),
  3. drive the patrol at 8x with a chase camera and take a screenshot every few seconds,
  4. take an overview of the trail, write Saved/Showcase/patrol.json, stop and quit.
"""

import json
import os
import time

import unreal

OUTPUT_DIR = os.path.join(unreal.Paths.project_saved_dir(), "Showcase")
SHOT_SIZE = (1600, 900)
LOAD_TIMEOUT_S = 300.0
PLAYBACK_SPEED = 8.0
SHOT_EVERY_S = 5.0
DRIVE_TIMEOUT_S = 300.0
CHASE_BACK_M = 260.0
CHASE_UP_M = 140.0

results = {}
steps = []
state = {"step": 0, "until": 0.0, "handle": None, "shots": 0}


def log(message):
    unreal.log("[GeoSight patrol] " + message)


def sim_world():
    worlds = unreal.EditorLevelLibrary.get_pie_worlds(False)
    return worlds[0] if len(worlds) > 0 else None


def first(world, cls):
    found = unreal.GameplayStatics.get_all_actors_of_class(world, cls)
    return found[0] if len(found) > 0 else None


def editor_actor(cls):
    for actor in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
        if isinstance(actor, cls):
            return actor
    raise RuntimeError("no {} in the level".format(cls.__name__))


def aim(location, target):
    rotation = unreal.MathLibrary.find_look_at_rotation(location, target)
    unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).set_level_viewport_camera_info(location, rotation)


def screenshot(name):
    path = os.path.join(OUTPUT_DIR, name + ".png").replace("\\", "/")
    unreal.SystemLibrary.execute_console_command(None, "HighResShot {}x{} filename={}".format(SHOT_SIZE[0], SHOT_SIZE[1], path))
    log("screenshot " + path)


def read(struct, names):
    return {name: struct.get_editor_property(name) for name in names}


def status():
    return read(state["patrol"].get_editor_property("status"),
                ["has_run", "finished", "detected", "meter_level", "seen_probability", "towers_in_sight", "towers",
                 "distance_meters", "length_meters", "exposed_meters", "detected_at_meters", "detected_after_seconds"])


def summary():
    return read(state["comparer"].get_editor_property("summary"),
                ["coverage_a_percent", "coverage_b_percent", "route_b_length_meters", "route_b_exposed_meters",
                 "compute_milliseconds", "terrain_misses"])


# --- Steps: each returns the seconds to wait, or ("again", seconds) ---------------

def step_prepare():
    # Set up in the editor world; Simulate copies it (and remaps the references). Nothing is saved.
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    comparer = editor_actor(unreal.ScenarioComparer)
    post = actors.spawn_actor_from_class(unreal.ObserverPost, comparer.get_actor_location())  # snaps to the ground
    scenario_b = comparer.get_editor_property("scenario_b")
    scenario_b.set_editor_property("observers", list(scenario_b.get_editor_property("observers")) + [post])
    comparer.set_editor_property("scenario_b", scenario_b)
    patrol = actors.spawn_actor_from_class(unreal.PatrolVehicle, unreal.Vector(0.0, 0.0, 0.0))
    patrol.set_editor_property("comparer", comparer)
    patrol.set_editor_property("playback_speed", PLAYBACK_SPEED)
    return 1.0


def step_simulate():
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_play_simulate()
    state["load_start"] = time.time()
    return 3.0


def step_wait_for_compare():
    world = sim_world()
    state["comparer"] = first(world, unreal.ScenarioComparer) if world else None
    if state["comparer"] is not None:
        s = summary()
        if s["route_b_length_meters"] > 0.0 and s["terrain_misses"] == 0:
            results["comparison"] = s
            log("compared: " + str(s))
            return 10.0
    if time.time() - state["load_start"] > LOAD_TIMEOUT_S:
        raise RuntimeError("no comparison on loaded terrain after {:.0f} s".format(LOAD_TIMEOUT_S))
    return ("again", 1.0)


def step_recompare():
    # Tiles keep refining after the first comparison; compare again on the finer ground (the comparer drops
    # its cached rows by itself when the terrain under the area changed).
    state["comparer"].call_method("CompareScenarios")
    results["comparison"] = summary()
    log("compared again: " + str(results["comparison"]))
    return 2.0


def step_drive():
    patrol = first(sim_world(), unreal.PatrolVehicle)
    patrol.call_method("DrivePatrol")
    state["patrol"] = patrol
    state["drive_start"] = time.time()
    state["next_shot"] = time.time() + 3.0
    return 0.0


def step_watch():
    patrol = state["patrol"]
    s = status()
    if not s["has_run"]:
        raise RuntimeError("the patrol did not start (no route?)")

    # Chase camera: behind and above the vehicle, looking at it.
    location = patrol.get_actor_location()
    forward = patrol.get_actor_forward_vector()
    eye = location - forward * (CHASE_BACK_M * 100.0) + unreal.Vector(0.0, 0.0, CHASE_UP_M * 100.0)
    aim(eye, location)

    now = time.time()
    if now >= state["next_shot"]:
        state["shots"] += 1
        screenshot("05_patrol_{:02d}".format(state["shots"]))
        log("status " + str(s))
        state["next_shot"] = now + SHOT_EVERY_S
    if s["finished"]:
        results["patrol"] = s
        log("patrol: " + str(s))
        return 2.0
    if now - state["drive_start"] > DRIVE_TIMEOUT_S:
        raise RuntimeError("the patrol did not finish in time")
    return ("again", 0.0)


def step_overview():
    centre = state["comparer"].get_actor_location()
    aim(centre + unreal.Vector(-130000.0, -130000.0, 100000.0), centre)  # the whole area, trail and beacon
    return 5.0


def step_shot_overview():
    screenshot("06_patrol_trail")
    return 3.0


def step_finish():
    with open(os.path.join(OUTPUT_DIR, "patrol.json"), "w") as handle:
        json.dump(results, handle, indent=2, default=str)
    log("results written: " + json.dumps(results, default=str))
    unreal.unregister_slate_post_tick_callback(state["handle"])
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_request_end_play()
    restore_and_quit()
    return None


def restore_and_quit():
    unreal.SystemLibrary.execute_console_command(None, "set EditorPerformanceSettings bThrottleCPUWhenNotForeground True")
    unreal.EditorPythonScripting.set_keep_python_script_alive(False)
    unreal.SystemLibrary.quit_editor()


def on_tick(delta_seconds):
    try:
        if time.time() < state["until"] or state["step"] >= len(steps):
            return
        wait = steps[state["step"]]()
        if isinstance(wait, tuple):  # ("again", seconds): run the same step again
            state["until"] = time.time() + wait[1]
            return
        state["step"] += 1
        state["until"] = time.time() + (wait or 0.0)
    except Exception as error:  # never leave an editor running
        unreal.log_error("[GeoSight patrol] failed: {}".format(error))
        results["error"] = str(error)
        state["step"] = len(steps) - 1
        state["until"] = 0.0


def main():
    unreal.EditorPythonScripting.set_keep_python_script_alive(True)
    unreal.SystemLibrary.execute_console_command(None, "set EditorPerformanceSettings bThrottleCPUWhenNotForeground False")
    if not os.path.isdir(OUTPUT_DIR):
        os.makedirs(OUTPUT_DIR)
    steps.extend([step_prepare, step_simulate, step_wait_for_compare, step_recompare, step_drive, step_watch,
                  step_overview, step_shot_overview, step_finish])
    state["handle"] = unreal.register_slate_post_tick_callback(on_tick)
    log("started")


try:
    main()
except Exception as error:
    unreal.log_error("[GeoSight patrol] could not start: {}".format(error))
    restore_and_quit()
