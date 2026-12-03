# Copyright (c) 2026 Ender Erol. MIT License.
"""Runs every GeoSight tool on the live Cesium terrain, records timings and takes screenshots.

Run it in an editor with a window (Cesium selects no tiles with -nullrhi or -RenderOffscreen):

    UnrealEditor.exe GeoSight.uproject -ExecutePythonScript="<repo>/Tools/Editor/capture_showcase.py"
        -unattended -nosplash -nopause

The window opens, runs for about a minute and closes itself.

Steps (driven by a Slate tick callback, so the editor keeps streaming tiles in between):
  1. aim the level viewport at the massif and wait until the terrain has loaded,
  2. press Compute Heatmap, Optimise Observers, Plan Route and Compare Scenarios in turn
     (scenario B = A plus a post on the planner's best site), each followed by a screenshot,
  3. write the timings to Saved/Showcase/results.json and quit.
"""

import json
import os
import time

import unreal

OUTPUT_DIR = os.path.join(unreal.Paths.project_saved_dir(), "Showcase")
SHOT_SIZE = (1600, 900)
LOAD_TIMEOUT_S = 240.0
SETTLE_S = 5.0            # after a button, before the screenshot (render, exposure)
SHOT_WAIT_S = 3.0         # after a screenshot, before the next step

actors = {}
results = {}
steps = []
state = {"step": 0, "until": 0.0, "load_start": None, "load_stable_since": None, "handle": None}


def log(message):
    unreal.log("[GeoSight showcase] " + message)


def find(label):
    for actor in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
        if actor.get_actor_label() == label:
            return actor
    raise RuntimeError("Actor not found: " + label)


def aim(location_m, look_at_m):
    location = unreal.Vector(*[v * 100.0 for v in location_m])
    target = unreal.Vector(*[v * 100.0 for v in look_at_m])
    rotation = unreal.MathLibrary.find_look_at_rotation(location, target)
    unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).set_level_viewport_camera_info(location, rotation)


def screenshot(name):
    path = os.path.join(OUTPUT_DIR, name + ".png").replace("\\", "/")
    unreal.SystemLibrary.execute_console_command(None, "HighResShot {}x{} filename={}".format(SHOT_SIZE[0], SHOT_SIZE[1], path))
    log("screenshot " + path)


def props(actor, names):
    return {name: actor.get_editor_property(name) for name in names}


def press(actor, method):
    start = time.perf_counter()
    actor.call_method(method)
    return (time.perf_counter() - start) * 1000.0


# --- Steps: each returns the seconds to wait before the next one -----------------

def step_wait_for_terrain():
    tileset = actors["terrain"]
    progress = tileset.get_editor_property("load_progress")
    now = time.time()
    if state["load_start"] is None:
        state["load_start"] = now
    if progress >= 99.9:
        if state["load_stable_since"] is None:
            state["load_stable_since"] = now
        if now - state["load_stable_since"] > 5.0:
            results["terrain_load_seconds"] = round(now - state["load_start"], 1)
            log("terrain loaded in {:.0f} s".format(now - state["load_start"]))
            return None  # done
    else:
        state["load_stable_since"] = None
    if now - state["load_start"] > LOAD_TIMEOUT_S:
        # Numbers and pictures without terrain would be wrong: stop instead of going on.
        raise RuntimeError("terrain load timed out at {:.0f} % (no network, or the window was minimised?)".format(progress))
    return "again"


def step_heatmap():
    heatmap = actors["heatmap"]
    tower = actors["tower"].get_actor_location()
    results["tower_ground_m"] = [round(v / 100.0, 1) for v in (tower.x, tower.y, tower.z)]  # snapped to the terrain
    wall = press(heatmap, "ComputeHeatmap")
    results["heatmap"] = dict(props(heatmap, ["last_compute_milliseconds", "last_mean_probability", "last_max_standard_error", "last_terrain_misses"]), wall_ms=wall)
    log("heatmap " + str(results["heatmap"]))
    return SETTLE_S


def step_placement():
    actors["heatmap"].call_method("ClearHeatmap")
    planner = actors["planner"]
    wall = press(planner, "OptimiseObservers")
    summary = props(planner, ["last_coverage_percent", "last_greedy_coverage_percent", "last_candidate_count",
                              "last_coverage_matrix_milliseconds", "last_optimise_milliseconds", "last_terrain_misses"])
    sites = planner.get_editor_property("last_chosen_sites")
    summary["chosen_sites_m"] = [[round(s.x / 100.0), round(s.y / 100.0), round(s.z / 100.0)] for s in sites]
    state["best_site"] = sites[0] if len(sites) > 0 else None  # ClearPlan empties the planner's list later
    results["placement"] = dict(summary, wall_ms=wall)
    log("placement " + str(results["placement"]))
    return SETTLE_S


def step_route():
    actors["planner"].call_method("ClearPlan")
    route = actors["route"]
    wall = press(route, "PlanRoute")
    results["route"] = dict(props(route, ["last_route_found", "last_length_meters", "last_exposed_meters", "last_max_exposure_percent",
                                          "last_shortest_length_meters", "last_shortest_exposed_meters", "last_grid_cells",
                                          "last_exposure_milliseconds", "last_search_milliseconds", "last_expanded_nodes",
                                          "last_terrain_misses"]), wall_ms=wall)
    results["route"]["last_grid_cells"] = [results["route"]["last_grid_cells"].x, results["route"]["last_grid_cells"].y]
    log("route " + str(results["route"]))
    return SETTLE_S


def step_compare():
    actors["route"].call_method("ClearRoute")
    comparer = actors["comparer"]
    if state.get("best_site") is not None:
        post = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).spawn_actor_from_class(unreal.ObserverPost, state["best_site"])
        scenario_b = comparer.get_editor_property("scenario_b")
        scenario_b.set_editor_property("observers", list(scenario_b.get_editor_property("observers")) + [post])
        comparer.set_editor_property("scenario_b", scenario_b)
    fields = ["coverage_a_percent", "coverage_b_percent", "route_a_length_meters", "route_b_length_meters",
              "route_a_exposed_meters", "route_b_exposed_meters", "rows_estimated", "compute_milliseconds", "terrain_misses"]
    comparer.call_method("ShowDifference")
    wall_first = press(comparer, "CompareScenarios")
    first = props(comparer.get_editor_property("summary"), fields)  # copy the values now
    wall_again = press(comparer, "CompareScenarios")  # nothing changed: everything comes from the cache
    again = props(comparer.get_editor_property("summary"), ["rows_estimated", "compute_milliseconds"])
    results["comparison"] = dict(first, wall_ms=wall_first,
                                 rows_estimated_unchanged=again["rows_estimated"],
                                 compute_milliseconds_unchanged=again["compute_milliseconds"],
                                 wall_ms_unchanged=wall_again)
    log("comparison " + str(results["comparison"]))
    return SETTLE_S


def make_shot(name):
    def step():
        screenshot(name)
        return SHOT_WAIT_S
    return step


def step_finish():
    with open(os.path.join(OUTPUT_DIR, "results.json"), "w") as handle:
        json.dump(results, handle, indent=2, default=str)
    log("results written: " + json.dumps(results, default=str))
    unreal.unregister_slate_post_tick_callback(state["handle"])
    restore_and_quit()
    return None


def restore_and_quit():
    if state.get("throttle_changed"):
        unreal.SystemLibrary.execute_console_command(None, "set EditorPerformanceSettings bThrottleCPUWhenNotForeground True")
    unreal.EditorPythonScripting.set_keep_python_script_alive(False)
    unreal.SystemLibrary.quit_editor()


def on_tick(delta_seconds):
    try:
        if time.time() < state["until"] or state["step"] >= len(steps):
            return
        wait = steps[state["step"]]()
        if wait == "again":
            state["until"] = time.time() + 1.0
            return
        state["step"] += 1
        state["until"] = time.time() + (wait or 0.0)
    except Exception as error:  # never leave a headless editor running
        unreal.log_error("[GeoSight showcase] failed: {}".format(error))
        results["error"] = str(error)
        state["step"] = len(steps) - 1
        state["until"] = 0.0


def main():
    # -ExecutePythonScript quits the editor after this file returns unless asked to keep it alive;
    # the tick callback below needs the editor running until step_finish quits it.
    unreal.EditorPythonScripting.set_keep_python_script_alive(True)
    # An editor window without focus turns its viewports non-realtime by default, so the editor world
    # stops ticking actors and Cesium streams nothing. Switch that off for this run only (in memory;
    # the ini is not written). The bitfield is not reachable through set_editor_property.
    unreal.SystemLibrary.execute_console_command(None, "set EditorPerformanceSettings bThrottleCPUWhenNotForeground False")
    state["throttle_changed"] = True
    if not os.path.isdir(OUTPUT_DIR):
        os.makedirs(OUTPUT_DIR)
    actors["terrain"] = find("Cesium World Terrain")
    actors["tower"] = find("GeoAnchoredMarker_Elmadag")
    actors["heatmap"] = find("VisibilityHeatmap_Elmadag")
    actors["planner"] = find("ObserverPlacementPlanner_Elmadag")
    actors["route"] = find("RoutePlanner_Elmadag")
    actors["comparer"] = find("ScenarioComparer_Elmadag")
    aim((-1300.0, -1300.0, 700.0), (0.0, 0.0, -330.0))  # one view for every shot: no re-streaming between them

    steps.extend([
        step_wait_for_terrain,
        step_heatmap, make_shot("01_visibility_heatmap"),
        step_placement, make_shot("02_observer_placement"),
        step_route, make_shot("03_least_visible_route"),
        step_compare, make_shot("04_scenario_difference"),
        step_finish,
    ])
    state["handle"] = unreal.register_slate_post_tick_callback(on_tick)
    log("started")


try:
    main()
except Exception as error:  # never leave a hidden editor running
    unreal.log_error("[GeoSight showcase] could not start: {}".format(error))
    restore_and_quit()
