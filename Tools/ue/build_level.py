# Builds /Game/Maps/L_Factory and /Game/Maps/L_MainMenu from the imported assets. Safe to re-run.
# All layout coordinates are Blender world meters (X east, Y north, Z up), as in SourceArt/Env/*/JOB.md.
import sys, os, math, json, unreal
unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous(["/Game"], True)
sys.path.append(os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Tools", "ue"))
from sm_import import eal, log, PROJ, SRC

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
mel = unreal.MaterialEditingLibrary
report = []


# ── Coordinates ───────────────────────────────────────────────────────────────
def V(x, y, z=0.0):
    """Blender meters -> UE centimeters (Y flips)."""
    return unreal.Vector(x * 100.0, -y * 100.0, z * 100.0)


def YAW(blender_yaw_deg):
    """Blender yaw (CCW from above, prop front = -Y) -> UE rotator."""
    return unreal.Rotator(roll=0.0, pitch=0.0, yaw=-blender_yaw_deg)


def FACE(dx, dy):
    """UE yaw for a character facing the Blender direction (dx, dy)."""
    return unreal.Rotator(roll=0.0, pitch=0.0, yaw=math.degrees(math.atan2(-dy, dx)))


def look_rot(src, dst):
    d = [dst[0] - src[0], -(dst[1] - src[1]), dst[2] - src[2]]
    yaw = math.degrees(math.atan2(d[1], d[0]))
    pitch = math.degrees(math.atan2(d[2], math.hypot(d[0], d[1])))
    return unreal.Rotator(roll=0.0, pitch=pitch, yaw=yaw)


def mesh(stage, name):
    path = "/Game/Env/%s/%s/%s.%s" % (stage, name, name, name)
    a = unreal.load_asset(path)
    if isinstance(a, unreal.StaticMesh):
        return a
    report.append("MISSING mesh " + path)
    return None


def T(loc=(0, 0, 0), rot=(0, 0, 0), scale=(1, 1, 1)):
    """UE relative transform from UE cm / (roll, pitch, yaw)."""
    return unreal.Transform(unreal.Vector(*loc), unreal.Rotator(roll=rot[0], pitch=rot[1], yaw=rot[2]), unreal.Vector(*scale))


def spawn(cls, loc, rot=None, label=None, folder=None):
    a = eas.spawn_actor_from_class(cls, loc, rot or unreal.Rotator())
    if label:
        a.set_actor_label(label)
    if folder:
        a.set_folder_path(folder)
    return a


# ── Level ─────────────────────────────────────────────────────────────────────
if not eal.does_directory_exist("/Game/Maps"):
    eal.make_directory("/Game/Maps")
def fresh_level(path):
    """Open (or create) a map and clear it; deleting a loaded startup map is refused by the editor."""
    if eal.does_asset_exist(path):
        les.load_level(path)
        for a in eas.get_all_level_actors():
            if isinstance(a, unreal.NavMeshBoundsVolume) or not isinstance(a, (unreal.WorldSettings, unreal.Brush)):
                eas.destroy_actor(a)
    else:
        les.new_level(path)


fresh_level("/Game/Maps/L_Factory")
world = unreal.EditorLevelLibrary.get_editor_world()

# Rooms (modeled in world space).
ROOMS = [("Stage1_BreakRoom", "SM_BreakRoom"), ("Stage2_Packing", "SM_PackingFloor"),
         ("Stage3_Kettle", "SM_KettleRoom"), ("Stage4_Control", "SM_ControlRoom")]
# World-space set dressing and signage passes (only if imported).
for n in range(1, 5):
    for stage, name in (("Stage9_Dressing", "SM_Dressing_S%d" % n), ("Stage8_SignsAndLife", "SM_Signs_S%d" % n)):
        if eal.does_asset_exist("/Game/Env/%s/%s/%s" % (stage, name, name)):
            ROOMS.append((stage, name))
for stage, name in ROOMS:
    m = mesh(stage, name)
    if m:
        a = spawn(unreal.StaticMeshActor, unreal.Vector(0, 0, 0), label=name, folder="Rooms")
        a.static_mesh_component.set_static_mesh(m)
        a.static_mesh_component.set_mobility(unreal.ComponentMobility.STATIC)
        a.static_mesh_component.set_collision_profile_name("NoCollision")


# ── Interactables ─────────────────────────────────────────────────────────────
def foley(name):
    path = "/Game/Audio/SFX/SFX_" + name
    return unreal.load_asset(path) if eal.does_asset_exist(path) else None


def interactable(iid, at, yaw, body=None, moving=None, moving_at=None, off=None, on=None, stand=None, stand_face=None,
                 cls=None, folder="Props", move_time=0.6, spin=None, light=None, light_off=None, light_on=None, locked=False):
    a = spawn(cls or unreal.SMInteractable, V(*at), YAW(yaw), label=iid, folder=folder)
    a.set_editor_property("interact_id", iid)
    if body:
        a.body.set_static_mesh(body)
        a.body.set_collision_profile_name("NoCollision")
    if moving:
        a.moving_part.set_static_mesh(moving)
        a.moving_part.set_collision_profile_name("NoCollision")
        base = T()
        if moving_at is not None:
            # moving_at is a Blender world point: express it in the actor's local frame.
            w = V(*moving_at)
            local = a.get_actor_transform().inverse_transform_location(w)
            base = T((local.x, local.y, local.z))
        offt = off or base
        ont = on or offt
        a.set_editor_property("off_transform", offt)
        a.set_editor_property("on_transform", ont)
        a.moving_part.set_relative_transform(offt, False, False)
    a.set_editor_property("move_duration", move_time)
    if spin:
        a.set_editor_property("spin_degrees", spin[0])
        a.set_editor_property("spin_axis", unreal.Vector(*spin[1]))
    if light is not None:
        local = a.get_actor_transform().inverse_transform_location(V(*light))
        a.status_light.set_relative_location(local, False, False)
    if light_off:
        a.set_editor_property("off_color", unreal.LinearColor(*light_off))
    if light_on:
        a.set_editor_property("on_color", unreal.LinearColor(*light_on))
    a.set_editor_property("b_locked", locked) if hasattr(a, "b_locked") else a.set_editor_property("locked", locked)
    if moving or iid in ("keypad", "alarm_panel"):
        cue = {"keypad": "Keypad", "alarm_panel": "Keypad", "lever_red": "Steam", "shutter": "Shutter"}.get(iid, "Latch")
        a.set_editor_property("on_sound", foley(cue))
        a.set_editor_property("off_sound", foley("Latch"))
        a.set_editor_property("fail_sound", foley("Deny"))
    if stand:
        sp = a.stand_point
        sp.set_world_location(V(stand[0], stand[1], 0.02), False, False)
        f = stand_face or (at[0] - stand[0], at[1] - stand[1])
        sp.set_world_rotation(FACE(*f), False, False)
    return a


S1, S2, S3, S4 = "Stage1_BreakRoom", "Stage2_Packing", "Stage3_Kettle", "Stage4_Control"
door = mesh(S1, "SM_Door_Industrial")

# Stage 1 — break room
interactable("couch", (3.0, 2.5, 0), 0, body=mesh(S1, "SM_Couch"), stand=(3.0, 1.85))
interactable("door_packing", (7.9, 0.575, 0), 0, moving=door, off=T(rot=(0, 0, 90)), on=T(rot=(0, 0, 0)),
             stand=(7.15, 0.0), stand_face=(1, 0), move_time=0.9)
interactable("vending", (6.5, -2.6, 0), 0, stand=(6.62, -1.3), stand_face=(0, -1))

# Stage 2 — packing floor
interactable("keypad", (21.8, 1.95, 1.4), -90, body=mesh(S2, "SM_Keypad"), stand=(21.1, 1.95), stand_face=(1, 0),
             light=(21.77, 1.95, 1.5), light_off=(1, 0.02, 0.01, 1), light_on=(0.05, 1, 0.1, 1))
interactable("door_kitchen", (21.9, 3.575, 0), 0, moving=door, off=T(rot=(0, 0, 90)), on=T(rot=(0, 0, 0)),
             stand=(21.15, 3.0), stand_face=(1, 0), move_time=0.9, locked=True)
interactable("whiteboard", (12.0, -4.8, 1.55), 180, body=mesh(S2, "SM_Whiteboard"), stand=(12.0, -4.36), stand_face=(0, -1))

# Stage 3 — kettle room
interactable("lever_panel", (31.0, -4.81, 1.3), 180, body=mesh(S3, "SM_LeverPanel_Base"), stand=(31.0, -3.9), stand_face=(0, -1))
for color, x in (("red", 31.42), ("blue", 31.0), ("yellow", 30.58)):
    interactable("lever_" + color, (x, -4.655, 1.228), 180, moving=mesh(S3, "SM_Lever_" + color.capitalize()),
                 off=T(), on=T(rot=(-70, 0, 0)), stand=(31.0, -3.9), stand_face=(0, -1), move_time=0.35, folder="Props/Levers")
interactable("shutter", (33.9, -3.0, 0), -90, moving=mesh(S3, "SM_RollingShutter"), off=T(),
             on=T(loc=(0, 0, 285), scale=(1, 1, 0.06)), stand=(33.0, -3.0), stand_face=(1, 0), move_time=3.0)
interactable("steam_vent", (29.4, -4.24, 1.8), 0, light=(29.4, -4.0, 1.8), light_off=(0, 0, 0, 1), light_on=(1, 0.95, 0.9, 1))
interactable("taffy", (23.4, -3.9, 0), 0)

# Stage 4 — control room
interactable("desk_drawer", (37.5, -5.42, 0), 0, body=mesh(S4, "SM_Desk"), moving=mesh(S4, "SM_Desk_Drawer"),
             off=T(loc=(0, -6, 57.9)), on=T(loc=(0, -42, 57.9)), stand=(37.5, -4.6), stand_face=(0, -1))
interactable("alarm_key", (37.27, -5.26, 0.768), 0, body=mesh(S4, "SM_AlarmKey"))
interactable("breaker", (40.8, -4.5, 1.4), -90, body=mesh(S4, "SM_BreakerBox"), moving=mesh(S4, "SM_BreakerBox_Handle"),
             moving_at=(40.49, -4.69, 1.4), stand=(39.9, -4.5), stand_face=(1, 0), move_time=0.5)
interactable("alarm_panel", (36.5, -0.2, 1.45), 0, body=mesh(S4, "SM_AlarmPanel"), stand=(36.5, -1.0), stand_face=(0, 1),
             light=(36.61, -0.45, 1.297), light_off=(1, 0.3, 0.02, 1), light_on=(0.05, 1, 0.15, 1))
interactable("valve", (40.7, -1.6, 0), -90, body=mesh(S4, "SM_SprinklerValve"), moving=mesh(S4, "SM_SprinklerValve_Wheel"),
             moving_at=(40.41, -1.6, 1.2), stand=(39.8, -1.6), stand_face=(1, 0), move_time=3.0, spin=(1080, (0, 1, 0)))

# Breaker handle: flip from down to up (rotation about the box's horizontal axis).
for a in eas.get_all_level_actors():
    if a.get_actor_label() == "breaker":
        off = a.get_editor_property("off_transform")
        on = unreal.Transform(off.translation, unreal.Rotator(roll=180.0, pitch=0.0, yaw=0.0), off.scale3d)
        a.set_editor_property("on_transform", on)

# Phones (same wall phone in every stage).
pbase, precv = mesh(S1, "SM_WallPhone_Base"), mesh(S1, "SM_WallPhone_Receiver")
PHONES = [("phone_1", (0.2, -1.4, 1.45), 90, (0.85, -1.4)),
          ("phone_2", (15.0, 4.8, 1.45), 0, (15.0, 4.1)),
          ("phone_3", (22.2, 1.6, 1.45), 90, (22.85, 1.6)),
          ("phone_4", (34.2, -1.2, 1.45), 90, (34.85, -1.2))]
for pid, at, yaw, stand in PHONES:
    ph = interactable(pid, at, yaw, cls=unreal.SMPhone, body=pbase, moving=precv, off=T(loc=(-3.4, 8.6, 0)),
                      stand=stand, folder="Phones", light=None)
    ph.set_editor_property("ring_sound", foley("PhoneRing"))
    ph.status_light.set_relative_location(unreal.Vector(0, 6, 9), False, False)


# ── Waypoints ─────────────────────────────────────────────────────────────────
WAYPOINTS = {
    "s1_start": ((3.0, 2.38), (0, -1)), "s1_couch": ((3.0, 1.6), (0, 1)), "s1_vending": ((6.62, -1.3), (0, -1)),
    "s1_lockers": ((6.4, 2.1), (0, 1)), "s1_kitchen": ((1.55, -1.5), (0, -1)),
    "s2_entry": ((9.0, 0.0), (1, 0)), "s2_conveyor": ((15.0, -0.6), (0, -1)), "s2_boxes": ((18.0, 1.0), (0, -1)),
    "s2_clock": ((8.95, -2.15), (0, -1)), "s2_beans": ((14.0, 1.4), (1, 0)),
    "s3_entry": ((22.9, 3.0), (1, 0)), "s3_kettle": ((25.5, 0.3), (0, -1)), "s3_taffy": ((24.3, -2.4), (-1, -1)),
    "s3_steam": ((29.4, -3.5), (0, -1)),
    "s4_entry": ((34.9, -3.0), (1, 0)), "s4_portrait": ((38.0, -1.2), (0, 1)), "s4_screens": ((39.6, -1.0), (0, 1)),
    "s4_gascan": ((35.9, -4.9), (-1, -1)),
}
for wid, (p, f) in WAYPOINTS.items():
    w = spawn(unreal.SMWaypoint, V(p[0], p[1], 0.05), FACE(*f), label=wid, folder="Waypoints")
    w.set_editor_property("waypoint_id", wid)


# ── CCTV post-process material ────────────────────────────────────────────────
def cctv_material():
    path = "/Game/Materials/PP_CCTV"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset("PP_CCTV", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    mat.set_editor_property("blendable_location", unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING)
    st = mel.create_material_expression(mat, unreal.MaterialExpressionSceneTexture, -600, 0)
    st.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    uv = mel.create_material_expression(mat, unreal.MaterialExpressionScreenPosition, -600, 200)
    tm = mel.create_material_expression(mat, unreal.MaterialExpressionTime, -600, 300)
    cu = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -200, 0)
    cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    inputs = []
    for n in ("Scene", "UV", "T"):
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        inputs.append(ci)
    cu.set_editor_property("inputs", inputs)
    cu.set_editor_property("code", r'''
float2 uv = UV;
float2 c = uv - 0.5;
float r2 = dot(c, c);
uv = 0.5 + c * (1.0 + 0.06 * r2);                       // slight barrel (cheap CCTV lens)
float jitter = (frac(sin(floor(T * 24.0) * 91.7) * 43758.5) - 0.5) * 0.0012;
uv.x += jitter * step(0.985, frac(uv.y * 3.0 + T * 0.35)); // occasional tracking wobble
float edge = step(0.0, uv.x) * step(uv.x, 1.0) * step(0.0, uv.y) * step(uv.y, 1.0);
float3 col = SceneTextureLookup(ViewportUVToSceneTextureUV(uv, 14), 14, false).rgb;
float lum = dot(col, float3(0.299, 0.587, 0.114));
col = lerp(lum.xxx, col, 0.55);                           // muted (not washed-out) colour
col *= float3(0.96, 1.0, 0.98);                           // faint cool tint
col = saturate((col - 0.015) * 1.06);                     // slightly crushed blacks
float scan = 0.97 + 0.03 * sin(uv.y * 1080.0 * 3.14159);
float n = frac(sin(dot(uv * (T + 1.7), float2(12.9898, 78.233))) * 43758.5453);
float roll = 0.03 * smoothstep(0.0, 0.08, abs(frac(uv.y - T * 0.07) - 0.5) < 0.04 ? 0.08 : 0.0);
col = col * scan + (n - 0.5) * 0.035 + roll * 0.5;
col *= 1.0 - smoothstep(0.2, 0.6, r2) * 0.5;             // vignette
return max(col, 0) * edge;
''')
    mel.connect_material_expressions(st, "Color", cu, "Scene")
    mel.connect_material_expressions(uv, "ViewportUV", cu, "UV")
    mel.connect_material_expressions(tm, "", cu, "T")
    mel.connect_material_property(cu, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


pp = cctv_material()


# ── Cameras ───────────────────────────────────────────────────────────────────
CAMS = [
    ("s1_cam1", "BREAK ROOM", (7.7, -2.7, 2.8), (2.0, 1.5, 0.8)),
    ("s1_cam2", "BREAK ROOM", (0.3, 2.7, 2.8), (7.0, -0.5, 1.0)),
    ("s2_cam1", "PACKING", (8.4, -4.6, 5.0), (16.0, 2.0, 0.5)),
    ("s2_cam2", "PACKING", (13.0, 4.75, 3.6), (12.0, -5.0, 1.5)),
    ("s2_cam3", "PACKING", (20.0, -1.6, 3.0), (21.9, 2.4, 1.3)),
    ("s3_cam1", "KETTLE", (22.4, -4.6, 5.5), (29.0, 2.0, 1.0)),
    ("s3_cam2", "KETTLE", (33.6, 4.6, 4.0), (30.5, -4.5, 1.2)),
    ("s3_cam3", "KETTLE", (28.4, -2.4, 2.6), (31.0, -4.8, 1.3)),
    ("s4_cam1", "CONTROL", (34.4, -0.4, 2.9), (39.0, -4.0, 1.0)),
    ("s4_cam2", "CONTROL", (40.6, -5.6, 2.9), (35.5, -1.0, 1.2)),
]
for cid, label, at, target in CAMS:
    cam = spawn(unreal.SMSecurityCamera, V(*at), look_rot(at, target), label=cid, folder="Cameras")
    cam.set_editor_property("camera_id", cid)
    cam.set_editor_property("label", label)
    cc = cam.camera
    cc.set_editor_property("field_of_view", 88.0)
    ps = cc.get_editor_property("post_process_settings")
    ps.set_editor_property("override_auto_exposure_method", True)
    ps.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
    ps.set_editor_property("override_auto_exposure_bias", True)
    ps.set_editor_property("auto_exposure_bias", 10.5)
    ps.set_editor_property("override_motion_blur_amount", True)
    ps.set_editor_property("motion_blur_amount", 0.0)
    ps.set_editor_property("override_bloom_intensity", True)
    ps.set_editor_property("bloom_intensity", 0.9)
    ps.set_editor_property("override_film_grain_intensity", True)
    ps.set_editor_property("film_grain_intensity", 0.12)
    wb = unreal.WeightedBlendables()
    wbl = unreal.WeightedBlendable()
    wbl.set_editor_property("weight", 1.0)
    wbl.set_editor_property("object", pp)
    wb.set_editor_property("array", [wbl])
    ps.set_editor_property("weighted_blendables", wb)
    cc.set_editor_property("post_process_settings", ps)
    cc.set_editor_property("post_process_blend_weight", 1.0)


# ── Lights ────────────────────────────────────────────────────────────────────
def rect_light(at, intensity, color=(0.85, 0.95, 1.0), size=(120, 25), tags=(), folder="Lights"):
    l = spawn(unreal.RectLight, V(*at), unreal.Rotator(roll=0, pitch=-90, yaw=0), folder=folder)
    c = l.get_component_by_class(unreal.RectLightComponent)
    c.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
    c.set_intensity(intensity)
    c.set_light_color(unreal.LinearColor(color[0], color[1], color[2], 1))
    c.set_editor_property("source_width", size[0])
    c.set_editor_property("source_height", size[1])
    c.set_editor_property("attenuation_radius", 1000)
    c.set_mobility(unreal.ComponentMobility.MOVABLE)
    l.tags = [unreal.Name(t) for t in tags]
    return l


def point_light(at, intensity, color, radius=500, tags=(), shadows=True):
    l = spawn(unreal.PointLight, V(*at), folder="Lights")
    c = l.get_component_by_class(unreal.PointLightComponent)
    c.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
    c.set_intensity(intensity)
    c.set_light_color(unreal.LinearColor(color[0], color[1], color[2], 1))
    c.set_editor_property("attenuation_radius", radius)
    c.set_cast_shadows(shadows)
    c.set_mobility(unreal.ComponentMobility.MOVABLE)
    l.tags = [unreal.Name(t) for t in tags]
    return l


# Night: a few tubes left on, practical glows.
rect_light((2.4, 0.0, 2.92), 60)
flicker_tubes = [rect_light((5.8, 0.6, 2.92), 35, color=(0.8, 0.95, 0.85))]
point_light((6.5, -2.2, 1.6), 25, (1.0, 0.55, 0.75), 380)           # vending glow
def spot_light(at, intensity, color=(1.0, 0.95, 0.85), outer=58, radius=1400, tags=()):
    l = spawn(unreal.SpotLight, V(*at), unreal.Rotator(roll=0, pitch=-90, yaw=0), folder="Lights")
    c = l.get_component_by_class(unreal.SpotLightComponent)
    c.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
    c.set_intensity(intensity)
    c.set_light_color(unreal.LinearColor(color[0], color[1], color[2], 1))
    c.set_editor_property("outer_cone_angle", outer)
    c.set_editor_property("inner_cone_angle", outer * 0.45)
    c.set_editor_property("attenuation_radius", radius)
    c.set_editor_property("source_radius", 6)
    c.set_mobility(unreal.ComponentMobility.MOVABLE)
    l.tags = [unreal.Name(t) for t in tags]
    return l


# Packing floor: one spot just under each pendant bulb (positions from Stage2 build.py).
for x in (10.3, 13.4, 16.6, 19.8):
    for y in (-2.55, 2.1):
        if x == 10.3 and y < 0:
            continue
        spot_light((x, y, 3.98), 55, color=(0.85, 0.93, 1.0))
point_light((21.5, 3.0, 2.5), 10, (1.0, 0.1, 0.05), 350, shadows=False)  # exit sign
# Kettle room: fluorescent fixtures at x 24/28/32, y +-2.65, tubes at z ~6.07.
for x in (24.0, 28.0, 32.0):
    for y in (-2.65, 2.65):
        l = rect_light((x, y, 6.0), 45, color=(0.85, 1.0, 0.95), size=(190, 20))
        if (x, y) == (32.0, 2.65):
            flicker_tubes.append(l)
point_light((25.5, -2.0, 2.2), 30, (1.0, 0.55, 0.2), 600)           # warm kettle glow
point_light((31.0, -3.6, 2.2), 25, (1.0, 0.85, 0.6), 450)           # over the lever panel
point_light((35.0, -3.0, 2.9), 30, (1.0, 0.08, 0.04), 900, tags=("PowerOff",))   # red emergency
for x in (35.8, 39.2):
    for y in (-1.5, -4.5):
        rect_light((x, y, 3.05), 40, size=(120, 50), tags=("PowerOn",))
point_light((39.6, -0.5, 1.6), 12, (0.6, 0.85, 1.0), 300, tags=("PowerOn",), shadows=False)  # CRT glow
# Low ambient so nothing is pitch black.
sky = spawn(unreal.SkyLight, V(20, 0, 8), folder="Lights")
skc = sky.get_component_by_class(unreal.SkyLightComponent)
skc.set_editor_property("source_type", unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
skc.set_intensity(0.15)
skc.set_light_color(unreal.LinearColor(0.35, 0.4, 0.5, 1))
skc.set_mobility(unreal.ComponentMobility.MOVABLE)
skc.set_editor_property("lower_hemisphere_is_black", False)
ppv = spawn(unreal.PostProcessVolume, V(20, 0, 3), folder="Lights")
ppv.set_editor_property("unbound", True)
pps = ppv.get_editor_property("settings")
pps.set_editor_property("override_auto_exposure_method", True)
pps.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
pps.set_editor_property("override_auto_exposure_bias", True)
pps.set_editor_property("auto_exposure_bias", 10.5)
ppv.set_editor_property("settings", pps)


# ── Ambient life ──────────────────────────────────────────────────────────────
def dust_material():
    path = "/Game/Materials/M_DustMote"
    if eal.does_asset_exist(path):
        return
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_DustMote", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    e = mel.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -400, 0)
    e.set_editor_property("constant", unreal.LinearColor(0.9, 0.85, 0.7, 1))
    mel.connect_material_property(e, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    eal.save_loaded_asset(m)


dust_material()
for at, ext in [((2.4, 0.0, 1.6), (180, 120, 120)), ((13.4, 2.1, 2.0), (90, 90, 190)), ((16.6, -2.55, 2.0), (90, 90, 190)),
                ((19.8, 2.1, 2.0), (90, 90, 190)), ((28.0, -2.65, 3.0), (180, 90, 280)), ((37.5, -3.0, 1.6), (200, 120, 120))]:
    d = spawn(unreal.SMDustMotes, V(*at), label="DustMotes", folder="Ambient")
    d.set_editor_property("extent", unreal.Vector(*ext))
for l in flicker_tubes:
    f = spawn(unreal.SMFlicker, l.get_actor_location(), label="Flicker", folder="Ambient")
    f.set_editor_property("target_light", l)

# Break-room wall clock (left of the Packing Floor door) shows the real time. Face normal points -X (into the room).
spawn(unreal.SMWallClock, V(7.686, 1.25, 2.13), YAW(180), label="WallClock", folder="Ambient")

# Fans, flies and the mouse use Astra's props and its suggested placements (Stage8_SignsAndLife/export/manifest.json).
life_manifest = os.path.join(SRC, "Env", "Stage8_SignsAndLife", "export", "manifest.json")
if os.path.exists(life_manifest):
    import json
    life = json.load(open(life_manifest, encoding="utf-8")).get("placements", {})
    report.append("life placements: " + ", ".join(life.keys()))
    LIFE = "Stage8_SignsAndLife"
    hubs = {}
    for a in json.load(open(life_manifest, encoding="utf-8")).get("assets", []):
        if "hub" in a.get("points", {}):
            hubs[a["file"][:-4]] = a["points"]["hub"]

    def fan(f, body, blades, label, dps, axis, osc):
        s = spawn(unreal.SMSpinner, V(*f["position"]), YAW(f.get("yawDegrees", 0)), label=label, folder="Ambient")
        s.get_editor_property("body").set_static_mesh(mesh(LIFE, body)); s.get_editor_property("rotor").set_static_mesh(mesh(LIFE, blades))
        h = hubs.get(body, [0, 0, 0])
        s.get_editor_property("rotor").set_relative_location(unreal.Vector(h[0] * 100, -h[1] * 100, h[2] * 100), False, False)
        s.set_editor_property("spin_axis", unreal.Vector(*axis))
        s.set_editor_property("degrees_per_second", dps)
        s.set_editor_property("oscillate_degrees", osc)

    desk = life.get("deskFan")
    for f in (desk if isinstance(desk, list) else [desk] if desk else []):
        fan(f, "SM_DeskFan_Base", "SM_DeskFan_Blades", "DeskFan", 900.0, (0, 1, 0), 30.0)
    for f in life.get("ceilingFans", []):
        fan(f, "SM_CeilingFan_Body", "SM_CeilingFan_Blades", "CeilingFan", 150.0, (0, 0, 1), 0.0)
    for room, run in life.get("mouseRuns", {}).items():
        pts = run["points"] if isinstance(run, dict) else run
        m = spawn(unreal.SMMouse, V(*pts[0]), label="Mouse_%s" % room, folder="Ambient")
        m.get_editor_property("body").set_static_mesh(mesh(LIFE, "SM_Mouse"))
        m.set_editor_property("path", [V(q[0], q[1], 0.0) for q in pts])
        m.set_editor_property("mesh_yaw_offset", -90.0)  # nose is Blender -Y = UE +Y
    fixtures = life.get("lightFixtures", {})
    picks = [("S1", 0), ("S2", 3), ("S2", 6), ("S3", 2), ("S4", 1)]
    for i, (room, idx) in enumerate(picks):
        lst = fixtures.get(room, [])
        if idx < len(lst):
            q = lst[idx]
            fl = spawn(unreal.SMFlies, V(q[0], q[1], q[2] - 0.4), label="Flies", folder="Ambient")
            fl.set_editor_property("count", 2 + i % 3)


# ── Navigation ────────────────────────────────────────────────────────────────
# A continuous collision surface closes seams in the individual tiles and door
# thresholds. Separate actor so it does not depend on imported mesh winding.
floor = spawn(unreal.StaticMeshActor, V(20.5, 0, -0.05), label="WalkSurface", folder="Nav")
floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube.Cube"))
floor.set_actor_scale3d(unreal.Vector(41, 12, .10))
floor.static_mesh_component.set_cast_shadow(False)
floor.set_actor_hidden_in_game(True)
floor.static_mesh_component.set_collision_profile_name("BlockAll")
# Author the walkable aisles independently of the single-piece room meshes.
# Their auto-generated convex hulls can seal off whole rooms. Keep doors open
# to Recast. The action sequencer opens them before asking Fud to cross.
def blocker(i, x, y, w, d):
    a = spawn(unreal.StaticMeshActor, V(x, y, 1.15), label="Solid_%02d" % i, folder="Nav")
    a.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube.Cube"))
    a.set_actor_scale3d(unreal.Vector(w, d, 2.3))
    a.static_mesh_component.set_cast_shadow(False)
    a.set_actor_hidden_in_game(True)
    a.static_mesh_component.set_collision_profile_name("BlockAll")


obstacles = [
    (3, 2.5, 2, .84), (5, -1.99, 1.9, 1.05), (3.53, -1.87, .45, .4),
    (.60, 1.08, .57, 1.01), (1.48, -2.48, 2.1, .65), (6.52, -2.47, 1.25, .87),
    (15, -2.50, 10, 2.6), (20.9, -3.39, 1.7, 2.43), (20.94, -.27, 1.2, 1),
    (10.41, 3.47, 2.59, 2.61), (12.55, 2.34, 1.32, 1.1), (16.57, 2.04, .96, .69),
    (19.24, -.69, .96, .69), (25.5, -2, 2.9, 2.86), (31, 2, 2.92, 2.95),
    (25.06, 3.19, 1.4, .75), (23.34, -3.85, 1.28, 1.22), (37.5, -5.47, 2.1, .78),
]
for x, door_y in [(8, 0), (22, 3), (34, -3)]:
    for edge, jamb in [(-6, door_y - .69), (6, door_y + .69)]:
        obstacles.append((x, (edge+jamb)/2, .19, abs(edge-jamb)))
for i, box in enumerate(obstacles):
    blocker(i, *box)
nav = spawn(unreal.NavMeshBoundsVolume, V(20.5, -0.5, 1.5), folder="Nav")
_, extent = nav.get_actor_bounds(False)
nav.set_actor_scale3d(unreal.Vector(2350 / max(1, extent.x), 810 / max(1, extent.y), 490 / max(1, extent.z)))
report.append("Nav bounds " + str(nav.get_actor_bounds(False)))


# ── Fud ───────────────────────────────────────────────────────────────────────
fud = spawn(unreal.FudCharacter, V(3.0, 2.0, 1.0), FACE(0, -1), label="Fud")
sk = unreal.load_asset("/Game/Characters/Fud/Male_Adult_04.Male_Adult_04")
if sk:
    fud.mesh.set_skinned_asset_and_update(sk)
else:
    report.append("MISSING Fud mesh")

# Story sets use the same coordinate system as the factory. Keep the ending out
# of the security cameras' sight and the booth in the lightweight menu map.
def story_mesh(stage, name, at):
    model = mesh(stage, name)
    if not model:
        raise RuntimeError(name)
    actor = spawn(unreal.StaticMeshActor, V(*at), label=name, folder="Story")
    actor.static_mesh_component.set_static_mesh(model)
    actor.static_mesh_component.set_collision_profile_name("NoCollision")
    actor.tags = [unreal.Name(name)]
    return actor


def manifest(stage):
    with open(os.path.join(SRC, "Env", stage, "export", "manifest.json")) as f:
        return json.load(f)


def story_camera(tag, at, target, fov):
    actor = spawn(unreal.CameraActor, V(*at), look_rot(at, target), label=tag, folder="Story")
    actor.tags = [unreal.Name(tag)]
    cc = actor.get_component_by_class(unreal.CameraComponent)
    cc.set_editor_property("field_of_view", fov)
    cc.set_editor_property("constrain_aspect_ratio", False)
    ps = cc.get_editor_property("post_process_settings")
    ps.set_editor_property("override_auto_exposure_method", True)
    ps.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
    ps.set_editor_property("override_auto_exposure_bias", True)
    ps.set_editor_property("auto_exposure_bias", 10.5)
    ps.set_editor_property("override_motion_blur_amount", True)
    ps.set_editor_property("motion_blur_amount", 0.0)
    cc.set_editor_property("post_process_settings", ps)


ending = "Stage10_Ending"
if eal.does_directory_exist("/Game/Env/" + ending):
    for name in ["SM_HellLine", "SM_HellSky", "SM_Stairway"]:
        story_mesh(ending, name, (120, 0, 0))
    story_camera("Ascent", (120, 0, 1.65), (120, 2, 1.1), 84)
    for light in manifest(ending)["lights"]:
        x, y, z = light["position"]
        point_light((120+x, y, z), light["watts"] * 0.38, light["rgb"], 740, shadows=False)

# World settings → factory game mode.
ws = world.get_world_settings()
ws.set_editor_property("default_game_mode", unreal.SMFactoryGameMode.static_class())
les.save_current_level()
report.append("L_Factory saved; actors=%d" % len(eas.get_all_level_actors()))

# ── Main menu map ─────────────────────────────────────────────────────────────
fresh_level("/Game/Maps/L_MainMenu")
w2 = unreal.EditorLevelLibrary.get_editor_world()
def crt_material():
    path = "/Game/Materials/M_CRT"
    if eal.does_asset_exist(path):
        mat = unreal.load_asset(path)
        mel.delete_all_material_expressions(mat)
    else:
        mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_CRT", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    screen = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -600, 0)
    screen.set_editor_property("parameter_name", "Signal")
    screen.set_editor_property("texture", unreal.load_asset("/Engine/EngineResources/DefaultTexture.DefaultTexture"))
    uv = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -600, 250)
    t = mel.create_material_expression(mat, unreal.MaterialExpressionTime, -600, 400)
    phosphor = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -180, 0)
    phosphor.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    inputs = []
    for n in ("Feed", "Coord", "Seconds"):
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        inputs.append(ci)
    phosphor.set_editor_property("inputs", inputs)
    phosphor.set_editor_property("code", """
float2 p = Coord * 2 - 1;
float light = dot(Feed, float3(0.30, 0.59, 0.11));
float sweep = exp(-60.0 * frac(Coord.y - Seconds * 0.17));
float lines = 0.92 + 0.08 * sin(Coord.y * 420.0);
float corners = 1.0 - 0.38 * dot(p,p);
float glow = 0.024 + 1.45 * pow(saturate(light), 0.78);
return float3(0.68, 0.91, 0.92) * (glow * lines + 0.04 * sweep) * corners;
""")
    mel.connect_material_expressions(screen, "RGB", phosphor, "Feed")
    mel.connect_material_expressions(uv, "", phosphor, "Coord")
    mel.connect_material_expressions(t, "", phosphor, "Seconds")
    mel.connect_material_property(phosphor, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)


booth = "Stage11_Booth"
if eal.does_directory_exist("/Game/Env/" + booth):
    crt_material()
    spawn(unreal.SMBoothMonitor, V(0, 0, 0), label="Seven feeds", folder="Story")
    data = manifest(booth)
    story_mesh(booth, "SM_Booth", (0, 0, 0))
    story_mesh(booth, "SM_Booth_CallButton", data["cap_world_pivot"])
    story_camera("Booth", (0.32, -0.365, 1.45), (-0.36, 0.8, 0.96), 91)
    for name, pos, rgb, watts, size, target in data["area_lights"][1:]:
        point_light(pos, watts*0.38, rgb, 420, shadows=name in ("Task", "Gate"))
    point_light((0, 0.53, 1.15), 1.1, (0.28, 0.85, 1.0), 105, shadows=False)
w2.get_world_settings().set_editor_property("default_game_mode", unreal.SMMenuGameMode.static_class())
les.save_current_level()
report.append("L_MainMenu saved")
open(os.path.join(PROJ, "Saved", "sm_build_level.txt"), "w").write("\n".join(report))
