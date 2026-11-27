"""
Unreal Editor Python (Tools > Execute Python Script):
populates the currently open World Partition level from Tools/WorldGen/output/layout.json.
Supports both the five-region world (generate_world.py, format "world-v1") and the single
first region (generate_region.py).

Prerequisites (see Docs/WorldSetup.md):
  1. A World Partition level is open (e.g. /Game/Maps/L_GreenLands created from "Open World").
  2. The landscape was imported from heightmap.png with the location/scale from layout.json.

What it creates (idempotent: previously generated actors with the AR_Generated tag are removed):
  - AARSkyController (sun, moon, atmosphere, clouds, fog, sky light)
  - AARRegionVolume per region (Green Lands, Old Forest, Highlands)
  - AARSettlementGenerator at the village site, then runs Generate()
  - PlayerStart on the eastern road just outside the village
  - AAREnemySpawner at the bandit camp, wolf den, ruins and along the forest road
  - AARVegetationCell per 256 m cell from vegetation.json (trees, bushes, rocks, cliffs)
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


VEGETATION = os.path.join(PROJECT_DIR, "Tools", "WorldGen", "output", "vegetation.json")
MESH_FOLDERS = ("Trees", "Foliage", "Rocks")
# Fade distances (cm) per mesh family; trees stay visible far out (HLOD takes over beyond).
CULL = {"SM_Bush": (5000.0, 9000.0), "SM_Rock": (8000.0, 14000.0), "SM_Boulder": (0.0, 0.0), "SM_Cliff": (0.0, 0.0)}


def place_vegetation():
    """One AARVegetationCell per 256 m cell from vegetation.json (needs ar_import_assets.py first)."""
    if not os.path.exists(VEGETATION):
        unreal.log_warning("[AR] vegetation.json missing - run Tools/WorldGen/generate_world.py")
        return
    meshes = {}
    for folder in MESH_FOLDERS:
        for asset_path in unreal.EditorAssetLibrary.list_assets(f"/Game/AR/Meshes/{folder}", recursive=False):
            asset = unreal.EditorAssetLibrary.load_asset(asset_path)
            if isinstance(asset, unreal.StaticMesh):
                meshes[asset.get_name()] = asset
    if not meshes:
        unreal.log_warning("[AR] no vegetation meshes in /Game/AR/Meshes - run ar_import_assets.py first")
        return
    with open(VEGETATION, "r", encoding="utf-8") as f:
        data = json.load(f)
    count = 0
    with unreal.ScopedSlowTask(len(data["cells"]), "Placing vegetation cells") as task:
        task.make_dialog(True)
        for cell in data["cells"]:
            if task.should_cancel():
                break
            task.enter_progress_frame(1)
            layers = []
            for mesh_name, instances in cell["layers"].items():
                mesh = meshes.get(mesh_name)
                if mesh is None:
                    continue
                layer = unreal.ARScatterLayer()
                layer.set_editor_property("mesh", mesh)
                layer.set_editor_property("instances", [
                    unreal.Transform(unreal.Vector(x, y, z), unreal.Rotator(0.0, yaw, 0.0), unreal.Vector(sc, sc, sc))
                    for x, y, z, yaw, sc in instances])
                cull = next((v for k, v in CULL.items() if mesh_name.startswith(k)), (0.0, 0.0))
                layer.set_editor_property("cull_distance", unreal.Vector2D(cull[0], cull[1]))
                layer.set_editor_property("collision", not mesh_name.startswith("SM_Bush"))
                layers.append(layer)
                count += len(instances)
            if not layers:
                continue
            ix, iy = cell["index"]
            actor = spawn(unreal.ARVegetationCell, unreal.Vector(cell["center"][0], cell["center"][1], 0.0),
                          label=f"Vegetation_{ix:02d}_{iy:02d}", folder="AR/Vegetation")
            actor.set_editor_property("layers", layers)
            actor.rebuild()
    unreal.log(f"[AR] placed {count} vegetation instances in {len(data['cells'])} cells")


CLIMATES = {"Temperate": "TEMPERATE", "Forest": "FOREST", "Alpine": "ALPINE", "Swamp": "SWAMP", "Arctic": "ARCTIC"}
KIND_PARAMS = {  # settlement kind -> (road count, market radius cm)
    "town": (5, 1800.0), "village": (4, 1100.0), "hamlet": (3, 700.0),
}


def build_world(layout):
    """Populates the five-region world written by Tools/WorldGen/generate_world.py."""
    regions = {r["key"]: r for r in layout["regions"]}

    # Region volumes: horizontal strips of the 1 km region grid.
    for i, box in enumerate(layout["region_boxes"]):
        r = regions[box["region"]]
        volume = spawn(unreal.ARRegionVolume, vec(box["center"]), label=f"Region_{box['region']}_{i:03d}", folder=f"AR/Regions/{box['region']}")
        volume.set_editor_property("extent", unreal.Vector(*box["extent"]))
        volume.set_editor_property("inline_name", r["name"])
        volume.set_editor_property("inline_tag", gameplay_tag(r["tag"]))
        volume.set_editor_property("inline_climate", getattr(unreal.ARClimate, CLIMATES[r["climate"]]))

    # Settlements: a generator per settlement, sized by kind.
    with unreal.ScopedSlowTask(len(layout["settlements"]), "Generating settlements") as task:
        task.make_dialog(True)
        for s in layout["settlements"]:
            task.enter_progress_frame(1, s["name"])
            gen = spawn(unreal.ARSettlementGenerator, vec(s["center"], 300.0), label=f"Settlement_{s['name']}",
                        folder=f"AR/Settlements/{s['region']}")
            roads, market = KIND_PARAMS[s["kind"]]
            params = gen.get_editor_property("params")
            params.set_editor_property("seed", int(s["seed"]))
            params.set_editor_property("radius", float(s["radius_cm"]) * 0.85)
            params.set_editor_property("building_count", int(s["buildings"]))
            params.set_editor_property("road_count", roads)
            params.set_editor_property("market_radius", market)
            gen.set_editor_property("params", params)
            gen.set_editor_property("settlement_name", s["name"])
            gen.generate()

    # Player start: just outside the largest settlement, facing it.
    town = max(layout["settlements"], key=lambda s: s["buildings"])
    road = next((r["points"] for r in layout["roads"] if town["name"] in (r["from"], r["to"])), None)
    if road:
        # Walk the road outwards from the town.
        pts = road if math.dist(road[0][:2], town["center"][:2]) < math.dist(road[-1][:2], town["center"][:2]) else road[::-1]
        start = next((p for p in pts if math.dist(p[:2], town["center"][:2]) > town["radius_cm"] * 1.2), pts[-1])
    else:
        start = [town["center"][0] + town["radius_cm"] * 1.3, town["center"][1], town["center"][2]]
    yaw = math.degrees(math.atan2(town["center"][1] - start[1], town["center"][0] - start[0]))
    spawn(unreal.PlayerStart, vec(start, 150.0), unreal.Rotator(0, yaw, 0), label="AR_PlayerStart", folder="AR")

    # Points of interest: marker + enemy group where the type has guards.
    for i, poi in enumerate(layout["poi"]):
        label = f"POI_{poi['region']}_{poi['type']}_{i:02d}"
        if poi["archetype"]:
            sp = spawn(unreal.AREnemySpawner, vec(poi["location"], 100.0), label=label, folder=f"AR/POI/{poi['region']}")
            sp.set_editor_property("use_default_wolf", poi["archetype"] == "wolf")
            sp.set_editor_property("group_size", int(poi["group"]))
            sp.set_editor_property("spawn_radius", 600.0)
        else:
            spawn(unreal.TargetPoint, vec(poi["location"], 50.0), label=label, folder=f"AR/POI/{poi['region']}")

    place_vegetation()

    # Navigation over the playable world, lake surfaces.
    half = (layout["size_px"] - 1) * 0.5 * layout["meters_per_px"] * 100.0
    nav = spawn(unreal.NavMeshBoundsVolume, unreal.Vector(0, 0, 60000.0), label="AR_NavBounds", folder="AR")
    nav.set_actor_scale3d(unreal.Vector(half / 100.0, half / 100.0, 800.0))
    plane_mesh = unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Plane")
    for lake in layout["lakes"]:
        surface = spawn(unreal.StaticMeshActor, unreal.Vector(lake["center"][0], lake["center"][1], lake["level_cm"]),
                        label=f"Lake_{lake['name']}", folder="AR/Environment")
        surface.static_mesh_component.set_static_mesh(plane_mesh)
        rx, ry = lake["radii_cm"]
        surface.set_actor_scale3d(unreal.Vector(rx * 2.6 / 100.0, ry * 2.6 / 100.0, 1.0))
        surface.static_mesh_component.set_collision_profile_name("NoCollision")
        surface.tags = list(surface.tags) + ["Water"]
    unreal.log(f"[AR] world built: {len(layout['settlements'])} settlements, {len(layout['poi'])} POIs, "
               f"{len(layout['region_boxes'])} region volumes. Next: Build Paths, Build HLODs.")


def main():
    if not os.path.exists(LAYOUT):
        unreal.log_error(f"[AR] {LAYOUT} not found - run Tools/WorldGen/generate_world.py first")
        return
    with open(LAYOUT, "r", encoding="utf-8") as f:
        layout = json.load(f)

    if not has_landscape():
        unreal.log_warning("[AR] no landscape in the level - import heightmap.png first (Docs/WorldSetup.md). "
                           "Actors are still placed, the village generator will find no ground.")

    remove_previous()

    # --- sky ---------------------------------------------------------------------------
    spawn(unreal.ARSkyController, unreal.Vector(0, 0, 0), label="AR_Sky", folder="AR/Environment")

    if layout.get("format") == "world-v1":
        build_world(layout)
        return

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

    # --- vegetation and rocks ----------------------------------------------------------
    place_vegetation()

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
