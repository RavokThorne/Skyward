"""Model Skyward's original scenery and hero.  blender -b --factory-startup -P Tools/Kit.py -- OUT_DIR [name ...]
Written in Unreal centimetres and axes; converted on export. Vertex color: R shade, G sway, B tint pick, A spare. Every shape is computed here."""
import math, sys
from pathlib import Path
import bpy, bmesh
import numpy as np
from mathutils import Matrix, Vector, noise
a_ = sys.argv[sys.argv.index("--") + 1:]; OUT = Path(a_[0]).resolve(); OUT.mkdir(parents=True, exist_ok=True); only = set(a_[1:]); TAU = math.tau
bpy.ops.wm.read_factory_settings(use_empty=True)
rad = lambda a: np.array([math.cos(a), math.sin(a), 0.]); up = np.array([0, 0, 1.]); unit = lambda v: v / max(1e-9, np.linalg.norm(v))


class Kit:
    def __init__(s): s.v, s.f, s.uv, s.c, s.n, s.m = [], [], [], [], [], []; s.mats = []
    def mat(s, name):
        if name not in s.mats: s.mats.append(name)
        return s.mats.index(name)
    def face(s, pts, mat, uv=None, col=(1, 0, .5), nrm=None):
        """col and nrm may be one value or one per corner. No nrm means a flat face."""
        P = [np.asarray(p, float) for p in pts]; k = len(P); i = len(s.v); s.v += P; s.f.append(list(range(i, i + k))); s.m.append(s.mat(mat)); s.uv += list(uv) if uv is not None else [(0, 0)] * k
        s.c += [tuple(col)] * k if np.ndim(col) == 1 else [tuple(x) for x in col]; n = unit(np.cross(P[1] - P[0], P[2] - P[0])); s.n += [n] * k if nrm is None else [unit(np.asarray(x, float)) for x in (nrm if np.ndim(nrm) == 2 else [nrm] * k)]
    def grid(s, P, mat, uv, col=None, closed=False, smooth=True, flip=False):
        """P[row][col] points. Smooth normals from the surface itself."""
        P = np.asarray(P, float); R, C = P.shape[:2]; du = np.gradient(P, axis=1) if not closed else np.concatenate([(P[:, 1:2] - P[:, -2:-1]), P[:, 2:] - P[:, :-2], (P[:, 1:2] - P[:, -2:-1])], 1); dv = np.gradient(P, axis=0); N = np.cross(du, dv); N /= np.maximum(np.linalg.norm(N, axis=-1, keepdims=True), 1e-9); N = -N if flip else N
        for r in range(R - 1):
            for c in range(C - 1):
                q = [(r, c), (r, c + 1), (r + 1, c + 1), (r + 1, c)]; q = q[::-1] if flip else q; p = [P[i] for i in q]
                if np.linalg.norm(np.cross(p[2] - p[0], p[3] - p[1])) < 1e-6: continue
                s.face(p, mat, [uv[i] for i in q], [(1, 0, .5) if col is None else col[i] for i in q], [N[i] for i in q] if smooth else None)
    def lathe(s, prof, mat, S=24, at=(0, 0, 0), fold=None, tile=(2, 1), col=None, squash=(1, 1)):
        """prof: (radius, z) from bottom to top. fold(angle, t) scales the radius."""
        R = len(prof); L = np.concatenate([[0], np.cumsum([math.dist(prof[i], prof[i + 1]) for i in range(R - 1)])]); P = np.zeros((R, S + 1, 3)); uv = np.zeros((R, S + 1, 2)); C = np.ones((R, S + 1, 3)) * (1, 0, .5)
        for i, (r, z) in enumerate(prof):
            for j in range(S + 1):
                a = TAU * j / S; k = r * (fold(a, i / (R - 1)) if fold else 1); P[i, j] = np.array(at) + (k * math.cos(a) * squash[0], k * math.sin(a) * squash[1], z); uv[i, j] = (tile[0] * j / S, tile[1] * L[i] / max(L[-1], 1e-6))
                if col: C[i, j] = col(a, i / (R - 1))
        s.grid(P, mat, uv, C, closed=True)
    def block(s, c, r, mat, bev=4., ang=0., jit=0., seed=0):
        """Beveled box, half sizes r, optionally chipped."""
        bm = bmesh.new(); bmesh.ops.create_cube(bm, size=2); [setattr(v, "co", Vector((v.co.x * r[0], v.co.y * r[1], v.co.z * r[2]))) for v in bm.verts]; b = min(bev, min(r) * .45); bmesh.ops.bevel(bm, geom=bm.edges[:], offset=b, segments=2, profile=.6, affect="EDGES")
        if jit: bmesh.ops.subdivide_edges(bm, edges=[e for e in bm.edges if e.calc_length() > 45], cuts=2, use_grid_fill=True)
        M = Matrix.Rotation(ang, 3, "Z")
        if jit: [setattr(v, "co", v.co + noise.noise_vector(v.co * .021 + Vector((seed * 7.3, 0, 0))) * jit) for v in bm.verts]
        bm.normal_update()
        for f in bm.faces: big = f.calc_area() > 60; s.face([np.array(M @ v.co) + c for v in f.verts], mat, None, (1, 0, .5), [np.array(M @ (f.normal if big else v.normal)) for v in f.verts])
        bm.free()
    def tube(s, pts, r, mat, S=10, tile=1., col=None, close=True):
        P = [np.asarray(p, float) for p in pts]; R = [r] * len(P) if np.isscalar(r) else r; t = [unit(P[min(i + 1, len(P) - 1)] - P[max(i - 1, 0)]) for i in range(len(P))]; x = unit(np.cross(t[0], up if abs(t[0][2]) < .9 else (1, 0, 0))); G = np.zeros((len(P), S + 1, 3)); uv = np.zeros((len(P), S + 1, 2)); C = np.ones((len(P), S + 1, 3)) * (1, 0, .5); L = 0
        for i, p in enumerate(P):
            x = unit(x - t[i] * x.dot(t[i])); y = np.cross(t[i], x); L += np.linalg.norm(p - P[i - 1]) if i else 0
            for j in range(S + 1): a = TAU * j / S; G[i, j] = p + (x * math.cos(a) + y * math.sin(a)) * R[i]; uv[i, j] = (j / S * tile, L / 200 * tile); C[i, j] = col(i / (len(P) - 1)) if col else (1, 0, .5)
        s.grid(G, mat, uv, C, closed=True)
    def ball(s, p, r, mat, S=16, R=10, bump=0., seed=0, col=None):
        p, r = np.asarray(p, float), np.broadcast_to(np.asarray(r, float), 3); G = np.zeros((R + 1, S + 1, 3)); uv = np.zeros((R + 1, S + 1, 2)); C = np.ones((R + 1, S + 1, 3)) * (1, 0, .5)
        for i in range(R + 1):
            b = math.pi * (i / R - .5)
            for j in range(S + 1): d = rad(TAU * j / S) * math.cos(b) + up * math.sin(b); k = 1 + (bump * noise.noise(Vector(d * 1.7) + Vector((seed * 3.1, 0, 0))) if bump else 0); G[i, j] = p + d * r * k; uv[i, j] = (2 * j / S, i / R); C[i, j] = col(d) if col else (1, 0, .5)
        s.grid(G, mat, uv, C, closed=True)
    def card(s, p, n, size, mat, cell, spin, col, nrm, bend=.12):
        """Leaf card facing n, a quarter of the sheet, slightly cupped."""
        n = unit(n); x = unit(np.cross(n, up if abs(n[2]) < .95 else (1, 0, 0))); y = np.cross(n, x); x, y = x * math.cos(spin) + y * math.sin(spin), y * math.cos(spin) - x * math.sin(spin); u0, v0 = (cell % 2) * .5, (cell // 2) * .5; q = [(-1, -1), (1, -1), (1, 1), (-1, 1)]; P = [p + (x * u + y * v) * size - n * size * bend for u, v in q]; U = [(u0 + .25 + .25 * u, v0 + .25 + .25 * v) for u, v in q]; mid = p + n * size * bend; um = (u0 + .25, v0 + .25)
        for i in range(4): j = (i + 1) % 4; s.face([P[i], P[j], mid], mat, [U[i], U[j], um], col, [nrm(P[i]), nrm(P[j]), nrm(mid)])
    def save(s, name):
        me = bpy.data.meshes.new(name); V = np.array(s.v) * (.01, -.01, .01); me.from_pydata(V.tolist(), [], [f[::-1] for f in s.f]); L = [i for f in s.f for i in f[::-1]]; ul = me.uv_layers.new(name="UVMap"); ul.data.foreach_set("uv", np.array([s.uv[i] for i in L], np.float32).ravel()); vc = me.color_attributes.new("Col", "BYTE_COLOR", "CORNER"); vc.data.foreach_set("color_srgb", np.array([(*s.c[i], 1) for i in L], np.float32).ravel())
        [me.materials.append(bpy.data.materials.get(m) or bpy.data.materials.new(m)) for m in s.mats]; me.polygons.foreach_set("material_index", s.m); me.polygons.foreach_set("use_smooth", [True] * len(me.polygons)); me.normals_split_custom_set([tuple(np.array(s.n[i]) * (1, -1, 1)) for i in L]); me.update(); o = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(o)
        bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
        bpy.ops.export_scene.fbx(filepath=str(OUT / f"{name}.fbx"), use_selection=True, object_types={"MESH"}, mesh_smooth_type="OFF", axis_forward="-Y", axis_up="Z", apply_scale_options="FBX_SCALE_NONE", colors_type="SRGB", bake_anim=False, path_mode="RELATIVE")
        tris = sum(len(f) - 2 for f in s.f); b = np.array(s.v); print("KIT", name, tris, "tris", s.mats, np.round(b.min(0)).astype(int).tolist(), np.round(b.max(0)).astype(int).tolist(), flush=True)


# ------------------------------------------------------------------------------------------------ plants
def tree(name, seed, style):
    k, g = Kit(), np.random.default_rng(seed); lean = rad(g.random() * TAU) * g.uniform(20, 60); H = 560; spine = lambda t: lean * t * t + up * H * t + np.array([18 * math.sin(3 * t + seed), 18 * math.cos(2.4 * t + seed), 0]) * t
    ts = np.linspace(-.03, 1, 12); k.tube([spine(t) for t in ts], [74 * (1 - .62 * max(t, 0)) + 46 * math.exp(-max(t, 0) * 14) for t in ts], "Bark", 14, 2, lambda t: (min(1, .55 + t), 0, .5))
    for i in range(6): a = i * TAU / 6 + g.uniform(-.3, .3); d = rad(a); k.tube([d * 40 + up * 95, d * 88 + up * 34, d * 150 + up * 4, d * 215 - up * 22], [36, 28, 17, 5], "Bark", 8, 1, lambda t: (.55, 0, .5))
    blobs = []
    if style == "round": blobs = [(spine(1) + up * 175, 225)] + [(spine(1) + rad(i * TAU / 6 + g.uniform(-.3, .3)) * g.uniform(175, 225) + up * g.uniform(10, 130), g.uniform(140, 185)) for i in range(6)] + [(spine(1) + rad(1 + i * 2.1) * 95 + up * g.uniform(285, 330), 145) for i in range(3)]
    if style == "layered": blobs = [(spine(1) + rad(i * 2.4) * (i > 0) * (225 - z * .42) + up * z, (1.34, 1.34, .55, 195 - z * .22)) for i, z in enumerate((0, -20, 60, 110, 170, 230, 290, 340))] + [(spine(1) + up * 400, (1.1, 1.1, .7, 118))]
    if style == "wide": blobs = [(spine(1) + up * 120, 215)] + [(spine(1) + rad(i * TAU / 7) * g.uniform(235, 290) + up * g.uniform(0, 90), g.uniform(120, 160)) for i in range(7)] + [(spine(1) + rad(i * 2.1) * 120 + up * 215, 150) for i in range(3)]
    ctr = np.mean([b[0] for b in blobs], 0)
    for i, (p, r) in enumerate(blobs):
        R = np.array(r[:3]) * r[3] if np.ndim(r) else np.array([1, 1, .88]) * r
        if 0 < i < 8: b0 = spine(g.uniform(.62, .92)); k.tube([b0, (b0 + p) / 2 - up * 22, p], [22, 15, 6], "Bark", 7, 1, lambda t: (.55, 0, .5))
        n = int(62 * (R.max() / 170) ** 2)
        for j in range(n):
            z = 1 - 2 * (j + .5) / n; d = rad(j * 2.39996 + i) * math.sqrt(1 - z * z) + up * z; q = p + d * R * g.uniform(.80, 1.02); face = unit(d + np.array(g.normal(0, .42, 3))); shade = np.clip(.60 + .28 * d[2] + .20 * (q[2] - ctr[2]) / 250 + .10 * np.linalg.norm(q - ctr) / 300, .28, 1); nr = lambda x, p=p, R=R: .62 * unit((x - p) / R) + .38 * unit(x - ctr + up * 90)
            k.card(q, face, g.uniform(74, 104) * (R.max() / 170) ** .35, "Leaf", int(g.integers(4)), g.random() * TAU, (shade, .55 + .45 * min(1, np.linalg.norm(q - ctr) / 400), g.random()), nr)
        k.ball(p, R * .70, "LeafCore", 10, 6, .25, i, lambda d: (.30 + .10 * d[2], .5, .5))
    k.save(name)


def bush():
    k, g = Kit(), np.random.default_rng(9)
    for i, (p, r) in enumerate((((0, 0, 42), 92), ((78, 30, 26), 66), ((-62, 52, 24), 70), ((-20, -80, 22), 62))):
        p = np.array(p, float)
        for j in range(26): z = 1 - 1.35 * (j + .5) / 26; d = rad(j * 2.4 + i) * math.sqrt(1 - z * z) + up * z; q = p + d * r * g.uniform(.75, 1); k.card(q, unit(d + g.normal(0, .4, 3)), g.uniform(40, 56), "Leaf", int(g.integers(4)), g.random() * TAU, (np.clip(.5 + .4 * d[2] + q[2] / 500, .25, 1), .5, g.random()), lambda x, p=p: unit(x - p + up * 40))
        k.ball(p, r * .66, "LeafCore", 9, 5, .2, i, lambda d: (.30, .3, .5))
    k.save("Bush")


def ivy():
    """Hanging curtain, 100 wide, 260 long, top at 0, facing -X."""
    k, g = Kit(), np.random.default_rng(12)
    for i in range(9):
        y0, L = -52 + i * 13 + g.uniform(-4, 4), g.uniform(110, 265); pts = [np.array([-6 - 5 * math.sin(t * 4 + i), y0 + 9 * math.sin(t * 5 + i * 2), -L * t]) for t in np.linspace(0, 1, 8)]; k.tube(pts, [2.2] * 7 + [.6], "Bark", 5, 1, lambda t: (.6, .3 * t, .5))
        for t in np.linspace(.02, .98, int(L / 15)): p = np.array([-10 - 5 * math.sin(t * 4 + i), y0 + 9 * math.sin(t * 5 + i * 2) + g.uniform(-7, 7), -L * t]); k.card(p, unit(np.array([-1, g.normal(0, .5), g.normal(.25, .3)])), g.uniform(17, 25), "Leaf", int(g.integers(4)), g.random() * TAU, (.62 + .3 * g.random(), .25 + .6 * t, g.random()), lambda x: np.array([-1, 0, .5]))
    k.save("Ivy")


def blade(k, p, a, H, w, curve, lo, hi, seg=3, mat="Blade", sway=1.):
    d, s = rad(a), rad(a + math.pi / 2); P = [(p + d * curve * (t ** 2) * H + up * H * (t - .18 * curve * t * t), w * (1 - t ** 1.6)) for t in np.linspace(0, 1, seg + 1)]; n = unit(up * 1.1 + d * -.25)
    for i in range(seg):
        (A, wa), (B, wb) = P[i], P[i + 1]; ta, tb = i / seg, (i + 1) / seg; c = lambda t: (lo + (hi - lo) * t, sway * t * t, .5)
        if i < seg - 1: k.face([A - s * wa, A + s * wa, B + s * wb, B - s * wb], mat, [(0, ta), (1, ta), (1, tb), (0, tb)], [c(ta), c(ta), c(tb), c(tb)], n)
        else: k.face([A - s * wa, A + s * wa, B], mat, [(0, ta), (1, ta), (.5, 1)], [c(ta), c(ta), c(1)], n)


def grass(name, seed, count, spread, lo, hi, width):
    k, g = Kit(), np.random.default_rng(seed)
    for i in range(count): a = g.random() * TAU; r = spread * math.sqrt(g.random()); blade(k, rad(a) * r, a + g.normal(0, .9), g.uniform(lo, hi) * (1 - .35 * r / spread), g.uniform(.75, 1.15) * width, g.uniform(.15, .75), .34, g.uniform(.85, 1.0))
    k.save(name)


def flower(name, seed, kind):
    """Blossom color comes from the instance; petals use the Petal material."""
    k, g = Kit(), np.random.default_rng(seed)
    for i in range(6):
        a = g.random() * TAU; p = rad(a) * g.uniform(4, 24); H = g.uniform(26, 48); top = p + rad(a) * 5 + up * H; k.tube([p, p + up * H * .55 + rad(a) * 1.5, top], [.8, .7, .6], "Blade", 5, 1, lambda t: (.45 + .3 * t, t * t, .5))
        for j in range(3): blade(k, p, a + j * 2.1, g.uniform(12, 20), 2.0, .8, .4, .85)
        n = {"daisy": 11, "bell": 6, "star": 5}[kind]; tilt = unit(up + rad(a) * .45); x = unit(np.cross(tilt, (0, 1, 0))); y = np.cross(tilt, x); L = {"daisy": 8.5, "bell": 9.5, "star": 10}[kind]; W = {"daisy": 1.7, "bell": 3.6, "star": 3.2}[kind]; rise = {"daisy": .12, "bell": 1.25, "star": .45}[kind]; hue = g.random()
        for j in range(n):
            b = TAU * j / n; o = x * math.cos(b) + y * math.sin(b); s = np.cross(tilt, o); m = top + o * L * .55 + tilt * L * .5 * rise; e = top + o * L * (1 if kind != "bell" else .8) + tilt * L * (rise * .72 if kind != "bell" else 1.3); q = [top + o * .8, m + s * W, e, m - s * W]; k.face(q, "Petal", [(.5, 0), (1, .5), (.5, 1), (0, .5)], [(.62, 1, hue), (.92, 1, hue), (1, 1, hue), (.86, 1, hue)], unit(tilt + o * .3))
        k.ball(top + tilt * .7, (2.1, 2.1, 1.5), "Pollen", 7, 4, 0, 0, lambda d: (1, 1, .5))
    k.save(name)


# ------------------------------------------------------------------------------------------------ stone
def ornament(k, x, y, z, r, mat, face=-1):
    """Raised sun disc on a wall facing face*X."""
    for rr, w in ((r, .09), (r * .62, .07)):
        pts = [np.array([x + face * 2, y + rr * math.cos(t), z + rr * math.sin(t)]) for t in np.linspace(0, TAU, 33)]; k.tube(pts, r * w, mat, 7)
    k.ball((x + face * 2, y, z), (r * .16, r * .30, r * .30), mat, 14, 8)
    for i in range(12):
        t = i * TAU / 12; o = np.array([0, math.cos(t), math.sin(t)]); s = np.array([0, -math.sin(t), math.cos(t)]); A = np.array([x + face * 1, y, z]); L = r * (1.62 if i % 2 == 0 else 1.36); tip = A + o * L; b0, b1 = A + o * r * 1.12 - s * r * .12, A + o * r * 1.12 + s * r * .12; ridge = A + o * r * 1.22 + np.array([face * r * .13, 0, 0]); q = [(b0, b1, ridge), (b1, tip, ridge), (tip, b0, ridge)]; [k.face(f if face > 0 else f[::-1], mat) for f in q]


def arch():
    """Same envelope as the collision arch: posts at Y +-360, beam at 706, cap at 795."""
    k = Kit()
    for s in (-1, 1):
        y = 360 * s
        for z, h, w in ((26, 26, 138), (66, 14, 124), (92, 12, 112)): k.block((0, y, z), (w, w, h), "Stone", 6, 0, 2.2, s * 3 + z)
        for j in range(5): k.block((0, y, 160 + j * 96), (93, 93, 46), "Stone", 7, 0, 2.6, j * 5 + s)
        for sx in (-1, 1):
            for dy in (-1, 1): k.tube([(sx * 90, y + dy * 90, 112), (sx * 90, y + dy * 90, 590)], 11, "Stone", 10)
        for z, h, w, m in ((604, 10, 106, "Gold"), (624, 14, 118, "Stone"), (644, 10, 130, "Stone"), (658, 6, 136, "Gold")): k.block((0, y, z), (w, w, h), m, 5)
        for f in (-1, 1): ornament(k, f * 95, y, 352, 46, "Gold", f)
        for f in (-1, 1): k.block((f * 94, y, 200), (5, 52, 20), "Stone", 3); k.block((f * 94, y, 500), (5, 52, 20), "Stone", 3)
    for j in range(9): k.block((0, (j - 4) * 123, 712), (116 + 6 * (j == 4), 60, 50 + 8 * (j == 4)), "Stone", 7, 0, 2.4, 40 + j)
    for f in (-1, 1):
        k.block((f * 118, 0, 672), (7, 548, 6), "Gold", 3); k.block((f * 118, 0, 752), (7, 548, 6), "Gold", 3); ornament(k, f * 124, 0, 712, 34, "Gold", f)
        for y in (-420, -270, -150, 150, 270, 420): k.tube([np.array([f * 119, y + 26 * math.cos(t), 712 + 26 * math.sin(t)]) for t in np.linspace(0, TAU, 25)], 3.2, "Gold", 6)
    k.block((0, 0, 777), (138, 578, 12), "Stone", 5, 0, 1.5, 60)
    # Layered tile roof with a ridge and upturned ends.
    for f in (-1, 1):
        for r in range(4):
            for j in range(27): y = (j - 13) * 46 + (23 if r % 2 else 0); lift = 26 * (abs(y) / 610) ** 3; c = np.array([f * (142 - r * 38), y, 797 + r * 15 + lift]); k.block(c, (27, 22.6, 8.5), "Slate", 3, 0, 1.2, j + r * 31)
    ends = lambda t: np.array([0, 640 * t, 862 + 34 * abs(t) ** 3]); k.tube([ends(t) for t in np.linspace(-1, 1, 15)], 17, "Slate", 10); [k.ball(ends(s) + (0, 0, 4), (23, 23, 23), "Gold", 14, 9) for s in (-1, 1)]; k.save("Arch")


def column():
    """Temple column, 1630 high, radius 181 to 152 like the collision column."""
    k = Kit(); fl = lambda a, t: 1 - .055 * (abs(math.sin(a * 10)) ** .6 < .0) - .06 * (1 - abs(math.sin(a * 10))) ** 1.6
    k.block((0, 0, 18), (262, 262, 20), "Slate", 8, 0, 2, 1); k.lathe([(258, 36), (262, 52), (250, 76), (226, 84), (222, 104), (236, 122), (232, 142), (206, 154), (192, 176)], "Stone", 40); k.lathe([(208, 150), (214, 158), (208, 166)], "Gold", 40); k.lathe([(184, 170), (181, 420), (174, 800), (165, 1160), (154, 1450)], "Stone", 80, fold=fl); k.lathe([(162, 1440), (170, 1452), (162, 1464)], "Gold", 40); k.lathe([(156, 1460), (168, 1490), (200, 1530), (238, 1560), (246, 1580)], "Stone", 40)
    for i in range(12):
        a = i * TAU / 12; o, s = rad(a), rad(a + math.pi / 2); base = [(164, 1462), (190, 1510), (232, 1545), (262, 1540)]; P = np.zeros((4, 3, 3)); w = (24, 34, 26, 5)
        for r, (R, z) in enumerate(base):
            for c in range(3): P[r, c] = o * (R + (6 if c == 1 else 0)) + s * (c - 1) * w[r] + up * z
        k.grid(P, "Gold", np.zeros((4, 3, 2)))
    k.block((0, 0, 1602), (228, 228, 20), "Stone", 7, 0, 2, 7); k.block((0, 0, 1630), (240, 240, 9), "Gold", 4); k.lathe([(150, 1638), (120, 1652), (96, 1676)], "Stone", 28); k.save("Column")


def crystal(name, seed, spires):
    k, g = Kit(), np.random.default_rng(seed)
    for i in range(spires):
        a = g.random() * TAU; tilt = unit(up + rad(a) * (.0 if i == 0 else g.uniform(.18, .55))); p = rad(a) * (0 if i == 0 else g.uniform(18, 46)); H = 200 if i == 0 else g.uniform(70, 150); r = H * .155; x = unit(np.cross(tilt, (0, 1, 0))); y = np.cross(tilt, x); S = 6; w = g.uniform(.8, 1.15, S); ring = lambda h, m: [p - tilt * 14 + tilt * h + (x * math.cos(TAU * j / S + i) + y * math.sin(TAU * j / S + i)) * r * m * w[j] for j in range(S)]; A, B, C = ring(0, .78), ring(H * .70, 1.0), p + tilt * H
        for j in range(S): q = (j + 1) % S; k.face([A[j], A[q], B[q], B[j]], "Crystal", [(0, 0), (1, 0), (1, .7), (0, .7)], [(.35, 0, .5), (.35, 0, .5), (.8, 0, .5), (.8, 0, .5)]); k.face([B[j], B[q], C], "Crystal", [(0, .7), (1, .7), (.5, 1)], [(.8, 0, .5), (.8, 0, .5), (1, 0, .5)])
    k.save(name)


def boulder(name, seed):
    k = Kit(); G = np.zeros((19, 29, 3)); uv = np.zeros((19, 29, 2)); g = np.random.default_rng(seed); cut = [(unit(g.normal(0, 1, 3)), g.uniform(.62, .86)) for _ in range(13)]
    for i in range(19):
        for j in range(29):
            b = math.pi * (i / 18 - .5); d = rad(TAU * j / 28) * math.cos(b) + up * math.sin(b); r = min([1.] + [h / max(1e-3, d.dot(n)) for n, h in cut if d.dot(n) > 0]); r += .06 * noise.noise(Vector(d * 2.6) + Vector((seed, 0, 0))) + .025 * noise.noise(Vector(d * 7)); G[i, j] = d * 100 * r * (1.15, .95, .8)
    k.grid(G, "Rock", uv, closed=True); k.save(name)


# ------------------------------------------------------------------------------------------------ hero
def hero():
    """Traveler, feet at -85, facing +X."""
    k = Kit(); fold = lambda a, t: 1 + (.085 * math.sin(a * 9 + .6) + .035 * math.sin(a * 17)) * (1 - t) ** 1.2; C = lambda s: (lambda a, t: (s * (.72 + .28 * t) * (.9 + .1 * math.sin(a * 9 + .6)), 0, .5))
    k.lathe([(46, -46), (49, -43), (46, -30), (40, -13), (33, 4), (27, 22), (24, 32)], "Robe", 72, fold=fold, tile=(3, 1.1), col=C(1), squash=(.92, 1)); k.lathe([(43, -44), (36, -22), (24, 10)], "Lining", 40, fold=lambda a, t: .97 * fold(a, t), squash=(.92, 1)); k.lathe([(47.4, -48), (50.2, -44), (48.6, -38)], "Gold", 72, fold=fold, squash=(.92, 1))
    k.lathe([(29.5, 1), (31.5, 5), (29.5, 9)], "Gold", 40, squash=(.92, 1)); k.ball((29, 0, 5), (3.5, 6.5, 6.5), "Gold", 14, 8); k.ball((31.5, 0, 5), (2.2, 4, 4), "Gem", 12, 7)
    cape = lambda a, t: 1 + .10 * math.sin(a * 7 + 1) * (1 - t) ** 1.5; k.lathe([(45, 2), (46, 5), (42, 18), (33, 32), (22, 40), (17, 44)], "Cape", 64, fold=cape, tile=(3, .7), col=C(1)); k.lathe([(45.6, 0), (47, 3.5), (45.4, 7)], "Gold", 64, fold=cape); k.lathe([(43, 3), (30, 25), (16, 40)], "Lining", 32, fold=lambda a, t: .96 * cape(a, t))
    # Hood: a smooth shell, open to the front, drawn to a point at the back.
    G = np.zeros((15, 25, 3)); uv = np.zeros((15, 25, 2)); I = G.copy()
    for i in range(15):
        for j in range(25): t, u = i / 14, j / 24; a = math.radians(48 + 264 * u); b = -.62 + 2.19 * t; r = 27 * math.cos(b) + 1.5; back = max(0, -math.cos(a)) ** 2; G[i, j] = (r * math.cos(a) * 1.04 - back * 7 * math.sin(max(0, b)), r * math.sin(a) * .98, 58 + 27 * math.sin(b) + back * 7 * max(0, t - .5)); I[i, j] = (G[i, j] - (0, 0, 58)) * .93 + (0, 0, 58); uv[i, j] = (u * 2, t)
    k.grid(G, "Cape", uv, np.array([[(.75 + .25 * i / 14, 0, .5)] * 25 for i in range(15)])); k.grid(I, "Lining", uv, flip=True); rim = [G[i, 0] for i in range(15)] + [G[i, 24] for i in range(14, -1, -1)]; k.tube(rim, 1.9, "Gold", 7); k.lathe([(19, 38), (24, 42), (23, 47), (19, 49)], "Cape", 36)
    k.ball((4, 0, 58), (18, 18.5, 21), "Shade", 22, 14); [k.ball((21.4, 7.2 * s, 60), (1.6, 2.5, 4.4), "Eyes", 12, 8) for s in (-1, 1)]
    for s in (-1, 1):
        k.tube([(2, 27 * s, 26), (6, 35 * s, 10), (13, 35 * s, -6), (17, 31 * s, -14)], [10, 11, 11.5, 13], "Robe", 16, .8, lambda t: (.92, 0, .5)); k.tube([(16.4, 31.4 * s, -13), (17.6, 30.6 * s, -16)], [14, 14], "Gold", 18); k.ball((19, 30 * s, -20), (6, 5.5, 7.5), "Leather", 12, 8)
    k.lathe([(4, 8), (13, 8.5), (15, 12), (13, 15.5), (4, 16)], "Gold", 28, at=(-41, 0, 0)) if False else None
    ornament(k, -41, 0, 20, 10, "Gold", -1); k.ball((-43.5, 0, 20), (2.6, 4.2, 4.2), "Gem", 14, 8)
    for s in (-1, 1): ts = np.linspace(0, 1, 9); P = np.zeros((9, 3, 3)); U = np.zeros((9, 3, 2)); [P.__setitem__((i, c), np.array([-27 - 34 * t, s * (9 + 9 * t) + (c - 1) * (5.5 + 2 * t), 36 - 62 * t + 7 * math.sin(t * 6 + s)])) or U.__setitem__((i, c), (c / 2 * .4, t)) for i, t in enumerate(ts) for c in range(3)]; k.grid(P, "Cape", U, np.array([[(1, t * .6, .5)] * 3 for t in ts])); k.grid(P, "Cape", U, np.array([[(.8, t * .6, .5)] * 3 for t in ts]), flip=True)
    k.save("Hero")


def shin():
    """One lower leg, ankle at the origin, reaching up under the robe. The game places it; see AWanderer::Steps."""
    k = Kit(); k.tube([(0, 0, 40), (0, 0, 24), (0, 0, 8), (0, 0, -1)], [10, 9.6, 8.2, 8.8], "Leather", 16); k.ball((0, 0, 40), (10, 10, 8), "Leather", 14, 8); k.tube([(0, 0, 9), (0, 0, 13)], [10, 10], "Gold", 16); k.save("Shin")


def foot():
    """One foot, ankle at the origin, sole at -11.5, toes toward +X."""
    k = Kit(); k.ball((0, 0, -1), (8.9, 8.9, 8.9), "Leather", 14, 9); k.ball((7, 0, -5), (15, 8, 6.5), "Leather", 16, 9); k.save("Foot")


def wing():
    """Left wing (toward -Y), hinge at the origin. Three overlapping rows of feathers along a curved arm. Vertex blue picks the feather color."""
    k = Kit(); arm = lambda t: np.array([-8 - 26 * t + 14 * math.sin(t * 3), -(6 + 118 * t), 6 + 62 * math.sin(t * 1.9)]); k.tube([arm(t) for t in np.linspace(0, 1, 14)], [6.5 * (1 - .75 * t) + 1 for t in np.linspace(0, 1, 14)], "Gold", 10)
    def feather(p, d, L, W, hue, shade, lift, bend):
        x = unit(np.cross(d, (1, 0, 0))); nrm = unit(np.cross(x, d)); nrm = -nrm if nrm[0] > 0 else nrm; P = np.zeros((6, 3, 3)); U = np.zeros((6, 3, 2)); C = np.zeros((6, 3, 3))
        for i, t in enumerate(np.linspace(0, 1, 6)):
            for c in range(3): P[i, c] = p + d * L * t + x * (c - 1) * W + nrm * (lift - 2.2 * abs(c - 1) - bend * t * t); U[i, c] = (c / 2, t); C[i, c] = (shade * (.72 + .28 * t), t, hue)
        k.grid(P, "Feather", U, C)
    for row, (n, L0, L1, W, hue, lift) in enumerate(((17, 92, 168, 23, .06, 0), (15, 62, 104, 19, .46, 4.6), (13, 34, 54, 15, .86, 8.8))):
        for i in range(n):
            t = (i + .3) / n; p = arm(t); a = math.radians(-97 + 100 * t ** 1.25); d = unit(np.array([-.42 + .20 * t, -math.cos(a) if False else -abs(math.cos(a)) * (1 if a > -math.pi / 2 else -.12), math.sin(a)])); L = L0 + (L1 - L0) * math.sin(min(1, t * 1.12) * math.pi / 2); feather(p, d, L, W * (1 - .18 * t), hue + .10 * (i % 2) - .05 + .10 * t * (row == 0), .82 + .18 * (i % 3) / 2, lift + .5 * (i % 2), L * .07)
    k.save("Wing")


def gem():
    k = Kit(); S = 8; w = [40, 54]; rg = lambda r, z, o=0: [rad(TAU * (j + o) / S) * r + up * z for j in range(S)]; T, U_, M, L, B = up * 112, rg(30, 62), rg(54, 12, .5), rg(38, -44), -up * 98; f = lambda *p, s=1.: k.face(p, "Ember", None, (s, 0, .5))
    for j in range(S): q = (j + 1) % S; f(U_[j], U_[q], T, s=1.); f(M[j], U_[q], U_[j], s=.86); f(M[j], M[q], U_[q], s=.93); f(L[q], M[q], M[j], s=.66) ; f(L[j], L[q], M[j], s=.6); f(B, L[q], L[j], s=.5)
    for r, z, t in ((78, 8, .16), (92, 0, -.2)): pts = [rad(a) * r + up * (z + r * t * math.sin(a)) for a in np.linspace(0, TAU, 49)]; k.tube(pts, 2.6, "Gold", 7)
    k.save("Shard")


jobs = dict(TreeA=lambda: tree("TreeA", 3, "round"), TreeB=lambda: tree("TreeB", 5, "layered"), TreeC=lambda: tree("TreeC", 8, "wide"), Bush=bush, Ivy=ivy, GrassA=lambda: grass("GrassA", 21, 26, 30, 17, 36, 1.5), GrassB=lambda: grass("GrassB", 22, 16, 22, 34, 66, 1.35), Daisy=lambda: flower("Daisy", 31, "daisy"), Bell=lambda: flower("Bell", 32, "bell"), Star=lambda: flower("Star", 33, "star"), Arch=arch, Column=column, CrystalA=lambda: crystal("CrystalA", 41, 6), CrystalB=lambda: crystal("CrystalB", 42, 4), RockA=lambda: boulder("RockA", 51), RockB=lambda: boulder("RockB", 52), Hero=hero, Shin=shin, Foot=foot, Wing=wing, Shard=gem)
for n, j in jobs.items():
    if not only or n in only: j()
