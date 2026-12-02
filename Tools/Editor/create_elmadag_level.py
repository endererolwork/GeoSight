"""
Creates the M1 level /Game/Maps/L_Elmadag:
  - CesiumGeoreference with its origin at Elmadag (Ankara)
  - Cesium World Terrain (ion asset 1) + Bing Maps Aerial imagery (ion asset 2)
  - CesiumSunSky
  - AGeoAnchoredMarker at its default Elmadag position
  - PlayerStart 1.5 km west of the marker, looking east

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

PLAYER_START_OFFSET_CM = unreal.Vector(-150000.0, 0.0, 10000.0)  # 1.5 km west, 100 m up


def log(message):
    unreal.log("[GeoSight] " + message)


def open_fresh_level(level_subsystem):
    if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
        unreal.EditorAssetLibrary.delete_asset(MAP_PATH)
    if not level_subsystem.new_level(MAP_PATH):
        raise RuntimeError("Could not create " + MAP_PATH)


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


def main():
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    open_fresh_level(level_subsystem)

    georeference = spawn(actor_subsystem, unreal.CesiumGeoreference, "CesiumGeoreference")
    georeference.set_origin_longitude_latitude_height(
        unreal.Vector(ORIGIN_LONGITUDE, ORIGIN_LATITUDE, ORIGIN_HEIGHT_M))

    terrain = spawn(actor_subsystem, unreal.Cesium3DTileset, "Cesium World Terrain")
    terrain.set_tileset_source(unreal.TilesetSource.FROM_CESIUM_ION)
    terrain.set_ion_asset_id(WORLD_TERRAIN_ASSET_ID)
    terrain.set_georeference(georeference)

    imagery = add_component(terrain, unreal.CesiumIonRasterOverlay)
    imagery.set_editor_property("ion_asset_id", BING_AERIAL_ASSET_ID)
    terrain.refresh_tileset()

    spawn(actor_subsystem, unreal.CesiumSunSky, "CesiumSunSky")
    spawn(actor_subsystem, unreal.GeoAnchoredMarker, "GeoAnchoredMarker_Elmadag")
    spawn(actor_subsystem, unreal.PlayerStart, "PlayerStart", PLAYER_START_OFFSET_CM)

    if not level_subsystem.save_current_level():
        raise RuntimeError("Could not save " + MAP_PATH)

    log("Created " + MAP_PATH + ". Press Play to fly (WASD + mouse) toward the cube in the east.")


main()
