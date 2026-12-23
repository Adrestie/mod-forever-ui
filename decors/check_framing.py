"""Checks the creation and character list framing in the decors of the modern game, draws a preview of each.

    python check_framing.py [client Data folder] [--creation]

For each creation decor (extension/framing/framing_table.py's Decor<faction> scenes, the eye moved
forward): the eye stands above the decor's floor; no triangle of the decor lies between the eye and
any race's character (feet, middle, head), nor on the zoom's path toward the eyes; every ray through
the screen meets the decor (no edge or void seen) at 3840x1600, 1920x1080 and 1366x768, for the
tilt of every race and at full zoom. Geometry: the decor's vertices at rest and skin 00 (bones not
animated). Writes decors/out/apercu_<decor>.png: the decor drawn from the eye (textures, no light)
with the reference race's outline (feet to top) where the character stands.

The character list decors (Select_<stem>): the same checks for the race the decor is shown for, at its
size of today (no zoom on that screen). The 3D scene of both screens is drawn in a 16:9 zone, black
bands beside it on wider screens (Maitre's 3840x1600 capture of 23/12/2026 03:14:11: 2844 pixels wide):
a wider screen is checked at 16:9. A turned decor (framing_table.TURN): eye and view turned around the
character.
"""
import io, math, os, struct, sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'extension', 'framing'))
sys.path.insert(0, os.path.join(HERE, '..', 'tools'))
import framing_table as F  # noqa: E402
from foreverui import mpq, blp  # noqa: E402

SCREENS = [(3840, 1600), (1920, 1080), (1366, 768)]


def aspect_of(w, h):
    """The 3D scene's aspect on a w x h screen: 16:9 at most (black bands beside it)."""
    return min(w / h, 16 / 9)


def turned(sc, X):
    """Point X of the scene (camera side) moved and turned around the character as the extension does."""
    A = np.array(sc['A']); a = sc.get('turn', 0.0)
    v = np.array(X) + np.array(sc['move']) - A
    c_, s_ = math.cos(a), math.sin(a)
    return A + np.array([c_ * v[0] - s_ * v[1], s_ * v[0] + c_ * v[1], v[2]])


def geometry(m, skin):
    nv, ov = struct.unpack_from('<II', m, 0x3C)
    V = np.frombuffer(m, dtype=np.uint8, count=48 * nv, offset=ov).reshape(nv, 48)
    pos = V[:, 0:12].copy().view('<f4').reshape(nv, 3).astype(np.float64)
    uv = V[:, 32:40].copy().view('<f4').reshape(nv, 2).astype(np.float64)
    ni, oi, nt, ot = struct.unpack_from('<IIII', skin, 4)
    I = np.frombuffer(skin, dtype='<u2', count=ni, offset=oi).astype(np.int64)
    T = np.frombuffer(skin, dtype='<u2', count=nt, offset=ot).astype(np.int64)
    return pos, uv, I, T


def textures_of(raw, m, arc, client):
    """Decoded alpha (0..1 arrays) of each texture of the model, None where unknown: a modern model's
    TXID numbers through our list (decors/build_decors.py), an old model's file names in the client."""
    paths = dict(l.strip().split(';', 1) for l in io.open(r'E:\WoW-mods\_work\decors\textures_decors.txt', encoding='utf-8') if ';' in l)
    txid, p = [], 0
    while raw[:4] == b'MD21' and p + 8 <= len(raw):
        tag, size = raw[p:p + 4], struct.unpack_from('<I', raw, p + 4)[0]
        if tag == b'TXID': txid = struct.unpack_from('<%dI' % (size // 4), raw, p + 8)
        p += 8 + size
    nt, ot = struct.unpack_from('<II', m, 0x50)
    out = []
    for i in range(nt):
        ty, _, ln, ofs = struct.unpack_from('<IIII', m, ot + 16 * i)
        name = m[ofs:ofs + ln - 1].decode('latin1') if ln > 1 else (paths.get(str(txid[i])) if i < len(txid) else None)
        data = None
        for src in (arc, client):
            if name and src is not None and src.has(name):
                data = src.read(name); break
        if data is None:
            out.append(None); continue
        w, h, rgba, _ = blp.decode(data)
        out.append(np.frombuffer(bytes(rgba), dtype=np.uint8).reshape(h, w, 4)[..., 3] / 255.0)
    return out


def solid(m, skin, T, textures=None):
    """Mask of the triangles that hide what is behind them: opaque or alpha-key materials (blend 0, 1),
    and blended ones whose texture is opaque almost everywhere (the modern decors' ground). Blended
    layers with a see-through texture (grass cards, glows, lens flares, fire) are seen through: the old
    scenes that Maitre validated (UI_Tauren's GRASS06 and LENSALPHA, UI_Draenei's glow) would count as
    obstacles otherwise."""
    nb, ob = struct.unpack_from('<II', skin, 0x24); ns, os_ = struct.unpack_from('<II', skin, 0x1C)
    nm, om = struct.unpack_from('<II', m, 0x70); ntl, otl = struct.unpack_from('<II', m, 0x80)
    keep = np.zeros(len(T) // 3, bool)
    for b in range(nb):
        o = ob + 24 * b
        sub = struct.unpack_from('<H', skin, o + 4)[0]; mat = struct.unpack_from('<H', skin, o + 10)[0]
        ti = struct.unpack_from('<H', skin, o + 16)[0]
        start, count = struct.unpack_from('<HH', skin, os_ + 48 * sub + 8)
        start |= struct.unpack_from('<H', skin, os_ + 48 * sub + 2)[0] << 16
        blend = struct.unpack_from('<H', m, om + 4 * mat + 2)[0] if mat < nm else 0
        ok = blend <= 1
        if not ok and textures is not None and ti < ntl:
            tex = struct.unpack_from('<H', m, otl + 2 * ti)[0]
            a = textures[tex] if tex < len(textures) else None
            ok = blend == 2 and a is not None and float((a > 0.9).mean()) > 0.95
        if ok:
            keep[start // 3:(start + count) // 3] = True
    return keep


def hit(orig, dirs, tri, tmax):
    """Nearest hit distance of each ray (orig + t dirs, 0 < t < tmax) on triangles tri (n,3,3); inf if none."""
    best = np.full(len(dirs), np.inf)
    a, b, c = tri[:, 0], tri[:, 1], tri[:, 2]
    e1, e2 = b - a, c - a
    for i in range(0, len(dirs)):
        d = dirs[i]
        p = np.cross(d, e2); det = np.einsum('ij,ij->i', e1, p)
        ok = np.abs(det) > 1e-12
        inv = np.where(ok, 1.0 / np.where(ok, det, 1), 0)
        s = orig - a
        u = np.einsum('ij,ij->i', s, p) * inv
        q = np.cross(s, e1)
        v = (q @ d) * inv
        t = np.einsum('ij,ij->i', e2, q) * inv
        good = ok & (u >= 0) & (v >= 0) & (u + v <= 1) & (t > 1e-4) & (t < tmax[i] if np.ndim(tmax) else t < tmax)
        if good.any():
            best[i] = t[good].min()
    return best


def basis(E, look):
    f = np.array(look) - np.array(E); f /= np.linalg.norm(f)
    r = np.cross(f, [0, 0, 1.0]); r /= np.linalg.norm(r)
    u = np.cross(r, f)
    return f, r, u


def rays(E, look, tan_v, aspect, nx, ny):
    f, r, u = basis(E, look)
    xs = np.linspace(-1, 1, nx); ys = np.linspace(-1, 1, ny)
    d = [f + r * (x * tan_v * aspect) + u * (y * tan_v) for y in ys for x in xs]
    d = np.array(d)
    return d / np.linalg.norm(d, axis=1)[:, None]


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    data = args[0] if args else r'E:\World of Warcraft 335a\Data'
    scenes, races = F.build(data)
    c = mpq.open_client(data, 'frFR')
    cal = F.json.load(open(os.path.join(HERE, '..', 'extension', 'framing', 'calage.json'), encoding='utf-8'))
    extra, by_race = F.decors(c, cal, scenes, races)
    rows = F.json.load(open(os.path.join(HERE, '..', 'extension', 'framing', 'heights.json'), encoding='utf-8'))
    selects = F.select_decors(c, scenes, rows)
    arc = mpq.Archive(os.path.join(HERE, 'out', 'patch-ForeverUI-decors.MPQ'))
    failures = 0
    items = []
    for name, sc in sorted(extra.items()):
        members = [r for r in races if by_race[(r['race'], r['sexe'])]['decor'] == name]
        items.append((name, F.DECORS[name[5:]][0], sc, members, lambda r: by_race[(r['race'], r['sexe'])], True))
    for name, sc in sorted(selects.items()) if '--creation' not in sys.argv else ():
        r0 = next(r for r in rows if r['nom'] == sc['race'] and r['sexe'] == 0)
        items.append((name, name[7:], sc, [dict(r0, race=0)], lambda r, t=sc['t'], k=sc.get('size', 1.0): dict(scale=k, tilt=t), False))
    for name, stem, sc, members, of, zoom in items:
        base = F.FOLDER % (stem, stem)
        skin = arc.read(base[:-3] + '00.skin')
        pos, uv, I, T = geometry(sc['m2'], skin)
        alltri = pos[I[T]].reshape(-1, 3, 3)
        tri = alltri[solid(sc['m2'], skin, T, textures_of(arc.read(base), sc['m2'], arc, c))]   # obstacles; all count for the floor and edges
        P, A = np.array(sc['P']), np.array(sc['A'])
        E = turned(sc, P)
        tan_v = math.tan(F.VF * sc['fov'] / 2)
        # 1. the eye above the floor
        # (outside the decor, nothing under nor over it, as Midnight's own camera often is: no floor to pass)
        down = hit(E, np.array([[0, 0, -1.0]]), alltri, 1e4)[0]
        up = hit(E, np.array([[0, 0, 1.0]]), alltri, 1e4)[0]
        floor_ok = (np.isfinite(down) and down > 0.1) or (not np.isfinite(down) and not np.isfinite(up))
        # 2. nothing between the eye and each character (feet, middle, head) nor on the zoom path
        blocked = []
        for r in members:
            k = of(r)['scale']
            for h in (0.05, 0.5, 0.95):
                X = A + np.array([0, 0, r['sommet'] * k * h])
                d = X - E; n = np.linalg.norm(d)
                if np.isfinite(hit(E, np.array([d / n]), tri, n - 0.05)[0]):
                    blocked.append('%s %d a %.0f %%' % (r['nom'], r['sexe'], h * 100))
        # 3. no edge seen: every ray through the screen meets the decor, for each race's tilt and at full zoom
        voids = []
        tilts = sorted(set(round(of(r)['tilt'], 3) for r in members))
        for (w, h) in SCREENS:
            for t in (tilts[0], tilts[-1]):
                look = turned(sc, sc['T']) - np.array([0, 0, t])
                dirs = rays(E, look, tan_v, aspect_of(w, h), 33, 15)
                miss = int(np.sum(~np.isfinite(hit(E, dirs, alltri, 600.0))))
                if miss: voids.append('%dx%d bascule %.3f : %d rayons sans decor' % (w, h, t, miss))
            # full zoom on the tallest and the smallest race: eye near the eyes, looking at them
            for r in ((max(members, key=lambda x: x['sommet'] * of(x)['scale']),
                       min(members, key=lambda x: x['sommet'] * of(x)['scale'])) if zoom else ()):
                k = of(r)['scale']
                H = A + np.array([0, 0, (r['pieds'] + (r['tete'] - r['pieds']) * (1 - F.EYES) * r['gap']) * k])
                full = max((r['tete'] - r['pieds']) * F.FULL_VIEW * r['gap'] * k / (2 * tan_v), 0.6)
                Z = H + (E - H) * (full / np.linalg.norm(E - H))
                n = np.linalg.norm(Z - E)
                if np.isfinite(hit(E, np.array([(Z - E) / n]), tri, n)[0]):
                    blocked.append('chemin du zoom %s %d' % (r['nom'], r['sexe']))
                miss = int(np.sum(~np.isfinite(hit(Z, rays(Z, H, tan_v, aspect_of(w, h), 33, 15), alltri, 600.0))))
                if miss: voids.append('%dx%d zoom 100 %s %d : %d rayons sans decor' % (w, h, r['nom'], r['sexe'], miss))
        ok = floor_ok and not blocked and not voids
        failures += not ok
        print('%s : oeil %.2f au-dessus du sol, %s, %s -> %s' % (
            name, down, 'rien devant les personnages' if not blocked else 'cache : ' + ', '.join(blocked[:6]),
            'aucun bord vu' if not voids else '; '.join(voids[:6]), 'VERT' if ok else 'ROUGE'))
        # the decor's textures: TXID -> our path (decors/build_decors.py's list) -> decoded
        paths = dict(l.strip().split(';', 1) for l in io.open(r'E:\WoW-mods\_work\decors\textures_decors.txt', encoding='utf-8') if ';' in l)
        raw = arc.read(base); pos_, txid = 0, []
        while pos_ + 8 <= len(raw):
            tag, size = raw[pos_:pos_ + 4], struct.unpack_from('<I', raw, pos_ + 4)[0]
            if tag == b'TXID': txid = struct.unpack_from('<%dI' % (size // 4), raw, pos_ + 8)
            pos_ += 8 + size
        sc['textures'] = []
        for t in txid:
            p = paths.get(str(t))
            if p and arc.has(p):
                w, h, rgba, _ = blp.decode(arc.read(p))
                sc['textures'].append(np.frombuffer(bytes(rgba), dtype=np.uint8).reshape(h, w, 4).astype(np.float64))
            else:
                sc['textures'].append(None)
        preview(sc, name, pos, uv, I, T, skin, arc, E, tan_v, members, of)
    arc.close()
    sys.exit(1 if failures else 0)


def preview(sc, name, pos, uv, I, T, skin, arc, E, tan_v, members, of, W=640, H=360):
    """Textured drawing without light, z-buffered, from the eye with the reference race's tilt."""
    from PIL import Image, ImageDraw
    m = sc['m2']
    ref = members[0] if name.startswith('Select_') else next(r for r in members if r['race'] == F.DECORS[name[5:]][1] and r['sexe'] == 0)
    t = of(ref)['tilt']
    look = turned(sc, sc['T']) - np.array([0, 0, t])
    f, r, u = basis(E, look)
    aspect = W / H
    rel = pos - E
    z = rel @ f
    sx = (rel @ r) / np.maximum(z, 1e-6) / (tan_v * aspect) * (W / 2) + W / 2
    sy = H / 2 - (rel @ u) / np.maximum(z, 1e-6) / tan_v * (H / 2)
    img = np.zeros((H, W, 3)); depth = np.full((H, W), np.inf)
    # textures per batch: skin batches -> texture combo -> texture -> TXID path in our archive
    nb, ob = struct.unpack_from('<II', skin, 0x24); ns, os_ = struct.unpack_from('<II', skin, 0x1C)
    ntl, otl = struct.unpack_from('<II', m, 0x80); ntex, otex = struct.unpack_from('<II', m, 0x50)
    lookup = struct.unpack_from('<%dH' % ntl, m, otl) if ntl else ()
    names = {}
    txid_paths = sc.get('texture_paths', {})
    cache = {}
    order = []
    for b in range(nb):
        o = ob + 24 * b
        sub = struct.unpack_from('<H', skin, o + 4)[0]; ti = struct.unpack_from('<H', skin, o + 16)[0]
        mat = struct.unpack_from('<H', skin, o + 10)[0]
        start, count = struct.unpack_from('<HH', skin, os_ + 48 * sub + 8)
        start |= struct.unpack_from('<H', skin, os_ + 48 * sub + 2)[0] << 16
        order.append((sub, ti, start, count, mat))
    nm, om = struct.unpack_from('<II', m, 0x70)
    for sub, ti, start, count, mat in order:
        blend = struct.unpack_from('<HH', m, om + 4 * mat)[1] if mat < nm else 0
        tex = lookup[ti] if ti < len(lookup) else 0
        key = tex
        if key not in cache:
            cache[key] = sc['textures'][tex] if tex < len(sc['textures']) else None
        image = cache[key]
        tris = T[start:start + count].reshape(-1, 3)
        for t3 in tris:
            idx = I[t3]
            if (z[idx] < 0.2).any(): continue
            xs, ys = sx[idx], sy[idx]
            x0, x1 = int(max(0, math.floor(xs.min()))), int(min(W - 1, math.ceil(xs.max())))
            y0, y1 = int(max(0, math.floor(ys.min()))), int(min(H - 1, math.ceil(ys.max())))
            if x0 > x1 or y0 > y1: continue
            gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
            den = (ys[1] - ys[2]) * (xs[0] - xs[2]) + (xs[2] - xs[1]) * (ys[0] - ys[2])
            if abs(den) < 1e-9: continue
            l0 = ((ys[1] - ys[2]) * (gx - xs[2]) + (xs[2] - xs[1]) * (gy - ys[2])) / den
            l1 = ((ys[2] - ys[0]) * (gx - xs[2]) + (xs[0] - xs[2]) * (gy - ys[2])) / den
            l2 = 1 - l0 - l1
            inside = (l0 >= 0) & (l1 >= 0) & (l2 >= 0)
            if not inside.any(): continue
            iz = l0 / z[idx[0]] + l1 / z[idx[1]] + l2 / z[idx[2]]
            zz = 1 / iz
            region = depth[y0:y1 + 1, x0:x1 + 1]
            front = inside & (zz < region)
            if blend >= 2:   # glows and additive layers: drawn over, no depth write
                front = inside & (zz < region)
            if not front.any(): continue
            if image is not None:
                uu = (l0 * uv[idx[0], 0] / z[idx[0]] + l1 * uv[idx[1], 0] / z[idx[1]] + l2 * uv[idx[2], 0] / z[idx[2]]) * zz
                vv = (l0 * uv[idx[0], 1] / z[idx[0]] + l1 * uv[idx[1], 1] / z[idx[1]] + l2 * uv[idx[2], 1] / z[idx[2]]) * zz
                th, tw = image.shape[:2]
                px = image[(np.mod(vv, 1) * th).astype(int) % th, (np.mod(uu, 1) * tw).astype(int) % tw]
                col, alpha = px[..., :3], px[..., 3:4] / 255.0
            else:
                col, alpha = np.full(gx.shape + (3,), 128.0), np.ones(gx.shape + (1,))
            sub_img = img[y0:y1 + 1, x0:x1 + 1]
            if blend >= 2:
                sub_img[front] = np.clip(sub_img[front] + col[front] * alpha[front] * 0.6, 0, 255)
            else:
                # opaque materials (blend 0) ignore the texture's alpha, as the client does: the
                # painted backdrops keep their picture under a cut-out alpha (ui_dracthyr_07..09, BC3)
                keep = front if blend == 0 else front & (alpha[..., 0] > 0.5)
                sub_img[keep] = col[keep]
                region[keep] = zz[keep]
    pic = Image.fromarray(img.astype(np.uint8))
    d = ImageDraw.Draw(pic)
    k = of(ref)['scale']
    A = np.array(sc['A'])
    pts = []
    for h in (ref['pieds'], ref['sommet']):
        X = A + np.array([0, 0, h * k]) - E
        zz = X @ f
        pts.append((W / 2 + (X @ r) / zz / (tan_v * aspect) * W / 2, H / 2 - (X @ u) / zz / tan_v * H / 2))
    width = (pts[0][1] - pts[1][1]) * 0.22
    d.rectangle([pts[1][0] - width, pts[1][1], pts[0][0] + width, pts[0][1]], outline=(255, 60, 60), width=2)
    d.line([(0, H * (1 - 0.228)), (W, H * (1 - 0.228))], fill=(60, 200, 255), width=1)
    out = os.path.join(HERE, 'out', 'apercu_%s.png' % name)
    pic.save(out)
    print('   apercu : %s' % out)


if __name__ == '__main__':
    main()
