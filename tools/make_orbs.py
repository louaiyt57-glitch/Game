#!/usr/bin/env python3
"""Turns the five boss orb .glb models into native/app/src/main/cpp/orbdata.inc.

usage: make_orbs.py <dir holding the .glb files> <out.inc> [debug_dir]
 file names must contain the colour word (blue, green, orange, red, purple).

What it does per model:
 * reads the mesh, splits long edges (so vertex colours keep the paint detail),
 * bakes the colour texture into vertex colours, marks bright saturated triangles as 'glow',
 * finds the separate pieces (rings, spikes, pods ...) and turns each into a rigid bone with a pivot,
 * packs everything into one compact binary blob stored as base64 text.
"""
import sys, os, io, json, struct, base64, glob, math
import numpy as np
from PIL import Image

NAMES = ['blue', 'green', 'orange', 'red', 'purple']
MAXE = 0.032           # longest edge kept (model units, the model is ~1 unit across)
MAXV = 60000

CT = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
NC = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4}

def load_glb(path):
    d = open(path, 'rb').read(); off = 12; js = None; bo = None
    while off < len(d):
        cl, ct = struct.unpack('<II', d[off:off + 8])
        if ct == 0x4E4F534A: js = json.loads(d[off + 8:off + 8 + cl])
        elif ct == 0x004E4942: bo = d[off + 8:off + 8 + cl]
        off += 8 + cl
    return js, bo

def accessor(j, bo, i):
    a = j['accessors'][i]; bv = j['bufferViews'][a['bufferView']]; dt = np.dtype(CT[a['componentType']]).newbyteorder('<'); n = NC[a['type']]
    off = bv.get('byteOffset', 0) + a.get('byteOffset', 0); stride = bv.get('byteStride', dt.itemsize * n)
    out = np.zeros((a['count'], n), np.float64)
    buf = np.frombuffer(bo, dtype=np.uint8)
    for c in range(n):
        idx = off + np.arange(a['count']) * stride + c * dt.itemsize
        col = np.frombuffer(b''.join(buf[idx + k].tobytes() for k in range(dt.itemsize)), dtype=np.uint8) if False else None
        raw = np.stack([buf[idx + k] for k in range(dt.itemsize)], 1).astype(np.uint8).tobytes()
        out[:, c] = np.frombuffer(raw, dtype=dt)
    if a.get('normalized'):
        mx = {np.int8: 127, np.uint8: 255, np.int16: 32767, np.uint16: 65535}[dt.type]; out = np.maximum(out / mx, -1) if dt.kind == 'i' else out / mx
    return out

def load_model(path):
    j, bo = load_glb(path); p = j['meshes'][0]['primitives'][0]
    pos = accessor(j, bo, p['attributes']['POSITION']); nor = accessor(j, bo, p['attributes']['NORMAL']); uv = accessor(j, bo, p['attributes']['TEXCOORD_0'])
    idx = accessor(j, bo, p['indices']).astype(np.int64).ravel()
    bv = j['bufferViews'][j['images'][0]['bufferView']]; img = Image.open(io.BytesIO(bo[bv.get('byteOffset', 0):bv.get('byteOffset', 0) + bv['byteLength']])).convert('RGB')
    img = img.resize((2048, 2048), Image.BOX) if img.size[0] > 2048 else img
    return pos, nor, uv, idx.reshape(-1, 3), np.asarray(img).astype(np.float32) / 255

def sample(tex, uv):
    h, w, _ = tex.shape; x = np.clip(uv[:, 0] * (w - 1), 0, w - 1); y = np.clip(uv[:, 1] * (h - 1), 0, h - 1)
    x0 = np.floor(x).astype(int); y0 = np.floor(y).astype(int); x1 = np.minimum(x0 + 1, w - 1); y1 = np.minimum(y0 + 1, h - 1); fx = (x - x0)[:, None]; fy = (y - y0)[:, None]
    return (tex[y0, x0] * (1 - fx) * (1 - fy) + tex[y0, x1] * fx * (1 - fy) + tex[y1, x0] * (1 - fx) * fy + tex[y1, x1] * fx * fy)

def subdivide(pos, nor, uv, tri, maxe):
    pos = [p for p in pos]; nor = [n for n in nor]; uv = [u for u in uv]; tri = [tuple(t) for t in tri]
    for _ in range(6):
        mid = {}; split = False
        def edge_long(a, b): return np.linalg.norm(pos[a] - pos[b]) > maxe
        # decide which edges split
        marks = set()
        for a, b, c in tri:
            for u, v in ((a, b), (b, c), (c, a)):
                if edge_long(u, v): marks.add((min(u, v), max(u, v)))
        if not marks: break
        def midpoint(u, v):
            k = (min(u, v), max(u, v))
            if k not in mid:
                pos.append((pos[u] + pos[v]) / 2); n = nor[u] + nor[v]; nor.append(n / max(np.linalg.norm(n), 1e-9)); uv.append((uv[u] + uv[v]) / 2); mid[k] = len(pos) - 1
            return mid[k]
        out = []
        for a, b, c in tri:
            sa = (min(a, b), max(a, b)) in marks; sb = (min(b, c), max(b, c)) in marks; sc = (min(c, a), max(c, a)) in marks; n = sa + sb + sc
            if n == 0: out.append((a, b, c)); continue
            mab = midpoint(a, b) if sa else -1; mbc = midpoint(b, c) if sb else -1; mca = midpoint(c, a) if sc else -1
            if n == 3: out += [(a, mab, mca), (mab, b, mbc), (mca, mbc, c), (mab, mbc, mca)]
            elif n == 1:
                if sa: out += [(a, mab, c), (mab, b, c)]
                elif sb: out += [(b, mbc, a), (mbc, c, a)]
                else: out += [(c, mca, b), (mca, a, b)]
            else:
                if not sa: out += [(a, b, mbc), (a, mbc, mca), (mca, mbc, c)] if False else [(b, mbc, mca), (b, mca, a), (mca, mbc, c)]
                elif not sb: out += [(c, mca, mab), (c, mab, b), (mab, mca, a)] if False else [(c, mca, mab), (c, mab, b), (mca, a, mab)]
                else: out += [(a, mab, mbc), (a, mbc, c), (mab, b, mbc)]
        tri = out
        if len(pos) > MAXV: break
    return np.array(pos), np.array(nor), np.array(uv), np.array(tri)

def weld_components(pos, tri):
    key = {}; rep = np.zeros(len(pos), int)
    for i, p in enumerate(pos): rep[i] = key.setdefault(tuple(np.round(p * 2000).astype(int)), len(key))
    par = list(range(len(key)))
    def f(x):
        while par[x] != x: par[x] = par[par[x]]; x = par[x]
        return x
    for a, b, c in tri:
        ra, rb, rc = f(rep[a]), f(rep[b]), f(rep[c]); par[rb] = ra; par[f(rc)] = f(ra)
    root = np.array([f(rep[i]) for i in range(len(pos))]); u = {r: i for i, r in enumerate(sorted(set(root)))}
    return np.array([u[r] for r in root]), len(u)

def pca(q):
    c = q.mean(0); w, v = np.linalg.eigh(np.cov((q - c).T) + np.eye(3) * 1e-12); return c, w, v   # ascending eigenvalues

KIND_CORE, KIND_RING, KIND_AXLE, KIND_ARM = 0, 1, 2, 3

def ring_test(q):
    """(axis, score) when the piece lies on a circle around an axis through the model centre (full rings and arcs), else None"""
    c, w, v = pca(q); best = None
    for n in ([v[:, 0]] + [np.array(a, float) for a in ([0, 1, 0], [1, 0, 0], [0, 0, 1])]):
        h = q @ n; rho = np.linalg.norm(q - np.outer(h, n), axis=1)
        if len(q) < 20 or rho.mean() < 0.07 or rho.std() / rho.mean() > 0.30 or h.std() > 0.07 + 0.2 * rho.mean(): continue
        u0 = np.cross(n, [0.3, 0.5, 0.8]); u0 /= np.linalg.norm(u0); w0 = np.cross(n, u0); th = np.arctan2(q @ w0, q @ u0); span = abs(np.exp(1j * th).mean())
        if span > 0.86: continue
        sc = h.std() / max(rho.mean(), 1e-6) + rho.std() / rho.mean()
        if best is None or sc < best[1]: best = (n, sc)
    return best

def make_bones(pos, tri, comp, nc):
    """rings are their own bones, other big pieces too; small spikes are merged by direction so a boss stays near 20-30 bones"""
    groups, ringax = [], {}
    rest = []
    for c in range(nc):
        q = pos[comp == c]
        rt = ring_test(q)
        if rt is not None: groups.append([c]); ringax[len(groups) - 1] = rt[0]
        else: rest.append(c)
    big, small = [], []
    for c in rest:
        q = pos[comp == c]; ext = q.max(0) - q.min(0)
        (big if (len(q) >= 90 or ext.max() >= 0.28) else small).append(c)
    for c in big: groups.append([c])
    dirs = np.array([[1, 0, 0], [-1, 0, 0], [0, 1, 0], [0, -1, 0], [0, 0, 1], [0, 0, -1]], float)
    bucket = {}
    for c in small:
        ctr = pos[comp == c].mean(0); n = np.linalg.norm(ctr)
        k = int(np.argmax(dirs @ (ctr / n))) if n > 1e-6 else 0; bucket.setdefault(k, []).append(c)
    for k in sorted(bucket): groups.append(bucket[k])
    bones = []
    for gi, g in enumerate(groups):
        mask = np.isin(comp, g); q = pos[mask]; ctr, w, v = pca(q); r = np.linalg.norm(ctr); ext = q.max(0) - q.min(0)
        flat = math.sqrt(w[0] / w[2]) if w[2] > 0 else 1; nrm = v[:, 0]; lng = v[:, 2]
        if gi in ringax: kind, axis, piv = KIND_RING, ringax[gi], np.zeros(3)
        elif len(g) == 1 and r < 0.12 and len(q) > 0.3 * len(pos) and flat < 0.6: kind, axis, piv = KIND_RING, nrm, np.zeros(3)   # one big fused wheel (the orange saw)
        elif len(g) == 1 and r < 0.12 and ext.max() > 0.3 and math.sqrt(w[1] / w[2]) < 0.45: kind, axis, piv = KIND_AXLE, lng, ctr   # long bar through the centre
        elif r < 0.09: kind, axis, piv = KIND_CORE, np.array([0, 1.0, 0]), np.zeros(3)
        else: kind = KIND_ARM; axis = ctr / r; piv = ctr    # swings about its own centre, extends along the radial direction
        if axis[np.argmax(np.abs(axis))] < 0: axis = -axis
        bones.append(dict(comps=g, kind=kind, axis=axis, pivot=piv, ctr=ctr, r=r, verts=int(mask.sum()), ext=ext))
    return bones

def build(path, debug=None, name='x'):
    pos, nor, uv, tri, tex = load_model(path)
    pos, nor, uv, tri = subdivide(pos, nor, uv, tri, MAXE)
    col = sample(tex, uv)
    comp, nc = weld_components(pos, tri)
    bones = make_bones(pos, tri, comp, nc)
    bone_of_comp = {}
    for bi, b in enumerate(bones):
        for c in b['comps']: bone_of_comp[c] = bi
    tb = np.array([bone_of_comp[comp[t[0]]] for t in tri])
    # glow: bright + saturated triangles
    tc = col[tri].mean(1); mx = tc.max(1); mn = tc.min(1); sat = (mx - mn) / np.maximum(mx, 1e-4); lum = tc @ np.array([.3, .59, .11])
    glow = ((mx > 0.85) & (sat > 0.3)) | ((lum > 0.55) & (sat > 0.55))
    order = sorted(range(len(tri)), key=lambda i: (tb[i], glow[i]))
    tri = tri[order]; tb = tb[order]; glow = glow[order]
    # drop unused vertices
    used = np.unique(tri.ravel()); remap = -np.ones(len(pos), int); remap[used] = np.arange(len(used)); tri = remap[tri]
    pos, nor, col = pos[used], nor[used], col[used]
    assert len(pos) < 65535, len(pos)
    blob = bytearray(); blob += struct.pack('<4sHHB', b'ORB1', len(pos), len(tri), len(bones))
    for bi, b in enumerate(bones):
        sel = tb == bi; nb = int((sel & ~glow).sum()); ng = int((sel & glow).sum())
        blob += struct.pack('<B3f3f3ff2H', b['kind'], *b['pivot'], *b['axis'], *b['ctr'], float(b['ext'].max() / 2), nb, ng)
    blob += np.clip(np.round(pos / 0.5 * 32000), -32768, 32767).astype('<i2').tobytes()
    blob += np.clip(np.round(nor * 127), -127, 127).astype('i1').tobytes()
    blob += np.clip(np.round(col * 255), 0, 255).astype('u1').tobytes()
    blob += tri.astype('<u2').tobytes()
    info = dict(name=name, verts=len(pos), tris=len(tri), bones=len(bones), kinds=[b['kind'] for b in bones], glow=int(glow.sum()))
    if debug: pickle_debug(debug, name, pos, nor, col, tri, tb, glow, bones)
    return bytes(blob), info, bones

def pickle_debug(d, name, pos, nor, col, tri, tb, glow, bones):
    import pickle; os.makedirs(d, exist_ok=True); pickle.dump(dict(pos=pos, nor=nor, col=col, tri=tri, tb=tb, glow=glow, bones=bones), open(os.path.join(d, name + '.pkl'), 'wb'))

def main():
    src, out = sys.argv[1], sys.argv[2]; dbg = sys.argv[3] if len(sys.argv) > 3 else None
    lines = ['// generated by tools/make_orbs.py from the five boss orb models: base64 blobs, see boss.inc for the layout', '#pragma once']
    for k, nm in enumerate(NAMES):
        f = [p for p in glob.glob(os.path.join(src, '*')) if nm in os.path.basename(p).lower()][0]
        blob, info, bones = build(f, dbg, nm); print(info)
        b64 = base64.b64encode(blob).decode(); lines.append(f'static const char* const ORB_B64_{k}[] = {{')
        for i in range(0, len(b64), 100000): lines.append('"' + b64[i:i + 100000] + '",')
        lines.append('nullptr};')
    open(out, 'w').write('\n'.join(lines) + '\n')

if __name__ == '__main__': main()
