# Copyright (c) 2026 Ender Erol. MIT License.
# Copyright (c) 2026 Ender Erol. MIT License.
"""Simulates the level and compares scenario B under every weather against A on a clear day.

    UnrealEditor.exe GeoSight.uproject -ExecutePythonScript="<repo>/Tools/Editor/measure_weather.py"
        -unattended -nosplash -nopause

B gets A's towers, so only the weather differs. For each condition it sets B's Model.Weather (the same
property the details panel edits; the comparer drops B's rows), compares, logs coverage and the route
seen, takes a screenshot of B's map and writes everything to Saved/Showcase/weather.json. Nothing is saved.
"""

import json
import os
import time

import unreal

OUTPUT_DIR = os.path.join(unreal.Paths.project_saved_dir(), "Showcase")
SHOT_SIZE = (1600, 900)
LOAD_TIMEOUT_S = 300.0
WEATHERS = ["CLEAR", "HAZE", "NIGHT", "FOG"]

results = {"weather": []}
state = {"step": 0, "until": 0.0, "handle": None, "weather": 0}
def log(message):
    unreal.log("[GeoSight weather] " + message)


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
            log("first comparison: " + str(s))
            return 10.0  # let the tiles refine
    if time.time() - state["load_start"] > LOAD_TIMEOUT_S:
        raise RuntimeError("no comparison on loaded terrain after {:.0f} s".format(LOAD_TIMEOUT_S))
    return ("again", 1.0)


def step_view():
    comparer = state["comparer"]
    comparer.set_editor_property("view", unreal.ScenarioView.SCENARIO_B)
    center = comparer.get_actor_location()
    aim(center + unreal.Vector(-130000.0, -130000.0, 150000.0), center)
    return 1.0


def step_weather():
    comparer = state["comparer"]
    name = WEATHERS[state["weather"]]
    scenario_b = comparer.get_editor_property("scenario_b")
    model = scenario_b.get_editor_property("model")
    model.set_editor_property("weather", getattr(unreal.WeatherCondition, name))
    scenario_b.set_editor_property("model", model)
    comparer.set_editor_property("scenario_b", scenario_b)  # PostEditChangeProperty drops B's rows
    comparer.call_method("CompareScenarios")
    s = summary()
    s["weather"] = name
    results["weather"].append(s)
    log(str(s))
    return 3.0


def step_shot():
    screenshot("07_weather_" + WEATHERS[state["weather"]].lower())
    state["weather"] += 1
    if state["weather"] < len(WEATHERS):
        state["step"] -= 2  # next condition
    return 3.0






def step_finish():
    with open(os.path.join(OUTPUT_DIR, "weather.json"), "w") as handle:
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


steps = [step_simulate, step_wait_for_compare, step_view, step_weather, step_shot, step_finish]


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
        unreal.log_error("[GeoSight weather] failed: {}".format(error))
        results["error"] = str(error)
        state["step"] = len(steps) - 1
        state["until"] = 0.0


def main():
    unreal.EditorPythonScripting.set_keep_python_script_alive(True)
    unreal.SystemLibrary.execute_console_command(None, "set EditorPerformanceSettings bThrottleCPUWhenNotForeground False")
    if not os.path.isdir(OUTPUT_DIR):
        os.makedirs(OUTPUT_DIR)
    state["handle"] = unreal.register_slate_post_tick_callback(on_tick)
    log("started")


try:
    main()
except Exception as error:
    unreal.log_error("[GeoSight weather] could not start: {}".format(error))
    restore_and_quit()
