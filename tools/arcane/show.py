"""Painted beauty renders of the exported model, in a warm key and teal rim light."""

import sys
from pathlib import Path

import bpy
import numpy as np
from mathutils import Vector as V

sys.path.insert(0, str(Path(__file__).parent))
import look  # noqa: E402

glb, out, views, size = sys.argv[sys.argv.index("--") + 1 :][:4]
SIZE = 528  # height in sculpting units
SHOTS = {
    "headq": {"center": (95, 0, 378), "frame": 300}, "heads": {"center": (95, 0, 380), "frame": 310},
    "hands": {"center": (170, 0, 190), "frame": 170}, "tusks": {"center": (120, 0, 370), "frame": 130},
    "chest": {"center": (80, 0, 270), "frame": 190}, "thigh": {"center": (-150, 0, 120), "frame": 220},
    "farhead": {"center": (95, 0, 376), "frame": 290},
    "feet": {"center": (-120, 0, 60), "frame": 260}, "cloth": {"center": (-100, 0, 270), "frame": 300},
}
look.VIEWS |= {"feet": (52, 6), "cloth": (4, 8), "hands": (60, 10), "tusks": (150, 14), "chest": (85, 8), "thigh": (10, 5), "farhead": (140, 10)}
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=glb)
root = [o for o in bpy.context.scene.objects if o.type == "MESH"]
# Back to sculpting units, so the reference cameras in look.py line up.
low, high = (V([f((o.matrix_world @ V(c))[i] for o in root for c in o.bound_box) for i in range(3)]) for f in (min, max))
for o in root:
    o.scale = o.scale * (SIZE / high.z)
    o.location.x = -247 - low.x * SIZE / high.z
s = bpy.context.scene
s.render.engine = "BLENDER_EEVEE"
s.eevee.taa_render_samples = 32
s.render.resolution_x = s.render.resolution_y = int(size)
s.view_settings.view_transform = "AgX"
s.view_settings.look = "AgX - Medium High Contrast"
s.world = bpy.data.worlds.new("dusk")
s.world.node_tree.nodes["Background"].inputs[0].default_value = (0.20, 0.24, 0.33, 1)
s.world.node_tree.nodes["Background"].inputs[1].default_value = 0.9
for way, power, color, soft in (
    ((-0.62, -0.62, -0.72), 4.2, (1, 0.83, 0.6), 0.15),  # late sun
    ((0.85, 0.42, -0.1), 2.6, (0.3, 0.75, 0.85), 0.3),  # teal rim
    ((0.2, -0.9, 0.5), 0.5, (0.8, 0.45, 0.7), 1.0),  # violet bounce
):
    data = bpy.data.lights.new("sun", "SUN")
    data.energy, data.color, data.angle = power, color, soft
    lamp = bpy.data.objects.new("sun", data)
    lamp.rotation_euler = V(way).to_track_quat("-Z", "Y").to_euler()
    bpy.context.collection.objects.link(lamp)
for name in views.split(","):
    look.aim(name, **SHOTS.get(name, {}))
    s.render.filepath = str(Path(out) / f"p_{name}.png")
    bpy.ops.render.render(write_still=True)
