"""
Projet GAIA - Mise en place des assets du projet dans l'editeur Unreal (idempotent).

  1. Materiaux : M_GaiaTerrain     (couleurs de biomes par sommet, sRGB -> lineaire, variation macro)
                 M_GaiaWater       (surface de l'eau translucide, profondeur par DepthFade)
                 M_GaiaVertexColor (vegetation L-system, couleur par sommet)
                 M_GaiaCreature    (parametre "Color" x occlusion par sommet + lisere Fresnel)
     Les palettes du code C++ sont choisies "a l'oeil" (valeurs sRGB) : les materiaux les linearisent
     (puissance 2.2), sinon le rendu physique les affiche delavees.
  2. Import du kit modulaire de creatures (SourceArt/Creatures/*.obj)  -> /Game/Gaia/Meshes/Creatures
  3. Import des meshs de vegetation L-system (SourceArt/Vegetation/*.obj) -> /Game/Gaia/Meshes/Vegetation
  4. Textures Landscape (heightmap 16 bits, masque RGB, humidite) -> /Game/Gaia/Textures + M_GaiaLandscape
  5. Export FBX du kit et de la vegetation -> SourceArt/*/FBX
  6. Niveau /Game/Gaia/Maps/L_Gaia : generateur de monde pose (apercu dans l'editeur), le reste est cree au Play.

Etapes selectionnables : GAIA_SETUP_STEPS=materials,import,landscape,fbx,level (toutes par defaut).

Lancement (editeur ferme) :
  UnrealEditor.exe projgaia.uproject -ExecutePythonScript="<chemin>/Tools/unreal_setup_assets.py" -unattended
ou, editeur ouvert : Tools > Execute Python Script.
"""
import os
import unreal

PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SOURCE_ART = os.path.join(PROJECT_DIR, "SourceArt")
MAT_DIR = "/Game/Gaia/Materials"
CREATURE_DIR = "/Game/Gaia/Meshes/Creatures"
VEGETATION_DIR = "/Game/Gaia/Meshes/Vegetation"
MAP_PATH = "/Game/Gaia/Maps/L_Gaia"
TEX_DIR = "/Game/Gaia/Textures"

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
report = []


def log(msg):
    unreal.log("[GAIA-SETUP] " + msg)
    report.append(msg)


def fresh_material(name):
    path = f"{MAT_DIR}/{name}"
    if eal.does_asset_exist(path):
        # On vide le graphe plutot que de supprimer l'asset : les meshs qui le referencent restent valides.
        mat = eal.load_asset(path)
        mel.delete_all_material_expressions(mat)
        return mat
    return asset_tools.create_asset(name, MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())


def expr(mat, cls, x, y, **props):
    e = mel.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def srgb_to_linear(mat, source, x, y, gamma=2.2):
    power = expr(mat, unreal.MaterialExpressionPower, x, y, const_exponent=gamma)
    mel.connect_material_expressions(source, "", power, "Base")
    return power


def build_terrain_material():
    """Couleur des biomes par sommet (sRGB -> lineaire) modulee par deux bruits monde : grain fin et taches larges."""
    mat = fresh_material("M_GaiaTerrain")
    vc = expr(mat, unreal.MaterialExpressionVertexColor, -1100, -200)
    lin = srgb_to_linear(mat, vc, -850, -200)
    macro = expr(mat, unreal.MaterialExpressionNoise, -1100, 50, scale=0.0012, levels=3,
                 output_min=0.88, output_max=1.08)
    # Grain : deux echelles (taches de ~5 m et ~50 cm) pour que le sol reste vivant en vue rapprochee.
    mid = expr(mat, unreal.MaterialExpressionNoise, -1300, 300, scale=0.006, levels=3,
               output_min=0.72, output_max=1.12)
    fine = expr(mat, unreal.MaterialExpressionNoise, -1300, 500, scale=0.05, levels=2,
                output_min=0.82, output_max=1.06)
    grain = expr(mat, unreal.MaterialExpressionMultiply, -1100, 400)
    mel.connect_material_expressions(mid, "", grain, "A")
    mel.connect_material_expressions(fine, "", grain, "B")
    # Biomasse de la flore : texture dynamique ecrite par le jeu (1 texel = 1 cellule), alpha = intensite.
    overlay = expr(mat, unreal.MaterialExpressionTextureSampleParameter2D, -1100, -500, parameter_name="Overlay",
                   texture=unreal.load_asset("/Engine/EngineResources/DefaultTexture"))
    strength = expr(mat, unreal.MaterialExpressionScalarParameter, -1100, -650, parameter_name="OverlayStrength",
                     default_value=0.0)
    alpha = expr(mat, unreal.MaterialExpressionMultiply, -850, -550)
    mel.connect_material_expressions(overlay, "A", alpha, "A")
    mel.connect_material_expressions(strength, "", alpha, "B")
    mix = expr(mat, unreal.MaterialExpressionLinearInterpolate, -700, -300)
    mel.connect_material_expressions(lin, "", mix, "A")
    mel.connect_material_expressions(overlay, "RGB", mix, "B")
    mel.connect_material_expressions(alpha, "", mix, "Alpha")
    m1 = expr(mat, unreal.MaterialExpressionMultiply, -600, -100)
    mel.connect_material_expressions(mix, "", m1, "A")
    mel.connect_material_expressions(macro, "", m1, "B")
    m2 = expr(mat, unreal.MaterialExpressionMultiply, -400, 0)
    mel.connect_material_expressions(m1, "", m2, "A")
    mel.connect_material_expressions(grain, "", m2, "B")
    mel.connect_material_property(m2, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = expr(mat, unreal.MaterialExpressionConstant, -400, 250, r=0.92)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    spec = expr(mat, unreal.MaterialExpressionConstant, -400, 350, r=0.3)
    mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    log("Materiau M_GaiaTerrain cree")


def build_water_material():
    """Surface de l'eau translucide : couleur et opacite selon l'epaisseur d'eau (DepthFade), reflets du ciel."""
    mat = fresh_material("M_GaiaWater")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    depth = expr(mat, unreal.MaterialExpressionDepthFade, -1000, 0, fade_distance_default=700.0, opacity_default=1.0)
    shallow = expr(mat, unreal.MaterialExpressionConstant3Vector, -1000, -250,
                   constant=unreal.LinearColor(0.03, 0.22, 0.24, 1.0))
    deep = expr(mat, unreal.MaterialExpressionConstant3Vector, -1000, -400,
                constant=unreal.LinearColor(0.005, 0.03, 0.08, 1.0))
    color = expr(mat, unreal.MaterialExpressionLinearInterpolate, -650, -300)
    mel.connect_material_expressions(shallow, "", color, "A")
    mel.connect_material_expressions(deep, "", color, "B")
    mel.connect_material_expressions(depth, "", color, "Alpha")
    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    # Opacite : 0.25 au bord (on voit le sable), 0.88 au large ; le Fresnel rend l'eau plus opaque en vue rasante.
    op = expr(mat, unreal.MaterialExpressionLinearInterpolate, -650, 50)
    op.set_editor_property("const_a", 0.25)
    op.set_editor_property("const_b", 0.88)
    mel.connect_material_expressions(depth, "", op, "Alpha")
    fres = expr(mat, unreal.MaterialExpressionFresnel, -650, 250, exponent=4.0, base_reflect_fraction=0.05)
    op2 = expr(mat, unreal.MaterialExpressionMax, -400, 100)
    mel.connect_material_expressions(op, "", op2, "A")
    mel.connect_material_expressions(fres, "", op2, "B")
    mel.connect_material_property(op2, "", unreal.MaterialProperty.MP_OPACITY)
    rough = expr(mat, unreal.MaterialExpressionConstant, -400, 300, r=0.06)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    spec = expr(mat, unreal.MaterialExpressionConstant, -400, 400, r=0.9)
    mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    log("Materiau M_GaiaWater cree")


def build_vertex_color_material():
    mat = fresh_material("M_GaiaVertexColor")
    vc = expr(mat, unreal.MaterialExpressionVertexColor, -700, -100)
    lin = srgb_to_linear(mat, vc, -450, -100, gamma=1.6)
    mel.connect_material_property(lin, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = expr(mat, unreal.MaterialExpressionConstant, -350, 250, r=0.8)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    log("Materiau M_GaiaVertexColor cree")


def build_creature_material():
    mat = fresh_material("M_GaiaCreature")
    color = expr(mat, unreal.MaterialExpressionVectorParameter, -800, -200,
                 parameter_name="Color", default_value=unreal.LinearColor(1, 1, 1, 1))
    vc = expr(mat, unreal.MaterialExpressionVertexColor, -1000, 50)
    # Occlusion par sommet adoucie : lerp(0.55, 1, AO) pour ne pas noircir les especes sombres.
    ao = expr(mat, unreal.MaterialExpressionLinearInterpolate, -750, 50, const_a=0.55, const_b=1.0)
    mel.connect_material_expressions(vc, "R", ao, "Alpha")
    color_lin = color  # couleurs d'especes/mutations deja choisies pour le rendu
    mult = expr(mat, unreal.MaterialExpressionMultiply, -450, -100)
    mel.connect_material_expressions(color_lin, "", mult, "A")
    mel.connect_material_expressions(ao, "", mult, "B")
    mel.connect_material_property(mult, "", unreal.MaterialProperty.MP_BASE_COLOR)

    # Lisere Fresnel : silhouettes lisibles en vue de dessus (critere "lisibilite visuelle").
    fresnel = expr(mat, unreal.MaterialExpressionFresnel, -800, 300, exponent=3.0, base_reflect_fraction=0.0)
    rim = expr(mat, unreal.MaterialExpressionMultiply, -450, 250)
    mel.connect_material_expressions(fresnel, "", rim, "A")
    mel.connect_material_expressions(color_lin, "", rim, "B")
    rim_strength = expr(mat, unreal.MaterialExpressionMultiply, -250, 250, const_b=0.6)
    mel.connect_material_expressions(rim, "", rim_strength, "A")
    mel.connect_material_property(rim_strength, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    rough = expr(mat, unreal.MaterialExpressionConstant, -450, 450, r=0.55)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    log("Materiau M_GaiaCreature cree (parametre Color)")


def import_folder(src_dir, dest_dir, material_path):
    files = sorted(f for f in os.listdir(src_dir) if f.lower().endswith(".obj"))
    tasks = []
    for f in files:
        t = unreal.AssetImportTask()
        t.set_editor_property("filename", os.path.join(src_dir, f))
        t.set_editor_property("destination_path", dest_dir)
        t.set_editor_property("destination_name", os.path.splitext(f)[0])
        t.set_editor_property("automated", True)
        t.set_editor_property("replace_existing", True)
        t.set_editor_property("save", False)
        tasks.append(t)
    asset_tools.import_asset_tasks(tasks)

    material = eal.load_asset(material_path)
    for f in files:
        name = os.path.splitext(f)[0]
        path = f"{dest_dir}/{name}"
        mesh = eal.load_asset(path)
        if not isinstance(mesh, unreal.StaticMesh):
            log(f"ECHEC import {f}")
            continue
        for i in range(mesh.get_num_sections(0)):
            mesh.set_material(i, material)
        box = mesh.get_bounding_box()
        mn, mx = box.min, box.max
        log(f"{name}: X[{mn.x:.0f},{mx.x:.0f}] Y[{mn.y:.0f},{mx.y:.0f}] Z[{mn.z:.0f},{mx.z:.0f}] "
            f"tris={mesh.get_num_triangles(0)}")
        eal.save_loaded_asset(mesh)

    # Les materiaux generes automatiquement par l'import (OBJ sans .mtl) ne servent a rien.
    for asset in eal.list_assets(dest_dir, recursive=True, include_folder=False):
        data = eal.find_asset_data(asset)
        if data.asset_class_path.asset_name in ("Material", "MaterialInstanceConstant"):
            eal.delete_asset(asset)


def build_level():
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if eal.does_asset_exist(MAP_PATH):
        les.load_level(MAP_PATH)
    else:
        les.new_level(MAP_PATH)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    gen_class = unreal.load_class(None, "/Script/projgaia.GaiaWorldGenerator")
    if not any(a.get_class() == gen_class for a in eas.get_all_level_actors()):
        gen = eas.spawn_actor_from_class(gen_class, unreal.Vector(0, 0, 0))
        gen.set_actor_label("GaiaWorldGenerator")
        log("Generateur de monde pose dans le niveau")
    # Regenere le monde de l'apercu editeur avec le materiau terrain courant (le maillage est serialise dans le niveau).
    terrain_mat = unreal.load_asset(f"{MAT_DIR}/M_GaiaTerrain")
    for gen in [a for a in eas.get_all_level_actors() if a.get_class() == gen_class]:
        if terrain_mat:
            gen.set_editor_property("terrain_material", terrain_mat)
        gen.generate()
        log(f"Monde de l'apercu regenere ({gen.get_actor_label()})")
    add_level_lighting(eas)
    les.save_current_level()
    log(f"Niveau {MAP_PATH} enregistre")


def add_level_lighting(eas):
    """Enregistre soleil, ciel, lumiere d'ambiance, brouillard et exposition dans le niveau.

    Memes reglages que AGaiaGameMode::EnsureEnvironment, qui ne cree ces acteurs en jeu
    que s'ils manquent : sans eux, le viewport de l'editeur reste noir.
    """
    actors = eas.get_all_level_actors()

    def has(cls):
        return any(isinstance(a, cls) for a in actors)

    movable = unreal.ComponentMobility.MOVABLE
    if not has(unreal.DirectionalLight):
        sun = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 10000), unreal.Rotator(0.0, -36.0, 128.0))
        sun.set_actor_label("Gaia_Soleil")
        comp = sun.get_component_by_class(unreal.DirectionalLightComponent)
        comp.set_mobility(movable)
        comp.set_intensity(9.0)
        comp.set_light_color(unreal.LinearColor(1.0, 0.95, 0.86, 1.0))
        comp.set_editor_property("atmosphere_sun_light", True)
        log("Soleil ajoute au niveau")
    if not has(unreal.SkyAtmosphere):
        eas.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0)).set_actor_label("Gaia_Ciel")
        log("Atmosphere ajoutee au niveau")
    if not has(unreal.SkyLight):
        sky = eas.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 5000))
        sky.set_actor_label("Gaia_LumiereCiel")
        comp = sky.get_component_by_class(unreal.SkyLightComponent)
        comp.set_mobility(movable)
        comp.set_editor_property("real_time_capture", True)
        log("Lumiere du ciel ajoutee au niveau")
    if not has(unreal.ExponentialHeightFog):
        fog = eas.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 0))
        fog.set_actor_label("Gaia_Brume")
        comp = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
        comp.set_fog_density(0.0018)
        comp.set_fog_height_falloff(0.35)
        comp.set_start_distance(6000.0)
        comp.set_fog_inscattering_color(unreal.LinearColor(0.32, 0.45, 0.62, 1.0))
        log("Brume ajoutee au niveau")
    if not has(unreal.PostProcessVolume):
        ppv = eas.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
        ppv.set_actor_label("Gaia_Exposition")
        ppv.set_editor_property("unbound", True)
        st = ppv.get_editor_property("settings")
        for name, value in [
            ("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL),
            ("auto_exposure_apply_physical_camera_exposure", False),
            ("auto_exposure_bias", -1.5),
            ("vignette_intensity", 0.3),
            ("color_saturation", unreal.Vector4(1.08, 1.08, 1.08, 1.0)),
            ("color_contrast", unreal.Vector4(1.06, 1.06, 1.06, 1.0)),
            ("ambient_occlusion_intensity", 0.6),
            ("bloom_intensity", 0.35),
            ("motion_blur_amount", 0.0),
        ]:
            st.set_editor_property("override_" + name, True)
            st.set_editor_property(name, value)
        ppv.set_editor_property("settings", st)
        log("Volume d'exposition ajoute au niveau")


def import_landscape_textures(world_dir):
    """Heightmap 16 bits + masque RGB des biomes (R sable/desert, G vegetation, B roche/neige) en textures."""
    if not os.path.isdir(world_dir):
        log(f"Pas d'export de monde dans {world_dir} : textures Landscape ignorees")
        return False
    eal.make_directory(TEX_DIR)
    tasks = []
    for src, name in (("heightmap_16bit.png", "T_Gaia_Heightmap"), ("biome_mask_rgb.png", "T_Gaia_BiomeMask"),
                      ("moisture.png", "T_Gaia_Moisture")):
        t = unreal.AssetImportTask()
        t.set_editor_property("filename", os.path.join(world_dir, src))
        t.set_editor_property("destination_path", TEX_DIR)
        t.set_editor_property("destination_name", name)
        t.set_editor_property("automated", True)
        t.set_editor_property("replace_existing", True)
        tasks.append(t)
    asset_tools.import_asset_tasks(tasks)
    for name in ("T_Gaia_Heightmap", "T_Gaia_BiomeMask", "T_Gaia_Moisture"):
        tex = eal.load_asset(f"{TEX_DIR}/{name}")
        if tex:
            tex.set_editor_property("srgb", False)  # donnees, pas des couleurs
            tex.set_editor_property("compression_settings",
                                    unreal.TextureCompressionSettings.TC_MASKS if name == "T_Gaia_BiomeMask"
                                    else unreal.TextureCompressionSettings.TC_GRAYSCALE)
            eal.save_loaded_asset(tex)
            log(f"Texture {name} importee")
    return True


def build_landscape_material():
    """Landscape Material : recolore un Landscape importe depuis heightmap_16bit.png a l'aide du masque RGB."""
    mat = fresh_material("M_GaiaLandscape")
    coords = expr(mat, unreal.MaterialExpressionLandscapeLayerCoords, -1300, 0)
    size = expr(mat, unreal.MaterialExpressionScalarParameter, -1300, 150, parameter_name="SizeQuads", default_value=127.0)
    uv = expr(mat, unreal.MaterialExpressionDivide, -1100, 50)
    mel.connect_material_expressions(coords, "", uv, "A")
    mel.connect_material_expressions(size, "", uv, "B")
    mask = expr(mat, unreal.MaterialExpressionTextureSampleParameter2D, -900, 50, parameter_name="BiomeMask",
                texture=eal.load_asset(f"{TEX_DIR}/T_Gaia_BiomeMask"),
                sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    mel.connect_material_expressions(uv, "", mask, "UVs")

    def color_param(name, rgb, y):
        return expr(mat, unreal.MaterialExpressionVectorParameter, -900, y, parameter_name=name,
                    default_value=unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1))
    water = color_param("Eau", (0.004, 0.03, 0.09), -450)
    sand = color_param("Sable_R", (0.55, 0.42, 0.18), -350)
    veg = color_param("Vegetation_G", (0.06, 0.22, 0.04), -250)
    rock = color_param("Roche_B", (0.25, 0.23, 0.22), -150)
    current = water
    for i, (col, channel) in enumerate(((sand, "R"), (veg, "G"), (rock, "B"))):
        lerp_node = expr(mat, unreal.MaterialExpressionLinearInterpolate, -600 + i * 150, -300)
        mel.connect_material_expressions(current, "", lerp_node, "A")
        mel.connect_material_expressions(col, "", lerp_node, "B")
        mel.connect_material_expressions(mask, channel, lerp_node, "Alpha")
        current = lerp_node
    noise = expr(mat, unreal.MaterialExpressionNoise, -400, 200, scale=0.0025, levels=4, output_min=0.8, output_max=1.1)
    mult = expr(mat, unreal.MaterialExpressionMultiply, -150, -100)
    mel.connect_material_expressions(current, "", mult, "A")
    mel.connect_material_expressions(noise, "", mult, "B")
    mel.connect_material_property(mult, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = expr(mat, unreal.MaterialExpressionConstant, -150, 150, r=0.9)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    log("Materiau M_GaiaLandscape cree (masque RGB des biomes)")


def export_fbx(content_dir, out_dir):
    """Exporte les meshs du kit en FBX (livrable : morceaux de creatures en fbx, rig commun)."""
    os.makedirs(out_dir, exist_ok=True)
    count = 0
    for asset in eal.list_assets(content_dir, recursive=False, include_folder=False):
        mesh = eal.load_asset(asset)
        if not isinstance(mesh, unreal.StaticMesh):
            continue
        task = unreal.AssetExportTask()
        task.set_editor_property("object", mesh)
        task.set_editor_property("filename", os.path.join(out_dir, mesh.get_name() + ".fbx"))
        task.set_editor_property("automated", True)
        task.set_editor_property("prompt", False)
        task.set_editor_property("replace_identical", True)
        task.set_editor_property("exporter", unreal.StaticMeshExporterFBX())
        if unreal.Exporter.run_asset_export_task(task):
            count += 1
    log(f"{count} FBX exportes dans {out_dir}")


def main():
    steps = os.environ.get("GAIA_SETUP_STEPS", "materials,import,landscape,fbx,level").split(",")
    for d in (MAT_DIR, CREATURE_DIR, VEGETATION_DIR, "/Game/Gaia/Maps"):
        eal.make_directory(d)
    if "materials" in steps:
        build_terrain_material()
        build_water_material()
        build_vertex_color_material()
        build_creature_material()
    if "import" in steps:
        import_folder(os.path.join(SOURCE_ART, "Creatures"), CREATURE_DIR, f"{MAT_DIR}/M_GaiaCreature")
        import_folder(os.path.join(SOURCE_ART, "Vegetation"), VEGETATION_DIR, f"{MAT_DIR}/M_GaiaVertexColor")
    if "landscape" in steps:
        world_dir = os.environ.get("GAIA_WORLD_EXPORT", os.path.join("Docs", "data", "World_Pangee_temperee_2024"))
        if not os.path.isabs(world_dir):
            world_dir = os.path.join(PROJECT_DIR, world_dir)  # relatif au projet, pas au dossier de l'editeur
        if import_landscape_textures(world_dir):
            build_landscape_material()
    if "fbx" in steps:
        export_fbx(CREATURE_DIR, os.path.join(SOURCE_ART, "Creatures", "FBX"))
        export_fbx(VEGETATION_DIR, os.path.join(SOURCE_ART, "Vegetation", "FBX"))
    if "level" in steps:
        build_level()
    with open(os.path.join(PROJECT_DIR, "Saved", "gaia_setup_report.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(report))


try:
    main()
except Exception as exc:  # le rapport indique l'etape fautive
    log(f"ERREUR : {exc!r}")
    with open(os.path.join(PROJECT_DIR, "Saved", "gaia_setup_report.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(report))
    raise
finally:
    if os.environ.get("GAIA_SETUP_QUIT") == "1":
        unreal.SystemLibrary.quit_editor()
