"""
Creates the M1 level /Game/Maps/L_Elmadag:
  - CesiumGeoreference with its origin at Elmadag (Ankara)
  - Cesium World Terrain (ion asset 1) + Bing Maps Aerial imagery (ion asset 2)
  - CesiumSunSky + an unbound PostProcessVolume clamping exposure to daylight
  - AGeoAnchoredMarker (25 m, emissive red) at its default Elmadag position
  - PlayerStart 150 m west / 50 m above the marker, looking at it
  - VisibilityHeatmap (M3) centred on the marker, using it as the observer

Run inside the editor: File -> Execute Python Script... -> this file.
The tileset uses the project's default ion token (stored in the git-ignored
CesiumIonServer asset), so no token is written into the level.
Re-running the script rebuilds the level from scratch.
"""
import unreal

MAP_PATH = "/Game/Maps/L_Elmadag"

ORIGIN_LATITUDE = 39.8167
ORIGIN_LONGITUDE = 33.0061
ORIGIN_HEIGHT_M = 2000.0          # ellipsoidal; a little above the ridge

WORLD_TERRAIN_ASSET_ID = 1        # Cesium World Terrain
BING_AERIAL_ASSET_ID = 2          # Bing Maps Aerial

ANKARA_TIME_ZONE = 3.0           # hours from GMT (TRT)
SOLAR_TIME_HOURS = 11.0          # late morning: low enough sun for relief shading
DAYLIGHT_MIN_EV100 = 12.0         # auto-exposure clamp for a physically based sun
DAYLIGHT_MAX_EV100 = 16.0

# The marker sits 100 m below the origin (1900 m vs 2000 m ellipsoidal), i.e. at Z = -10000 cm.
# Start 150 m west of it and 50 m above it, looking straight at it.
PLAYER_START_OFFSET_CM = unreal.Vector(-15000.0, 0.0, -5000.0)
PLAYER_START_ROTATION = unreal.Rotator(roll=0.0, pitch=-18.4, yaw=0.0)  # atan(50 / 150) ~ 18.4 deg down

MARKER_SIZE_M = 25.0
MATERIAL_DIR = "/Game/GeoSight/Materials"
MARKER_MATERIAL_NAME = "M_MarkerEmissive"
HEATMAP_MATERIAL_NAME = "M_HeatmapVertexColor"
HEATMAP_OPACITY = 0.65
# Unlit emissive red. Exposure is clamped to daylight (EV100 12-16), so the
# emissive value must be in daylight luminance range (thousands of nits) to stand out.
MARKER_EMISSIVE = unreal.LinearColor(8000.0, 300.0, 100.0, 1.0)


def log(message):
    unreal.log("[GeoSight] " + message)


def open_fresh_level(level_subsystem, actor_subsystem):
    """Creates the map, or reopens it and removes every actor so re-runs start clean."""
    if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
        if not level_subsystem.load_level(MAP_PATH):
            raise RuntimeError("Could not open " + MAP_PATH)
        actors = [a for a in actor_subsystem.get_all_level_actors() if not isinstance(a, unreal.WorldSettings)]
        actor_subsystem.destroy_actors(actors)
    elif not level_subsystem.new_level(MAP_PATH):
        raise RuntimeError("Could not create " + MAP_PATH)


def disable_world_bounds_checks():
    """Cesium recommends this: actors far from the origin must not be killed."""
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property("enable_world_bounds_checks", False)


def spawn(actor_subsystem, actor_class, label, location=unreal.Vector(0, 0, 0), rotation=unreal.Rotator(0, 0, 0)):
    actor = actor_subsystem.spawn_actor_from_class(actor_class, location, rotation)
    if actor is None:
        raise RuntimeError("Could not spawn " + label)
    actor.set_actor_label(label)
    return actor


def add_component(actor, component_class):
    subobjects = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    root_handle = subobjects.k2_gather_subobject_data_for_instance(actor)[0]
    params = unreal.AddNewSubobjectParams(parent_handle=root_handle, new_class=component_class, blueprint_context=None)
    handle, fail_reason = subobjects.add_new_subobject(params)
    if not fail_reason.is_empty():
        raise RuntimeError("Could not add {}: {}".format(component_class, fail_reason))
    data = unreal.SubobjectDataBlueprintFunctionLibrary.get_data(handle)
    return unreal.SubobjectDataBlueprintFunctionLibrary.get_object(data)


def add_exposure_volume(actor_subsystem):
    """Unbound post-process volume that clamps auto exposure to daylight values.

    CesiumSunSky uses a physically based sun (~120,000 lux). With the extended
    luminance range enabled (DefaultEngine.ini), Min/Max Brightness are EV100;
    12-16 EV100 covers overcast to bright sun, so the view never blows out white.
    """
    volume = spawn(actor_subsystem, unreal.PostProcessVolume, "PostProcess_DaylightExposure")
    volume.set_editor_property("unbound", True)

    settings = volume.get_editor_property("settings")
    settings.set_editor_property("override_auto_exposure_method", True)
    settings.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_HISTOGRAM)
    settings.set_editor_property("override_auto_exposure_min_brightness", True)
    settings.set_editor_property("auto_exposure_min_brightness", DAYLIGHT_MIN_EV100)
    settings.set_editor_property("override_auto_exposure_max_brightness", True)
    settings.set_editor_property("auto_exposure_max_brightness", DAYLIGHT_MAX_EV100)
    volume.set_editor_property("settings", settings)


def rebuild_material(name, build_graph):
    """Loads or creates MATERIAL_DIR/name, replaces its graph via build_graph(material), saves it."""
    path = MATERIAL_DIR + "/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        material = unreal.EditorAssetLibrary.load_asset(path)
        unreal.MaterialEditingLibrary.delete_all_material_expressions(material)
    else:
        material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, MATERIAL_DIR, unreal.Material, unreal.MaterialFactoryNew())

    build_graph(material)
    unreal.MaterialEditingLibrary.recompile_material(material)
    unreal.EditorAssetLibrary.save_asset(path)
    return material


def build_marker_graph(material):
    """Unlit, emissive MARKER_EMISSIVE."""
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    colour = unreal.MaterialEditingLibrary.create_material_expression(
        material, unreal.MaterialExpressionConstant3Vector, -300, 0)
    colour.set_editor_property("constant", MARKER_EMISSIVE)
    unreal.MaterialEditingLibrary.connect_material_property(colour, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)


def build_heatmap_graph(material):
    """Lit, two-sided, translucent; base colour = vertex colour written by AVisibilityHeatmap."""
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("two_sided", True)
    material.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE)
    vertex_colour = unreal.MaterialEditingLibrary.create_material_expression(
        material, unreal.MaterialExpressionVertexColor, -300, 0)
    unreal.MaterialEditingLibrary.connect_material_property(vertex_colour, "", unreal.MaterialProperty.MP_BASE_COLOR)
    opacity = unreal.MaterialEditingLibrary.create_material_expression(
        material, unreal.MaterialExpressionConstant, -300, 200)
    opacity.set_editor_property("r", HEATMAP_OPACITY)
    unreal.MaterialEditingLibrary.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)

def spawn_marker(actor_subsystem, marker_material):
    marker = spawn(actor_subsystem, unreal.GeoAnchoredMarker, "GeoAnchoredMarker_Elmadag")
    marker.set_editor_property("marker_size_meters", MARKER_SIZE_M)
    mesh = marker.get_component_by_class(unreal.StaticMeshComponent)
    mesh.set_material(0, marker_material)
    return marker


def spawn_heatmap(actor_subsystem, observer, heatmap_material):
    """Visibility heatmap centred under the marker; press "Compute Heatmap" once the terrain is loaded."""
    heatmap = spawn(actor_subsystem, unreal.VisibilityHeatmap, "VisibilityHeatmap_Elmadag")
    heatmap.set_editor_property("observer", observer)
    heatmap.set_editor_property("heatmap_material", heatmap_material)
    return heatmap


def spawn_planner(actor_subsystem, heatmap_material, site_material):
    """Observer placement over the same area; press "Optimise Observers" once the terrain is loaded."""
    planner = spawn(actor_subsystem, unreal.ObserverPlacementPlanner, "ObserverPlacementPlanner_Elmadag")
    planner.set_editor_property("heatmap_material", heatmap_material)
    planner.set_editor_property("chosen_site_material", site_material)
    return planner


def spawn_route_planner(actor_subsystem, observer, route_material):
    """Least-visible route across the massif, watched by the marker; press "Plan Route" once the terrain is loaded."""
    route = spawn(actor_subsystem, unreal.RoutePlanner, "RoutePlanner_Elmadag")
    route.set_editor_property("observers", [observer])
    route.set_editor_property("route_material", route_material)
    return route


def spawn_scenario_comparer(actor_subsystem, observer, overlay_material):
    """What-if A/B comparison; both scenarios start with the marker, Play mode adds posts to B."""
    comparer = spawn(actor_subsystem, unreal.ScenarioComparer, "ScenarioComparer_Elmadag")
    for name in ("scenario_a", "scenario_b"):
        scenario = comparer.get_editor_property(name)
        scenario.set_editor_property("observers", [observer])
        comparer.set_editor_property(name, scenario)
    comparer.set_editor_property("overlay_material", overlay_material)
    return comparer


def main():
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    open_fresh_level(level_subsystem, actor_subsystem)
    disable_world_bounds_checks()

    georeference = spawn(actor_subsystem, unreal.CesiumGeoreference, "CesiumGeoreference")
    georeference.set_origin_longitude_latitude_height(
        unreal.Vector(ORIGIN_LONGITUDE, ORIGIN_LATITUDE, ORIGIN_HEIGHT_M))
    # Cesium's default lookup finds a georeference by this tag; without it, the first
    # actor that asks spawns a second georeference at Cesium's default origin (Denver).
    georeference.set_editor_property("tags", [unreal.Name("DEFAULT_GEOREFERENCE")])

    terrain = spawn(actor_subsystem, unreal.Cesium3DTileset, "Cesium World Terrain")
    # Setters are C++-only in Cesium 2.17, so go through the reflected properties.
    # The tileset finds the level's georeference by itself.
    terrain.set_editor_property("tileset_source", unreal.TilesetSource.FROM_CESIUM_ION)
    terrain.set_editor_property("ion_asset_id", WORLD_TERRAIN_ASSET_ID)

    imagery = add_component(terrain, unreal.CesiumIonRasterOverlay)
    imagery.set_editor_property("ion_asset_id", BING_AERIAL_ASSET_ID)
    terrain.refresh_tileset()

    sun = spawn(actor_subsystem, unreal.CesiumSunSky, "CesiumSunSky")
    # Solar time is local to TimeZone; the default (-5, US) puts the sun below Ankara's horizon.
    sun.set_editor_property("time_zone", ANKARA_TIME_ZONE)
    sun.set_editor_property("solar_time", SOLAR_TIME_HOURS)
    sun.update_sun()
    add_exposure_volume(actor_subsystem)
    marker_material = rebuild_material(MARKER_MATERIAL_NAME, build_marker_graph)
    heatmap_material = rebuild_material(HEATMAP_MATERIAL_NAME, build_heatmap_graph)
    marker = spawn_marker(actor_subsystem, marker_material)
    spawn_heatmap(actor_subsystem, marker, heatmap_material)
    spawn_planner(actor_subsystem, heatmap_material, marker_material)
    spawn_route_planner(actor_subsystem, marker, heatmap_material)
    spawn_scenario_comparer(actor_subsystem, marker, heatmap_material)
    spawn(actor_subsystem, unreal.PlayerStart, "PlayerStart", PLAYER_START_OFFSET_CM, PLAYER_START_ROTATION)

    if not level_subsystem.save_current_level():
        raise RuntimeError("Could not save " + MAP_PATH)

    log("Created " + MAP_PATH + ". Once the terrain has loaded, select VisibilityHeatmap_Elmadag and press Compute Heatmap,"
        " ObserverPlacementPlanner_Elmadag and press Optimise Observers,"
        " RoutePlanner_Elmadag and press Plan Route, or ScenarioComparer_Elmadag and press Compare Scenarios."
        " In Play, click on the terrain to add what-if posts to scenario B.")


main()
