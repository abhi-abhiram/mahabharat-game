"""Turn the sculpted pieces into a painted game model. Runs inside Blender.

    blender -b -P finish.py -- bake  <parts> <work> <hide|dress> <size>
    blender -b -P finish.py -- join  <parts> <work> <out folder>
"""

import os
import sys
import time
from pathlib import Path

import bmesh
import bpy
import numpy as np

sys.path.insert(0, str(Path(__file__).parent))
import dress  # noqa: E402
import form  # noqa: E402
from field import rod  # noqa: E402

HIDE_SET = {dress.HIDE, dress.MOUTH, dress.IVORY, dress.EYEBALL}
FACES = {"head-0": 120000, "body-0": 110000, "saddle-5": 110000, "cap-4": 60000, "collar-4": 60000, "trunk-4": 50000}  # dense sculpts to reduce
HEIGHT, FEET_X = 140.25, -13  # ground to trunk tip as in the older guardian; set back so a facing pair's tusks don't cross


# ---------------------------------------------------------------- meshes


def outward(v, f):
    t = v[f]
    return f if np.einsum("ij,ij->", t[:, 0], np.cross(t[:, 1], t[:, 2])) > 0 else f[:, ::-1]


def solid(name, v, f):
    m = bpy.data.meshes.new(name)
    m.vertices.add(len(v))
    m.vertices.foreach_set("co", v.ravel())
    m.loops.add(f.size)
    m.loops.foreach_set("vertex_index", f.ravel())
    m.polygons.add(len(f))
    m.polygons.foreach_set("loop_start", np.arange(0, f.size, 3))
    m.update(calc_edges=True)
    m.validate()
    m.polygons.foreach_set("use_smooth", np.ones(len(m.polygons), bool))
    o = bpy.data.objects.new(name, m)
    bpy.context.collection.objects.link(o)
    return o


def normals(v, f):
    t = v[f]
    face = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
    n = np.stack([np.bincount(f.ravel(), np.repeat(face[:, i], 3), len(v)) for i in range(3)], -1)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)


def cavity(v, f, n, rounds=(2, 9), gain=(1.1, 0.7)):
    """Signed relief at two sizes: positive on crests, negative in grooves."""
    step = np.linalg.norm(v[f[:, 0]] - v[f[:, 1]], axis=1).mean()
    rounds = [max(1, round(r / step**2)) for r in rounds]  # the same reach whatever the mesh density
    a, b = f[:, [0, 1, 2]].ravel(), f[:, [1, 2, 0]].ravel()
    deg = np.maximum(np.bincount(a, minlength=len(v)), 1)
    out, p = np.zeros(len(v)), v.astype(float)
    for i in range(1, max(rounds) + 1):
        p = 0.5 * p + 0.5 * np.stack([np.bincount(a, p[b, k], len(v)) for k in range(3)], -1) / deg[:, None]
        if i in rounds:
            out += gain[rounds.index(i)] * ((v - p) * n).sum(1)
    return np.clip(out, -1, 1)


def grain(v, f, n, rounds=3):
    """The direction folds run in: across the steepest turn of the normals. Its length is how sure we are."""
    a, b = f[:, [0, 1, 2]].ravel(), f[:, [1, 2, 0]].ravel()
    turn, along = n[b] - n[a], v[b] - v[a]
    turn = turn / np.maximum(np.linalg.norm(along, axis=1, keepdims=True), 1e-3)
    pairs = [(0, 0), (0, 1), (0, 2), (1, 1), (1, 2), (2, 2)]
    t = np.stack([np.bincount(a, turn[:, i] * turn[:, j], len(v)) for i, j in pairs], -1)
    deg = np.maximum(np.bincount(a, minlength=len(v)), 1)[:, None]
    t /= deg
    for _ in range(rounds):
        t = 0.4 * t + 0.6 * np.stack([np.bincount(a, t[b, k], len(v)) for k in range(6)], -1) / deg
    full = np.empty((len(v), 3, 3))
    for k, (i, j) in enumerate(pairs):
        full[:, i, j] = full[:, j, i] = t[:, k]
    size, axes = np.linalg.eigh(full)
    way = np.cross(n, axes[:, :, 2])
    way /= np.maximum(np.linalg.norm(way, axis=1, keepdims=True), 1e-9)
    way *= np.where(way[:, 2:] + 0.3 * way[:, :1] < 0, -1, 1)  # one sign, so interpolation doesn't cancel
    sure = np.clip((np.sqrt(np.maximum(size[:, 2], 0)) - np.sqrt(np.maximum(size[:, 1], 0))) / 0.045, 0, 1)
    return np.column_stack([way * sure[:, None] + 2, np.ones(len(v))]).astype(np.float32)


def info(name, mat, v, f, rest):
    """Per-vertex material, accent and cavity for the painter. Patterns are placed on the unexaggerated `rest` shape."""
    n = normals(v, f)
    kind, accent = np.full(len(v), float(mat)), np.zeros(len(v))
    dense = name in FACES
    cav = cavity(v, f, n) if dense else np.zeros(len(v))
    if name in ("head-0", "body-0"):
        # Accent runs smoothly from 0 to 1 into a nail and to -1 into the mouth, so the painter can cut a clean edge.
        def near(dist, lo, hi, most, soft=1.6):
            close = np.flatnonzero(((rest > lo - 4) & (rest < hi + 4)).all(1))
            out = np.zeros(len(v))
            out[close] = np.clip((most - dist(*rest[close].T)) / soft + 0.5, 0, 1)
            return out

        for foot, count in ((form.FEET[k], 5 if "hand" in k else 4) for k in form.FEET):
            for nail in form.nails(foot, count):
                accent = np.maximum(accent, near(*nail, 0.3))
        kind += 0.45 * form.paint(rest, normals(rest, f))  # a fraction of a material number marks painted ornament
        accent -= near(rod(form.GAP_LINE, wide=form.GAP_WIDE), *form.GAP[1:], 1.6) * (np.abs(rest[:, 1]) < 30) + near(*form.nostril(), 1.2)
    if mat == dress.CLOTH:
        a, b = dress.cloth_uv(rest[:, 0], rest[:, 2])
        _, gold, spec = dress.brocade()
        outer = np.abs(n[:, 1]) + np.maximum(n[:, 2], 0) > 0.25
        accent = dress.lookup(gold, spec, a, b) * outer
        kite = np.abs(a - dress.WIDTH / 2) / 66 + np.abs(b - 82) / 54
        frame = np.minimum(np.minimum(a, dress.WIDTH - a), dress.DROP_ - b)
        accent += 2.0 * ((kite < 0.95) | (frame < 14))
    return np.column_stack([kind, accent, cav * 0.5 + 0.5, np.ones(len(v))]).astype(np.float32)


def pieces(parts, group):
    for p in sorted(Path(parts).glob("*.npz")):
        d = np.load(p)
        if (int(d["mat"]) in HIDE_SET) == (group == "hide"):
            v = d["v"].astype(float)
            yield p.stem, int(d["mat"]), v, outward(v, d["f"]), d["rest"].astype(float)


def pick(objects, active):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objects:
        o.select_set(True)
    bpy.context.view_layer.objects.active = active


def lighter(o, faces):
    if len(o.data.polygons) > faces:
        mod = o.modifiers.new("less", "DECIMATE")
        mod.ratio = faces / len(o.data.polygons)
        pick([o], o)
        bpy.ops.object.modifier_apply(modifier=mod.name)
        o.data.polygons.foreach_set("use_smooth", np.ones(len(o.data.polygons), bool))
    return o


def untangle(objects, rounds=8):
    """Give skin its own place in the texture wherever two layers were unwrapped on top of each other.

    Expects edit mode, and leaves the loose patches far outside for the packer to collect.
    """
    bpy.context.scene.tool_settings.use_uv_select_sync = False
    for turn in range(rounds):
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.uv.select_all(action="DESELECT")
        bpy.ops.uv.select_overlap()
        found = 0
        for o in objects:
            bm = bmesh.from_edit_mesh(o.data)
            uv = bm.loops.layers.uv.active
            todo = {f for f in bm.faces if f.uv_select}
            found += len(todo)
            shift = 0
            while todo:
                patch = [todo.pop()]
                for f in patch:  # grows as neighbours are found
                    # later rounds take smaller bites, in case a patch overlaps itself
                    near = {g for e in f.edges for g in e.link_faces} & todo if len(patch) < 4000 >> 2 * turn else set()
                    todo -= near
                    patch += near
                shift += 1
                for f in patch:
                    for loop in f.loops:
                        loop[uv].uv.x += 3 * shift
                        loop[uv].uv.y += 3 * (turn + 1)
            bmesh.update_edit_mesh(o.data)
        if not found:
            return
    print("still overlapping:", found)


# ---------------------------------------------------------------- baking


def probe(kind):
    """An emission material that writes geometry data instead of light."""
    m = bpy.data.materials.new(kind)
    t = m.node_tree
    t.nodes.clear()
    out, emit = t.nodes.new("ShaderNodeOutputMaterial"), t.nodes.new("ShaderNodeEmission")
    t.links.new(emit.outputs[0], out.inputs[0])
    if kind in ("info", "way"):
        src = t.nodes.new("ShaderNodeVertexColor")
        src.layer_name = kind
        t.links.new(src.outputs[0], emit.inputs[0])
    else:
        geo, add = t.nodes.new("ShaderNodeNewGeometry"), t.nodes.new("ShaderNodeVectorMath")
        add.operation = "ADD"
        add.inputs[1].default_value = (600,) * 3 if kind == "pos" else (2,) * 3
        t.links.new(geo.outputs["Position" if kind == "pos" else "Normal"], add.inputs[0])
        t.links.new(add.outputs[0], emit.inputs[0])
    return m


def wear(objects, material):
    for o in objects:
        o.data.materials.clear()
        o.data.materials.append(material)


def canvas(name, size, material):
    image = bpy.data.images.new(name, size, size, float_buffer=True, alpha=True, is_data=True)
    image.generated_color = (0, 0, 0, 0)
    node = material.node_tree.nodes.new("ShaderNodeTexImage")
    node.image = image
    material.node_tree.nodes.active = node
    return image


def take(image):
    """Copy an image's pixels out and free it."""
    a = np.empty(len(image.pixels), np.float32)
    image.pixels.foreach_get(a)
    bpy.data.images.remove(image)
    return a.reshape(-1, 4)


def device():
    """The graphics card when Cycles can use one, else the processor. ARCANE_DEVICE=CPU forces the latter."""
    prefs = bpy.context.preferences.addons["cycles"].preferences
    for kind in ("OPTIX", "HIP", "CUDA", "METAL", "ONEAPI"):
        try:
            prefs.compute_device_type = kind
        except TypeError:
            continue
        prefs.get_devices()
        found = [d for d in prefs.devices if d.type == kind and "Processor" not in d.name]
        if found and os.environ.get("ARCANE_DEVICE") != "CPU":
            for d in prefs.devices:
                d.use = d in found
            print("baking on", found[0].name)
            return "GPU"
    return "CPU"


def bake(parts, work, group, size):
    start = time.time()

    def say(what):
        print(group, what, f"{time.time() - start:.0f}s", flush=True)

    work = Path(work) / group
    work.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    dense_high, dense_low, loose = [], [], []
    for name, mat, v, f, rest in pieces(parts, group):
        o = solid(name, v, f)
        layer = o.data.color_attributes.new("info", "FLOAT_COLOR", "POINT")
        layer.data.foreach_set("color", info(name, mat, v, f, rest).ravel())
        way = o.data.color_attributes.new("way", "FLOAT_COLOR", "POINT")
        way.data.foreach_set("color", grain(v, f, normals(v, f)).ravel())
        if name in FACES:
            low = o.copy()
            low.data = o.data.copy()
            bpy.context.collection.objects.link(low)
            dense_low.append(lighter(low, FACES[name]))
            dense_high.append(o)
        else:
            loose.append(o)

    for some in (dense_high, dense_low):
        pick(some, some[0])
        if len(some) > 1:
            bpy.ops.object.join()
        some[:] = [bpy.context.object]

    # One unwrap for the whole group, then split again so loose pieces can bake onto themselves.
    lows = dense_low + loose
    for some, limit in ((dense_low, 62), (loose, 84)):  # beads split into fewer, bigger islands
        if some:
            pick(some, some[0])
            bpy.ops.object.mode_set(mode="EDIT")
            bpy.ops.mesh.select_all(action="SELECT")
            bpy.ops.uv.smart_project(angle_limit=np.radians(limit), area_weight=0.3)
            bpy.ops.object.mode_set(mode="OBJECT")
    pick(lows, lows[0])
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    untangle(lows)
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.average_islands_scale()
    bpy.ops.uv.pack_islands(margin_method="FRACTION", margin=1.5 / 2048, shape_method="AABB", rotate=True)
    bpy.ops.object.mode_set(mode="OBJECT")
    say("unwrapped")

    s = bpy.context.scene
    s.render.engine = "CYCLES"
    s.cycles.device, s.cycles.samples, s.cycles.use_denoising = device(), 1, False
    s.render.threads_mode, s.render.threads = "FIXED", 9
    b = s.render.bake
    b.cage_extrusion, b.max_ray_distance, b.margin, b.use_clear = 1.6, 4.0, 0, False

    def onto_low(kind, sized, make):
        """Bake `kind` for dense pieces from their sculpts and for loose pieces from themselves."""
        target = bpy.data.materials.new("target")
        image = canvas(kind, sized, target)
        source = make()
        wear(dense_low, target)
        wear(dense_high, source or target)
        for o in loose:
            o.hide_render = True
        b.use_selected_to_active = True
        dense_high[0].hide_render = False
        pick([dense_high[0], dense_low[0]], dense_low[0])
        yield image, "dense"
        for o in loose:
            o.hide_render = False
        for o in dense_high:
            o.hide_render = True
        if loose:
            own = source or target
            if source:
                node = own.node_tree.nodes.new("ShaderNodeTexImage")
                node.image = image
                own.node_tree.nodes.active = node
            wear(loose, own)
            b.use_selected_to_active = False
            pick(loose, loose[0])
            yield image, "loose"

    # A 4K float map is 270 MB, so each one goes to disk and is freed before the next.
    for kind, shift in (("pos", 600), ("nrm", 2), ("way", 2), ("info", 0)):
        for image, _ in onto_low(kind, size, lambda k=kind: probe(k)):
            bpy.ops.object.bake(type="EMIT")
        a = take(image)
        if kind == "info":
            mask = a[:, 3] > 0.5
            a[:, 0] = np.where(mask, np.where(a[:, 0] < 0.46, a[:, 0], np.round(a[:, 0])), -1)
            a[:, 2] = a[:, 2] * 2 - 1
            print(group, "texels used", round(mask.mean(), 3))
        (a[:, :3] - np.float32(shift)).tofile(work / f"{kind}.raw")
        del a

    say("probed")
    b.margin = 8
    for image, _ in onto_low("normal", size, lambda: None):
        bpy.ops.object.bake(type="NORMAL", normal_space="TANGENT")
    n = take(image)
    n[n[:, 3] < 0.5] = (0.5, 0.5, 1, 1)
    np.clip(n[:, :3] * 255 + 0.5, 0, 255).astype(np.uint8).tofile(work / "normal.rgb")
    del n

    say("normals")
    # Occlusion comes from the whole statue, so bring the other group in as a blocker.
    b.margin = 0
    for name, _, v, f, _ in pieces(parts, "dress" if group == "hide" else "hide"):
        blocker = solid("block " + name, v, f)
        lighter(blocker, FACES.get(name, 10**9))
    half = size // 2
    dark = bpy.data.materials.new("ao")
    image = canvas("ao", half, dark)
    wear(lows, dark)
    for o in dense_high:
        o.hide_render = True
    b.use_selected_to_active = False
    s.cycles.samples = 48
    s.world = bpy.data.worlds.new("w")
    s.world.light_settings.distance = 60
    pick(lows, lows[0])
    bpy.ops.object.bake(type="AO")
    ao = take(image).reshape(half, half, 4)
    # Average the sampling noise away without pulling in empty texels.
    full, dark_ = (ao[..., 3] > 0.5).astype(np.float32), ao[..., 0]
    near = [(i, j) for i in (-1, 0, 1) for j in (-1, 0, 1)]
    total = sum(np.roll(dark_ * full, k, (0, 1)) for k in near)
    ao = np.where(full > 0, total / np.maximum(sum(np.roll(full, k, (0, 1)) for k in near), 1), 1)
    np.repeat(np.repeat(ao, 2, 0), 2, 1).astype(np.float32).tofile(work / "ao.raw")

    say("occlusion")
    for o in [o for o in bpy.data.objects if o not in lows]:
        bpy.data.objects.remove(o)
    pick(lows, lows[0])
    bpy.ops.object.join()
    o = bpy.context.object
    o.name = o.data.name = group.title()
    while o.data.color_attributes:
        o.data.color_attributes.remove(o.data.color_attributes[0])
    o.data.materials.clear()
    bpy.ops.wm.save_as_mainfile(filepath=str(work / "low.blend"))
    print(group, "triangles", len(o.data.polygons))


# ---------------------------------------------------------------- assembly


def painted(group, folder):
    m = bpy.data.materials.new(f"Arcane {group}")
    t = m.node_tree
    p = t.nodes["Principled BSDF"]

    def image(name, data):
        node = t.nodes.new("ShaderNodeTexImage")
        node.image = bpy.data.images.load(str(folder / name))
        node.image.colorspace_settings.name = "Non-Color" if data else "sRGB"
        node.image.pack()
        return node.outputs[0]

    t.links.new(image(f"{group}_base.jpg", False), p.inputs["Base Color"])
    split = t.nodes.new("ShaderNodeSeparateColor")
    t.links.new(image(f"{group}_orm.jpg", True), split.inputs[0])
    t.links.new(split.outputs[1], p.inputs["Roughness"])
    t.links.new(split.outputs[2], p.inputs["Metallic"])
    bump = t.nodes.new("ShaderNodeNormalMap")
    t.links.new(image(f"{group}_normal.png", True), bump.inputs["Color"])
    t.links.new(bump.outputs[0], p.inputs["Normal"])
    # The exporter reads occlusion from a group with this exact name.
    extra = bpy.data.node_groups.get("glTF Material Output") or bpy.data.node_groups.new("glTF Material Output", "ShaderNodeTree")
    if not extra.interface.items_tree:
        extra.interface.new_socket("Occlusion", in_out="INPUT", socket_type="NodeSocketFloat")
    node = t.nodes.new("ShaderNodeGroup")
    node.node_tree = extra
    t.links.new(split.outputs[0], node.inputs["Occlusion"])
    return m


def join(work, out):
    out = Path(out)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    made = []
    for group in ("hide", "dress"):
        with bpy.data.libraries.load(str(Path(work) / group / "low.blend")) as (src, dst):
            dst.objects = [group.title()]
        o = dst.objects[0]
        bpy.context.collection.objects.link(o)
        o.data.materials.clear()
        o.data.materials.append(painted(group, out / "textures"))
        made.append(o)
    points = [np.empty(3 * len(o.data.vertices), np.float32) for o in made]
    for o, p in zip(made, points):
        o.data.vertices.foreach_get("co", p)
    p = np.vstack([q.reshape(-1, 3) for q in points])
    ground, size = p[:, 2].min(), HEIGHT / np.ptp(p[:, 2])
    feet = p[p[:, 2] < ground + 6, 0]
    for o in made:
        o.scale = (size,) * 3
        o.location = (FEET_X - size * (feet.min() + feet.max()) / 2, 0, -size * ground)
    pick(made, made[0])
    bpy.ops.object.transform_apply(location=True, rotation=False, scale=True)
    bpy.ops.export_scene.gltf(filepath=str(out / "arcane_elephant.glb"), export_format="GLB", use_selection=True, export_image_format="AUTO")
    bpy.ops.wm.save_as_mainfile(filepath=str(out / "arcane_elephant.blend"), compress=True)
    print("triangles", sum(len(o.data.polygons) for o in made))


if __name__ == "__main__":
    job, *rest = sys.argv[sys.argv.index("--") + 1 :]
    if job == "bake":
        bake(rest[0], rest[1], rest[2], int(rest[3]))
    else:
        join(*rest)
