"""Draw frames of CJ's arm going to a gun on his body, with the same code as the add-on.

    python viewer.py <folder of the game> <output.png> <gun> [other gun] [--anim run_armed] [--view back|side|front]

We take the skeleton, the skin and the animations from the game. The place of a gun on his body comes from PLACES, which
follow the log of Weapons on Straps. In the game, the add-on uses the real place."""
import argparse, ctypes, glob, math, os, struct
import numpy as np
from PIL import Image, ImageDraw

ap = argparse.ArgumentParser()
ap.add_argument('game'); ap.add_argument('out'); ap.add_argument('guns', nargs='+')
ap.add_argument('--anim', default='idle_armed'); ap.add_argument('--over', default='')  # file.ifp:animation, played once over the first one
ap.add_argument('--view', default='back,side')
ap.add_argument('--frames', type=int, default=9); ap.add_argument('--size', type=int, default=230)
ap.add_argument('--holding', default='')  # the gun in his hand at the start
ap.add_argument('--depth', action='store_true')  # print how deep the gun in his hand is inside his body, and draw nothing
ap.add_argument('--two', default='')  # the guns that he has two of, separated by commas
ap.add_argument('--film', default='')  # also write a GIF in real time
args = ap.parse_args()
HERE = os.path.dirname(os.path.abspath(__file__))
core = ctypes.CDLL(os.path.join(HERE, 'viewer_core.dll'))

class Mat(ctypes.Structure): _fields_ = [('m', ctypes.c_float * 16)]
class Reach(ctypes.Structure):
    _fields_ = [('phase', ctypes.c_int), ('held', ctypes.c_int), ('want', ctypes.c_int), ('put_away', ctypes.c_int), ('time', ctypes.c_float),
                ('length', ctypes.c_float), ('weight', ctypes.c_float), ('w0', ctypes.c_float), ('goal', Mat), ('goal0', Mat)]
core.step.argtypes = [ctypes.POINTER(Reach), ctypes.c_int, ctypes.POINTER(Mat), ctypes.POINTER(Mat), ctypes.c_float]
core.apply.argtypes = [ctypes.POINTER(Mat), ctypes.POINTER(Mat), ctypes.POINTER(Mat), ctypes.c_float]
P_ = ctypes.POINTER
core.follow.argtypes = [P_(Reach), P_(Reach), P_(Mat), P_(Mat), ctypes.c_float]
core.apply_left.argtypes = core.apply.argtypes
def to_c(a): return Mat((ctypes.c_float * 16)(*np.asarray(a, dtype=np.float32).ravel()))
def from_c(m): a = np.array(m.m[:], dtype=float).reshape(4, 4); a[:, 3] = [0, 0, 0, 1]; return a

def chunks(b, o, e):
    while o + 12 <= e:
        t, s, _ = struct.unpack_from('<III', b, o); yield t, o + 12, s; o += 12 + s
def child(b, o, s, want): return [(p, n) for t, p, n in chunks(b, o, o + s) if t == want]

def geometry(b, o, s):
    p, _ = child(b, o, s, 1)[0]; flags, tris, verts, _ = struct.unpack_from('<IIII', b, p); p += 16
    if flags & 8: p += 4 * verts
    p += 8 * verts * ((flags >> 16 & 255) or (2 if flags & 0x80 else 1 if flags & 4 else 0))
    t = np.frombuffer(b, '<u2', tris * 4, p).reshape(-1, 4)[:, [1, 0, 3]].astype(int); p += 8 * tris + 24
    v = np.frombuffer(b, '<f4', verts * 3, p).reshape(-1, 3).astype(float)
    skin = None
    for e, n in child(b, o, s, 3):
        for m, _ in child(b, e, n, 0x116):
            bones, used, _, _ = b[m:m + 4]; m += 4 + used
            idx = np.frombuffer(b, 'u1', verts * 4, m).reshape(-1, 4); m += 4 * verts
            w = np.frombuffer(b, '<f4', verts * 4, m).reshape(-1, 4); m += 16 * verts
            inv = np.frombuffer(b, '<f4', bones * 16, m).reshape(-1, 4, 4).astype(float).copy(); inv[:, :3, 3] = 0; inv[:, 3, 3] = 1
            skin = idx, w, inv
    return v, t, skin

def model(b):
    _, o, s = next(chunks(b, 0, len(b)))
    f, n = child(b, o, s, 0xE)[0]; parts = list(chunks(b, f, f + n)); q = parts[0][1]; frames = []; names = {}; ids = {}; order = []
    for i in range(struct.unpack_from('<I', b, q)[0]):
        v = struct.unpack_from('<12fiI', b, q + 4 + 56 * i); m = np.eye(4); m[:3, :3] = np.array(v[:9]).reshape(3, 3); m[3, :3] = v[9:12]
        frames.append((m, v[12]))
    for i, (_, e, n) in enumerate(parts[1:]):
        for t, k, m in chunks(b, e, e + n):
            if t == 0x253F2FE: names[i] = b[k:k + m].split(b'\0')[0].decode('latin1')
            if t == 0x11E:
                _, ident, count = struct.unpack_from('<iii', b, k); ids[i] = ident
                if count: order = [struct.unpack_from('<iii', b, k + 20 + 12 * j)[0] for j in range(count)]
    g, n = child(b, o, s, 0x1A)[0]; geos = [geometry(b, p, m) for p, m in child(b, g, n, 0xF)]
    atomics = [struct.unpack_from('<II', b, child(b, p, m, 1)[0][0]) for p, m in child(b, o, s, 0x14)]
    return frames, names, ids, order, geos, atomics

def from_img(path, name):
    with open(path, 'rb') as f:
        n = struct.unpack('<4sI', f.read(8))[1]; table = [struct.unpack('<IHH24s', f.read(32)) for _ in range(n)]
        for o, s, _, nm in table:
            if nm.split(b'\0')[0].decode('latin1').lower() == name: f.seek(o * 2048); return f.read(s * 2048)

def animations(path):
    b = open(path, 'rb').read(); n = struct.unpack_from('<I', b, 32)[0]; o = 36; A = {}
    for _ in range(n):
        name = b[o:o + 24].split(b'\0')[0].decode('latin1').lower(); c = struct.unpack_from('<I', b, o + 24)[0]; o += 36; A[name] = {}
        for _ in range(c):
            t, f, bid = struct.unpack_from('<IIi', b, o + 24); o += 36; size = {3: 10, 4: 16}[t]
            A[name][bid] = [(struct.unpack_from('<h', b, o + i * size + 8)[0] / 60, np.array(struct.unpack_from('<4h', b, o + i * size)) / 4096,
                             np.array(struct.unpack_from('<3h', b, o + i * size + 10)) / 1024 if t == 4 else None) for i in range(f)]
            o += f * size
    return A

def sample(keys, t):
    t = t % keys[-1][0] if keys[-1][0] > 0 else 0
    for a, b in zip(keys, keys[1:]):
        if a[0] <= t <= b[0]:
            u = (t - a[0]) / ((b[0] - a[0]) or 1); s = 1 if a[1] @ b[1] >= 0 else -1
            return a[1] * (1 - u) + s * b[1] * u, None if a[2] is None else a[2] * (1 - u) + b[2] * u
    return keys[0][1], keys[0][2]

def rotation(q):
    x, y, z, w = q / np.linalg.norm(q)
    return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y + w * z), 2 * (x * z - w * y)], [2 * (x * y - w * z), 1 - 2 * (x * x + z * z), 2 * (y * z + w * x)],
                     [2 * (x * z + w * y), 2 * (y * z - w * x), 1 - 2 * (x * x + y * y)]])

body = model(from_img(args.game + '/models/gta3.img', 'male01.dff'))
frames, _, ids, order, geos, _ = body

anims = animations(args.game + '/anim/ped.ifp')

OVER = animations(args.over.rsplit(':', 1)[0])[args.over.rsplit(':', 1)[1]] if args.over else {}

def pose(name, t):
    A = anims[name]; world = {}
    for i, (m, parent) in enumerate(frames):
        m = m.copy(); ident = ids.get(i)
        if ident in A:
            q, p = sample(A[ident], t)
            if ident in OVER and t < OVER[ident][-1][0]:
                q2, _ = sample(OVER[ident], t); mix = min(1, t / 0.15, (OVER[ident][-1][0] - t) / 0.15); q = q * (1 - mix) + q2 * mix * (1 if q @ q2 >= 0 else -1)
            m[:3, :3] = rotation(q)
            if p is not None: m[3, :3] = p
        elif parent < 0: m = np.eye(4)
        world[i] = m @ world[parent] if parent >= 0 else m
    middle = next(world[i] for i in ids if ids[i] == 0)[3, :2].copy()
    for w in world.values(): w[3, :2] -= middle
    return {ids[i]: w for i, w in world.items() if i in ids}

def unit(v): return np.array(v, float) / np.linalg.norm(v)
def place(middle, muzzle, top, centre):
    """The gun with `centre` (in the gun) at `middle` on the body. Directions and points are right, forward, up."""
    x = unit(muzzle); z = np.array(top, float); z = unit(z - x * (x @ z)); y = np.cross(z, x)
    R = np.array([[v[2], v[1], -v[0]] for v in (x, y, z)]); m = np.eye(4); m[:3, :3] = R
    m[3, :3] = np.array([middle[2], middle[1], -middle[0]]) - np.array(centre) @ R; return m
PLACES = {  # numbers of the weapons in the game: AK-47, MP5, shotgun, country rifle, pistol, Desert Eagle, M4
    'ak47': (30, place((0.00, -0.15, 0.10), (-0.25, 0.10, 0.96), (-1, 0, 0), (0.21, 0.0, 0.06))),
    'm4': (31, place((0.00, -0.15, 0.10), (0.30, 0.0, 0.95), (1, 0, 0), (0.21, 0.0, 0.06))),
    'mp5lng': (29, place((0.00, -0.15, 0.10), (-0.35, 0.09, 0.93), (-1, 0, 0), (0.17, 0.02, 0.02))),
    'chromegun': (25, place((0.03, -0.15, 0.10), (0.68, 0.01, 0.74), (1, 0, 0), (0.25, 0.03, 0.05))),
    'tec9': (32, place((-0.01, -0.13, 0.02), (-0.43, 0.10, -0.88), (0.9, 0, -0.43), (0, 0, 0))),
    'micro_uzi': (28, place((-0.01, -0.13, 0.02), (-0.43, 0.10, -0.88), (0.9, 0, -0.43), (0, 0, 0))),
    'sawnoff': (26, place((0.03, -0.15, 0.10), (0.68, 0.01, 0.74), (1, 0, 0), (0.25, 0.03, 0.05))),
    'colt45': (22, place((0.20, 0.00, -0.30), (0.0, 0.15, -0.98), (0, 1, 0), (0.12, 0.03, 0.03))),
}
GUNS = {n: model(open(glob.glob(args.game + '/modloader/**/' + n + '.dff', recursive=True)[0], 'rb').read()) for n in set(args.guns + ([args.holding] if args.holding else []))}
NUMBER = {PLACES[n][0]: n for n in GUNS}

def gun_mesh(name, m):
    fr, names, _, _, gs, ats = GUNS[name]; out = []
    for f, g in ats:
        if 'flash' in names.get(f, '').lower(): continue
        w = np.eye(4); i = f
        while fr[i][1] >= 0: w = w @ fr[i][0]; i = fr[i][1]
        v, t, _ = gs[g]; out.append((np.c_[v, np.ones(len(v))] @ w @ m, t))
    return out

VIEWS = {'back': ((1, 0, 0), (0, 1, 0)), 'front': ((-1, 0, 0), (0, -1, 0)), 'side': ((0, 1, 0), (-1, 0, 0)), 'corner': ((0.7, 0.7, 0), (-0.7, 0.7, 0))}
def draw(meshes, view, S):
    right, depth = (np.array(v, float) for v in VIEWS[view]); img = np.full((S, S, 3), 245, np.uint8); zb = np.full((S, S), 1e9); k = S / 1.35
    for v, t, colour in meshes:
        v = v[:, :3]; sx = S / 2 + (v @ right) * k; sy = S * 0.62 - v[:, 2] * k; sz = v @ depth
        n = np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]]); n /= np.linalg.norm(n, axis=1)[:, None] + 1e-9
        light = 0.45 + 0.55 * np.abs(n @ unit(right * 0.5 - depth + np.array([0, 0, 0.6])))
        for j, (a, b, c) in enumerate(t):
            xs, ys = sx[[a, b, c]], sy[[a, b, c]]; x0, x1 = max(int(xs.min()), 0), min(int(xs.max()) + 1, S - 1); y0, y1 = max(int(ys.min()), 0), min(int(ys.max()) + 1, S - 1)
            if x0 > x1 or y0 > y1: continue
            d = (ys[1] - ys[2]) * (xs[0] - xs[2]) + (xs[2] - xs[1]) * (ys[0] - ys[2])
            if abs(d) < 1e-9: continue
            X, Y = np.meshgrid(np.arange(x0, x1 + 1), np.arange(y0, y1 + 1))
            u = ((ys[1] - ys[2]) * (X - xs[2]) + (xs[2] - xs[1]) * (Y - ys[2])) / d; w = ((ys[2] - ys[0]) * (X - xs[2]) + (xs[0] - xs[2]) * (Y - ys[2])) / d
            z = u * sz[a] + w * sz[b] + (1 - u - w) * sz[c]; ok = (u >= -.01) & (w >= -.01) & (u + w <= 1.01) & (z < zb[y0:y1 + 1, x0:x1 + 1])
            zb[y0:y1 + 1, x0:x1 + 1][ok] = z[ok]; img[y0:y1 + 1, x0:x1 + 1][ok] = np.array(colour) * light[j]
    return img

ARM = [22, 23, 24, 25, 26]
LEFT_ARM = [32, 33, 34, 35, 36]
TWO = set(filter(None, args.two.split(',')))
def call(f, *mats):
    """Call a function that writes its last argument, a matrix."""
    out = Mat(); f(*[ctypes.byref(m) for m in mats], ctypes.byref(out)); return from_c(out)
def vec(v): return (ctypes.c_float * 3)(*[float(q) for q in v])
def second_place(name, P):
    """The place of the second gun in the space of the spine, as weapon_reach.c computes it."""
    to_spine = np.linalg.inv(P[3])
    if name == 'colt45':
        left, right = P[41][3] @ to_spine, P[51][3] @ to_spine
        point, normal = (left + right)[:3] / 2, unit((left - right)[:3])
        return call(core.second, to_c(PLACES[name][1]), vec(point), vec(normal))
    behind = 0.10 if any(n not in TWO and n != 'colt45' for n in GUNS) else 0.055
    return call(core.second_on_back, to_c(PLACES[name][1]), ctypes.c_float(behind))
held = PLACES[args.holding][0] if args.holding else 0
r = Reach(held=held, want=held); left = Reach(); want = PLACES[args.guns[-1]][0]
carried = sorted(set([PLACES[n][0] for n in GUNS])); DT = 1 / 60; shots = []; now = 0.0
while True:
    P = pose(args.anim, now + DT)
    def goals(n):
        """The goals of the right and of the left hand for a gun on his body."""
        if n not in NUMBER: return None, None
        right = to_c(PLACES[NUMBER[n]][1])
        if NUMBER[n] not in TWO: return ctypes.byref(right), None
        left_goal = Mat(); core.share(ctypes.byref(right), ctypes.byref(to_c(second_place(NUMBER[n], P))), ctypes.byref(left_goal))
        return ctypes.byref(right), ctypes.byref(left_goal)
    (from_right, from_left), (to_right, to_left) = goals(r.held), goals(want)
    core.step(ctypes.byref(r), want, from_right, to_right, DT); now += DT
    if r.phase == 2 and r.time == 0 and to_left is not None and left.weight < 0.5: r.length = 0.30
    core.follow(ctypes.byref(left), ctypes.byref(r), from_left, to_left, DT)
    spine = to_c(P[3])
    for arm, state, apply in ((ARM, r, core.apply), (LEFT_ARM, left, core.apply_left)):
        if not state.phase: continue
        bones = (Mat * 5)(*[to_c(P[i]) for i in arm]); apply(bones, ctypes.byref(spine), ctypes.byref(state.goal), state.weight)
        for i, m in zip(arm, bones): P[i] = from_c(m)
    shots.append((now, r.phase, r.held, r.weight, P))
    if (r.phase == 0 and now > (1.1 if OVER else 0)) or now > 3: break
def skin_mesh(P):
    for v, tri, (idx, wt, inv) in geos:
        M = np.array([inv[j] @ P[order[j]] for j in range(len(inv))]); H = np.c_[v, np.ones(len(v))]
        yield np.einsum('ij,ikjl,ik->il', H, M[idx], wt), tri, idx, wt

def depth_in_body(P, name, m):
    """How deep the gun is inside the body without the arms, in metres: the winding number says which points are inside."""
    points = np.concatenate([np.concatenate([v[:, :3], v[t][:, :, :3].mean(1)]) for v, t in gun_mesh(name, m)]); deepest = 0
    for v, tri, idx, wt in skin_mesh(P):
        arm = np.array([order[j] in range(21, 27) or order[j] in range(31, 37) for j in range(len(order))])
        on_arm = (arm[idx] * wt).sum(1) > 0.5; t = tri[~on_arm[tri].any(1)]; v = v[:, :3]
        a, b, c = (v[t[:, k]][None] - points[:, None] for k in range(3)); la, lb, lc = (np.linalg.norm(q, axis=2) for q in (a, b, c))
        solid = 2 * np.arctan2((a * np.cross(b, c)).sum(2), la * lb * lc + (a * b).sum(2) * lc + (b * c).sum(2) * la + (c * a).sum(2) * lb)
        inside = np.abs(solid.sum(1)) / (4 * math.pi) > 0.5
        if inside.any():
            surface = v[t].mean(1); near = np.linalg.norm(points[inside][:, None] - np.concatenate([surface, v[np.unique(t)]])[None], axis=2).min(1)
            deepest = max(deepest, near.max())
    return deepest
if args.depth:
    print(args.anim, args.holding or '-', '>', args.guns[-1], ' '.join('%s%.0f:%.0f' % ('-pdr'[p], w * 100, depth_in_body(P, NUMBER[h], P[24]) * 100) for t, p, h, w, P in shots[::2] if h))
    lefts = [(p, w, P, h) for t, p, h, w, P in shots[::2] if h and NUMBER[h] in TWO]
    if lefts: print(args.anim, args.holding or '-', '>', args.guns[-1], 'LEFT', ' '.join('%s%.0f:%.0f' % ('-pdr'[p], w * 100, depth_in_body(P, NUMBER[h], call(core.gun_in_hand, to_c(P[34]))) * 100) for p, w, P, h in lefts))
    raise SystemExit
views = args.view.split(','); S = args.size
def picture(shot):
    """One moment, with the views below each other."""
    t, phase, h, w, P = shot; meshes = []
    for v, tri, (idx, wt, inv) in geos:
        M = np.array([inv[j] @ P[order[j]] for j in range(len(inv))]); H = np.c_[v, np.ones(len(v))]
        meshes.append((np.einsum('ij,ikjl,ik->il', H, M[idx], wt), tri, (190, 150, 120)))
    for n in carried:
        if n == h: continue
        meshes += [(v, tr, (70, 90, 70)) for v, tr in gun_mesh(NUMBER[n], PLACES[NUMBER[n]][1] @ P[3])]
        if NUMBER[n] in TWO: meshes += [(v, tr, (150, 80, 60)) for v, tr in gun_mesh(NUMBER[n], second_place(NUMBER[n], P) @ P[3])]
    if h:
        meshes += [(v, tr, (40, 60, 160)) for v, tr in gun_mesh(NUMBER[h], P[24])]
        if NUMBER[h] in TWO: meshes += [(v, tr, (190, 60, 40)) for v, tr in gun_mesh(NUMBER[h], call(core.gun_in_hand, to_c(P[34])))]
    out = Image.new('RGB', (S, (S + 14) * len(views)), 'white'); pen = ImageDraw.Draw(out)
    for row, view in enumerate(views):
        out.paste(Image.fromarray(draw(meshes, view, S)), (0, (S + 14) * row + 14))
        pen.text((4, (S + 14) * row + 1), '%.2f s %s %.0f%%' % (t, ['', 'put away', 'draw', 'return'][phase], w * 100), fill='black')
    return out
film = shots[::2] if args.film else []
pick = [shots[int(round(i * (len(shots) - 1) / (args.frames - 1)))] for i in range(args.frames)]
from concurrent.futures import ThreadPoolExecutor
with ThreadPoolExecutor(4) as pool: pictures = list(pool.map(picture, pick + film))
sheet = Image.new('RGB', (S * args.frames, (S + 14) * len(views)), 'white')
for col, im in enumerate(pictures[:args.frames]): sheet.paste(im, (S * col, 0))
sheet.save(args.out); print(args.out, 'length %.2f s' % shots[-1][0])
if film:
    row = pictures[args.frames:]
    wide = [Image.new('RGB', (S * len(views), S + 14), 'white') for _ in row]
    for w, im in zip(wide, row):
        for k in range(len(views)): w.paste(im.crop((0, (S + 14) * k, S, (S + 14) * (k + 1))), (S * k, 0))
    # He stands still for a moment before and after, so that the start and the end can be seen.
    wide[0].save(args.film, save_all=True, append_images=wide[1:], duration=[500] + [33] * (len(wide) - 2) + [900], loop=0)
