"""Makes the cabin enterable (headless):

    UnrealEditor-Cmd.exe PCGCabin.uproject -run=pythonscript -script=<this file>

- cuts a doorway into the front glass wall and hangs an opening door (ACabinDoor) in it,
- switches every cabin mesh to its real (complex) collision,
- lays an invisible walkable ramp over the steep loft ladder (tagged "Stairs" so the traveller climbs slowly),
- saves Island_Main. Re-running is safe (old door/ramp/transom are replaced).
"""
import os
import unreal

MAP = "/Game/Maps/Island_Main"
CUT_DIR = "/Game/Hollowmere/Cabin"
LOG = os.path.join(unreal.Paths.project_saved_dir(), "FixCabin.log")
lines = []


def log(msg):
    lines.append(msg)
    unreal.log("[FixCabin] " + msg)


T = unreal.CabinToolsLibrary
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level(MAP)
actors = eas.get_all_level_actors()
by_label = {a.get_actor_label(): a for a in actors}

# Remove what an earlier run added.
for a in actors:
    if a.get_actor_label().startswith("Cabin_Fix_"):
        eas.destroy_actor(a)

# Doorway in the middle panel of the glass front (world space).
DOOR_Y0, DOOR_Y1 = -515.0, -360.0
DOOR_X = 999.0
SILL_Z = 288.0
DOOR_TOP = 492.0

glass_actor = by_label["SM_SimpleCabin_SM_GlassFrame_Glass"]
glass_comp = glass_actor.static_mesh_component
src = glass_comp.static_mesh
if src.get_path_name().startswith(CUT_DIR):
    src = unreal.load_asset("/Game/Meshes/TableAndChair/SM_SimpleCabin_SM_GlassFrame_Glass")
xf = glass_comp.get_world_transform()
corners = []
for x in (DOOR_X - 40, DOOR_X + 40):
    for y in (DOOR_Y0, DOOR_Y1):
        for z in (SILL_Z - 40, 1200):
            corners.append(xf.inverse_transform_location(unreal.Vector(x, y, z)))
lo = unreal.Vector(min(c.x for c in corners), min(c.y for c in corners), min(c.z for c in corners))
hi = unreal.Vector(max(c.x for c in corners), max(c.y for c in corners), max(c.z for c in corners))
cut = T.cut_hole(src, CUT_DIR + "/SM_CabinGlass_Doorway", unreal.Box(lo, hi))
glass_comp.set_static_mesh(cut)
log("glass cut -> %s (local box %s..%s)" % (cut.get_path_name(), lo, hi))

# Real collision for every cabin piece.
for a in eas.get_all_level_actors():
    if a.get_actor_label().startswith("SM_SimpleCabin") or a.get_actor_label().startswith("Bed_"):
        m = a.static_mesh_component.static_mesh
        log("complex collision %s: %s" % (m.get_name(), T.use_complex_collision(m)))

# The PCG exclusion volumes around the cabin must not block characters.
for a in eas.get_all_level_actors():
    if a.get_class().get_name() == "BlockingVolume":
        b = a.get_component_by_class(unreal.BrushComponent)
        log("volume %s profile=%s" % (a.get_actor_label(), b.get_collision_profile_name() if b else None))

cube = unreal.load_asset("/Engine/BasicShapes/Cube")
glass_mat = src.get_material(0)
frame_mat = unreal.load_asset("/Game/Meshes/TableAndChair/SM_SimpleCabin_SM_GlassFrame_Frame").get_material(0)


def box_actor(label, centre, size, rot=unreal.Rotator(0, 0, 0), material=None, visible=True):
    act = eas.spawn_actor_from_class(unreal.StaticMeshActor, centre, rot)
    act.set_actor_label(label)
    comp = act.static_mesh_component
    comp.set_mobility(unreal.ComponentMobility.STATIC)
    comp.set_static_mesh(cube)
    act.set_actor_scale3d(unreal.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
    if material:
        comp.set_material(0, material)
    if not visible:
        act.set_actor_hidden_in_game(True)
        comp.set_editor_property("cast_shadow", False)
        comp.set_visibility(False)
    return act


width = DOOR_Y1 - DOOR_Y0
mid_y = (DOOR_Y0 + DOOR_Y1) / 2
# Glass above the door, and a header beam.
top = 1010.0
t = box_actor("Cabin_Fix_Transom", unreal.Vector(DOOR_X, mid_y, (DOOR_TOP + 8 + top) / 2), (top - DOOR_TOP - 8, width + 4, 1.0), rot=unreal.Rotator(roll=0, pitch=-90, yaw=0), material=glass_mat)   # plane faces +X (outside)
t.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Plane"))
t.static_mesh_component.set_collision_profile_name("BlockAll")
box_actor("Cabin_Fix_Header", unreal.Vector(DOOR_X, mid_y, DOOR_TOP + 5), (14.0, width + 8, 11.0),
          material=unreal.load_asset("/Game/Meshes/TableAndChair/SM_SimpleCabin_SM_InnerStairs_Beams").get_material(0))

# Door leaf (StarterContent SM_Door) scaled into the opening, hinged at DOOR_Y0.
door_mesh = unreal.load_asset("/Game/StarterContent/Props/SM_Door")
bb = door_mesh.get_bounding_box()
size = bb.max - bb.min
log("SM_Door bounds min=%s max=%s" % (bb.min, bb.max))
width_along_x = size.x > size.y
thick = min(size.x, size.y)
yaw = 90.0 if width_along_x else 0.0
w_src = max(size.x, size.y)
scale = unreal.Vector(1.0, 1.0, 1.0)
if width_along_x:
    scale = unreal.Vector((width - 4) / w_src, 1.0, (DOOR_TOP - SILL_Z - 2) / size.z)
else:
    scale = unreal.Vector(1.0, (width - 4) / w_src, (DOOR_TOP - SILL_Z - 2) / size.z)
leaf_rot = unreal.Rotator(roll=0, pitch=0, yaw=yaw)
# AABB of the scaled+rotated leaf in the door's frame, then shift so it spans y [2, width-2], x centred, z [0, h].
pts = []
for x in (bb.min.x, bb.max.x):
    for y in (bb.min.y, bb.max.y):
        for z in (bb.min.z, bb.max.z):
            p = unreal.Vector(x * scale.x, y * scale.y, z * scale.z)
            pts.append(leaf_rot.quaternion().rotate_vector(p))
amin = unreal.Vector(min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts))
amax = unreal.Vector(max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts))
offset = unreal.Vector(-(amin.x + amax.x) / 2, 2.0 - amin.y, 1.0 - amin.z)

door = eas.spawn_actor_from_class(unreal.CabinDoor, unreal.Vector(DOOR_X, DOOR_Y0, SILL_Z), unreal.Rotator(0, 0, 0))
door.set_actor_label("Cabin_Fix_FrontDoor")
door.get_editor_property("leaf").set_static_mesh(door_mesh)
door.get_editor_property("leaf").set_relative_location(offset, False, False)
door.get_editor_property("leaf").set_relative_rotation(leaf_rot, False, False)
door.get_editor_property("leaf").set_relative_scale3d(scale)
log("door placed: leaf offset %s rot %s scale %s" % (offset, leaf_rot, scale))

# Walkable ramp over the loft ladder.
bottom = unreal.Vector(540, -592, 258)
top_pt = unreal.Vector(540, -368, 646)
d = top_pt - bottom
length = d.length()
rot = unreal.MathLibrary.find_look_at_rotation(bottom, top_pt)
normal = rot.get_up_vector()
centre = (bottom + top_pt) * 0.5 - normal * 5.0
ramp = box_actor("Cabin_Fix_LadderRamp", centre, (length, 96.0, 10.0), rot=rot, visible=False)
rc = ramp.static_mesh_component
rc.set_collision_profile_name("BlockAll")
rc.component_tags = ["Stairs"]
override = unreal.WalkableSlopeOverride()
override.set_editor_property("walkable_slope_behavior", unreal.WalkableSlopeBehavior.WALKABLE_SLOPE_INCREASE)
override.set_editor_property("walkable_slope_angle", 75.0)
rc.set_walkable_slope_override(override)
log("ramp: length %.0f pitch %.1f" % (length, rot.pitch))

# Small landing pad joining the ladder top to the loft floor (fills any lip between them).
pad = box_actor("Cabin_Fix_LadderLanding", unreal.Vector(555, -305, 640), (170.0, 130.0, 12.0), visible=False)
pad.static_mesh_component.set_collision_profile_name("BlockAll")

# The bedside table on the open (+X) side stands exactly where he has to stand for the kiss: cut it out of the
# combined nightstand mesh (the far one stays).
ns_actor = by_label.get("Bed_Smania_Caesar_Nightstand_Continental")
if ns_actor:
    ns_comp = ns_actor.static_mesh_component
    ns_src = ns_comp.static_mesh
    if ns_src.get_path_name().startswith(CUT_DIR):
        ns_src = unreal.load_asset("/Game/Meshes/Bed_Smania_Caesar_Nightstand_Continental")
    nxf = ns_comp.get_world_transform()
    pts = [nxf.inverse_transform_location(unreal.Vector(x, y, z)) for x in (2, 90) for y in (-590, -490) for z in (630, 720)]
    nlo = unreal.Vector(min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts))
    nhi = unreal.Vector(max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts))
    ns_cut = T.cut_hole(ns_src, CUT_DIR + "/SM_Nightstand_FarSide", unreal.Box(nlo, nhi))
    T.use_complex_collision(ns_cut)
    ns_comp.set_static_mesh(ns_cut)
    log("nightstand cut -> %s" % ns_cut.get_path_name())

# Princess: on her back on the near pillow, head 66 cm in from the open edge. The sleep pose is played on the
# upright mesh (actor yaw 90, mesh yaw -90: mesh axes = world axes), so world = actor + (0,0,-90) + mesh.
# At runtime she settles onto the mattress and pillow by herself (PrincessCharacter::FitToBed).
princess = [a for a in eas.get_all_level_actors() if a.get_class().get_name() == "PrincessCharacter"][0]
sleep_anim = unreal.load_asset("/Game/Hollowmere/Cinematics/A_Aurelia_Sleep")
h = T.get_bone_location_at(sleep_anim, "head", 0.0)
p = T.get_bone_location_at(sleep_anim, "pelvis", 0.0)
HEAD_XY = (-25.0, -528.0)
PELVIS_Z = 712.0 + 11.0   # mattress top + pelvis lift
loc = unreal.Vector(HEAD_XY[0] - h.x, HEAD_XY[1] - h.y, PELVIS_Z - (p.z - 90.0))
princess.set_actor_location_and_rotation(loc, unreal.Rotator(roll=0, pitch=0, yaw=90), False, False)
princess.set_editor_property("sleep_mesh_offset", unreal.Vector(0, 0, -90))
princess.set_editor_property("sleep_spot", loc)
princess.set_editor_property("sleep_mesh_rotation", unreal.Rotator(roll=0, pitch=0, yaw=-90))
princess.set_editor_property("wake_location", unreal.Vector(150, -420, 740))
princess.set_editor_property("wake_yaw", 0.0)
log("princess actor %s, head at (%.0f, %.0f, %.0f), pelvis at (%.0f, %.0f, %.0f)" % (
    loc, loc.x + h.x, loc.y + h.y, loc.z - 90 + h.z, loc.x + p.x, loc.y + p.y, loc.z - 90 + p.z))

les.save_current_level()
with open(LOG, "w", encoding="utf-8") as f:
    f.write("\n".join(lines))
log("saved")
