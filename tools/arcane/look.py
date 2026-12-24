"""Clay renders from the two reference cameras, for checking shape only."""

import sys
from pathlib import Path

import bpy
import numpy as np
from mathutils import Vector as V

VIEWS = {
    # name: (degrees from profile, degrees looking up)
    "side": (10, 6), "quarter": (50, 8), "front": (88, 2), "back": (-90, 4), "left": (0, 0), "rear": (-42, 5),
    "heads": (6, 0), "headq": (48, 4), "hands": (60, 10), "tusks": (150, 14), "neartusk": (40, 14), "far": (170, 4), "low": (62, 28), "top": (30, -42), "far": (170, 4),
}


def aim(name, center=(24, 0, 268), far=1500, frame=580):
    turn, up = np.radians(VIEWS[name])
    way = V((np.sin(turn) * np.cos(up), np.cos(turn) * np.cos(up), -np.sin(up)))
    data = bpy.data.cameras.new(name)
    cam = bpy.data.objects.new(name, data)
    bpy.context.collection.objects.link(cam)
    cam.location = V(center) + way * far
    cam.rotation_euler = (-way).to_track_quat("-Z", "Y").to_euler()
    data.clip_start, data.clip_end, data.lens = 200, 4000, 36 * far / frame
    bpy.context.scene.camera = cam


def clay(out, names, size=900, shots=None):
    s = bpy.context.scene
    s.render.engine = "BLENDER_WORKBENCH"
    s.render.resolution_x = s.render.resolution_y = size
    s.view_settings.view_transform = "Standard"
    d = s.display.shading
    d.light, d.color_type = "STUDIO", "OBJECT"
    d.show_cavity, d.cavity_type, d.show_shadows = True, "BOTH", True
    d.background_type, d.background_color = "VIEWPORT", (0.9, 0.89, 0.86)
    s.display.light_direction = (0.5, 0.35, 0.78)
    for n in names:
        aim(n, **((shots or {}).get(n, {})))
        s.render.filepath = str(Path(out) / f"{n}.png")
        bpy.ops.render.render(write_still=True)
