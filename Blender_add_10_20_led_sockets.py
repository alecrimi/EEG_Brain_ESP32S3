"""Blender script: add 8 stepped EEG LED bores to the supplied top-half STL.

Run from Blender's Scripting workspace. Edit INPUT_STL if needed, then Run Script.
The output STL is written beside the input file.
"""
import bpy
import bmesh
import math
import os
from mathutils import Vector

INPUT_STL = "/home/alex/Documents/EEG_Brain_ESP32S3_package/obj_3_Top_EEG_LED_modified.stl"
OUTPUT_STL = "/home/alex/Documents/EEG_Brain_ESP32S3_package/obj_3_Top_EEG_LED_10-20_modified.stl"

# Reduced infant 10-20 layout, in the supplied model's XY coordinates.
# Inion reference: (90, -200). X=90 is the sagittal midline.
ELECTRODES = {
    "Fp1": (67.0, -63.0),
    "Fp2": (113.0, -63.0),
    "C3":  (57.0, -124.0),
    "C4":  (123.0, -124.0),
    "P3":  (57.0, -162.0),
    "P4":  (123.0, -162.0),
    "O1":  (72.0, -185.0),
    "O2":  (108.0, -185.0),
}

APERTURE_D = 3.0       # surface opening
SOCKET_D = 5.5         # LED body socket
SOCKET_DEPTH = 9.0     # depth of the wider socket below the shoulder
APERTURE_DEPTH = 3.0   # narrow opening depth from surface to shoulder
RADIAL_SEGMENTS = 64
SURFACE_SEARCH_RADIUS = 2.5

# Clear scene and import the source mesh.
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete(use_global=False)
bpy.ops.wm.stl_import(filepath=INPUT_STL)
brain = bpy.context.selected_objects[0]
brain.name = "Brain_top_with_10-20_LED_channels"

# Find the upper surface Z at each XY point from the imported mesh vertices.
verts = [v.co.copy() for v in brain.data.vertices]

def local_surface_z(x, y):
    nearby = [v.z for v in verts if (v.x-x)**2 + (v.y-y)**2 <= SURFACE_SEARCH_RADIUS**2]
    if not nearby:
        raise RuntimeError(f"No mesh vertices found near electrode XY {(x, y)}")
    return max(nearby)

# Build one cutter mesh containing eight disconnected stepped solids.
all_verts = []
all_faces = []
N = RADIAL_SEGMENTS

def add_stepped_cutter(x, y, z_surface):
    # The wide 5.5 mm socket lies below the 3 mm surface aperture.
    z_bottom = z_surface - APERTURE_DEPTH - SOCKET_DEPTH
    z_shoulder = z_surface - APERTURE_DEPTH
    z_top = z_surface + 1.0
    rings = [
        (z_bottom, SOCKET_D / 2.0),
        (z_shoulder, SOCKET_D / 2.0),
        (z_shoulder, APERTURE_D / 2.0),
        (z_top, APERTURE_D / 2.0),
    ]
    base = len(all_verts)
    for z, r in rings:
        for i in range(N):
            a = 2.0 * math.pi * i / N
            all_verts.append((x + r*math.cos(a), y + r*math.sin(a), z))

    # Outer wall, inner wall, and horizontal retaining shoulder.
    for ring in (0, 2):
        for i in range(N):
            j = (i + 1) % N
            a = base + ring*N + i
            b = base + ring*N + j
            c = base + (ring+1)*N + j
            d = base + (ring+1)*N + i
            if ring == 2:  # narrow inner wall, normals face into the bore
                all_faces.append((a, d, c, b))
            else:
                all_faces.append((a, b, c, d))

    # Bottom cap (normal down), top cap (normal up), and shoulder annulus (up).
    bottom_center = len(all_verts)
    all_verts.append((x, y, z_bottom))
    top_center = len(all_verts)
    all_verts.append((x, y, z_top))
    for i in range(N):
        j = (i + 1) % N
        all_faces.append((bottom_center, base+j, base+i))
        top_ring = base + 3*N
        all_faces.append((top_center, top_ring+i, top_ring+j))
        outer = base + N + i
        outer_next = base + N + j
        inner = base + 2*N + i
        inner_next = base + 2*N + j
        all_faces.append((outer, outer_next, inner_next, inner))

for label, (x, y) in ELECTRODES.items():
    z = local_surface_z(x, y)
    add_stepped_cutter(x, y, z)
    print(f"{label}: XY=({x:.1f}, {y:.1f}), surface Z={z:.2f}")

cutter_mesh = bpy.data.meshes.new("Eight_stepped_LED_cutters_mesh")
cutter_mesh.from_pydata(all_verts, [], all_faces)
cutter_mesh.update()
# Recalculate cutter normals consistently before the exact boolean.
bm = bmesh.new()
bm.from_mesh(cutter_mesh)
bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
bm.to_mesh(cutter_mesh)
bm.free()
cutter = bpy.data.objects.new("TEMP_3mm_apertures_5p5mm_LED_sockets", cutter_mesh)
bpy.context.collection.objects.link(cutter)

# Apply one exact boolean difference; the original brain mesh is not decimated.
bpy.ops.object.select_all(action='DESELECT')
brain.select_set(True)
bpy.context.view_layer.objects.active = brain
mod = brain.modifiers.new("Eight_10-20_LED_channels", 'BOOLEAN')
mod.operation = 'DIFFERENCE'
mod.solver = 'EXACT'
mod.object = cutter
bpy.ops.object.modifier_apply(modifier=mod.name)

# Remove cutter and export the edited brain only.
bpy.data.objects.remove(cutter, do_unlink=True)
bpy.ops.object.select_all(action='DESELECT')
brain.select_set(True)
bpy.context.view_layer.objects.active = brain
bpy.ops.wm.stl_export(filepath=OUTPUT_STL, export_selected_objects=True, apply_modifiers=True)
print("Saved modified model:", OUTPUT_STL)
