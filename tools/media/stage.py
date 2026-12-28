"""Render the 3D shots of the film with Blender (EEVEE): the recorded Gallery takes as lit panels in space.

Runs inside Blender. film.py prepares the clips, starts this script and caches what it writes:

    blender -b --factory-startup -P tools/media/stage.py -- job.json

job.json: {"shot": {...}, "clips": {name: {"path": mp4, "frames": n}}, "first": 0, "last": 300, "fps": 60,
           "size": [1920, 1080], "color": [r, g, b], "out": folder, "layouts": {take: {probe: [x0, y0, x1, y1]}}}

No text is drawn here, so one render serves every language. A panel is 16 units wide and faces -Y; positions on it are given
in pixels of the 1920x1080 recording.
"""
import bmesh
import bpy
import json
import math
import random
import sys
from bpy_extras import anim_utils
from mathutils import Euler, Matrix, Vector

JOB = json.loads(open(sys.argv[sys.argv.index("--") + 1], encoding="utf-8").read())
SHOT, FPS = JOB["shot"], JOB["fps"]
SW, SH = 1920.0, 1080.0
UNIT = 16.0 / SW
LENS = 40.0
COLOR = [(c / 255.0) ** 2.2 for c in JOB["color"]]
SECONDS = SHOT["seconds"]


def ease(u):
    u = max(0.0, min(1.0, u))
    return u * u * u * (u * (u * 6 - 15) + 10)


def ease_out(u):
    u = max(0.0, min(1.0, u))
    return 1 - (1 - u) ** 3


def back_out(u):
    u = max(0.0, min(1.0, u))
    return 1 + 2.2 * (u - 1) ** 3 + 1.2 * (u - 1) ** 2


def track(keys, t):
    """Value of a list of {"t": seconds, "v": number or list} at `t`, eased between keys."""
    if t <= keys[0]["t"]:
        return keys[0]["v"]
    for a, b in zip(keys, keys[1:]):
        if t < b["t"]:
            u = ease((t - a["t"]) / (b["t"] - a["t"]))
            if isinstance(a["v"], (int, float)):
                return a["v"] + (b["v"] - a["v"]) * u
            return [x + (y - x) * u for x, y in zip(a["v"], b["v"])]
    return keys[-1]["v"]


# ------------------------------------------------------------------------------------------------ scene
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = "BLENDER_EEVEE"
scene.render.resolution_x, scene.render.resolution_y = JOB["size"]
scene.render.fps = FPS
scene.render.image_settings.file_format = "PNG"
scene.render.image_settings.color_mode = "RGB"
scene.render.image_settings.compression = 10
scene.view_settings.view_transform = "Standard"  # The interface keeps its exact colours.
scene.view_settings.look = "None"
scene.eevee.taa_render_samples = SHOT.get("samples", 16)
scene.eevee.use_raytracing = True
scene.eevee.ray_tracing_options.resolution_scale = "2"
scene.eevee.use_shadows = True
scene.eevee.shadow_ray_count = 1
scene.render.use_motion_blur = SHOT.get("blur", True)
scene.render.motion_blur_shutter = 0.35
scene.eevee.motion_blur_steps = 1
world = bpy.data.worlds.new("w")
scene.world = world
world.use_nodes = True
world.node_tree.nodes["Background"].inputs[0].default_value = (0.0035, 0.0045, 0.0075, 1)

IMAGES = {}


def movie(name):
    if name not in IMAGES:
        image = bpy.data.images.load(JOB["clips"][name]["path"])
        image.source = "MOVIE"
        image.colorspace_settings.name = "sRGB"
        IMAGES[name] = image
    return IMAGES[name]


def panel_material(clip, dim=1.0, name="panel"):
    """The recording, emitted as it is, under a faint glossy coat that catches the lights."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    n, l = m.node_tree.nodes, m.node_tree.links
    n.clear()
    out = n.new("ShaderNodeOutputMaterial")
    tex = n.new("ShaderNodeTexImage")
    tex.image = movie(clip)
    tex.interpolation = "Cubic"
    tex.extension = "EXTEND"
    tex.image_user.frame_duration = JOB["clips"][clip]["frames"]
    tex.image_user.frame_start = 1
    tex.image_user.use_auto_refresh = True
    emit = n.new("ShaderNodeEmission")
    emit.name = "emit"
    emit.inputs["Strength"].default_value = dim
    gloss = n.new("ShaderNodeBsdfGlossy")
    gloss.inputs["Roughness"].default_value = 0.32
    gloss.inputs["Color"].default_value = (0.012, 0.013, 0.016, 1)
    add = n.new("ShaderNodeAddShader")
    l.new(tex.outputs["Color"], emit.inputs["Color"])
    l.new(emit.outputs[0], add.inputs[0])
    l.new(gloss.outputs[0], add.inputs[1])
    l.new(add.outputs[0], out.inputs["Surface"])
    return m


def solid(color, rough=0.35, metal=0.0, emission=0.0, name="solid"):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*color, 1)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    b.inputs["Emission Color"].default_value = (*color, 1)
    b.inputs["Emission Strength"].default_value = emission
    return m


SLAB = solid((0.02, 0.024, 0.032), 0.28, 0.4, name="slab")
RIM = solid(COLOR, 0.4, 0.0, 1.5, name="rim")


def rounded(rect, radius):
    """Corner points of a pixel rectangle, counter-clockwise, in panel units around its centre."""
    x0, y0, x1, y1 = rect
    w, h = (x1 - x0) * UNIT / 2, (y1 - y0) * UNIT / 2
    r = max(0.0001, min(radius * UNIT, w, h))
    pts = []
    for cx, cy, a0 in [(w - r, h - r, 0), (-w + r, h - r, 90), (-w + r, -h + r, 180), (w - r, -h + r, 270)]:
        for k in range(9):
            a = math.radians(a0 + k * 11.25)
            pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return pts


def card(rect, materials, radius=18.0, depth=0.10, parent=None, back_clip=False):
    """A slab showing `rect` of a recording on its front (and, when asked, the same place of another on its back)."""
    x0, y0, x1, y1 = rect
    pts = rounded(rect, radius)
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new()
    front = [bm.verts.new((x, -depth / 2, y)) for x, y in pts]
    rear = [bm.verts.new((x, depth / 2, y)) for x, y in pts]
    f = bm.faces.new(front)
    f.material_index = 0
    g = bm.faces.new(list(reversed(rear)))
    g.material_index = 1
    for face, mirrored in ((f, False), (g, True)):
        for loop in face.loops:
            x, _, z = loop.vert.co
            u = (x if not mirrored else -x) / UNIT + (x0 + x1) / 2
            v = (y0 + y1) / 2 - z / UNIT
            loop[uv].uv = (u / SW, 1 - v / SH)
    count = len(pts)
    for i in range(count):
        side = bm.faces.new((front[(i + 1) % count], front[i], rear[i], rear[(i + 1) % count]))
        side.material_index = 2
    bm.normal_update()
    mesh = bpy.data.meshes.new("card")
    bm.to_mesh(mesh)
    bm.free()
    ob = bpy.data.objects.new("card", mesh)
    scene.collection.objects.link(ob)
    for m in (materials[0], materials[1] if back_clip else SLAB, materials[2] if len(materials) > 2 else RIM):
        mesh.materials.append(m)
    ob.location = place((x0 + x1) / 2, (y0 + y1) / 2)
    ob.parent = parent
    return ob


def place(px, py, lift=0.0):
    return Vector(((px - SW / 2) * UNIT, -lift, (SH / 2 - py) * UNIT))


def empty(location=(0, 0, 0), rotation=(0, 0, 0)):
    ob = bpy.data.objects.new("rig", None)
    ob.location, ob.rotation_euler = location, [math.radians(a) for a in rotation]
    scene.collection.objects.link(ob)
    return ob


def light(location, target, color, energy, size):
    data = bpy.data.lights.new("area", "AREA")
    data.energy, data.color, data.size = energy, color, size
    ob = bpy.data.objects.new("area", data)
    ob.location = location
    ob.rotation_euler = (Vector(target) - Vector(location)).to_track_quat("-Z", "Y").to_euler()
    scene.collection.objects.link(ob)
    return ob


def halo(location, size, color, strength):
    """A soft pool of light in the air: additive, never hides anything."""
    mesh = bpy.data.meshes.new("halo")
    s = size / 2
    mesh.from_pydata([(-s, 0, -s), (s, 0, -s), (s, 0, s), (-s, 0, s)], [], [(0, 1, 2, 3)])
    layer = mesh.uv_layers.new()
    for i, c in enumerate([(0, 0), (1, 0), (1, 1), (0, 1)]):
        layer.data[i].uv = c
    ob = bpy.data.objects.new("halo", mesh)
    ob.location = location
    scene.collection.objects.link(ob)
    m = bpy.data.materials.new("halo")
    m.use_nodes = True
    m.surface_render_method = "BLENDED"
    n, l = m.node_tree.nodes, m.node_tree.links
    n.clear()
    out, coord = n.new("ShaderNodeOutputMaterial"), n.new("ShaderNodeTexCoord")
    mapping, grad = n.new("ShaderNodeMapping"), n.new("ShaderNodeTexGradient")
    mapping.inputs["Location"].default_value = (-1, -1, 0)
    mapping.inputs["Scale"].default_value = (2, 2, 1)
    grad.gradient_type = "QUADRATIC_SPHERE"
    emit, clear, add = n.new("ShaderNodeEmission"), n.new("ShaderNodeBsdfTransparent"), n.new("ShaderNodeAddShader")
    emit.inputs["Color"].default_value = (*color, 1)
    mul = n.new("ShaderNodeMath")
    mul.operation = "MULTIPLY"
    mul.inputs[1].default_value = strength
    l.new(coord.outputs["UV"], mapping.inputs["Vector"])
    l.new(mapping.outputs[0], grad.inputs[0])
    l.new(grad.outputs["Fac"], mul.inputs[0])
    l.new(mul.outputs[0], emit.inputs["Strength"])
    l.new(emit.outputs[0], add.inputs[0])
    l.new(clear.outputs[0], add.inputs[1])
    l.new(add.outputs[0], out.inputs["Surface"])
    ob.data.materials.append(m)
    return ob


def floor(z=-5.4, rough=0.22):
    mesh = bpy.data.meshes.new("floor")
    mesh.from_pydata([(-90, -50, z), (90, -50, z), (90, 90, z), (-90, 90, z)], [], [(0, 1, 2, 3)])
    ob = bpy.data.objects.new("floor", mesh)
    scene.collection.objects.link(ob)
    mesh.materials.append(solid((0.012, 0.014, 0.02), rough, 0.0, name="floor"))
    return ob


def dust(count=90, seed=3):
    """Slow motes that give the camera moves something to pass."""
    rng = random.Random(seed)
    mesh = bpy.data.meshes.new("mote")
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=1, radius=0.018)
    bm.to_mesh(mesh)
    bm.free()
    mesh.materials.append(solid(COLOR, 0.5, 0, 2.2, name="mote"))
    for _ in range(count):
        ob = bpy.data.objects.new("mote", mesh)
        ob.location = (rng.uniform(-18, 18), rng.uniform(1.5, 10), rng.uniform(-5, 9))  # Behind the panels.
        scene.collection.objects.link(ob)
        a, phase = rng.uniform(0.1, 0.4), rng.uniform(0, 6)
        base = ob.location.copy()
        animate.append(lambda t, ob=ob, a=a, p=phase, b=base: setattr(
            ob, "location", b + Vector((math.sin(t * 0.3 + p) * a, 0, math.cos(t * 0.24 + p) * a + t * 0.05))))


animate = []  # Functions of the local time, applied to every frame.
camera = bpy.data.objects.new("camera", bpy.data.cameras.new("camera"))
camera.data.lens = LENS
camera.data.clip_end = 400
scene.collection.objects.link(camera)
scene.camera = camera


def shoot(keys, focus=True):
    """Camera keys: {"t", "at": [px, py], "width": pixels across the frame, "yaw", "pitch", "roll", "lift"}."""
    def value(name, default):
        return [{"t": k["t"], "v": k.get(name, default)} for k in keys]

    at, width = value("at", [960, 540]), value("width", 2000)
    yaw, pitch, roll, lift = (value(n, 0.0) for n in ("yaw", "pitch", "roll", "lift"))

    def apply(t):
        target = place(*track(at, t), track(lift, t))
        distance = track(width, t) * UNIT * LENS / 36.0
        sway = 0.35
        y = math.radians(track(yaw, t) + math.sin(t * 0.55) * sway)
        p = math.radians(track(pitch, t) + math.cos(t * 0.43) * sway)
        offset = Euler((-p, 0, y)).to_matrix() @ Vector((0, -distance, 0))
        camera.location = target + offset
        camera.rotation_euler = ((-offset).to_track_quat("-Z", "Y").to_matrix() @ Matrix.Rotation(
            math.radians(track(roll, t)), 3, "Z")).to_euler()
        camera.data.dof.focus_distance = distance
    animate.append(apply)
    if focus:
        camera.data.dof.use_dof = True
        camera.data.dof.aperture_fstop = SHOT.get("fstop", 0.35)


def studio(strength=1.0, back=9.0):
    floor()
    light((-9, -10, 9), (0, 0, 0), (0.75, 0.85, 1.0), 900 * strength, 7)
    light((11, -6, 4), (0, 0, 0), COLOR, 700 * strength, 5)
    light((0, 9, 8), (0, 0, 0), COLOR, 1100 * strength, 9)
    halo((-7, back, 2.5), 26, COLOR, 0.13)
    halo((9, back + 2, -1), 30, (0.12, 0.2, 0.55), 0.16)
    dust()


# ------------------------------------------------------------------------------------------------ shots
def shot_flip():
    """The plain interface breaks into tiles that turn over, one wave, into the themed one."""
    studio()
    front, rear = panel_material(SHOT["clips"][0]), panel_material(SHOT["clips"][1])
    cols, rows = SHOT.get("grid", [12, 7])
    begin, spread, turn = SHOT["flip"]
    side = solid((0.05, 0.07, 0.09), 0.25, 0.7, 0.0, name="edge")
    for c in range(cols):
        for r in range(rows):
            rect = (c * SW / cols, r * SH / rows, (c + 1) * SW / cols, (r + 1) * SH / rows)
            ob = card(rect, (front, rear, side), radius=0.5, depth=0.06, back_clip=True)
            home = ob.location.copy()
            delay = begin + spread * (c / cols * 0.75 + r / rows * 0.25)

            def move(t, ob=ob, home=home, delay=delay, c=c, r=r):
                u = ease((t - delay) / turn)
                pop = math.sin(math.pi * max(0.0, min(1.0, (t - delay) / turn)))
                ob.rotation_euler = (0, 0, math.pi * u)
                ob.location = home + Vector((0, -pop * (1.3 + 0.5 * math.sin(c * 1.7 + r)), pop * 0.12))
                ob.scale = [1 - 0.05 * pop] * 3
            animate.append(move)
    glow = light((-9, -2.2, 0), (-9, 1, 0), COLOR, 0, 2.5)

    def sweep(t):
        u = (t - begin) / (spread + turn)
        glow.location.x = -10 + 20 * u
        glow.data.energy = 900 * math.sin(math.pi * max(0.0, min(1.0, u)))
    animate.append(sweep)
    shoot(SHOT["camera"])


def shot_hero():
    """One recording as a single large panel; the camera follows the work on it."""
    studio()
    card((0, 0, SW, SH), (panel_material(SHOT["clips"][0]),), radius=22)
    shoot(SHOT["camera"])


def shot_explode():
    """Parts of the interface lift off the page, each its own slab, and settle back."""
    studio()
    base = panel_material(SHOT["clips"][0], name="base")
    lit = panel_material(SHOT["clips"][0], name="lit")
    card((0, 0, SW, SH), (base,), radius=22)
    up, down = SHOT["lift"]
    layout = JOB["layouts"][SHOT["layout"]]

    def amount(t):
        return ease((t - up) / 1.1) * (1 - ease((t - down) / 1.0))

    animate.append(lambda t: setattr(base.node_tree.nodes["emit"].inputs["Strength"], "default_value", 1 - 0.72 * amount(t)))
    for i, (key, height) in enumerate(SHOT["parts"]):
        rect = layout[key] if isinstance(key, str) else key
        pad = SHOT.get("pad", 8)
        rect = (rect[0] - pad, rect[1] - pad, rect[2] + pad, rect[3] + pad)
        ob = card(rect, (lit,), radius=16, depth=0.05)
        home = ob.location.copy()

        def move(t, ob=ob, home=home, i=i, height=height):
            stagger = i * 0.07
            u = back_out((t - up - stagger) / 0.9) * (1 - ease((t - down - stagger * 0.5) / 0.9))
            ob.location = home + Vector((0, -0.055 - height * max(0.0, u) - 0.05 * math.sin(t * 1.3 + i) * u, 0))
        animate.append(move)
    shoot(SHOT["camera"])


def shot_layers():
    """Full panels stacked in depth, spread apart so each can be read, then closed again."""
    studio(back=14.0)
    opened, closed = SHOT["spread"]
    clips = SHOT["clips"]
    for i, clip in enumerate(clips):
        ob = card((0, 0, SW, SH), (panel_material(clip),), radius=22, depth=0.08)

        def move(t, ob=ob, i=i):
            # Apart in depth first, then sideways and turned, so the panels never cut through each other.
            apart = ease((t - opened) / 1.0) * (1 - ease((t - closed - 0.7) / 0.9))
            u = ease((t - opened - 0.7 - i * 0.1) / 1.2) * (1 - ease((t - closed) / 1.0))
            k = i - (len(clips) - 1) / 2
            ob.location = (k * 7.4 * u, i * 0.12 + i * 5.0 * apart, k * 1.0 * u)
            ob.rotation_euler = (0, 0, math.radians(-34) * u)
        animate.append(move)
    shoot(SHOT["camera"])


def shot_pair():
    """Two recordings side by side like an open book."""
    studio()
    for clip, sign in zip(SHOT["clips"], (-1, 1)):
        rig = empty()
        ob = card((0, 0, SW, SH), (panel_material(clip),), radius=22, parent=rig)
        ob.location = (sign * 8.25, 0, 0)

        def move(t, rig=rig, sign=sign):
            u = back_out(t / 1.0)
            rig.rotation_euler = (0, 0, math.radians(sign * (44 - 31 * u)))
        animate.append(move)
    shoot(SHOT["camera"])


def shot_stage():
    """A curved LED wall above an operator's desk; both show live recordings."""
    floor(-5.2, 0.12)
    wall = panel_material(SHOT["clips"][0], 1.0)
    cols, rows, radius = 16, 9, 26.0
    gap = solid((0.004, 0.005, 0.007), 0.6, name="gap")
    for c in range(cols):
        for r in range(rows):
            inset = 1.2
            rect = (c * 120 + inset, r * 120 + inset, (c + 1) * 120 - inset, (r + 1) * 120 - inset)
            ob = card(rect, (wall, gap, gap), radius=0.5, depth=0.12)
            a = ((c + 0.5) / cols - 0.5) * 1.12
            ob.location = (math.sin(a) * radius, 12 - (1 - math.cos(a)) * radius, (4.5 - (r + 0.5)) * 1.74 + 3.6)
            ob.rotation_euler = (0, 0, -a)
            ob.scale = (1.8, 1, 1.72)
            order = 0.012 * (abs(c - 7.5) * 3 + r)
            home = ob.location.copy()
            animate.append(lambda t, ob=ob, home=home, order=order: setattr(
                ob, "location", home + Vector((0, 0, 5 * (1 - ease_out((t + 0.45 - order) / 0.8))))))
    desk = card((0, 0, SW, SH), (panel_material(SHOT["clips"][1]),), radius=24, depth=0.3)
    desk.rotation_euler = (math.radians(-58), 0, 0)
    desk.scale = (0.62, 0.62, 0.62)
    desk.location = (0, -4.6, -2.9)
    animate.append(lambda t: setattr(desk, "location", Vector((0, -4.6, -2.9 - 3.5 * (1 - ease_out((t + 0.1) / 1.0))))))
    for i in range(7):
        x = (i - 3) * 4.6
        beam = light((x, 3, 13), (x * 0.4, -2, -5), COLOR if i % 2 else (0.35, 0.45, 1.0), 0, 0.5)
        beam.data.spread = math.radians(30)

        def pulse(t, beam=beam, i=i, x=x):
            beat = t / JOB["beat"]
            beam.data.energy = 2600 * (0.35 + 0.65 * max(0.0, 1 - (beat + i * 0.5) % 4 / 1.6))
            to = Vector((x * 0.4 + math.sin(t * 0.8 + i) * 5, -2, -5)) - beam.location
            beam.rotation_euler = to.to_track_quat("-Z", "Y").to_euler()
        animate.append(pulse)
    halo((0, 16, 4), 60, COLOR, 0.035)
    dust(70)
    shoot(SHOT["camera"])


def shot_wall():
    """Every recording at once: a curved wall that the camera leaves behind."""
    floor(-9.5, 0.16)
    light((0, -14, 12), (0, 6, 0), (0.8, 0.88, 1), 1800, 12)
    halo((0, 16, 0), 70, COLOR, 0.10)
    dust(80)
    cols, rows, radius = 5, 3, 46.0
    for k, clip in enumerate(SHOT["clips"][:cols * rows]):
        c, r = k % cols, k // cols
        ob = card((0, 0, SW, SH), (panel_material(clip),), radius=26, depth=0.16)
        a = (c - (cols - 1) / 2) * 0.375
        home = Vector((math.sin(a) * radius, radius * (1 - math.cos(a)) * -0.55, (1 - r) * 9.7))
        ob.rotation_euler = (0, 0, -a * 0.55)
        distance = abs(c - 2) + abs(r - 1)

        def move(t, ob=ob, home=home, d=distance):
            u = 1.0 if d == 0 else back_out((t - 0.5 - d * 0.16) / 0.9)
            ob.location = home + Vector((0, 26 * (1 - u), 0))
        animate.append(move)
    shoot(SHOT["camera"], focus=False)


def shot_mark():
    """The mark of the library: three nodes and a link, in glass, with the recordings drifting behind."""
    studio(1.4)
    colors = [COLOR, (0.38, 0.25, 0.95), (0.92, 0.52, 0.15)]
    balls = []
    for i, c in enumerate(colors):
        bpy.ops.mesh.primitive_uv_sphere_add(segments=64, ring_count=32, radius=0.62)
        ob = bpy.context.object
        bpy.ops.object.shade_smooth()
        ob.data.materials.append(solid(c, 0.16, 0.0, 0.55))
        balls.append(ob)
    bars = []
    for _ in range(2):
        bpy.ops.mesh.primitive_cylinder_add(vertices=48, radius=0.11, depth=1)
        ob = bpy.context.object
        bpy.ops.object.shade_smooth()
        ob.data.materials.append(solid((0.75, 0.8, 0.88), 0.2, 0.9))
        bars.append(ob)
    offset = SHOT.get("offset", [0, 0, 0])

    def move(t):
        points = []
        for i, ob in enumerate(balls):
            u = back_out((t - 0.12 * i) / 0.8)
            bob = math.sin(t * 2.1 + i * 1.3) * 0.16
            p = Vector(((i - 1) * 2.25 + offset[0], -5 + offset[1], offset[2] + bob + (1 - u) * 6))
            ob.location, ob.scale = p, [max(0.001, u)] * 3
            points.append(p)
        for ob, a, b in zip(bars, points, points[1:]):
            ob.location = (a + b) / 2
            ob.scale = (1, 1, (b - a).length)
            ob.rotation_euler = (b - a).to_track_quat("Z", "Y").to_euler()
    animate.append(move)
    rng = random.Random(5)
    for i, clip in enumerate(SHOT["clips"]):
        a = i / len(SHOT["clips"]) * math.tau
        ob = card((0, 0, SW, SH), (panel_material(clip, 0.55),), radius=24, depth=0.12)
        ob.scale = [0.5] * 3
        ob.rotation_euler = (0, 0, rng.uniform(-0.3, 0.3))
        animate.append(lambda t, ob=ob, a=a: setattr(ob, "location", Vector((
            math.cos(a + t * 0.10) * 11.5, 5.0 + math.sin(a * 2) * 1.5, math.sin(a + t * 0.10) * 5.6 + 0.4))))
    shoot(SHOT["camera"])


globals()["shot_" + SHOT["scene"]]()

# ------------------------------------------------------------------------------------------------ render
# Motion blur needs real animation curves, so every animated value is sampled per frame and written in bulk.
SAMPLES = list(range(max(0, JOB["first"] - 1), JOB["last"] + 1))
moving = [ob for ob in scene.objects if ob.type in {"MESH", "CAMERA", "LIGHT", "EMPTY"}]
emitters = [m for m in bpy.data.materials if m.node_tree and m.node_tree.nodes.get("emit")]
tracks = {}  # (owner, data path, index) -> values


def sample(owner, path, index, value):
    tracks.setdefault((owner, path, index), []).append(value)


for number in SAMPLES:
    for function in animate:
        function(number / FPS)
    for ob in moving:
        for path in ("location", "rotation_euler", "scale"):
            for index, value in enumerate(getattr(ob, path)):
                sample(ob, path, index, value)
        if ob.type == "LIGHT":
            sample(ob.data, "energy", 0, ob.data.energy)
    sample(camera.data, "dof.focus_distance", 0, camera.data.dof.focus_distance)
    for m in emitters:
        sample(m.node_tree, 'nodes["emit"].inputs[1].default_value', 0, m.node_tree.nodes["emit"].inputs[1].default_value)

bags = {}
for (owner, path, index), values in tracks.items():
    if max(values) - min(values) < 1e-7:
        continue
    if owner not in bags:
        action = bpy.data.actions.new("bake")
        slot = action.slots.new(owner.id_type, owner.name)
        data = owner.animation_data_create()
        data.action, data.action_slot = action, slot
        bags[owner] = anim_utils.action_ensure_channelbag_for_slot(action, slot)
    curve = bags[owner].fcurves.new(path, index=index)
    curve.keyframe_points.add(len(values))
    curve.keyframe_points.foreach_set("co", [c for number, value in zip(SAMPLES, values) for c in (number + 1, value)])
    curve.keyframe_points.foreach_set("interpolation", [1] * len(values))  # LINEAR
    curve.update()

for index in range(JOB["first"], JOB["last"], JOB.get("step", 1)):
    scene.frame_set(index + 1)
    scene.render.filepath = f"{JOB['out']}/{index:05d}.png"
    bpy.ops.render.render(write_still=True)
print("STAGE DONE")
