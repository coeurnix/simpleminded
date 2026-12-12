# Re-export a GLB with every texture resized to a power of two (max 2048) so Unreal builds mipmaps.
# blender -b -P pot_glb.py -- in.glb out.glb
import bpy, sys
args = sys.argv[sys.argv.index("--") + 1:]
src, dst = args[0], args[1]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=src)
# Optional additional meshes in the same local space, e.g. the shutter sign.
for attachment in args[2:]:
    bpy.ops.import_scene.gltf(filepath=attachment)
def pot(n):
    p = 1
    while p * 2 <= n * 1.25 and p < 2048: p *= 2
    return max(p, 4)
changed = 0
for img in bpy.data.images:
    if img.size[0] == 0: continue
    w, h = img.size
    nw, nh = pot(w), pot(h)
    if (nw, nh) != (w, h):
        img.scale(nw, nh); changed += 1
    img.pack()
bpy.ops.export_scene.gltf(filepath=dst, export_format='GLB', export_apply=True, export_yup=True)
print("POT_DONE", src, "resized", changed)
