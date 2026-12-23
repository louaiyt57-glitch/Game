#!/usr/bin/env python3
"""Builds the 15 generated boss models of chapters 2-4 (boss ids 5..19) into native/app/src/main/cpp/bossmodels.inc.

usage: make_bosses.py [--out bossmodels.inc] [--preview DIR] [--only NAME,NAME] [--orbs]
  --out      the generated C++ include (default: native/app/src/main/cpp/bossmodels.inc next to this tool)
  --preview  writes <name>_{front,side,top,34}.png per model and contact.png (all models, 4 angles) into DIR
  --only     builds only the named models (the .inc is not written then)
  --orbs     also previews the five chapter-1 orb models from orbdata.inc (for comparing the look)

A small procedural modelling kit (numpy only, no downloads, fully deterministic):
 * primitives: lathe (sphere, ellipsoid, torus, cone, cylinder, lens, spinning top ...), faceted lathe (hex keep, gems),
   bevelled box, bipyramid crystal, ribbon (blades, fins, feathers, banners, flames), tube along a curve, chain of spheres,
 * every primitive paints flat tones per band (palette keys), so a part reads as 3-4 flat tones plus a darker crevice band
   and a light rim band, like the owner's orb models; vertices are split where the tone changes so the bands stay crisp,
 * tone keys starting with 'g' are glow (drawn emissive in the boss colour by boss.inc),
 * bones: kind (OK_CORE/RING/AXLE/ARM/FLAP/PISTON/ORBIT), pivot, axis, ctr, size; triangles sorted by bone, body before glow,
 * ORB1 packing exactly like tools/make_orbs.py (see boss.inc buildBossMesh), base64 in 100,000-char pieces, plus BossModelMeta.

Model frame: about 1 unit across, centred on the heart, nose / eye toward -z, y up. The eye itself is drawn by boss.inc at
(0, eyeU, -eyeF); the generator models a flattened socket with a dark rim there.
Bone conventions (for the pose code in boss.inc):
  CORE   rigid.                          RING / AXLE  spin about `axis` through `pivot`.
  ARM    `pivot` = root joint, `axis` = preferred swing axis, `ctr` = the business end (pod muzzle / head), extends along ctr.
  FLAP   hinge: rotates about `axis` through `pivot` (positive angle = opens).
  PISTON slides along `axis` (pivot = its base).    ORBIT circles the model centre about `axis` (a destructible satellite).
"""
import sys, os, math, struct, base64, argparse
import numpy as np

OK_CORE, OK_RING, OK_AXLE, OK_ARM, OK_FLAP, OK_PISTON, OK_ORBIT = range(7)
KIND_NAME = ['CORE', 'RING', 'AXLE', 'ARM', 'FLAP', 'PISTON', 'ORBIT']
SUN = np.array([-0.45, 0.78, -0.45]); SUN = SUN / np.linalg.norm(SUN)   # preview light, close to the game's afternoon sun

def hexc(h): return np.array([(h >> 16) & 255, (h >> 8) & 255, h & 255], float) / 255.0
def unit(v): v = np.asarray(v, float); n = np.linalg.norm(v); return v / n if n > 1e-12 else v
def rot(axis, ang):
    x, y, z = unit(axis); c, s = math.cos(ang), math.sin(ang); t = 1 - c
    return np.array([[t*x*x + c, t*x*y - s*z, t*x*z + s*y], [t*x*y + s*z, t*y*y + c, t*y*z - s*x], [t*x*z - s*y, t*y*z + s*x, t*z*z + c]])
def frame_from_y(d):
    """rotation matrix that takes +y to direction d (keeps things upright where it can)"""
    d = unit(d); a = np.array([0.0, 1.0, 0.0]); v = np.cross(a, d); s = np.linalg.norm(v); c = float(a @ d)
    if s < 1e-9: return np.eye(3) if c > 0 else np.diag([1.0, -1.0, -1.0])
    return rot(v, math.atan2(s, c))

# ------------------------------------------------------------------------------------------------ meshes
class Mesh:
    """vertices, normals, a tone key per vertex, triangles. Tone keys are palette names ('b', 'd', 'g' ...)."""
    def __init__(self, V=None, N=None, K=None, T=None):
        self.V = np.zeros((0, 3)) if V is None else np.asarray(V, float)
        self.N = np.zeros((0, 3)) if N is None else np.asarray(N, float)
        self.K = [] if K is None else list(K)
        self.T = np.zeros((0, 3), int) if T is None else np.asarray(T, int).reshape(-1, 3)
    def __add__(self, o):
        if not len(self.V): return o.copy()
        if not len(o.V): return self.copy()
        return Mesh(np.vstack([self.V, o.V]), np.vstack([self.N, o.N]), self.K + o.K, np.vstack([self.T, o.T + len(self.V)]))
    def copy(self): return Mesh(self.V.copy(), self.N.copy(), list(self.K), self.T.copy())
    def xf(self, M=None, t=(0, 0, 0), s=None):
        """scale (3 numbers), then rotate (3x3), then translate; normals follow the inverse transpose"""
        V = self.V.copy(); N = self.N.copy()
        if s is not None:
            s = np.broadcast_to(np.asarray(s, float), (3,)); V = V * s; N = N / s
        if M is not None: V = V @ np.asarray(M).T; N = N @ np.asarray(M).T
        N = N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-12)
        m = Mesh(V + np.asarray(t, float), N, self.K, self.T)
        if s is not None and np.prod(s) < 0: m.T = m.T[:, ::-1].copy()
        return m
    def mirror_x(self): return self.xf(s=(-1, 1, 1))
    def retone(self, f):
        """f(key) -> key, or a dict"""
        m = self.copy(); m.K = [f.get(k, k) if isinstance(f, dict) else f(k) for k in m.K]; return m
    def paint(self, key): m = self.copy(); m.K = [key] * len(m.K); return m
    def ntri(self): return len(self.T)

def merge(ms):
    out = Mesh()
    for m in ms: out = out + m
    return out

def _tri_tone(K, T): return [K[t[0]] for t in T]

# ---- lathe: a profile (r, y) turned around the y axis. tones: one key per profile segment (between point i and i+1).
def weld(V, N, K, T):
    """merge vertices with the same position, normal and tone (so bands split cleanly and smooth parts share vertices)"""
    V = np.asarray(V, float); N = np.asarray(N, float); key = {}; rep = np.zeros(len(V), int); out = []
    q = np.round(V * 1e5).astype(np.int64); qn = np.round(N * 100).astype(np.int64)
    for i in range(len(V)):
        k = (q[i, 0], q[i, 1], q[i, 2], qn[i, 0], qn[i, 1], qn[i, 2], K[i])
        if k not in key: key[k] = len(out); out.append(i)
        rep[i] = key[k]
    T = rep[np.asarray(T, int).reshape(-1, 3)] if len(T) else np.zeros((0, 3), int)
    keep = (T[:, 0] != T[:, 1]) & (T[:, 1] != T[:, 2]) & (T[:, 0] != T[:, 2]) if len(T) else np.zeros(0, bool)
    return Mesh(V[out], N[out], [K[i] for i in out], T[keep])

def lathe(prof, tones, seg=24, a0=0.0, a1=2 * math.pi, smooth=40.0, stripes=None, flat=False, closed=False, wave=None):
    """prof: list of (r, y) going up the profile (outward normals on the right-hand side). tones: key per segment.
    stripes: (n, {key: key2}) paints every other angular sector with the second key (shows rotation, like painted bands).
    flat: every quad gets its face normal (faceted gems, hex keeps). wave: f(theta) -> dy for the first (bottom) profile point (wavy hem)."""
    prof = [(float(r), float(y)) for r, y in prof]; P = len(prof); nseg = P if closed else P - 1
    if isinstance(tones, str): tones = [tones] * nseg
    A = [a0 + (a1 - a0) * i / seg for i in range(seg + 1)]
    st_n, st_map = (stripes[0], stripes[1]) if stripes else (0, {}); spiral = bool(stripes and len(stripes) > 2 and stripes[2])
    def pt(i, th):
        r, y = prof[i % P]; dy = wave(th) if (wave is not None and not closed and i == 0) else 0.0
        return np.array([r * math.sin(th), y + dy, r * math.cos(th)])
    sd = []
    for s in range(nseg):
        (r0, y0), (r1, y1) = prof[s], prof[(s + 1) % P]; d = np.array([r1 - r0, y1 - y0]); n = np.linalg.norm(d)
        sd.append(d / n if n > 1e-12 else np.array([0.0, 1.0]))
    def sn(s): return np.array([sd[s][1], -sd[s][0]])
    def end_n(s, at_top):
        o = s + 1 if at_top else s - 1
        if closed: o %= nseg
        if 0 <= o < nseg and tones[o] == tones[s] and math.degrees(math.acos(np.clip(sd[s] @ sd[o], -1, 1))) < smooth:
            n = sn(s) + sn(o); return n / max(np.linalg.norm(n), 1e-12)
        return sn(s)
    V, N, K, T = [], [], [], []
    for s in range(nseg):
        nb, nt = end_n(s, False), end_n(s, True)
        for j in range(seg):
            key = st_map.get(tones[s], tones[s]) if (st_n and (int(j * st_n / seg) + (s if spiral else 0)) % 2 == 1) else tones[s]
            ta, tb = A[j], A[j + 1]
            p = [pt(s, ta), pt(s, tb), pt(s + 1, tb), pt(s + 1, ta)]
            if flat:
                n = np.cross(p[1] - p[3], p[2] - p[0])
                if np.linalg.norm(n) < 1e-12: continue
                n = unit(n); nn = [n] * 4
            else:
                nn = [np.array([nb[0] * math.sin(ta), nb[1], nb[0] * math.cos(ta)]), np.array([nb[0] * math.sin(tb), nb[1], nb[0] * math.cos(tb)]),
                      np.array([nt[0] * math.sin(tb), nt[1], nt[0] * math.cos(tb)]), np.array([nt[0] * math.sin(ta), nt[1], nt[0] * math.cos(ta)])]
            b0 = len(V); V += p; N += nn; K += [key] * 4
            for tri in ((b0, b0 + 1, b0 + 2), (b0, b0 + 2, b0 + 3)):
                if np.linalg.norm(np.cross(V[tri[1]] - V[tri[0]], V[tri[2]] - V[tri[0]])) > 1e-11: T.append(tri)
    return weld(V, N, K, T)

def _dedupe_keys(m):
    """vertices copied for a tone that nobody else needed stay; drop unused vertices"""
    used = np.unique(m.T.ravel()) if len(m.T) else np.zeros(0, int)
    remap = -np.ones(len(m.V), int); remap[used] = np.arange(len(used))
    return Mesh(m.V[used], m.N[used], [m.K[i] for i in used], remap[m.T])

def sphere(r, bands=None, seg=20, rings=12, stripes=None, flat=False):
    """bands: list of (y_fraction from -1 bottom to 1 top, key) ascending: the key paints up to that height"""
    bands = bands or [(1.0, 'b')]
    prof, tones = [], []
    cuts = sorted(set([-1.0, 1.0] + [b[0] for b in bands if -1 < b[0] < 1]))
    lat = sorted(set([-math.pi / 2 + math.pi * i / rings for i in range(rings + 1)] + [math.asin(c) for c in cuts]))
    for a in lat: prof.append((r * math.cos(a), r * math.sin(a)))
    for i in range(len(lat) - 1):
        ym = math.sin((lat[i] + lat[i + 1]) / 2)
        tones.append(next(k for (y, k) in bands if ym <= y + 1e-9) if any(ym <= y + 1e-9 for (y, k) in bands) else bands[-1][1])
    prof[0] = (0.0, prof[0][1]); prof[-1] = (0.0, prof[-1][1])
    return lathe(prof, tones, seg=seg, stripes=stripes, flat=flat)

def torus(R, r, tones=('l', 'b', 'd', 'b'), seg=32, rseg=8, a0=0.0, a1=2 * math.pi, stripes=None, flat=False):
    """ring in the x-z plane (axis y). tones over the tube from outside: outer, top, inner, bottom (rim light outside, crevice inside)"""
    prof = []; tk = []
    for i in range(rseg):
        a = 2 * math.pi * i / rseg; prof.append((R + r * math.cos(a), r * math.sin(a)))
        q = int(((a + math.pi / rseg) / (2 * math.pi)) * 4) % 4   # 0 outer, 1 top, 2 inner, 3 bottom
        tk.append(tones[q])
    return lathe(prof, tk, seg=seg, a0=a0, a1=a1, closed=True, stripes=stripes, flat=flat)

def cyl(r0, r1, h, tones=('d', 'b', 'l'), seg=16, caps=True, flat=False, stripes=None, y0=0.0):
    """cylinder / cone frustum along +y from y0 to y0+h: tones = bottom cap, side, top cap"""
    prof = []; tk = []
    if caps and r0 > 0: prof.append((0.0, y0)); tk.append(tones[0])
    prof.append((r0, y0)); tk.append(tones[1]); prof.append((r1, y0 + h))
    if caps and r1 > 0: tk.append(tones[2]); prof.append((0.0, y0 + h))
    return lathe(prof, tk, seg=seg, flat=flat, stripes=stripes, smooth=30)

def box(hx, hy, hz, bev=0.02, face='b', edge='l', faces=None):
    """bevelled box: flat faces in `face` (or faces dict by '+x','-y'...), the chamfer strips and corners in `edge` (the light rim band)"""
    V, N, K, T = [], [], [], []
    h = np.array([hx, hy, hz], float); b = min(bev, hx * .9, hy * .9, hz * .9)
    def quad(p, n, k):
        i = len(V); V.extend(p); N.extend([n] * 4); K.extend([k] * 4)
        T.append((i, i + 1, i + 2)); T.append((i, i + 2, i + 3))
    def fix(p, n):   # wind counter-clockwise seen from outside
        e = np.cross(np.array(p[1]) - p[0], np.array(p[2]) - p[0])
        return p if e @ n > 0 else p[::-1]
    for ax in range(3):
        for sg in (-1, 1):
            n = np.zeros(3); n[ax] = sg; u, v = [a for a in range(3) if a != ax]
            pts = []
            for cu, cv in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                p = np.zeros(3); p[ax] = sg * h[ax]; p[u] = cu * (h[u] - b); p[v] = cv * (h[v] - b); pts.append(p)
            key = (faces or {}).get(('+' if sg > 0 else '-') + 'xyz'[ax], face); quad(fix(pts, n), n, key)
    if b > 1e-6:
        for ax in range(3):            # the 12 edge strips, parallel to axis ax
            u, v = [a for a in range(3) if a != ax]
            for su in (-1, 1):
                for sv in (-1, 1):
                    n = np.zeros(3); n[u] = su; n[v] = sv; n = unit(n); pts = []
                    for sa, side in ((-1, 0), (1, 0), (1, 1), (-1, 1)):
                        p = np.zeros(3); p[ax] = sa * (h[ax] - b)
                        if side == 0: p[u] = su * h[u]; p[v] = sv * (h[v] - b)
                        else: p[u] = su * (h[u] - b); p[v] = sv * h[v]
                        pts.append(p)
                    quad(fix(pts, n), n, edge)
        for sx in (-1, 1):
            for sy in (-1, 1):
                for sz in (-1, 1):
                    s = np.array([sx, sy, sz], float); n = unit(s); pts = []
                    for ax in range(3):
                        p = s * (h - b); p[ax] = s[ax] * h[ax]; pts.append(p)
                    i = len(V); pts = fix(pts + [pts[0]], n)[:3] if False else pts
                    e = np.cross(pts[1] - pts[0], pts[2] - pts[0])
                    if e @ n < 0: pts = pts[::-1]
                    V.extend(pts); N.extend([n] * 3); K.extend([edge] * 3); T.append((i, i + 1, i + 2))
    return Mesh(V, N, K, T)

def crystal(r, h_up, h_dn, sides=6, tones=('b', 'l', 'm', 'd'), tip=None, belt=0.0):
    """bipyramid gem along +y (flat facets): alternating facet tones read as cut crystal; tip = key for the top facets' upper part"""
    prof = [(0.0, -h_dn), (r, -belt), (r, belt), (0.0, h_up)] if belt > 0 else [(0.0, -h_dn), (r, 0.0), (0.0, h_up)]
    tk = [tones[3], tones[0], tones[1]] if belt > 0 else [tones[3], tones[0]]
    m = lathe(prof, tk, seg=sides, flat=True, stripes=(sides // 2 if sides % 2 == 0 else 0, {tones[0]: tones[1], tones[1]: tones[2], tones[3]: tones[2]}))
    if tip:
        # glowing point: a smaller bipyramid cap that sits just over the tip
        f = 0.38; cap = lathe([(r * f * 1.04, h_up * (1 - f)), (0.0, h_up * 1.005)], [tip], seg=sides, flat=True)
        m = m + cap
    return m

def ribbon(path, width, thick=0.012, up=None, top='b', bot='m', edge='l', tipkey=None, tipfrac=0.0, edgekey2=None):
    """a flat strip along a 3D path (blades, fins, feathers, banners, flames).
    width: number or list per point (full width); up: the strip's normal per point (or one vector) - width runs along path x up.
    top / bot: the two faces, edge: the thin side walls (light rim band), tipkey: paints the last tipfrac of the strip (glow tip)."""
    P = np.asarray(path, float); n = len(P)
    W = np.broadcast_to(np.asarray(width, float), (n,)).copy()
    U = np.asarray(up if up is not None else [0, 1, 0], float); U = np.broadcast_to(U, (n, 3)) if U.ndim == 1 else U
    TH = np.broadcast_to(np.asarray(thick, float), (n,))
    tg = np.gradient(P, axis=0); tg = tg / np.maximum(np.linalg.norm(tg, axis=1, keepdims=True), 1e-12)
    side = np.cross(tg, U); side = side / np.maximum(np.linalg.norm(side, axis=1, keepdims=True), 1e-12)
    nrm = np.cross(side, tg); nrm = nrm / np.maximum(np.linalg.norm(nrm, axis=1, keepdims=True), 1e-12)
    L = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]); L = L / max(L[-1], 1e-9)
    def key_at(i, base): return tipkey if (tipkey and L[i] >= 1 - tipfrac - 1e-9) else base
    V, N, K, T = [], [], [], []
    for face, sg, base in ((0, 1, top), (1, -1, bot)):
        ids = []
        for i in range(n):
            row = []
            for s in (-1, 1):
                V.append(P[i] + side[i] * s * W[i] / 2 + nrm[i] * sg * TH[i] / 2); N.append(nrm[i] * sg); K.append(key_at(i, base)); row.append(len(V) - 1)
            ids.append(row)
        for i in range(n - 1):
            # split a quad where the tip tone begins so it stays crisp
            a, b = ids[i]; c, d = ids[i + 1]
            if K[a] != K[c]:
                V += [V[a], V[b]]; N += [N[a], N[b]]; K += [K[c], K[c]]; a, b = len(V) - 2, len(V) - 1
            if sg > 0: T += [(a, b, c), (b, d, c)]
            else: T += [(a, c, b), (b, c, d)]
    for s in (-1, 1):
        ek = edgekey2 if (edgekey2 and s > 0) else edge
        for i in range(n - 1):
            p = [P[i] + side[i] * s * W[i] / 2 + nrm[i] * TH[i] / 2, P[i + 1] + side[i + 1] * s * W[i + 1] / 2 + nrm[i + 1] * TH[i + 1] / 2,
                 P[i + 1] + side[i + 1] * s * W[i + 1] / 2 - nrm[i + 1] * TH[i + 1] / 2, P[i] + side[i] * s * W[i] / 2 - nrm[i] * TH[i] / 2]
            nn = side[i] * s; b0 = len(V); kk = key_at(i + 1, ek) if tipkey else ek
            V += p; N += [nn] * 4; K += [kk] * 4
            e = np.cross(p[1] - p[0], p[2] - p[0])
            T += [(b0, b0 + 1, b0 + 2), (b0, b0 + 2, b0 + 3)] if e @ nn > 0 else [(b0, b0 + 2, b0 + 1), (b0, b0 + 3, b0 + 2)]
    return Mesh(V, N, K, T)

def tube(path, radius, tones='b', seg=10, caps=True, cap_keys=None, stripes=None):
    """a round tube swept along a 3D path; radius and tones per point / per segment"""
    P = np.asarray(path, float); n = len(P); R = np.broadcast_to(np.asarray(radius, float), (n,))
    tk = [tones] * (n - 1) if isinstance(tones, str) else list(tones)
    tg = np.gradient(P, axis=0); tg = tg / np.maximum(np.linalg.norm(tg, axis=1, keepdims=True), 1e-12)
    ref = np.array([0.0, 1.0, 0.0]) if abs(tg[0][1]) < .9 else np.array([1.0, 0.0, 0.0])
    a = unit(np.cross(tg[0], ref)); frames = []
    for i in range(n):   # parallel transport
        if i > 0:
            a = a - tg[i] * (a @ tg[i]); a = unit(a) if np.linalg.norm(a) > 1e-9 else unit(np.cross(tg[i], ref))
        b = np.cross(tg[i], a); frames.append((a, b))
    st_n, st_map = (stripes if stripes else (0, {}))
    V, N, K, T = [], [], [], []
    for s in range(n - 1):
        for j in range(seg):
            key = st_map.get(tk[s], tk[s]) if (st_n and int(j * st_n / seg) % 2) else tk[s]
            q = []
            for (i, jj) in ((s, j), (s, j + 1), (s + 1, j + 1), (s + 1, j)):
                th = 2 * math.pi * jj / seg; a_, b_ = frames[i]; d = a_ * math.cos(th) + b_ * math.sin(th)
                q.append((P[i] + d * R[i], d))
            b0 = len(V)
            for p, d in q: V.append(p); N.append(d); K.append(key)
            T += [(b0, b0 + 1, b0 + 2), (b0, b0 + 2, b0 + 3)]
    m = weld(V, N, K, T)
    if caps:
        ck = cap_keys or (tk[0], tk[-1])
        for end, sgn, key in ((0, -1, ck[0]), (n - 1, 1, ck[1])):
            if R[end] < 1e-6: continue
            a_, b_ = frames[end]; c = P[end]; nn = tg[end] * sgn; b0 = len(m.V); Vs = [c]; Ns = [nn]; Ks = [key]; Ts = []
            for j in range(seg):
                th = 2 * math.pi * j / seg; Vs.append(c + (a_ * math.cos(th) + b_ * math.sin(th)) * R[end]); Ns.append(nn); Ks.append(key)
            for j in range(seg):
                t3 = (b0, b0 + 1 + j, b0 + 1 + (j + 1) % seg)
                Ts.append((t3[0], t3[2], t3[1]) if sgn < 0 else t3)
            m = m + Mesh(Vs, Ns, Ks, np.array(Ts) - b0)
    return m

def chain(points, radii, bands=None, seg=14, rings=8):
    return merge([sphere(r, bands, seg=seg, rings=rings).xf(t=p) for p, r in zip(points, radii)])

def socket(eyeU, z, r, key='k', key2='d', tube_r=0.022, flat_r=None):
    """the flattened spot round the eye: a dark lid rim (torus facing -z) plus a darker backing disc the eye sits in"""
    rim = torus(r * 1.04, tube_r, tones=(key2, key, key, key), seg=28, rseg=6).xf(rot([1, 0, 0], math.pi / 2), t=(0, eyeU, z))
    disc = cyl(r * 1.02, r * 1.02, 0.01, tones=(key, key, key), seg=24).xf(rot([1, 0, 0], -math.pi / 2), t=(0, eyeU, z + 0.006))
    return rim + disc

# ------------------------------------------------------------------------------------------------ models
class Model:
    def __init__(self, name, glow, pal):
        self.name = name; self.glow = glow; self.pal = dict(pal); self.bones = []; self.meta = None
        self.pal.setdefault('g', glow)
    def bone(self, kind, pivot=(0, 0, 0), axis=(0, 1, 0), ctr=None, name=''):
        self.bones.append(dict(kind=kind, pivot=np.asarray(pivot, float), axis=unit(axis), ctr=None if ctr is None else np.asarray(ctr, float), mesh=Mesh(), name=name))
        return len(self.bones) - 1
    def add(self, b, mesh): self.bones[b]['mesh'] = self.bones[b]['mesh'] + mesh
    def color(self, key):
        c = self.pal[key]
        return hexc(c) if isinstance(c, int) else np.asarray(c, float)

def is_glow(key): return key.startswith('g')

LIMIT = 0.505   # ORB1 stores positions as int16 x 0.5/32000: the model must stay inside +-0.512 on every axis

def fit(model):
    """scales the whole model uniformly (geometry, pivots, ctrs, eye and hit radii) so it fits the ORB1 range; returns the factor"""
    mx = max(np.abs(b['mesh'].V).max() for b in model.bones); f = min(1.0, LIMIT / mx)
    if f < 1.0:
        for b in model.bones:
            b['mesh'] = b['mesh'].xf(s=(f, f, f)); b['pivot'] = b['pivot'] * f
            if b['ctr'] is not None: b['ctr'] = b['ctr'] * f
        mt = list(model.meta); mt[:6] = [v * f for v in mt[:6]]; model.meta = tuple(mt)
    model.fit = f
    return f

def winding_errors(model):
    """triangles whose winding disagrees with their vertex normals (the game flips the normal of back faces, so these would light wrong)"""
    bad = 0
    for b in model.bones:
        m = b['mesh']; P = m.V[m.T]; gn = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]); vn = m.N[m.T].sum(1)
        bad += int(((gn * vn).sum(1) < 0).sum())
    return bad

def pack(model):
    """ORB1 blob as boss.inc reads it, plus stats"""
    if not hasattr(model, 'fit'): fit(model)
    Vs, Ns, Cs, Ts, binfo = [], [], [], [], []; base = 0
    for b in model.bones:
        m = b['mesh']
        if not len(m.T): raise ValueError(f"{model.name}: empty bone {b['name']}")
        tk = _tri_tone(m.K, m.T); g = np.array([is_glow(k) for k in tk])
        order = np.argsort(g, kind='stable'); T = m.T[order]
        used = np.unique(T.ravel()); remap = -np.ones(len(m.V), int); remap[used] = np.arange(len(used))
        Vs.append(m.V[used]); Ns.append(m.N[used]); Cs.append(np.array([model.color(m.K[i]) for i in used])); Ts.append(remap[T] + base); base += len(used)
        q = m.V[used]; lo, hi = q.min(0), q.max(0)
        ctr = b['ctr'] if b['ctr'] is not None else (lo + hi) / 2
        binfo.append((b['kind'], b['pivot'], b['axis'], ctr, float((hi - lo).max() / 2), int((~g).sum()), int(g.sum())))
    V = np.vstack(Vs); N = np.vstack(Ns); C = np.vstack(Cs); T = np.vstack(Ts)
    assert len(V) < 65535 and len(T) < 65535 and len(model.bones) <= 255
    assert np.abs(V).max() < 0.512, f"{model.name}: vertex outside the int16 range +-0.512 ({np.abs(V).max():.3f})"
    blob = bytearray(struct.pack('<4sHHB', b'ORB1', len(V), len(T), len(model.bones)))
    for kind, piv, ax, ctr, size, nb, ng in binfo: blob += struct.pack('<B3f3f3ff2H', kind, *piv, *ax, *ctr, size, nb, ng)
    blob += np.clip(np.round(V / 0.5 * 32000), -32768, 32767).astype('<i2').tobytes()
    blob += np.clip(np.round(N * 127), -127, 127).astype('i1').tobytes()
    blob += np.clip(np.round(C * 255), 0, 255).astype('u1').tobytes()
    blob += T.astype('<u2').tobytes()
    glow_t = sum(i[6] for i in binfo)
    st = dict(name=model.name, verts=len(V), tris=len(T), bones=len(model.bones), kinds=''.join('CRXAFPO'[i[0]] for i in binfo),
              glow=glow_t / len(T), bytes=len(blob), b64=len(base64.b64encode(bytes(blob))),
              extent=np.abs(V).max(0), fit=model.fit, wind=winding_errors(model))
    return bytes(blob), st, (V, N, C, T, binfo)

def unpack(blob):
    """reads an ORB1 blob back (used for the previews, so they show exactly what the game decodes)"""
    p = 4; nV, nT, nB = struct.unpack_from('<HHB', blob, p); p += 5; bones = []
    for _ in range(nB):
        v = struct.unpack_from('<B3f3f3ff2H', blob, p); p += struct.calcsize('<B3f3f3ff2H')
        bones.append(dict(kind=v[0], pivot=np.array(v[1:4]), axis=np.array(v[4:7]), ctr=np.array(v[7:10]), size=v[10], nb=v[11], ng=v[12]))
    V = np.frombuffer(blob, '<i2', nV * 3, p).reshape(-1, 3) * (0.5 / 32000); p += nV * 6
    N = np.frombuffer(blob, 'i1', nV * 3, p).reshape(-1, 3) / 127.0; p += nV * 3
    C = np.frombuffer(blob, 'u1', nV * 3, p).reshape(-1, 3) / 255.0; p += nV * 3
    T = np.frombuffer(blob, '<u2', nT * 3, p).reshape(-1, 3).astype(int)
    G = np.zeros(nT, bool); TB = np.zeros(nT, int); t0 = 0
    for bi, b in enumerate(bones):
        TB[t0:t0 + b['nb'] + b['ng']] = bi; G[t0 + b['nb']:t0 + b['nb'] + b['ng']] = True; t0 += b['nb'] + b['ng']
    return V, N, C, T, G, TB, bones

# ------------------------------------------------------------------------------------------------ preview rasteriser
def render(V, N, C, T, G, glow, view, size=240, extent=None, eye=None):
    """flat painted light bands like the game's metal shader, glow parts emissive, ink lines from depth jumps (z-buffer)."""
    Rm = view; P = V @ Rm.T; Nn = N @ Rm.T; L = SUN @ Rm.T
    ext = extent or max(0.62, np.abs(P[:, :2]).max() * 1.08)
    sc = size / (2 * ext); X = P[:, 0] * sc + size / 2; Y = -P[:, 1] * sc + size / 2; Z = P[:, 2]   # camera looks down -z: larger z is nearer
    lift = np.minimum(1, np.power(np.clip(C, 0, 1), .8) * 1.12)
    # the game's metal shader, per vertex: painted light bands, cool shade, x.56 then a sky reflection (see gfx.inc)
    hemiS, hemiG, sunC, fog = np.array([.52, .62, .8]), np.array([.42, .38, .32]), np.array([1.05, .95, .82]), np.array([.7, .75, .8])
    vd = Rm.T @ np.array([0, 0, -1.0]); n = N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)
    n = np.where((n @ -vd)[:, None] < 0, -n, n)
    ndl = np.clip(n @ SUN, 0, 1); tb = .4 * (ndl > .13) + .32 * (ndl > .45) + .28 * (ndl > .81)
    hemi = np.where((n[:, 1] >= 0)[:, None], hemiG + (hemiS - hemiG) * .8, hemiG + (hemiS - hemiG) * .2)
    l = hemi * 1.3 * (np.array([.86, .86, 1.12]) + (1 - np.array([.86, .86, 1.12])) * tb[:, None]) + sunC * tb[:, None] * np.array([1.04, 1, .9])
    l = l + hemiS * .2 * np.clip(n @ -vd, 0, 1)[:, None]
    gcol = hexc(glow); gv = np.zeros(len(V), bool); gv[T[G].ravel()] = True
    col = (lift * l + np.where(gv[:, None], gcol * .45, 0)) * .56
    rf = vd - 2 * (n @ vd)[:, None] * n; up = np.clip(rf[:, 1] / .08, 0, 1) * .7 + .15
    sky = hemiG * 1.1 + (hemiS * 1.35 + fog * .2 - hemiG * 1.1) * up[:, None]
    fe = .14 + .86 * (1 - np.clip(n @ -vd, 0, 1)) ** 4; k = (fe * .3 + .1)[:, None]
    shade = col * (1 - k) + sky * (.5 + .75 * lift) * k + sunC * (np.clip(rf @ SUN, 0, 1) ** 120 * .7)[:, None]
    zb = np.full((size, size), -1e9); img = np.zeros((size, size, 3))
    bg = np.linspace(0, 1, size)[:, None, None] * (np.array([.62, .7, .78]) - np.array([.42, .55, .72])) + np.array([.42, .55, .72])
    img[:] = bg
    for ti in range(len(T)):
        a, b, c = T[ti]; x0, y0, x1, y1, x2, y2 = X[a], Y[a], X[b], Y[b], X[c], Y[c]
        den = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2)
        if abs(den) < 1e-12: continue
        mnx = max(int(math.floor(min(x0, x1, x2))), 0); mxx = min(int(math.ceil(max(x0, x1, x2))), size - 1)
        mny = max(int(math.floor(min(y0, y1, y2))), 0); mxy = min(int(math.ceil(max(y0, y1, y2))), size - 1)
        if mnx > mxx or mny > mxy: continue
        xs, ys = np.meshgrid(np.arange(mnx, mxx + 1) + .5, np.arange(mny, mxy + 1) + .5)
        w0 = ((y1 - y2) * (xs - x2) + (x2 - x1) * (ys - y2)) / den; w1 = ((y2 - y0) * (xs - x2) + (x0 - x2) * (ys - y2)) / den; w2 = 1 - w0 - w1
        ins = (w0 >= -1e-6) & (w1 >= -1e-6) & (w2 >= -1e-6)
        if not ins.any(): continue
        z = w0 * Z[a] + w1 * Z[b] + w2 * Z[c]; sub = zb[mny:mxy + 1, mnx:mxx + 1]; upd = ins & (z > sub)
        if not upd.any(): continue
        sub[upd] = z[upd]
        col = w0[..., None] * shade[a] + w1[..., None] * shade[b] + w2[..., None] * shade[c]
        img[mny:mxy + 1, mnx:mxx + 1][upd] = col[upd]
    if eye is not None:   # where boss.inc draws the eye (white ball, dark pupil), so the socket placement can be judged
        eF, eU, eR = eye; ec = np.array([0, eU, -eF]) @ Rm.T; ex, ey = ec[0] * sc + size / 2, -ec[1] * sc + size / 2; er = eR * sc
        ys, xs = np.mgrid[0:size, 0:size] + .5; d2 = (xs - ex) ** 2 + (ys - ey) ** 2
        zz = ec[2] + np.sqrt(np.maximum(eR * eR - d2 / (sc * sc), 0)); m = (d2 < er * er) & (zz > zb)
        img[m] = [.97, .96, .92]; zb[m] = zz[m]
        pr = er * .42; pc = np.array([0, eU, -eF - eR * .8]) @ Rm.T
        if pc[2] > ec[2]: m2 = ((xs - (pc[0] * sc + size / 2)) ** 2 + (ys - (-pc[1] * sc + size / 2)) ** 2 < pr * pr) & m; img[m2] = [.12, .1, .14]
    # ink: second difference of depth, like the game's post pass
    zf = np.where(zb < -1e8, -3.0, zb); e = np.zeros_like(zf)
    e[1:-1, 1:-1] = np.maximum(np.abs(zf[1:-1, :-2] + zf[1:-1, 2:] - 2 * zf[1:-1, 1:-1]), np.abs(zf[:-2, 1:-1] + zf[2:, 1:-1] - 2 * zf[1:-1, 1:-1]))
    px = 2 * ext / size; ink = np.clip((e - 1.2 * px) / (2.5 * px), 0, 1)
    img = img * (1 - ink[..., None] * .62) + img * np.array([.34, .32, .4]) * ink[..., None] * .62
    return np.clip(img, 0, 1)

VIEWS = {'front': np.diag([-1.0, 1.0, -1.0]),                          # camera in front (-z side) looking at the face
         'side': rot([0, 1, 0], -math.pi / 2),                         # from the left (-x side)... nose to the left of the picture
         'top': rot([1, 0, 0], math.pi / 2) @ np.diag([1.0, 1.0, 1.0]),
         '34': rot([1, 0, 0], 0.38) @ rot([0, 1, 0], math.pi + 0.7)}

def preview_images(V, N, C, T, G, glow, size=240, eye=None):
    from PIL import Image
    ext = max(0.62, np.linalg.norm(V, axis=1).max() * 1.04)
    return {k: Image.fromarray((render(V, N, C, T, G, glow, R, size, ext, eye) * 255).astype(np.uint8)) for k, R in VIEWS.items()}

# ------------------------------------------------------------------------------------------------ the bosses
def pal(body, acc=None, glow=0xffffff, extra=None):
    """body: 5 tones dark -> light (crevice k, dark d, mid m, base b, light rim l); acc: 4 accent tones (ad am ab al)"""
    p = dict(zip(['k', 'd', 'm', 'b', 'l'], body))
    if acc: p.update(zip(['ad', 'am', 'ab', 'al'], acc))
    g = hexc(glow); p['g'] = glow; p['gw'] = np.clip(g * .45 + .58, 0, 1); p['gd'] = np.clip(g * .78, 0, 1)
    if extra: p.update(extra)
    return p

def meta(eyeF, eyeU, eyeR, core, mid, out, ln=1.0): return (eyeF, eyeU, eyeR, core, mid, out, ln)
RX90 = rot([1, 0, 0], -math.pi / 2)      # lathe axis +y -> -z (faces the player)
def ring_axis(n):
    """rotation taking a torus built in the x-z plane (axis y) to the plane with normal n"""
    return frame_from_y(n)

BUILDERS = {}
def builder(f): BUILDERS[f.__name__.upper()] = f; return f

# ---- chapter 2: the elementals ----------------------------------------------------------------------------
@builder
def sirocco():
    m = Model('SIROCCO', 0xffd27a, pal([0x3c2a14, 0x6e4c22, 0xa87432, 0xd8a858, 0xf6dea4], [0x55380e, 0x8c6418, 0xc8962c, 0xf0cc6a], 0xffd27a))
    c = m.bone(OK_CORE, name='core')
    m.add(c, sphere(.27, [(-.8, 'd'), (-.5, 'm'), (-.36, 'ab'), (-.26, 'ad'), (.62, 'b'), (.84, 'l'), (1, 'al')], seg=22, rings=12))
    m.add(c, cyl(.07, .02, .1, ('ab', 'ab', 'al'), seg=10, y0=.255) + sphere(.035, [(1, 'g')], seg=10, rings=6).xf(t=(0, .37, 0)))
    m.add(c, cyl(.08, .08, .03, ('ad', 'ab', 'al'), seg=12, y0=.25))
    m.add(c, socket(.07, -.255, .125))
    # three stacked counter-spinning rings, striped so the spin reads
    for y, R, r, beads in ((.23, .25, .026, 0), (-.2, .38, .036, 6), (-.37, .25, .028, 0)):
        b = m.bone(OK_RING, (0, 0, 0), (0, 1, 0), name='ring')
        m.add(b, torus(R, r, ('al', 'ab', 'ad', 'am'), seg=30, rseg=6, stripes=(10, {'ab': 'am', 'al': 'ab'})).xf(t=(0, y, 0)))
        for k in range(beads):
            a = 2 * math.pi * k / beads; m.add(b, sphere(.03, [(1, 'g')], seg=10, rings=6).xf(t=(R * math.sin(a), y, R * math.cos(a))))
        for k in range(3 if beads == 0 else 0):
            a = 2 * math.pi * k / 3 + .5; m.add(b, sphere(.018, [(1, 'gw')], seg=8, rings=4).xf(t=(R * math.sin(a), y + r * .9, R * math.cos(a))))
    # the long spinning-top cone underneath
    x = m.bone(OK_AXLE, (0, 0, 0), (0, 1, 0), name='cone')
    prof = [(0, -.6), (.025, -.565), (.07, -.5), (.12, -.42), (.17, -.32), (.2, -.24), (.21, -.2), (.16, -.15), (0, -.15)]
    m.add(x, lathe(prof, ['g', 'gd', 'b', 'm', 'b', 'l', 'ab', 'd'], seg=20, stripes=(8, {'b': 'm', 'm': 'd', 'l': 'b'})))
    # six curved fin blades round the equator (pinwheel); the two at the sides come first so they become the pods
    for k, ang in enumerate([90, 270, 30, 150, 210, 330]):
        a = math.radians(ang); rad = np.array([math.sin(a), 0, math.cos(a)]); tan = np.array([math.cos(a), 0, -math.sin(a)])
        pts = [rad * (.2 + .29 * t) + tan * (.12 * t * t) + np.array([0, -.1 - .06 * t, 0]) for t in np.linspace(0, 1, 7)]
        upv = unit(np.array([0, 1, 0]) * .7 + tan * .7)
        blade = ribbon(pts, [.1, .11, .1, .085, .065, .045, .02], .016, upv, top='b', bot='m', edge='al', tipkey='g', tipfrac=.22)
        b = m.bone(OK_ARM, pts[0], (0, 1, 0), ctr=pts[-2], name='fin'); m.add(b, blade)
    m.meta = meta(.27, .07, .125, .1, .25, .5)
    return m

@builder
def mirage():
    m = Model('MIRAGE', 0x40f0e0, pal([0x14282c, 0x2e5258, 0x628a92, 0xa2c6ca, 0xe6f8f8], [0x203a52, 0x41658a, 0x7aa2c4, 0xc4def0], 0x40f0e0))
    c = m.bone(OK_CORE, name='lens')
    prof = [(0, -.13), (.16, -.12), (.28, -.08), (.34, -.03), (.35, .0), (.34, .035), (.3, .07), (.24, .1), (.17, .125), (.11, .14), (0, .15)]
    m.add(c, lathe(prof, ['k', 'd', 'm', 'g', 'gd', 'l', 'b', 'b', 'l', 'm'], seg=32, stripes=(12, {'b': 'm'})).xf(RX90))
    m.add(c, socket(0.0, -.148, .125))
    for sx in (-1, 1):   # mirror panels at the sides, glow edged
        pts = [[sx * (.3 + .2 * t), .02 * math.sin(t * 3), .02] for t in np.linspace(0, 1, 5)]
        m.add(c, ribbon(pts, [.22, .2, .16, .1, .04], .018, [0, 0, 1], top='b', bot='d', edge='g'))
    m.add(c, crystal(.045, .12, .04, 6, ('l', 'b', 'm', 'd'), tip='g').xf(t=(0, .35, .0)))
    # two thin crossing hoops (gyroscope), tilted so they never cross the eye
    for sg in (-1, 1):
        n = unit([0, math.sin(math.radians(38)) * sg, -math.cos(math.radians(38))])
        b = m.bone(OK_RING, (0, 0, 0), n, name='hoop')
        h = torus(.46 if sg < 0 else .5, .02, ('l', 'b', 'd', 'm'), seg=48, rseg=6, stripes=(12, {'b': 'g', 'l': 'gw'}))
        m.add(b, h.xf(ring_axis(n)))
    # four hanging crystal prisms on glowing threads: the outer two are bigger (the pods)
    for k, (x, r, ln) in enumerate([(.25, .072, .27), (-.25, .072, .27), (.09, .055, .21), (-.09, .055, .21)]):
        top = math.sqrt(max(.35 ** 2 - x * x, 0)) * -1 + .01; y0 = top - .04
        thr = tube([[x, top, 0], [x, y0 + .01, 0]], .008, 'g', seg=6, caps=False)
        g = crystal(r, ln * .25, ln * .75, 6, ('l', 'b', 'm', 'd'), tip=None).xf(t=(x, y0 - ln * .25, 0))
        tipg = crystal(r * .35, .01, ln * .28, 6, ('g', 'g', 'g', 'g')).xf(t=(x, y0 - ln * .25 - ln * .5, 0))
        b = m.bone(OK_ARM, (x, top, 0), (0, 0, 1), ctr=(x, y0 - ln * .3, 0), name='prism'); m.add(b, thr + g + tipg)
    m.meta = meta(.15, 0.0, .125, .09, .24, .5)
    return m

@builder
def glacier():
    m = Model('GLACIER', 0xb8f0ff, pal([0x1c3858, 0x386894, 0x6aa2cc, 0xa6d6ee, 0xe6faff], [0x4a6c8a, 0x8ab0cc, 0xcfe6f4, 0xffffff], 0xb8f0ff))
    c = m.bone(OK_CORE, name='core')
    prof = [(0, -.44), (.3, -.12), (.3, .12), (0, .46)]
    m.add(c, lathe(prof, ['d', 'gd', 'l'], seg=8, a0=math.pi / 8, a1=math.pi / 8 + 2 * math.pi, flat=True, stripes=(8, {'d': 'm', 'gd': 'b', 'l': 'b'})))
    m.add(c, crystal(.07, .1, .02, 8, ('g', 'gw', 'g', 'g')).xf(t=(0, .4, 0)) + crystal(.06, .02, .1, 8, ('g', 'g', 'g', 'gd')).xf(t=(0, -.38, 0)))
    m.add(c, socket(0.0, -.279, .118, key='k', key2='d'))
    for sx in (-1, 1):   # frosty brow ridges above the eye: heavy-browed look
        m.add(c, box(.07, .022, .03, .01, face='l', edge='al').xf(rot([0, 0, 1], sx * .28), t=(sx * .075, .145, -.27)))
    # frosted belt ring
    b = m.bone(OK_RING, (0, 0, 0), (0, 1, 0), name='belt')
    m.add(b, torus(.31, .045, ('al', 'ab', 'am', 'ad'), seg=36, rseg=8, stripes=(12, {'ab': 'al', 'al': 'ab'})).xf(t=(0, -.21, 0)))
    for k in range(6):
        a = 2 * math.pi * k / 6 + .26; m.add(b, crystal(.022, .07, .01, 4, ('l', 'b', 'm', 'd'), tip='gw').xf(rot([0, 0, 1], 0), t=(.31 * math.sin(a), -.21 + .03, .31 * math.cos(a))))
    # six big crystal shards orbiting the core (the ice shell satellites)
    for k in range(6):
        a = math.radians(30 + 60 * k); tilt = .45 if k % 2 == 0 else -.35
        rad = np.array([math.sin(a), 0, math.cos(a)]); d = unit(rad + np.array([0, tilt, 0])); pos = rad * .42 + np.array([0, tilt * .2, 0])
        sh = crystal(.095, .22, .13, 6, ('l', 'b', 'm', 'gd'), tip='g').xf(frame_from_y(d), t=pos)
        b = m.bone(OK_ORBIT, (0, 0, 0), (0, 1, 0), ctr=pos, name='shard'); m.add(b, sh)
    m.meta = meta(.285, 0.0, .118, .1, .26, .55)
    return m

@builder
def tempest():
    m = Model('TEMPEST', 0xfff23a, pal([0x262c3c, 0x454f68, 0x6a7692, 0x98a4bc, 0xd8dfea], [0x5a5020, 0x8c7c2c, 0xc0aa40, 0xece08a], 0xfff23a))
    c = m.bone(OK_CORE, name='core')
    m.add(c, sphere(.22, [(-.7, 'm'), (-.45, 'gd'), (.45, 'g'), (.75, 'gw'), (1, 'b')], seg=22, rings=12))
    m.add(c, socket(.0, -.215, .105, key='k', key2='d'))
    # puffy cloud lumps (ARM, they bob); the side lumps are the largest = the pods
    lumps = [((-.33, .02, .06), [(.0, .0, 0, .17), (-.05, .11, .06, .12)]), ((.33, .02, .06), [(.0, .0, 0, .17), (.05, .11, .06, .12)]),
             ((-.16, .24, .06), [(0, 0, 0, .15)]), ((.16, .24, .06), [(0, 0, 0, .15)]), ((0, .29, .16), [(0, 0, 0, .15)]),
             ((0, .0, .26), [(0, 0, 0, .2)]), ((-.17, -.2, .1), [(0, 0, 0, .12)]), ((.17, -.2, .1), [(0, 0, 0, .12)])]
    for ctr, balls in lumps:
        ctr = np.array(ctr); mesh = Mesh()
        for (x, y, z, r) in balls:
            mesh = mesh + sphere(r, [(-.5, 'd'), (-.05, 'm'), (.5, 'b'), (1, 'l')], seg=14, rings=8).xf(t=ctr + np.array([x, y, z]))
        b = m.bone(OK_ARM, ctr * .55, (0, 0, 1), ctr=ctr, name='lump'); m.add(b, mesh)
    # three lightning rods (pistons) with glowing tips
    for d in ([0, -1, .15], [-.62, -.75, .1], [.62, -.75, .1]):
        d = unit(d); base = d * .17
        rod = cyl(.026, .018, .2, ('am', 'ab', 'al'), seg=8) + cyl(.04, .04, .025, ('ad', 'am', 'al'), seg=8, y0=.05)
        rod = rod + crystal(.04, .07, .03, 4, ('g', 'gw', 'g', 'g')).xf(t=(0, .23, 0))
        b = m.bone(OK_PISTON, base, d, name='rod'); m.add(b, rod.xf(frame_from_y(d), t=base))
    # thin spinning ring
    n = unit([0, 1, -.36]); b = m.bone(OK_RING, (0, 0, 0), n, name='ring')
    m.add(b, torus(.47, .016, ('al', 'ab', 'am', 'ab'), seg=48, rseg=6, stripes=(16, {'ab': 'g', 'al': 'gw'})).xf(ring_axis(n)))
    m.meta = meta(.215, 0.0, .105, .09, .22, .5)
    return m

@builder
def boreas():
    m = Model('BOREAS', 0xd8e0ff, pal([0x2a2450, 0x4a4282, 0x7c76bc, 0xb8b2ec, 0xeeecff], [0x5c4c26, 0x947c40, 0xccb466, 0xf2e4a8], 0xd8e0ff,
                                       extra={'f1': 0xeae6ff, 'f2': 0xc6c0f2, 'f3': 0x8e86c8}))
    c = m.bone(OK_CORE, name='core')
    m.add(c, sphere(.25, [(-.7, 'd'), (-.42, 'ab'), (-.3, 'ad'), (.55, 'b'), (.85, 'l'), (1, 'al')], seg=22, rings=12).xf(s=(1, 1.05, 1.08)))
    m.add(c, socket(.03, -.262, .125))
    m.add(c, ribbon([[0, -.13, -.23], [0, -.2, -.2], [0, -.28, -.12]], [.12, .09, .03], .03, [0, 0, -1], top='ab', bot='ad', edge='al', tipkey='g', tipfrac=.3))
    # two huge feathered wings (FLAP): feathers fan out from the shoulder in the x-y plane
    for sx in (1, -1):
        sh = np.array([sx * .2, .07, .03]); b = m.bone(OK_FLAP, sh, (0, 0, sx), name='wing'); w = Mesh()
        for k, (ang, ln, wd) in enumerate([(46, .3, .09), (30, .4, .1), (14, .47, .105), (-2, .5, .105), (-18, .46, .1), (-34, .39, .1), (-50, .31, .09), (-66, .23, .08)]):
            a = math.radians(ang); d = np.array([sx * math.cos(a), math.sin(a), .0])
            pts = [sh + d * (ln * t) + np.array([0, -.06 * t * t, .07 * t + .006 * k]) for t in np.linspace(0, 1, 6)]
            key = 'f1' if k % 2 == 0 else 'f2'
            w = w + ribbon(pts, [wd * .6, wd, wd, wd * .85, wd * .55, wd * .08], .014, [0, 0, -1], top=key, bot='f3', edge='l', tipkey='g' if k < 6 else None, tipfrac=.16)
        for k, (ang, ln, wd) in enumerate([(22, .22, .09), (6, .26, .1), (-10, .26, .1), (-26, .22, .09), (-42, .18, .08)]):   # coverts in front of the primaries
            a = math.radians(ang); d = np.array([sx * math.cos(a), math.sin(a), .0])
            pts = [sh + d * (ln * t) + np.array([0, -.02 * t * t, -.025 + .04 * t]) for t in np.linspace(0, 1, 5)]
            w = w + ribbon(pts, [wd * .7, wd, wd * .9, wd * .6, wd * .2], .016, [0, 0, -1], top='b', bot='m', edge='l')
        cov = [sh + np.array([sx * .26 * t, .1 * math.sin(t * 2.4) + .03, -.04]) for t in np.linspace(0, 1, 6)]
        w = w + ribbon(cov, [.1, .12, .11, .09, .07, .03], .03, [0, 0, -1], top='ab', bot='am', edge='al', tipkey='g', tipfrac=.2)
        m.add(b, w)
    # a crown of five spikes (pistons)
    for k, ang in enumerate([0, -24, 24, -46, 46]):
        a = math.radians(ang); d = unit([math.sin(a), math.cos(a), .18]); base = d * .23
        sp = cyl(.04, .0, .2 - .035 * (k // 2), ('ad', 'ab', 'al'), seg=8, caps=True) + sphere(.03, [(1, 'g')], seg=8, rings=5).xf(t=(0, .2 - .035 * (k // 2), 0))
        sp = sp + cyl(.05, .05, .02, ('ad', 'am', 'al'), seg=8)
        b = m.bone(OK_PISTON, base, d, name='crown'); m.add(b, sp.xf(frame_from_y(d), t=base))
    # tail fins (ARM)
    for k, (dx, dy) in enumerate([(0, -.05), (-.17, -.12), (.17, -.12)]):
        root = np.array([dx * .3, -.06 + dy * .2, .2]); tip = np.array([dx * 1.5, -.14 + dy, .48])
        pts = [root + (tip - root) * t + np.array([0, .05 * math.sin(t * math.pi), 0]) for t in np.linspace(0, 1, 6)]
        f = ribbon(pts, [.12, .13, .12, .1, .07, .02], .02, unit([-dx * 2, 1, 0]) if dx else [1, 0, 0], top='f1', bot='f2', edge='l', tipkey='g', tipfrac=.22)
        b = m.bone(OK_ARM, root, (0, 1, 0), ctr=tip * .8 + root * .2, name='tail'); m.add(b, f)
    m.meta = meta(.265, .03, .125, .1, .26, .5)
    return m

# ---- chapter 3: the war machines --------------------------------------------------------------------------
@builder
def magmaw():
    m = Model('MAGMAW', 0xff5a14, pal([0x1c1614, 0x352a24, 0x54443a, 0x7c675a, 0xa89282], [0x3c3c44, 0x62646e, 0x9a9ca6, 0xd2d4da], 0xff5a14))
    c = m.bone(OK_CORE, name='head')
    m.add(c, sphere(.3, [(-.7, 'k'), (-.4, 'd'), (-.22, 'ab'), (-.1, 'ad'), (.6, 'm'), (.85, 'b'), (1, 'l')], seg=22, rings=12).xf(s=(1.05, .92, 1.1)))
    m.add(c, socket(.17, -.258, .115))
    m.add(c, box(.16, .03, .07, .015, face='ad', edge='al').xf(rot([1, 0, 0], .35), t=(0, .29, -.2)))   # heavy visor over the eye
    for sx in (-1, 1):
        for k in range(3):   # glowing heat vents along the flanks
            m.add(c, box(.012, .055, .02, .006, face='g', edge='gd').xf(rot([0, 1, 0], sx * .9), t=(sx * .27, .04, .1 + k * .07)))
        m.add(c, ribbon([[sx * .2, .05, .24], [sx * .3, .14, .38], [sx * .34, .22, .46]], [.14, .1, .03], .02, [sx, .4, 0], top='m', bot='d', edge='l', tipkey='g', tipfrac=.3))
    m.add(c, cyl(.17, .14, .06, ('d', 'ad', 'al'), seg=18).xf(RX90, t=(0, -.1, -.2)))   # drill socket
    # the big conical drill nose (spins about z), painted in a spiral
    x = m.bone(OK_AXLE, (0, -.1, 0), (0, 0, -1), name='drill')
    prof = [(.15, .25), (.15, .29), (.13, .35), (.105, .41), (.08, .46), (.055, .51), (.03, .555), (.0, .59)]
    m.add(x, lathe(prof, ['al', 'b', 'b', 'b', 'b', 'b', 'gw'], seg=18, stripes=(6, {'b': 'ad'}, True)).xf(RX90, t=(0, -.1, 0)))
    # two jaw plates either side of the drill (they swing open)
    for sx in (1, -1):
        piv = np.array([sx * .17, -.1, -.2]); b = m.bone(OK_FLAP, piv, (0, -sx, 0), name='jaw')
        pts = [piv + np.array([sx * (.02 + .04 * t - .07 * t * t), 0, -.28 * t]) for t in np.linspace(0, 1, 6)]
        jaw = ribbon(pts, [.2, .21, .2, .17, .13, .07], .035, [sx, 0, 0], top='am', bot='ad', edge='al', edgekey2=None)
        for k in range(3): jaw = jaw + crystal(.02, .045, .01, 4, ('g', 'gw', 'g', 'g')).xf(rot([0, 0, 1], sx * math.pi / 2), t=piv + np.array([-sx * .005, -.06 + k * .06, -.25 - .02 * k]))
        m.add(b, jaw)
    # magma drip pods (the two pods)
    for sx in (1, -1):
        root = np.array([sx * .24, -.16, .05]); ctr = np.array([sx * .33, -.33, .06]); b = m.bone(OK_ARM, root, (0, 0, 1), ctr=ctr, name='pod')
        pod = tube([root, (root + ctr) / 2 + np.array([sx * .02, 0, 0]), ctr], .035, 'ad', seg=8)
        pod = pod + sphere(.1, [(-.55, 'g'), (-.3, 'gd'), (.4, 'm'), (1, 'b')], seg=16, rings=9).xf(t=ctr)
        pod = pod + cyl(.05, .0, .1, ('g', 'g', 'g'), seg=10).xf(np.diag([1.0, -1.0, -1.0]), t=ctr + np.array([0, -.07, 0]))
        m.add(b, pod)
    m.meta = meta(.27, .17, .115, .1, .26, .5)
    return m

@builder
def hydra():
    m = Model('HYDRA', 0x3dffb0, pal([0x0e2420, 0x1e403a, 0x2f6658, 0x4e9480, 0x8ccab0], [0x4a3418, 0x7c5a28, 0xb08a44, 0xe0c27c], 0x3dffb0))
    c = m.bone(OK_CORE, name='body')
    m.add(c, sphere(.3, [(-.6, 'k'), (-.38, 'd'), (-.28, 'g'), (-.15, 'm'), (-.05, 'ab'), (.6, 'b'), (1, 'l')], seg=22, rings=12).xf(s=(1.1, .8, 1.0)))
    m.add(c, socket(.02, -.296, .11))
    for k in range(4):   # bronze back plates
        a = -.6 + .4 * k; m.add(c, box(.12, .03, .09, .02, face='am', edge='al').xf(rot([1, 0, 0], a), t=(0, .2 + .03 * math.cos(a), .06 + .2 * math.sin(a) * .8)))
    for sx in (-1, 1):
        for k in range(2): m.add(c, ribbon([[sx * .3, -.05 - k * .08, .05 + k * .08], [sx * .42, -.12 - k * .07, .12 + k * .08], [sx * .46, -.2 - k * .06, .2 + k * .06]], [.1, .07, .02], .02, [0, 1, .3], top='b', bot='d', edge='al', tipkey='g', tipfrac=.3))
    m.add(c, crystal(.04, .02, .18, 6, ('m', 'b', 'd', 'g')).xf(rot([1, 0, 0], -1.25), t=(0, -.06, .3)))
    # three long necks with turret heads (ARM): the side heads are larger, they become the pods
    for root, head, r0, hr in (((-.17, .14, .02), (-.38, .39, -.18), .085, .1), ((.17, .14, .02), (.38, .39, -.18), .085, .1), ((0, .2, .1), (0, .46, -.05), .07, .085)):
        root = np.array(root); head = np.array(head); mid = (root + head) / 2 + np.array([0, .12, .1])
        pts = [(1 - t) ** 2 * root + 2 * (1 - t) * t * mid + t * t * head for t in np.linspace(0, 1, 6)]
        neck = chain(pts[:-1], [r0 * (1 - .28 * i / 4) for i in range(5)], [(-.3, 'd'), (-.1, 'm'), (.12, 'g'), (.45, 'm'), (1, 'b')], seg=12, rings=7)
        d = unit(head - pts[-2]); fw = unit(np.array([d[0] * .4, 0, -1.0]))
        hb = box(hr, hr * .75, hr * 1.1, hr * .35, face='b', edge='al', faces={'-y': 'm'})
        hb = hb + box(hr * .7, hr * .16, hr * .2, hr * .05, face='g', edge='gw').xf(t=(0, -hr * .2, -hr * 1.02))   # glowing mouth
        hb = hb + crystal(hr * .22, hr * .7, .0, 4, ('ab', 'al', 'am', 'ad')).xf(rot([1, 0, 0], .5), t=(-hr * .5, hr * .7, hr * .3))
        hb = hb + crystal(hr * .22, hr * .7, .0, 4, ('ab', 'al', 'am', 'ad')).xf(rot([1, 0, 0], .5), t=(hr * .5, hr * .7, hr * .3))
        R = np.column_stack([np.cross([0, 1, 0], -fw), [0, 1, 0], -fw]); b = m.bone(OK_ARM, root, (0, 0, 1), ctr=head, name='neck')
        m.add(b, neck + hb.xf(R, t=head))
    m.meta = meta(.3, .02, .11, .1, .26, .5)
    return m

@builder
def scorpio():
    m = Model('SCORPIO', 0xffb81c, pal([0x2a1a08, 0x4e3210, 0x7c521c, 0xb07a2c, 0xe2b464], [0x2a2420, 0x4a403a, 0x6e6256, 0xa49482], 0xffb81c))
    c = m.bone(OK_CORE, name='body')
    for z, r in ((-.17, (.21, .15, .18)), (.03, (.25, .13, .17)), (.2, (.2, .12, .14))):   # three armour plates
        m.add(c, sphere(1, [(-.55, 'k'), (-.2, 'd'), (.35, 'm'), (.75, 'b'), (1, 'l')], seg=20, rings=10).xf(s=r, t=(0, .0, z)))
    m.add(c, socket(.03, -.34, .11))
    for sx in (-1, 1):
        m.add(c, box(.06, .016, .03, .008, face='ad', edge='al').xf(rot([0, 0, 1], sx * -.35), t=(sx * .07, .135, -.32)))
        for k in range(3):   # legs
            hip = np.array([sx * .18, -.05, -.06 + k * .12]); knee = hip + np.array([sx * .14, .06, 0]); foot = knee + np.array([sx * .06, -.2, .02])
            m.add(c, tube([hip, knee, foot], [.025, .02, .01], ['ad', 'am'], seg=6, caps=False))
    # two claws: the arm and the outer jaw are one ARM bone (the pods), the inner jaw is a FLAP that snaps
    for sx in (1, -1):
        sh = np.array([sx * .16, -.02, -.24]); el = np.array([sx * .38, .0, -.3]); pb = np.array([sx * .37, .0, -.42])
        b = m.bone(OK_ARM, sh, (0, 1, 0), ctr=pb + np.array([0, 0, -.06]), name='claw')
        arm = tube([sh, el, pb], [.04, .045, .05], ['ad', 'am'], seg=10) + sphere(.06, [(-.3, 'd'), (.4, 'm'), (1, 'b')], seg=12, rings=7).xf(t=el)
        arm = arm + sphere(.075, [(-.4, 'd'), (.3, 'm'), (.8, 'b'), (1, 'l')], seg=14, rings=8).xf(s=(1, .9, 1.25), t=pb)
        outer = [pb + np.array([sx * (.03 - .02 * t), 0, -.04 - .16 * t + .0]) + np.array([sx * .05 * math.sin(t * math.pi), 0, 0]) for t in np.linspace(0, 1, 6)]
        arm = arm + ribbon(outer, [.09, .1, .09, .07, .05, .01], .05, [0, 1, 0], top='b', bot='m', edge='l', tipkey='g', tipfrac=.2)
        m.add(b, arm)
        jp = pb + np.array([-sx * .03, 0, -.05]); f = m.bone(OK_FLAP, jp, (0, sx, 0), name='pincer')
        inner = [jp + np.array([-sx * (.02 + .05 * math.sin(t * math.pi)), 0, -.15 * t]) for t in np.linspace(0, 1, 6)]
        m.add(f, ribbon(inner, [.07, .08, .07, .055, .04, .01], .045, [0, 1, 0], top='b', bot='m', edge='l', tipkey='g', tipfrac=.2))
    # segmented arched tail (5 ARM segments) with the glowing stinger
    pts = [np.array([0, .04 + .5 * math.sin(a) * .9, .3 + .12 * math.cos(a) - .32 * (a / math.pi)]) for a in np.linspace(0, math.pi * .85, 6)]
    for k in range(5):
        p0, p1 = pts[k], pts[k + 1]; r = .085 - .01 * k; b = m.bone(OK_ARM, p0, (1, 0, 0), ctr=p1, name='tail')
        seg = sphere(r, [(-.4, 'd'), (.2, 'm'), (.7, 'b'), (1, 'l')], seg=14, rings=8).xf(s=(1, 1, 1.25), M=frame_from_y(p1 - p0) @ rot([1, 0, 0], math.pi / 2), t=(p0 + p1) / 2)
        seg = seg + torus(r * .9, .014, ('g', 'gd', 'gd', 'gd'), seg=16, rseg=4).xf(frame_from_y(p1 - p0), t=p0 + (p1 - p0) * .1)
        if k == 4:
            tipd = unit(np.array([0, -.75, -1])); seg = seg + sphere(.07, [(1, 'g')], seg=12, rings=7).xf(t=p1)
            seg = seg + cyl(.04, .0, .16, ('g', 'gw', 'gw'), seg=10).xf(frame_from_y(tipd), t=p1 + tipd * .04)
        m.add(b, seg)
    m.meta = meta(.335, .03, .11, .09, .24, .5)
    return m

@builder
def warden():
    m = Model('WARDEN', 0xff6a8a, pal([0x2a1420, 0x4a2a3a, 0x7a4a5e, 0xb07a8c, 0xe4b4c0], [0x40404c, 0x6a6a78, 0xa0a0ae, 0xdadae4], 0xff6a8a))
    c = m.bone(OK_CORE, name='keep')
    prof = [(0, -.38), (.12, -.29), (.25, -.21), (.28, -.18), (.28, .17), (.25, .2), (.21, .2), (.0, .4)]
    m.add(c, lathe(prof, ['g', 'd', 'al', 'b', 'al', 'ad', 'ab'], seg=6, a0=math.pi / 6, a1=math.pi / 6 + 2 * math.pi, flat=True, stripes=(6, {'b': 'm', 'd': 'k', 'ab': 'am'})))
    m.add(c, socket(0.0, -.244, .11))
    for k in range(6):
        a = math.pi / 6 + math.pi / 3 * k
        m.add(c, box(.035, .025, .02, .008, face='am', edge='al').xf(rot([0, 1, 0], a), t=(.24 * math.sin(a), .225, .24 * math.cos(a))))   # crenellations
        if k not in (2,):
            fa = math.pi / 6 * 2 + math.pi / 3 * k; fn = np.array([math.sin(fa), 0, math.cos(fa)])
            m.add(c, box(.022, .05, .01, .006, face='g', edge='gd').xf(rot([0, 1, 0], fa), t=fn * .243 + np.array([0, .04, 0])))   # glowing windows
    for k in range(4):   # buttresses reaching for the towers
        a = math.radians(45 + 90 * k); d = np.array([math.sin(a), 0, math.cos(a)])
        m.add(c, box(.03, .03, .05, .01, face='m', edge='al').xf(rot([0, 1, 0], a), t=d * .3 + np.array([0, -.05, 0])))
    # four turret towers (pistons: rise and fall)
    for k in range(4):
        a = math.radians(45 + 90 * k); p = np.array([math.sin(a) * .42, -.1, math.cos(a) * .42]); b = m.bone(OK_PISTON, p, (0, 1, 0), name='tower')
        t = cyl(.075, .08, .3, ('d', 'b', 'ad'), seg=10, stripes=(5, {'b': 'm'})).xf(t=p)
        t = t + cyl(.085, .085, .03, ('ad', 'g', 'g'), seg=10).xf(t=p + np.array([0, .2, 0]))
        t = t + cyl(.1, .0, .14, ('ad', 'ab', 'al'), seg=10).xf(t=p + np.array([0, .3, 0])) + sphere(.022, [(1, 'g')], seg=8, rings=5).xf(t=p + np.array([0, .45, 0]))
        t = t + cyl(.04, .0, .06, ('d', 'g', 'g'), seg=8).xf(np.diag([1.0, -1.0, -1.0]), t=p)
        m.add(b, t)
    # the wide shield ring
    b = m.bone(OK_RING, (0, 0, 0), (0, 1, 0), name='shield')
    m.add(b, lathe([(.33, -.26), (.48, -.255), (.5, -.23), (.48, -.205), (.33, -.2), (.32, -.23), (.33, -.26)], ['d', 'al', 'al', 'b', 'g', 'gd'], seg=36, closed=False,
                   stripes=(12, {'b': 'm', 'd': 'k'})))
    for k in range(8):
        a = 2 * math.pi * k / 8; m.add(b, crystal(.03, .06, .01, 4, ('ab', 'al', 'am', 'ad'), tip='g').xf(rot([0, 0, 1], -math.pi / 2) @ np.eye(3), t=(0, 0, 0)).xf(rot([0, 1, 0], a), t=(.51 * math.sin(a), -.23, .51 * math.cos(a))))
    # banner fins hanging from the keep (the pods)
    for sx in (1, -1):
        top = np.array([sx * .21, .13, -.2]); b = m.bone(OK_ARM, top, (1, 0, 0), ctr=top + np.array([sx * .03, -.2, -.02]), name='banner')
        pts = [top + np.array([sx * .04 * t, -.4 * t, -.03 * math.sin(t * 4)]) for t in np.linspace(0, 1, 7)]
        ban = ribbon(pts, [.1, .11, .11, .1, .09, .07, .02], .014, [0, 0, -1], top='g', bot='gd', edge='al')
        ban = ban + cyl(.012, .012, .14, ('am', 'al', 'al'), seg=6).xf(rot([0, 0, 1], math.pi / 2), t=top + np.array([sx * .07, .005, 0]))
        m.add(b, ban)
    m.meta = meta(.245, 0.0, .11, .1, .25, .5)
    return m

@builder
def colossus():
    m = Model('COLOSSUS', 0xffe8a0, pal([0x1c1a1e, 0x34323a, 0x55535c, 0x7e7c86, 0xb2b0ba], [0x5a4416, 0x8e6c26, 0xc8a046, 0xf2da8e], 0xffe8a0))
    c = m.bone(OK_CORE, name='torso')
    m.add(c, box(.28, .2, .19, .07, face='m', edge='ab', faces={'+y': 'b', '-y': 'd', '-z': 'b'}).xf(t=(0, .02, 0)))
    m.add(c, box(.18, .09, .14, .04, face='d', edge='am').xf(t=(0, -.23, .01)))
    m.add(c, box(.12, .05, .1, .03, face='ad', edge='al').xf(t=(0, -.35, .01)))
    m.add(c, cyl(.075, .075, .02, ('g', 'gw', 'gw'), seg=18).xf(RX90, t=(0, -.03, -.19)) + torus(.085, .016, ('al', 'ab', 'ad', 'ab'), seg=20, rseg=6).xf(RX90, t=(0, -.03, -.2)))
    m.add(c, cyl(.05, .0, .09, ('g', 'gw', 'gw'), seg=10).xf(np.diag([1.0, -1.0, -1.0]), t=(0, -.39, .01)))
    # head with a crest
    m.add(c, sphere(.15, [(-.5, 'd'), (.2, 'm'), (.75, 'b'), (1, 'l')], seg=18, rings=10).xf(s=(1, .95, 1.05), t=(0, .29, -.05)))
    m.add(c, socket(.29, -.205, .108))
    m.add(c, box(.11, .02, .04, .01, face='ab', edge='al').xf(t=(0, .415, -.13)))
    m.add(c, ribbon([[0, .43, -.1], [0, .49, -.0], [0, .5, .1], [0, .45, .2]], [.05, .09, .08, .02], .03, [1, 0, 0], top='ab', bot='am', edge='al', tipkey='g', tipfrac=.25))
    for sx in (-1, 1):   # shoulder plates
        m.add(c, sphere(.13, [(-.3, 'ad'), (.3, 'am'), (.8, 'ab'), (1, 'al')], seg=16, rings=9).xf(s=(1.25, .8, 1.05), t=(sx * .34, .2, 0)))
    # back exhaust rings
    for sx in (-1, 1):
        b = m.bone(OK_RING, (sx * .13, .1, .2), (0, 0, 1), name='exhaust')
        m.add(b, torus(.075, .026, ('al', 'ab', 'ad', 'am'), seg=18, rseg=6, stripes=(6, {'ab': 'ad'})).xf(RX90, t=(sx * .13, .1, .21)))
        m.add(b, cyl(.055, .055, .02, ('g', 'g', 'g'), seg=14).xf(RX90, t=(sx * .13, .1, .2)))
    # two huge fists (the pods: rocket fists)
    for sx in (1, -1):
        sh = np.array([sx * .38, .1, 0]); el = np.array([sx * .45, -.1, -.03]); fist = np.array([sx * .46, -.3, -.12])
        b = m.bone(OK_ARM, sh, (1, 0, 0), ctr=fist, name='fist')
        arm = tube([sh, el, fist], [.07, .065, .07], ['d', 'm'], seg=10) + sphere(.075, [(-.3, 'ad'), (.5, 'am'), (1, 'ab')], seg=12, rings=7).xf(t=el)
        arm = arm + box(.11, .1, .11, .035, face='m', edge='ab', faces={'-y': 'd', '+y': 'b'}).xf(t=fist)
        arm = arm + box(.1, .03, .025, .012, face='ab', edge='al').xf(t=fist + np.array([0, .03, -.11]))
        arm = arm + box(.06, .015, .012, .006, face='g', edge='gw').xf(t=fist + np.array([0, -.04, -.112]))
        m.add(b, arm)
    m.meta = meta(.205, .29, .108, .1, .27, .5)
    return m

# ---- chapter 4: the void ---------------------------------------------------------------------------------
@builder
def spectre():
    m = Model('SPECTRE', 0xb0ffd8, pal([0x0c2420, 0x1f4c44, 0x438676, 0x7cc0aa, 0xc2f0de], [0x14302e, 0x2a5652, 0x5a948a, 0x9cd6c8], 0xb0ffd8))
    c = m.bone(OK_CORE, name='hood')
    prof = [(.32, -.3), (.3, -.22), (.26, -.1), (.235, .02), (.24, .1), (.22, .2), (.17, .28), (.1, .34), (.04, .38), (.0, .4)]
    m.add(c, lathe(prof, ['m', 'm', 'b', 'b', 'b', 'l', 'l', 'l', 'gw'], seg=26, wave=lambda th: .035 * math.sin(th * 5)))
    m.add(c, lathe([(.0, -.29), (.3, -.29)], ['k'], seg=26, wave=None).xf(t=(0, 0, 0)))
    m.add(c, sphere(.17, [(1, 'k')], seg=18, rings=10).xf(s=(1, 1.08, .55), t=(0, .07, -.17)))      # the dark face hollow
    m.add(c, torus(.17, .034, ('l', 'l', 'm', 'b'), seg=26, rseg=6).xf(RX90 @ np.diag([1.0, 1.0, 1.0]), s=None, t=(0, .07, -.205)).xf(s=(1, 1.08, 1)))
    m.add(c, ribbon([[0, .38, .0], [0, .42, .12], [0, .38, .24], [0, .3, .3]], [.08, .06, .04, .01], .02, [1, 0, 0], top='l', bot='b', edge='l', tipkey='g', tipfrac=.3))   # the hood's tip
    m.add(c, socket(.07, -.17, .118, key='k', key2='k'))
    # wavy hem rings drifting round the body
    for y, R, h, ph in ((-.33, .33, .07, 0.0), (-.43, .27, .06, 1.0)):
        b = m.bone(OK_RING, (0, 0, 0), (0, 1, 0), name='hem')
        band = lathe([(R + .015, y - h), (R, y)], ['b'], seg=30, wave=lambda th, ph=ph: .03 * math.sin(th * 6 + ph), stripes=(10, {'b': 'g'}))
        band = band + lathe([(R - .01, y), (R + .015, y - h)], ['d'], seg=30, wave=None)
        m.add(b, band)
    # two floating hand orbs (satellites)
    for sx in (1, -1):
        p = np.array([sx * .4, -.04, -.1]); b = m.bone(OK_ORBIT, (0, 0, 0), (0, 1, 0), ctr=p, name='hand')
        h = sphere(.075, [(-.4, 'gd'), (1, 'g')], seg=14, rings=8).xf(t=p)
        for k in range(3):
            a = math.radians(-50 + 50 * k); d = unit([sx * math.cos(a) * .7, math.sin(a), -.6])
            h = h + cyl(.022, .0, .09, ('b', 'l', 'l'), seg=6).xf(frame_from_y(d), t=p + d * .07)
        h = h + torus(.095, .012, ('l', 'b', 'm', 'b'), seg=18, rseg=4).xf(rot([0, 0, 1], sx * .6), t=p)
        m.add(b, h)
    m.meta = meta(.17, .07, .118, .1, .24, .48)
    return m

@builder
def eclipse():
    m = Model('ECLIPSE', 0xff3cd0, pal([0x080610, 0x140e1e, 0x22182e, 0x342644, 0x54426c], [0x3a1030, 0x6a1c56, 0xa83088, 0xe070c4], 0xff3cd0))
    c = m.bone(OK_CORE, name='dark sun')
    m.add(c, sphere(.3, [(-.75, 'k'), (-.3, 'd'), (.3, 'm'), (.72, 'b'), (1, 'l')], seg=24, rings=12))
    m.add(c, socket(0.0, -.296, .128, key='k', key2='ab'))
    m.add(c, torus(.3, .012, ('gd', 'g', 'gd', 'g'), seg=40, rseg=4).xf(RX90, t=(0, 0, .0)))   # thin glowing limb round the face
    # the spiky corona (spins about z, facing the player)
    b = m.bone(OK_RING, (0, 0, 0), (0, 0, 1), name='corona')
    m.add(b, torus(.34, .03, ('ab', 'g', 'ad', 'g'), seg=36, rseg=6, stripes=(12, {'ab': 'am'})).xf(RX90))
    for k in range(14):
        a = 2 * math.pi * k / 14; d = np.array([math.sin(a), math.cos(a), 0.0]); ln = .17 if k % 2 == 0 else .1
        sp = crystal(.035 if k % 2 == 0 else .028, ln, .02, 4, ('g', 'gw', 'gd', 'ad'), tip='gw').xf(frame_from_y(d) @ rot([0, 1, 0], math.pi / 4), t=d * .35)
        m.add(b, sp)
    # thin tilted crescent ring
    n = unit([.35, .25, -.9]); b = m.bone(OK_RING, (0, 0, 0), n, name='crescent')
    m.add(b, torus(.48, .02, ('al', 'ab', 'ad', 'ab'), seg=40, rseg=6, a0=0, a1=math.pi * 1.35).xf(ring_axis(n)))
    m.add(b, sphere(.03, [(1, 'g')], seg=10, rings=6).xf(t=ring_axis(n) @ np.array([0, 0, .48])))
    # small flare arms
    for k, ang in enumerate([45, 135, 225, 315]):
        a = math.radians(ang); d = np.array([math.sin(a), math.cos(a), 0]); tg = np.array([math.cos(a), -math.sin(a), 0])
        pts = [d * (.4 + .1 * t) + tg * (.06 * t * t) + np.array([0, 0, .03]) for t in np.linspace(0, 1, 5)]
        b = m.bone(OK_ARM, pts[0], (0, 0, 1), ctr=pts[-1], name='flare')
        m.add(b, ribbon(pts, [.06, .07, .06, .04, .01], .02, [0, 0, -1], top='g', bot='gd', edge='gw'))
    m.meta = meta(.3, 0.0, .128, .1, .27, .5)
    return m

@builder
def nexus():
    m = Model('NEXUS', 0x7a6aff, pal([0x0e0c24, 0x201c46, 0x3a3478, 0x5e56b0, 0xa49cec], [0x1c2a4a, 0x34507e, 0x5a82b8, 0x9cc0ec], 0x7a6aff))
    c = m.bone(OK_CORE, name='core cube')
    m.add(c, box(.2, .2, .2, .045, face='m', edge='l', faces={'-z': 'b', '+y': 'b', '-y': 'd'}))
    m.add(c, socket(0.0, -.202, .12, key='k', key2='d'))
    for sx in (-1, 1):   # glowing circuit seams on the faces
        m.add(c, box(.006, .14, .004, .002, face='g', edge='g').xf(t=(sx * .16, 0, -.2)))
        m.add(c, box(.14, .006, .004, .002, face='g', edge='g').xf(rot([0, 1, 0], math.pi / 2), t=(sx * .2, .1, 0)))
        m.add(c, box(.14, .006, .004, .002, face='g', edge='g').xf(rot([0, 1, 0], math.pi / 2), t=(sx * .2, -.1, 0)))
        m.add(c, box(.006, .004, .14, .002, face='g', edge='g').xf(t=(sx * .1, .2, 0)))
    for sx in (-1, 1):
        for sy in (-1, 1):
            for sz in (-1, 1):
                m.add(c, crystal(.03, .04, .04, 4, ('g', 'gw', 'g', 'gd')).xf(frame_from_y([sx, sy, sz]), t=np.array([sx, sy, sz]) * .2))
    # eight smaller cubes, paired top and bottom on four orbiting arms, joined by glowing struts (the cube shield)
    for k in range(4):
        a = math.radians(45 + 90 * k); d = np.array([math.sin(a), 0, math.cos(a)]); p = d * .4
        b = m.bone(OK_ORBIT, (0, 0, 0), (0, 1, 0), ctr=p, name='node')
        g = Mesh()
        for sy in (-1, 1):
            g = g + box(.075, .075, .075, .02, face='m', edge='l', faces={'+y': 'b', '-y': 'd'}).xf(rot([0, 1, 0], a) @ rot([1, 0, 0], .3 * sy), t=p + np.array([0, sy * .27, 0]))
            g = g + box(.03, .03, .03, .01, face='g', edge='gw').xf(rot([0, 1, 0], a), t=p + np.array([0, sy * .27, 0]) + d * .078)
        g = g + tube([p + np.array([0, -.2, 0]), p + np.array([0, .2, 0])], .014, 'g', seg=6) + tube([d * .2, p], .012, 'g', seg=6, caps=False)
        m.add(b, g)
    m.meta = meta(.205, 0.0, .12, .1, .24, .5)
    return m

@builder
def leviathan():
    m = Model('LEVIATHAN', 0x28d8ff, pal([0x061e2a, 0x0f3a4e, 0x1e6078, 0x3a90a8, 0x86d0e0], [0x1a2a40, 0x2c4a6a, 0x4a76a0, 0x8ab4d8], 0x28d8ff))
    # the body follows a gentle S in the x-z plane; the model is centred on the middle of its length
    def spine(t): return np.array([.1 * math.sin(t * 2.6 + .4) * t, .03 * math.sin(t * 5), -.46 + .97 * t])
    c = m.bone(OK_CORE, name='head')
    hp = spine(0.0) + np.array([0, .02, .04])
    m.add(c, sphere(.13, [(-.6, 'd'), (-.2, 'm'), (.3, 'b'), (.8, 'l'), (1, 'al')], seg=18, rings=10).xf(s=(1.05, .85, 1.25), t=hp))
    m.add(c, socket(hp[1] + .025, hp[2] - .158, .07, tube_r=.016))
    for sx in (-1, 1):   # head fins
        m.add(c, ribbon([hp + [sx * .1, .04, .02], hp + [sx * .18, .08, .1], hp + [sx * .22, .1, .17]], [.08, .06, .015], .016, [0, 1, .3], top='ab', bot='am', edge='al', tipkey='g', tipfrac=.3))
    m.add(c, ribbon([hp + [0, .1, -.02], hp + [0, .17, .08], hp + [0, .17, .17]], [.08, .06, .01], .016, [1, 0, 0], top='ab', bot='am', edge='al', tipkey='g', tipfrac=.3))
    # the jaw (FLAP, opens downwards)
    jp = hp + np.array([0, -.05, .06]); b = m.bone(OK_FLAP, jp, (-1, 0, 0), name='jaw')
    jaw = sphere(.1, [(-.5, 'd'), (.2, 'm'), (1, 'b')], seg=14, rings=7).xf(s=(1.0, .45, 1.5), t=jp + np.array([0, -.02, -.1]))
    for k in range(5):
        a = math.radians(-60 + 30 * k); m_ = jp + np.array([.075 * math.sin(a), .01, -.1 - .1 * math.cos(a)])
        jaw = jaw + cyl(.012, .0, .035, ('gw', 'gw', 'gw'), seg=5).xf(t=m_)
    m.add(b, jaw)
    # eight body segments trailing behind (ARM, swing in a travelling wave about y through their front joint)
    for k in range(8):
        t0, t1 = .16 + k * .1, .16 + (k + 1) * .1; p0, p1 = spine(t0), spine(t1); ctr = (p0 + p1) / 2; r = .095 - .007 * k
        b = m.bone(OK_ARM, p0, (0, 1, 0), ctr=ctr, name='segment'); d = unit(p1 - p0)
        sg = sphere(r, [(-.55, 'gd'), (-.4, 'd'), (.1, 'm'), (.55, 'b'), (1, 'l')], seg=14, rings=8).xf(s=(1, .9, 1.35), M=frame_from_y(d) @ rot([1, 0, 0], math.pi / 2) @ rot([1, 0, 0], -math.pi / 2), t=ctr)
        sg = sg + ribbon([ctr + [0, r * .8, -.04], ctr + [0, r * 1.5, .0], ctr + [0, r * 1.2, .05]], [.05, .04, .01], .012, [1, 0, 0], top='g', bot='gd', edge='gw')
        if k == 7:
            tp = p1
            for sx in (-1, 1): sg = sg + ribbon([tp, tp + [sx * .08, .04, .03], tp + [sx * .14, .07, .05]], [.06, .07, .02], .014, [0, 1, 0], top='b', bot='m', edge='l', tipkey='g', tipfrac=.3)
        m.add(b, sg)
    m.meta = meta(-(hp[2] - .158), hp[1] + .025, .07, .06, .1, .2, 5.0)
    return m

@builder
def omega():
    m = Model('OMEGA', 0xffffff, pal([0x2a2620, 0x5a5242, 0x9a8e74, 0xd8d0bc, 0xfdfaf0], [0x6a4c14, 0xa07c2a, 0xd4ae4c, 0xf8e4a0], 0xffffff,
                                     extra={'c1': 0xffb04a, 'c1d': 0x8a5216, 'c2': 0x7ad0ff, 'c2d': 0x2a5a86, 'c3': 0xff6a3a, 'c3d': 0x84301a, 'c4': 0xb070ff, 'c4d': 0x4a2a7c,
                                            'gc1': 0xffb04a, 'gc2': 0x7ad0ff, 'gc3': 0xff6a3a, 'gc4': 0xb070ff}))
    c = m.bone(OK_CORE, name='heart')
    m.add(c, sphere(.2, [(-.7, 'ab'), (-.45, 'al'), (-.3, 'b'), (.6, 'l'), (.85, 'al'), (1, 'gw')], seg=22, rings=12))
    m.add(c, socket(0.0, -.196, .14, key='k', key2='ab', tube_r=.026))
    for d in ([0, 1, 0], [0, -1, 0]):
        m.add(c, crystal(.05, .1, .02, 6, ('al', 'gw', 'ab', 'ab'), tip='g').xf(frame_from_y(d), t=np.array(d) * .19))
    # four big rings, one per chapter colour, tilted like a gyroscope round the eye
    for k, (R, ax) in enumerate([(.28, [.0, .62, -1]), (.34, [.62, .0, -1]), (.4, [-.45, -.5, -1]), (.46, [.5, -.45, -1])]):
        n = unit(ax); b = m.bone(OK_RING, (0, 0, 0), n, name='ring'); key = f'c{k + 1}'
        ring = torus(R, .024 + .004 * k, (key, key, key + 'd', key), seg=44, rseg=6, stripes=(8, {key: 'g' + key}))
        for j in range(4):
            a = 2 * math.pi * j / 4 + .4 * k; ring = ring + sphere(.022, [(1, 'g' + key)], seg=8, rings=5).xf(t=(R * math.sin(a), 0, R * math.cos(a)))
        m.add(b, ring.xf(ring_axis(n)))
    # six orbiting shards
    for k in range(6):
        a = math.radians(60 * k + 30); rad = np.array([math.sin(a), 0, math.cos(a)]); pos = rad * .5 + np.array([0, .1 if k % 2 else -.1, 0])
        sh = crystal(.045, .1, .07, 6, ('l', 'al', 'b', 'ab'), tip='g').xf(frame_from_y(unit(rad + [0, .5 if k % 2 else -.5, 0])), t=pos)
        b = m.bone(OK_ORBIT, (0, 0, 0), (0, 1, 0), ctr=pos, name='shard'); m.add(b, sh)
    m.meta = meta(.2, 0.0, .14, .1, .22, .5)
    return m

# ------------------------------------------------------------------------------------------------ output
ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
INC = os.path.join(ROOT, 'native', 'app', 'src', 'main', 'cpp', 'bossmodels.inc')
ORB_COLS = [0x4aa8ff, 0x8aff40, 0xffa02a, 0xff3050, 0xc060ff]

def read_orbs():
    import re
    src = open(os.path.join(ROOT, 'native', 'app', 'src', 'main', 'cpp', 'orbdata.inc')).read(); out = []
    for k in range(5):
        body = src.split(f'ORB_B64_{k}[] = {{', 1)[1].split('nullptr};', 1)[0]
        out.append(base64.b64decode(''.join(re.findall(r'"([^"]*)"', body))))
    return out

def contact_sheet(rows, path, size):
    from PIL import Image, ImageDraw
    W = size * 4; H = (size + 16) * len(rows); sheet = Image.new('RGB', (W, H), (30, 34, 44)); d = ImageDraw.Draw(sheet)
    for r, (label, ims) in enumerate(rows):
        for c, k in enumerate(['front', 'side', 'top', '34']): sheet.paste(ims[k], (c * size, r * (size + 16) + 16))
        d.text((4, r * (size + 16) + 2), label, fill=(235, 235, 235))
    sheet.save(path)

def write_inc(path, blobs, metas):
    L = ['// ---- bossmodels.inc (owner: models). GENERATED by tools/make_bosses.py; do not edit by hand.',
         '// The 15 procedural boss models of chapters 2-4 (boss ids 5..19 = BOSSM_B64[id - 5]): ORB1 blobs (layout: see boss.inc buildBossMesh), base64.',
         '// Bones: CORE rigid; RING/AXLE spin about axis through pivot; ARM pivot = root joint, axis = swing axis, ctr = business end (pod);',
         '// FLAP hinge about axis through pivot; PISTON slides along axis; ORBIT circles the model centre about axis (destructible satellite).',
         '#pragma once']
    for k, b in enumerate(blobs):
        if b is None: continue
        s = base64.b64encode(b).decode(); L.append(f'static const char* const BOSSM_B64_{k}[] = {{')
        for i in range(0, len(s), 100000): L.append('"' + s[i:i + 100000] + '",')
        L.append('nullptr};')
    L.append('static const char* const* const BOSSM_B64[BOSSM_N] = {' + ', '.join(f'BOSSM_B64_{k}' if b is not None else 'nullptr' for k, b in enumerate(blobs)) + '};')
    L.append('// eyeF, eyeU, eyeR, hitCore, hitMid, hitOut, len (model units; len = half length along z / 0.5)')
    L.append('static const BossModelMeta BOSSM_META[BOSSM_N] = {')
    for k, m in enumerate(metas):
        L.append('  {' + ', '.join(f'{v:.3f}f' for v in m) + '},' + (f'   // {ORDER[k]}' if k < len(ORDER) else ''))
    L.append('};')
    open(path, 'w').write('\n'.join(L) + '\n')

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--out', default=INC); ap.add_argument('--preview'); ap.add_argument('--only'); ap.add_argument('--orbs', action='store_true')
    ap.add_argument('--size', type=int, default=220)
    a = ap.parse_args()
    from PIL import Image
    rows = []
    if a.orbs:
        for k, blob in enumerate(read_orbs()):
            V, N, C, T, G, TB, bones = unpack(blob)
            print(f'orb{k}: verts {len(V)} tris {len(T)} bones {len(bones)} glow {G.mean():.2f} kinds {"".join("CRXAFPO"[b["kind"]] for b in bones)}')
            if a.preview: rows.append((f'orb{k}', preview_images(V, N, C, T, G, ORB_COLS[k], a.size, eye=(.36, 0, .13))))
    only = set(a.only.split(',')) if a.only else None
    blobs = [None] * 15; metas = [(.36, 0, .13, .11, .24, .5, 1)] * 15; total = 0
    print(f'{"model":10s} {"verts":>6s} {"tris":>6s} {"bones":>5s} {"kinds":24s} {"glow":>5s} {"bytes":>7s} {"b64":>7s} {"fit":>5s} {"eyeR":>5s} wind')
    for k, name in enumerate(ORDER):
        if only and name not in only: continue
        m = BUILDERS[name](); blob, st, _ = pack(m); blobs[k] = blob; metas[k] = m.meta; total += st['b64']
        flag = '' if (st['tris'] <= 9000 and st['verts'] <= 6000 and st['bones'] <= 24) else '  OVER BUDGET'
        print(f'{name:10s} {st["verts"]:6d} {st["tris"]:6d} {st["bones"]:5d} {st["kinds"]:24s} {st["glow"]:5.2f} {st["bytes"]:7d} {st["b64"]:7d} {st["fit"]:5.2f} {m.meta[2]:5.3f} {st["wind"]}{flag}')
        if a.preview:
            V, N, C, T, G, TB, bones = unpack(blob)
            ims = preview_images(V, N, C, T, G, m.glow, a.size, eye=m.meta[:3]); rows.append((name, ims))
            for v, im in ims.items(): im.save(os.path.join(a.preview, f'{name.lower()}_{v}.png'))
    print(f'total base64 {total} bytes')
    if a.preview and rows:
        os.makedirs(a.preview, exist_ok=True); contact_sheet(rows, os.path.join(a.preview, 'contact.png' if not only else 'contact_only.png'), a.size)
    if not only:
        write_inc(a.out, blobs, metas); print('wrote', a.out, os.path.getsize(a.out), 'bytes')

ORDER = ['SIROCCO', 'MIRAGE', 'GLACIER', 'TEMPEST', 'BOREAS', 'MAGMAW', 'HYDRA', 'SCORPIO', 'WARDEN', 'COLOSSUS',
         'SPECTRE', 'ECLIPSE', 'NEXUS', 'LEVIATHAN', 'OMEGA']

if __name__ == '__main__': main()
