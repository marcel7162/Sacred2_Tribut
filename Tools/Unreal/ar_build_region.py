"""
Unreal Editor Python (Tools > Execute Python Script):
populates the currently open World Partition level from Tools/WorldGen/output/layout.json.

Prerequisites (see Docs/WorldSetup.md):
  1. A World Partition level is open (e.g. /Game/Maps/L_GreenLands created from "Open World").
  2. The landscape was imported from heightmap.png with the location/scale from layout.json.

What it creates (idempotent: previously generated actors with the AR_Generated tag are removed):
  - AARSkyController (sun, moon, atmosphere, clouds, fog, sky light)
  - AARRegionVolume per region (Green Lands, Old Forest, Highlands)
  - AARSettlementGenerator at the village site, then runs Generate()
  - PlayerStart on the eastern road just outside the village
  - AAREnemySpawner at the bandit camp, wolf den, ruins and along the forest road
  - NavMeshBoundsVolume covering the playable area
  - a lake surface (tagged "Water") at the lake level
"""
import json
import math
import os

import unreal

TAG = "AR_Generated"
PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
LAYOUT = os.path.join(PROJECT_DIR, "Tools", "WorldGen", "output", "layout.json")

actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def vec(p, dz=0.0):
    return unreal.Vector(p[0], p[1], p[2] + dz)


def spawn(cls, location, rotation=unreal.Rotator(0, 0, 0), label=None, folder="AR"):
    actor = actors.spawn_actor_from_class(cls, location, rotation)
    if actor is None:
        raise RuntimeError(f"could not spawn {cls}")
    tags = list(actor.tags)
    tags.append(TAG)
    actor.tags = tags
    if label:
        actor.set_actor_label(label)
    actor.set_folder_path(folder)
    return actor


def gameplay_tag(name):
    tag = unreal.GameplayTag()
    tag.import_text(f'(TagName="{name}")')
    return tag


def remove_previous():
    removed = 0
    for actor in actors.get_all_level_actors():
        if TAG in [str(t) for t in actor.tags]:
            if isinstance(actor, unreal.ARSettlementGenerator):
                actor.clear()
            actors.destroy_actor(actor)
            removed += 1
    unreal.log(f"[AR] removed {removed} previously generated actors")


def has_landscape():
    return any(isinstance(a, unreal.LandscapeProxy) for a in actors.get_all_level_actors())


def main():
    if not os.path.exists(LAYOUT):
        unreal.log_error(f"[AR] {LAYOUT} not found - run Tools/WorldGen/generate_region.py first")
        return
    with open(LAYOUT, "r", encoding="utf-8") as f:
        layout = json.load(f)

    if not has_landscape():
        unreal.log_warning("[AR] no landscape in the level - import heightmap.png first (Docs/WorldSetup.md). "
                           "Actors are still placed, the village generator will find no ground.")

    remove_previous()

    # --- sky ---------------------------------------------------------------------------
    spawn(unreal.ARSkyController, unreal.Vector(0, 0, 0), label="AR_Sky", folder="AR/Environment")

    # --- regions -----------------------------------------------------------------------
    climates = {"Temperate": unreal.ARClimate.TEMPERATE, "Forest": unreal.ARClimate.FOREST,
                "Alpine": unreal.ARClimate.ALPINE, "Swamp": unreal.ARClimate.SWAMP, "Arctic": unreal.ARClimate.ARCTIC}
    for region in layout["regions"]:
        volume = spawn(unreal.ARRegionVolume, vec(region["center"]), label=f"Region_{region['tag']}", folder="AR/Regions")
        volume.set_editor_property("extent", unreal.Vector(*region["extent"]))
        volume.set_editor_property("priority", region["priority"])
        volume.set_editor_property("inline_name", region["name"])
        volume.set_editor_property("inline_tag", gameplay_tag(region["tag"]))
        volume.set_editor_property("inline_climate", climates[region["climate"]])

    # --- village -----------------------------------------------------------------------
    village = layout["village"]
    generator = spawn(unreal.ARSettlementGenerator, vec(village["center"], 300.0), label=f"Settlement_{village['name']}",
                      folder="AR/Settlements")
    params = generator.get_editor_property("params")
    params.set_editor_property("seed", int(village["seed"]))
    params.set_editor_property("radius", float(village["radius_cm"]) * 0.8)
    params.set_editor_property("building_count", 16)
    params.set_editor_property("road_count", 4)
    generator.set_editor_property("params", params)
    generator.set_editor_property("settlement_name", village["name"])
    generator.generate()

    # --- player start: on the east road, ~80 m out of the village ------------------------
    road = layout["roads"].get("Osthandel") or next(iter(layout["roads"].values()))
    start_point = road[min(3, len(road) - 1)]
    towards = village["center"]
    yaw = math.degrees(math.atan2(towards[1] - start_point[1], towards[0] - start_point[0]))
    spawn(unreal.PlayerStart, vec(start_point, 150.0), unreal.Rotator(0, yaw, 0), label="AR_PlayerStart", folder="AR")

    # --- enemies -----------------------------------------------------------------------
    poi = layout["poi"]

    def spawner(name, point, wolves, group, radius):
        s = spawn(unreal.AREnemySpawner, vec(point, 100.0), label=f"Spawner_{name}", folder="AR/Enemies")
        s.set_editor_property("use_default_wolf", wolves)
        s.set_editor_property("group_size", group)
        s.set_editor_property("spawn_radius", radius)

    spawner("BanditCamp", poi["bandit_camp"], False, 4, 600.0)
    spawner("WolfDen", poi["wolf_den"], True, 4, 500.0)
    spawner("Ruins", poi["ruins"], False, 3, 500.0)
    forest_road = layout["roads"].get("Westwald")
    if forest_road:
        spawner("ForestRoadWolves", forest_road[len(forest_road) // 2], True, 3, 700.0)

    # --- navigation --------------------------------------------------------------------
    half = (layout["size_px"] - 1) * 0.5 * layout["meters_per_px"] * 100.0
    nav = spawn(unreal.NavMeshBoundsVolume, unreal.Vector(0, 0, 40000.0), label="AR_NavBounds", folder="AR")
    # Default brush is 200 uu; scale to the whole map and 1 km height.
    nav.set_actor_scale3d(unreal.Vector(half / 100.0, half / 100.0, 500.0))

    # --- lake surface ------------------------------------------------------------------
    water = layout["water"]
    plane_mesh = unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Plane")
    lake = spawn(unreal.StaticMeshActor, unreal.Vector(water["lake_center"][0], water["lake_center"][1], water["lake_level_cm"]),
                 label="AR_LakeSurface", folder="AR/Environment")
    lake.static_mesh_component.set_static_mesh(plane_mesh)
    rx, ry = water["lake_radii_cm"]
    lake.set_actor_scale3d(unreal.Vector(rx * 2.6 / 100.0, ry * 2.6 / 100.0, 1.0))
    lake.static_mesh_component.set_collision_profile_name("NoCollision")
    tags = list(lake.tags)
    tags.append("Water")
    lake.tags = tags

    unreal.log("[AR] region built. Next: build navigation (Build > Build Paths) and HLODs, then press Play.")


main()
