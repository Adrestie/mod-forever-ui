"""Writes extension/src/FramingTable.hpp: the creation screen's framing (Maitre, 23/12/2026).

For each scene (UI_<scene>.m2, read from the client): camera 0 and attachment 0 (the character's
place); the vertical angle is 0.6 x the M2's (calibrated on Maitre's screenshots, 23/12/2026). The
camera keeps its height; the view only tilts (target lowered) so the feet stand at calage.json's
height, above the class bar (its top at 0.208 to 0.228 of the screen); the Dwarf scene keeps the
values Maitre validated.
For each race and sex (heights.json: feet and top of the model, measured by the Midnight thread,
copied here): a scale around the feet for the height on screen calage.json wants, corrected by the
gap measured on Maitre's screenshots between that calculation and the game.

    python framing_table.py <client Data folder>      (needs tools/foreverui, local)
"""
import json, math, os, struct, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
from foreverui import mpq  # noqa: E402

# top of the class bar, measured in the bench's renders (23/12/2026): 0.208 of the height at 3840x1600,
# 0.227 at 1920x1080, 0.228 at 1366x768 (the old 0.339 was a misreading); v3 reads its values from calage.json
FEET, VF, HAIR, TOP_MAX = 0.23, 0.5, 1.0, 0.98
BAR = 0.228
# zoom: eyes 8 % of the height under the top of the head; at full zoom 40 % of the height is seen
EYES, FULL_VIEW = 0.08, 0.40
SCENE = dict(Human='Human', Orc='Orc', Dwarf='Dwarf', NightElf='NightElf', Scourge='Scourge', Tauren='Tauren',
             BloodElf='BloodElf', Draenei='Draenei', Gnome='Dwarf', Troll='Orc', Goblin='Orc', Worgen='Human',
             Vulpera='Orc', MagharOrc='Orc', DarkIronDwarf='Dwarf', Mechagnome='Dwarf', Nightborne='BloodElf',
             HighmountainTauren='Tauren', VoidElf='BloodElf', LightforgedDraenei='Draenei', ZandalariTroll='Orc',
             KulTiran='Human')
# the peoples of both factions, one file name for two races (Pandaren, EarthenDwarf, Harronir, Dracthyr: even
# number Alliance, odd Horde; Midnight thread, 23/12/2026): their scene by race number, never by name
SCENE_BY_RACE = {44: 'Human', 45: 'Orc', 46: 'Human', 47: 'Orc', 48: 'Human', 49: 'Orc', 50: 'Human', 51: 'Orc',
                 330: 'Human', 331: 'Orc'}
# 330 / 331: the dracthyr's Visage (wxl-modern-char's race 33, ModernLook_Form) shown in place of race 50 / 51 on the
# creation screen; the DLL looks it up so (ForeverUI_SetCreationForm). Heights: Midnight thread, 24/12/2026 (top 2.03 / 1.88)


def scene(c, s):
    d = c.read('Interface\\Glues\\Models\\UI_%s\\UI_%s.m2' % (s, s))
    k = c.read('Interface\\Glues\\Models\\UI_%s\\UI_%s00.skin' % (s, s))
    oc = struct.unpack_from('<I', d, 276)[0]; oa = struct.unpack_from('<I', d, 244)[0]
    fov = struct.unpack_from('<f', d, oc + 4)[0]
    P = struct.unpack_from('<3f', d, oc + 36); T = struct.unpack_from('<3f', d, oc + 68); A = struct.unpack_from('<3f', d, oa + 8)
    nv, ov = struct.unpack_from('<II', d, 60)
    V = [struct.unpack_from('<3f', d, ov + 48 * i) for i in range(nv)]
    ni, oi, nt, ot = struct.unpack_from('<IIII', k, 4)
    I = struct.unpack_from('<%dH' % ni, k, oi); Tr = struct.unpack_from('<%dH' % nt, k, ot)
    floor = None
    for j in range(0, nt, 3):
        a, b, cc = V[I[Tr[j]]], V[I[Tr[j + 1]]], V[I[Tr[j + 2]]]
        den = (b[1] - cc[1]) * (a[0] - cc[0]) + (cc[0] - b[0]) * (a[1] - cc[1])
        if abs(den) < 1e-9: continue
        l1 = ((b[1] - cc[1]) * (P[0] - cc[0]) + (cc[0] - b[0]) * (P[1] - cc[1])) / den
        l2 = ((cc[1] - a[1]) * (P[0] - cc[0]) + (a[0] - cc[0]) * (P[1] - cc[1])) / den
        if min(l1, l2, 1 - l1 - l2) < -1e-6: continue
        z = l1 * a[2] + l2 * b[2] + (1 - l1 - l2) * cc[2]
        if z <= P[2] + 1e-3: floor = z if floor is None else max(floor, z)
    return fov, P, T, A, floor


def basis(P, T):
    f = [T[i] - P[i] for i in range(3)]; n = math.sqrt(sum(v * v for v in f)); f = [v / n for v in f]
    d = f[2]; u = [-d * f[0], -d * f[1], 1 - d * f[2]]; n = math.sqrt(sum(v * v for v in u)); u = [v / n for v in u]
    return f, u


def screen(fov, P, T, X):
    f, u = basis(P, T); v = [X[i] - P[i] for i in range(3)]
    return (sum(v[i] * u[i] for i in range(3)) / (sum(v[i] * f[i] for i in range(3)) * math.tan(VF * fov / 2)) + 1) / 2


def lower_for_feet(fov, P, T, A, move_cam):
    lo, hi = -5.0, 5.0
    for _ in range(60):
        m = (lo + hi) / 2
        if screen(fov, (P[0], P[1], P[2] + (m if move_cam else 0)), (T[0], T[1], T[2] + m), A) < FEET: hi = m
        else: lo = m
    return -lo


# measured top (model units) -> height on screen; one growing curve (Maitre, 23/12/2026 02:43: « trop
# petit »): everyone nearly fills the free height, the order of sizes kept
CURVE = [(1.30, 0.53), (1.52, 0.55), (1.80, 0.58), (2.10, 0.59), (2.40, 0.61), (2.70, 0.62), (3.50, 0.625),
         (4.09, 0.635), (4.63, 0.64)]


def height_on_screen(top):
    if top <= CURVE[0][0]: return CURVE[0][1]
    for (h0, v0), (h1, v1) in zip(CURVE, CURVE[1:]):
        if top <= h1: return v0 + (v1 - v0) * (top - h0) / (h1 - h0)
    return CURVE[-1][1]


def build(data):
    """v3 (23/12/2026 03:20, calage.json): the frozen scenes (Dwarf, BloodElf) and races keep what b4f2d02
    showed (camera lowered, no tilt); every other scene keeps its camera's height and only tilts (the
    target, read by 0x4BECF0 from the camera's own fields) so the feet stand at calage['pieds']. Heights
    on screen are the wanted real ones, through the gap measured on Maitre's screenshots."""
    global VF
    cal = json.load(open(os.path.join(HERE, 'calage.json'), encoding='utf-8'))
    VF = cal['facteur_angle']
    scene_of = dict(SCENE, **{k: v for k, v in cal['decor_reel'].items() if k != 'note'})
    c = mpq.open_client(data, 'frFR')
    rows = json.load(open(os.path.join(HERE, 'heights.json'), encoding='utf-8'))
    old = cal['b4f2d02']
    raw = {s: scene(c, s) for s in sorted(set(scene_of.values()))}

    def view(s, d, t):
        fov, P, T, A, floor = raw[s]
        return fov, (P[0], P[1], P[2] - d), (T[0], T[1], T[2] - d - t), A

    def y(v, h, k):
        fov, P, T, A = v
        return screen(fov, P, T, (A[0], A[1], A[2] + h * k))

    # the gap game / calculation, on b4f2d02 as shown (descent only), from the top measured
    gap = {}
    for r in rows:
        m = cal['mesures'].get(r['nom'])
        top = m and m[r['sexe']]
        if not top: continue
        v = view(scene_of[r['nom']], old['descentes'][scene_of[r['nom']]], 0)
        k = old['echelles'][str(r['race'])][r['sexe']]
        pf, pt = y(v, r['pieds'], k), y(v, r['sommet'], k)
        gap[(r['nom'], r['sexe'])] = (top - pf) / (pt - pf)
    scenes = {}
    for s, (fov, P, T, A, floor) in raw.items():
        if s in cal['figes']['decors']:
            d, t = old['descentes'][s], 0.0
        else:
            d, t = 0.0, lower_for_feet_at(fov, P, T, A, cal['pieds'])
        v = view(s, d, t)
        dt = math.dist(v[1], v[2])
        scenes[s] = dict(P=P, T=T, A=A, fov=fov, d=d, t=t, v=v, per=2 * dt * math.tan(VF * fov / 2),
                         feet=y(v, 0, 1), tilt=pitch(P, T) - pitch(v[1], v[2]), frozen=s in cal['figes']['decors'])
    races, old_bones = [], {}
    for r in rows:
        s = SCENE_BY_RACE.get(r['race']) or scene_of[r['nom']]; sc = scenes[s]; v = sc['v']
        frozen = r['race'] in cal['figes']['races']
        g = gap.get((r['nom'], r['sexe'])) or gap.get((cal['parente'].get(r['nom'], ''), r['sexe'])) or 1.0
        # the old decor where that gap (or, without one, the validated size) was seen: the game gave
        # the character its attachment bone's scale there too, and the gap holds it
        src = r['nom'] if (r['nom'], r['sexe']) in gap else cal['parente'].get(r['nom'], r['nom'])
        if (src, r['sexe']) not in gap: src = r['nom']
        seen_in = scene_of.get(src, scene_of.get(r['nom']))
        if frozen:
            k = old['echelles'][str(r['race'])][r['sexe']]
        else:
            want = cal['taille_ecran'].get(r['nom'], cal['taille_ecran']['defaut'])[r['sexe']]
            want = min(want, cal['sommet_max'].get(r['nom'], cal['sommet_max']['defaut']) - y(v, r['pieds'], 1))
            k = 1.0
            for _ in range(60):
                k *= want / max(1e-6, (y(v, r['sommet'], k) - y(v, r['pieds'], k)) * g)
        pf = y(v, r['pieds'], k)
        races.append(dict(r, scene=s, scale=k, gap=g, feet=pf, top=pf + (y(v, r['sommet'], k) - pf) * g, fixed=frozen,
                          old_bone=old_bones.setdefault(seen_in, old_bone(c, seen_in))))
    return scenes, races


# the creation decors of the modern game (decors/build_decors.py, Lua CREATE_DECOR): faction -> decor,
# and the race of each faction whose validated size the decor's distance is set on, at scale 1
DECORS = {'Alliance': ('ui_alliance', 1), 'Horde': ('ui_horde', 2)}
# the eye turned around the character (degrees, counterclockwise from above), the character turned
# with it. None today: in ui_alliance the stone ledge seemed to hide the feet, but it is a blended layer
# (decors/check_framing.py counts only what hides what is behind it)
TURN = {'Alliance': 0.0, 'Horde': 0.0}
FACTION = dict(Human='Alliance', Dwarf='Alliance', NightElf='Alliance', Draenei='Alliance',
               Orc='Horde', Scourge='Horde', Tauren='Horde', BloodElf='Horde')
FOLDER = 'Interface\\Glues\\Models\\ForeverUI\\ForeverUI_%s\\ForeverUI_%s.m2'


# camera 0 (field of view from its track) and attachment 0 of a raw modern decor, from the client or
# from the archive as built (decors/out)
def _first_key(m, track, seq, size, fmt):
    """The first key of an M2 track (interpolation, global sequence, timestamps, values) for sequence
    seq (index; a global sequence's track has one list), or None if it has none."""
    gseq = struct.unpack_from('<h', m, track + 2)[0]
    nv, ov = struct.unpack_from('<II', m, track + 12)
    i = 0 if gseq >= 0 else seq
    if i >= nv: return None
    n, o = struct.unpack_from('<II', m, ov + 8 * i)
    return struct.unpack_from(fmt, m, o) if n else None


def _stand(m):
    """Index of the Stand sequence (animation 0), the one the glue scene plays."""
    ns, os_ = struct.unpack_from('<II', m, 0x1C)
    return next((i for i in range(ns) if struct.unpack_from('<H', m, os_ + 64 * i)[0] == 0), 0)


def _bone_matrix(m, b, seq, cache):
    """Bone b's matrix at the start of sequence seq (pivot, translation, rotation, scale, parents)."""
    if b in cache: return cache[b]
    nb, ob = struct.unpack_from('<II', m, 0x2C)
    o = ob + 88 * b
    parent = struct.unpack_from('<h', m, o + 8)[0]
    piv = struct.unpack_from('<3f', m, o + 76)
    tr = _first_key(m, o + 16, seq, 12, '<3f') or (0.0, 0.0, 0.0)
    q = _first_key(m, o + 36, seq, 8, '<4h')
    sc = _first_key(m, o + 56, seq, 12, '<3f') or (1.0, 1.0, 1.0)
    if q:
        x, y, z, w = [((v + 32768) if v < 0 else (v - 32767)) / 32767.0 for v in q]
    else:
        x, y, z, w = 0.0, 0.0, 0.0, 1.0
    R = [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
         [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
         [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]

    def local(p):
        v = [p[i] - piv[i] for i in range(3)]
        v = [v[i] * sc[i] for i in range(3)]
        v = [sum(R[i][j] * v[j] for j in range(3)) for i in range(3)]
        return tuple(v[i] + piv[i] + tr[i] for i in range(3))
    up = _bone_matrix(m, parent, seq, cache) if 0 <= parent < nb else (lambda p: p)
    cache[b] = lambda p: up(local(p))
    return cache[b]


def decor_scene(c, stem):
    """The decor's camera (position, target: base plus the first key of the Stand sequence's tracks),
    its field of view and the character's place: attachment 0 through its bone at that time."""
    name = FOLDER % (stem, stem)
    if c.has(name):
        d = c.read(name)
    else:
        a = mpq.Archive(os.path.join(HERE, '..', '..', 'decors', 'out', 'patch-ForeverUI-decors.MPQ'))
        d = a.read(name); a.close()
    m = d[8:8 + struct.unpack_from('<I', d, 4)[0]] if d[:4] == b'MD21' else d
    seq = _stand(m)
    oc = struct.unpack_from('<I', m, 0x114)[0]; oa = struct.unpack_from('<I', m, 0xF4)[0]
    P0 = struct.unpack_from('<3f', m, oc + 32); T0 = struct.unpack_from('<3f', m, oc + 64)
    dp = _first_key(m, oc + 12, seq, 36, '<3f') or (0.0, 0.0, 0.0)
    dt = _first_key(m, oc + 44, seq, 36, '<3f') or (0.0, 0.0, 0.0)
    P = tuple(P0[i] + dp[i] for i in range(3)); T = tuple(T0[i] + dt[i] for i in range(3))
    keys = struct.unpack_from('<I', m, oc + 96 + 16)[0]
    fov = struct.unpack_from('<f', m, struct.unpack_from('<I', m, keys + 4)[0])[0]
    bone = struct.unpack_from('<H', m, oa + 4)[0]
    A = _bone_matrix(m, bone, seq, {})(struct.unpack_from('<3f', m, oa + 8))
    return fov, P, T, A, m


def decors(c, cal, scenes, races):
    """The camera moves forward, level, along the line from the decor's camera to the character's middle,
    by the distance that gives the faction's reference race its validated height on screen at scale 1;
    then each race gets the tilt for its validated feet and the scale for its validated height (gap
    included), so every race keeps its place and size on screen (Maitre, 23/12/2026: the modern decors;
    the coordinator's way: move the camera, not the character)."""
    out_scenes, by_race = {}, {}
    for faction, (stem, ref_id) in DECORS.items():
        fov, P, T, A, m = decor_scene(c, stem)
        members = [r for r in races if FACTION.get(r['scene'] if r['nom'] not in cal['decor_reel'] else cal['decor_reel'][r['nom']]) == faction]
        ref = next(r for r in members if r['race'] == ref_id and r['sexe'] == 0)
        mid = (A[0], A[1], A[2] + ref['sommet'] / 2)
        u = (mid[0] - P[0], mid[1] - P[1]); n = math.hypot(*u); u = (u[0] / n, u[1] / n)

        def at(a):
            return (P[0] + a * u[0], P[1] + a * u[1], P[2]), (T[0] + a * u[0], T[1] + a * u[1], T[2])

        def place(a, r, k):
            E, Tn = at(a)
            t = lower_for_feet_at(fov, E, Tn, (A[0], A[1], A[2] + r['pieds'] * k), r['feet'])
            v = (fov, E, (Tn[0], Tn[1], Tn[2] - t), A)
            pf = screen(fov, v[1], v[2], (A[0], A[1], A[2] + r['pieds'] * k))
            pt = screen(fov, v[1], v[2], (A[0], A[1], A[2] + r['sommet'] * k))
            return t, pf, pf + (pt - pf) * r['gap']

        lo, hi = 0.0, n - 1.0
        for _ in range(60):
            a = (lo + hi) / 2
            if place(a, ref, 1.0)[2] - place(a, ref, 1.0)[1] < ref['top'] - ref['feet']: lo = a
            else: hi = a
        a = (lo + hi) / 2
        E, Tn = at(a)
        t0 = lower_for_feet_at(fov, E, Tn, A, FEET)
        v0 = (fov, E, (Tn[0], Tn[1], Tn[2] - t0), A)
        name = 'Decor' + faction
        out_scenes[name] = dict(P=P, T=T, A=A, fov=fov, d=0.0, t=t0, v=v0, per=2 * math.dist(E, v0[2]) * math.tan(VF * fov / 2),
                                feet=FEET, tilt=pitch(P, T) - pitch(E, v0[2]), frozen=False, move=(a * u[0], a * u[1], 0.0),
                                distance=(math.dist(P, mid), math.dist(E, mid)), m2=m, decor=True, turn=math.radians(TURN[faction]))
        # the game hangs the character on attachment 0 and gives it that bone's scale (ui_horde 1.185,
        # ui_alliance 1.044; found 24/12/2026 on Maitre's screenshots, as on the list the day before): the
        # camera stays where the reference race at size 1 put it, each race's scale is divided by the bone's
        bone = attach_scale(m)
        which = cal.get('os_attache_creation', {}).get('races', 'toutes')
        for r in members:
            b = bone if (which == 'toutes' or (which == 'Horde' and faction == 'Horde')
                         or (which == 'quatre' and (44 <= r['race'] <= 51 or r['race'] in (330, 331)))) else 1.0
            # the gap (or the validated size) was seen in an old decor whose bone the game applied
            # too (UI_Human 0.97, UI_BloodElf 0.97, UI_Tauren 1.04, UI_Draenei 0.80, others 1.00)
            if b != 1.0:
                b /= r['old_bone']
            # races kept at today's size until a screenshot confirms (draenei: -24 % on an uncertain gap)
            if r['nom'] in cal.get('os_attache_creation', {}).get('sans_os', []):
                b = 1.0
            k = 1.0
            for _ in range(60):
                t, pf, top = place(a, r, k * b)
                k *= (r['top'] - r['feet']) / max(1e-6, top - pf)
            t, pf, top = place(a, r, k * b)
            by_race[(r['race'], r['sexe'])] = dict(scale=k, tilt=t, feet=pf, top=top, decor=name, bone=b)
    return out_scenes, by_race


# the selection decors (Lua SELECT_DECOR): decor -> (race in heights.json, the scene the character list
# shows that race in today); decors of races the server lacks keep their own camera
SELECT = dict(ui_human=('Human', 'Human'), ui_orc=('Orc', 'Orc'), ui_dwarf=('Dwarf', 'Dwarf'),
              ui_nightelf=('NightElf', 'NightElf'), ui_scourge=('Scourge', 'Scourge'), ui_tauren=('Tauren', 'Tauren'),
              ui_gnome=('Gnome', 'Dwarf'), ui_troll=('Troll', 'Orc'), ui_goblin=('Goblin', 'Orc'),
              ui_bloodelf=('BloodElf', 'BloodElf'), ui_draenei=('Draenei', 'Draenei'), ui_worgen=('Worgen', 'Human'),
              ui_nightborneelf=('Nightborne', 'BloodElf'), ui_highmountaintauren=('HighmountainTauren', 'Tauren'),
              ui_voidelf=('VoidElf', 'Human'), ui_lightforgeddraenei=('LightforgedDraenei', 'Draenei'),
              ui_zandalari=('ZandalariTroll', 'Orc'), ui_kultiran=('KulTiran', 'Human'),
              ui_darkirondwarf=('DarkIronDwarf', 'Dwarf'), ui_vulpera=('Vulpera', 'Orc'), ui_orcclan=('MagharOrc', 'Orc'),
              ui_mechagnome=('Mechagnome', 'Dwarf'),
              ui_pandaren=('Pandaren', 'Human'), ui_earthen=('EarthenDwarf', 'Dwarf'), ui_haranir=('Harronir', 'NightElf'),
              ui_dracthyr=('Dracthyr', 'Human'))


# the list decors (checked 23/12/2026: decors/check_framing.py, coordinator's choices); while False the list
# keeps its scenes, and none is in the table (old scenes share cameras with list decors: BloodElf, Scourge,
# Tauren)
SELECT_ON = True


# list decors whose full advance shows the decor's edge (decors/check_framing.py): the eye moves at most
# this far (M2 units along its line, the sign of the full advance), feet kept in place, the character smaller
# or larger than today
SELECT_ADVANCE = dict(ui_darkirondwarf=-0.47, ui_highmountaintauren=0.0, ui_goblin=-0.04, ui_kultiran=3.91,
                      ui_mechagnome=4.75, ui_zandalari=5.17)
# the character larger at that screen (the extension scales it, 0x4E2E70), to make up for a short advance:
# at most 1.3 (coordinator, 23/12/2026); Kul Tiran stays at about 61 % of today's size
SELECT_SIZE = dict(ui_kultiran=1.3, ui_zandalari=1.3, ui_mechagnome=1.3)
# the eye turned around the character, and the character as much (degrees): the worgen's feet are behind a
# rock in its decor, Midnight's camera included
SELECT_TURN = dict(ui_worgen=-16.0)
# feet higher on screen than today, the head where it is: the view raised less, the decor's empty top not
# shown (the character at 94 % of today's size)
SELECT_FEET = dict(ui_lightforgeddraenei=0.162)


def old_bone(c, s):
    """Attachment 0's bone scale in an old decor UI_<s> (before Midnight's, 23/12/2026 05:32)."""
    return attach_scale(c.read('Interface\\Glues\\Models\\UI_%s\\UI_%s.m2' % (s, s)))


def attach_scale(m):
    """The scale attachment 0's bone gives what hangs on it, at the start of the Stand sequence."""
    oa = struct.unpack_from('<I', m, 0xF4)[0]
    bone = struct.unpack_from('<H', m, oa + 4)[0]
    p = struct.unpack_from('<3f', m, oa + 8)
    M = _bone_matrix(m, bone, _stand(m), {})
    return math.dist(M(p), M((p[0], p[1], p[2] + 1.0)))


def select_decors(c, scenes, rows):
    """The character list: in each race's decor the eye moves forward, level, and the view tilts so the
    race's man stands where and as tall as in the scene shown today (no scale at that screen)."""
    out = {}
    for stem, (nom, old) in sorted(SELECT.items()):
        r = next(x for x in rows if x['nom'] == nom and x['sexe'] == 0)
        o = scenes[old]
        oP, oT, oA, ofov = o['P'], o['T'], o['A'], o['fov']
        want = [screen(ofov, oP, oT, (oA[0], oA[1], oA[2] + r[h])) for h in ('pieds', 'sommet')]
        fov, P, T, A, m = decor_scene(c, stem)
        mid = (A[0], A[1], A[2] + r['sommet'] / 2)
        u = (mid[0] - P[0], mid[1] - P[1]); n = math.hypot(*u); u = (u[0] / n, u[1] / n)

        size = SELECT_SIZE.get(stem, 1.0); feet = SELECT_FEET.get(stem, want[0])

        def view(a):
            E = (P[0] + a * u[0], P[1] + a * u[1], P[2]); Tn = (T[0] + a * u[0], T[1] + a * u[1], T[2])
            t = lower_for_feet_at(fov, E, Tn, (A[0], A[1], A[2] + r['pieds'] * size), feet)
            V = (Tn[0], Tn[1], Tn[2] - t)
            return E, V, t, [screen(fov, E, V, (A[0], A[1], A[2] + r[h] * size)) for h in ('pieds', 'sommet')]

        lo, hi = -n, n - 0.8
        for _ in range(60):
            a = (lo + hi) / 2
            if view(a)[3][1] - view(a)[3][0] < want[1] - feet: lo = a
            else: hi = a
        a = (lo + hi) / 2
        cap = SELECT_ADVANCE.get(stem)
        if cap is not None and abs(a) > abs(cap): a = cap
        E, V, t, got = view(a)
        # the game hangs the list's character on the decor's attachment 0, so it takes that bone's scale too
        # (2.0 in the mechagnome's and vulpera's decors, 0.65 in the void elf's: Maitre's captures of
        # 23/12/2026 10:44-10:55 measured it); the extension's size undoes it
        bone = attach_scale(m)
        out['Select_' + stem] = dict(P=P, T=T, A=A, fov=fov, d=0.0, t=t, v=(fov, E, V, A), per=2 * math.dist(E, V) * math.tan(VF * fov / 2),
                                     feet=got[0], tilt=pitch(P, T) - pitch(E, V), frozen=False, move=(a * u[0], a * u[1], 0.0),
                                     distance=(math.dist(P, mid), math.dist(E, mid)), m2=m, decor=False, select=True,
                                     want=want, got=got, race=nom, old=old, capped=cap is not None, size=size / bone, bone=bone,
                                     turn=math.radians(SELECT_TURN.get(stem, 0.0)), lowered=stem in SELECT_FEET)
    return out


# The list decors as Midnight shows them (coordinator, 23/12/2026 11:00, after Maitre's captures of 10:44-10:55):
# Midnight's own camera, the character at size 1 on attachment 0 (whose bone scale the game applies, 0.46 to
# 2.1), no advance, no turn. Only where the 16:9 view would put the lowest feet under SELECT_FEET_LOW (from the
# top) the view tilts down, and where the tallest head would leave the image the eye moves back along its line.
# The view's height: the game splits the M2's diagonal angle by the screen's diagonal (0x47BF90: 1/sqrt(1+a^2));
# the scene is drawn in a 16:9 zone at most, so 16:9 is the widest case.
SELECT_MIDNIGHT = True
SELECT_FEET_LOW = 0.80
SELECT_HEAD_HIGH = 0.03
SELECT_ASPECT = 16 / 9


def select_midnight(c, rows):
    out = {}
    for stem, (nom, old) in sorted(SELECT.items()):
        fov, P, T, A, m = decor_scene(c, stem)
        bone = attach_scale(m)
        tan_v = math.tan(fov / 2) / math.sqrt(1 + SELECT_ASPECT ** 2)
        tops = [next(x for x in rows if x['nom'] == nom and x['sexe'] == sx)['sommet'] * bone for sx in (0, 1)]
        line = [P[0] - T[0], P[1] - T[1], 0.0]; n = math.hypot(line[0], line[1]); w = [x / n for x in line]

        def up(E, V, h):   # height on screen from the bottom of a point h above the feet
            f, u = basis(E, V); v = [A[0] - E[0], A[1] - E[1], A[2] + h - E[2]]
            return (sum(v[i] * u[i] for i in range(3)) / (sum(v[i] * f[i] for i in range(3)) * tan_v) + 1) / 2

        def frame(back):
            E = tuple(P[i] + back * w[i] for i in range(3))
            t = 0.0
            if up(E, T, 0.0) < 1 - SELECT_FEET_LOW:
                lo, hi = 0.0, 5.0 * max(1.0, n)
                for _ in range(60):
                    mid = (lo + hi) / 2
                    if up(E, (T[0], T[1], T[2] - mid), 0.0) < 1 - SELECT_FEET_LOW: lo = mid
                    else: hi = mid
                t = hi
            V = (T[0], T[1], T[2] - t)
            return E, V, t, up(E, V, 0.0), max(up(E, V, h) for h in tops)

        # where the tallest head leaves the image, the character is made smaller (around its feet) rather than
        # the eye moved back: moving the eye showed the decor's edges (Highmountain: 12 % of the image)
        back, size = 0.0, 1.0
        E, V, t, feet, top = frame(back)
        if top > 1 - SELECT_HEAD_HIGH:
            size = (1 - SELECT_HEAD_HIGH - feet) / (top - feet)
            tops = [h * size for h in tops]
            E, V, t, feet, top = frame(back)
        mv = tuple(back * w[i] for i in range(3))
        out['Select_' + stem] = dict(P=P, T=T, A=A, fov=fov, d=0.0, t=t, per=2 * math.dist(E, V) * tan_v, feet=feet,
                                     tilt=pitch(P, T) - pitch(E, V), frozen=False, move=mv, decor=False, select=True,
                                     turn=0.0, size=size, bone=bone, distance=(math.dist(P, A), math.dist(E, A)),
                                     m2=m, race=nom, old=old, top=top, lowered=True, capped=True, got=(feet, top), want=(feet, top))
        print('%-30s os %.2f  taille %.3f  recul %.2f  inclinaison %.3f  pieds %.3f  sommet %.3f (depuis le bas, 16:9)' % (
            'Select_' + stem, bone, size, back, t, feet, top))
    return out


def lower_for_feet_at(fov, P, T, A, feet):
    lo, hi = -30.0, 30.0
    for _ in range(60):
        m = (lo + hi) / 2
        if screen(fov, P, (T[0], T[1], T[2] + m), A) < feet: hi = m
        else: lo = m
    return -lo


def pitch(P, T):
    return math.degrees(math.atan2(T[2] - P[2], math.hypot(T[0] - P[0], T[1] - P[1])))


def main():
    data = sys.argv[1] if len(sys.argv) > 1 else r'E:\World of Warcraft 335a\Data'
    scenes, races = build(data)
    c = mpq.open_client(data, 'frFR')
    extra, by_race = decors(c, json.load(open(os.path.join(HERE, 'calage.json'), encoding='utf-8')), scenes, races)
    scenes.update(extra)
    hrows = json.load(open(os.path.join(HERE, 'heights.json'), encoding='utf-8'))
    selects = (select_midnight(c, hrows) if SELECT_MIDNIGHT else select_decors(c, scenes, hrows)) if SELECT_ON else {}
    scenes.update(selects)
    bad = [r for r in races if not r['fixed'] and (r['top'] > 0.98 + 1e-3 or r['feet'] < 0.22)]
    if bad: sys.exit('hors cadre : %s' % [(r['nom'], r['sexe']) for r in bad])
    out = ['// Generated by extension/framing/framing_table.py from heights.json and the client\'s scenes: do not edit.',
           '#pragma once', '', '#include <cstdint>', '', 'namespace foreverui::framing', '{',
           '    /// The feet\'s height on screen the table is made for (0 bottom, 1 top).',

           '    /// A scene, known by its camera\'s place (camera 0 of UI_<scene>.m2): the common descent of camera and',
           '    /// target, descent: the camera lowered (frozen scenes only); tilt: the target lowered, the camera kept; perScreen: target descent for one screen height; feet: their height on screen; frozen: validated by Maitre, no tilt ever.',
           '    /// All in the M2\'s units: the game hands them back scaled with the scene (0.41 on 23/12/2026).',
           '    struct Scene { const char* name; float camera[3]; float target[3]; float descent; float tilt; float perScreen; float feet; bool frozen; float attach[3]; float tanHalf; float move[3]; bool decor; bool select; float turn; float size; };',
           '    /// attach: where the character stands (attachment 0); tanHalf: tangent of half the vertical view angle (VF x the M2\'s).',
           '    /// move: the eye moved forward, level (the decors of the modern game, Decor<faction>: their camera is far); decor: each race\'s own tilt (Race::tilt) instead of the scene\'s.',
           '    constexpr Scene kScenes[] = {']
    for s, v in sorted(scenes.items()):
        mv = v.get('move', (0.0, 0.0, 0.0))
        out.append('        { "%s", { %.6ff, %.6ff, %.6ff }, { %.6ff, %.6ff, %.6ff }, %.4ff, %.4ff, %.4ff, %.3ff, %s, { %.6ff, %.6ff, %.6ff }, %.5ff, { %.6ff, %.6ff, %.6ff }, %s, %s, %.6ff, %.3ff },  // tilt %.1f deg%s' % (
            s, *v['P'], *v['T'], v['d'], v['t'], v['per'], v['feet'], 'true' if v['frozen'] else 'false', *v['A'], math.tan(VF * v['fov'] / 2),
            *mv, 'true' if v.get('decor') else 'false', 'true' if v.get('select') else 'false', v.get('turn', 0.0), v.get('size', 1.0), v['tilt'],
            ', eye %.2f -> %.2f from the body' % v['distance'] if 'distance' in v else ''))
    out += ['    };', '', '    /// A race (ChrRaces id): its scale on the creation screen (in its faction\'s decor), male then female; for the zoom, at scale 1:',
            '    /// aim, the height of the eyes above the feet; view, the height seen at full zoom (head and shoulders),',
            '    /// both through the gap measured on Maitre\'s screenshots.',
            '    /// tilt: the target lowered in a decor scene, for the validated feet.',
            '    struct Race { uint32_t id; float scale[2]; float aim[2]; float view[2]; float tilt[2]; };', '    constexpr Race kRaces[] = {']
    by = {}
    for r in races: by.setdefault((r['race'], r['nom']), {})[r['sexe']] = r
    for (rid, nom), v in sorted(by.items()):
        aim = [v[x]['pieds'] + (v[x]['tete'] - v[x]['pieds']) * (1 - EYES) * v[x]['gap'] for x in (0, 1)]
        view = [(v[x]['tete'] - v[x]['pieds']) * FULL_VIEW * v[x]['gap'] for x in (0, 1)]
        d = [by_race[(rid, x)] for x in (0, 1)]
        # the zoom's heights as the game shows them: through the attachment bone's scale
        aim = [aim[x] * d[x].get('bone', 1.0) for x in (0, 1)]
        view = [view[x] * d[x].get('bone', 1.0) for x in (0, 1)]
        out.append('        { %d, { %.4ff, %.4ff }, { %.4ff, %.4ff }, { %.4ff, %.4ff }, { %.4ff, %.4ff } },  // %s (%s): on screen %.3f-%.3f / %.3f-%.3f' % (
            rid, d[0]['scale'], d[1]['scale'], aim[0], aim[1], view[0], view[1], d[0]['tilt'], d[1]['tilt'], nom, d[0]['decor'], d[0]['feet'], d[0]['top'], d[1]['feet'], d[1]['top']))
    out += ['    };', '}', '']
    dst = os.path.join(HERE, '..', 'src', 'FramingTable.hpp')
    open(dst, 'w', encoding='utf-8', newline='\n').write('\n'.join(out))
    for s, v in sorted(scenes.items()):
        print('%-24s descente %.4f, cible %.3f, bascule %.1f deg, pieds %.3f%s' % (s, v['d'], v['t'], v['tilt'], v['feet'], ' (fige)' if v['frozen'] else ''))
    worst = 0
    for r in races:
        d = by_race[(r['race'], r['sexe'])]
        worst = max(worst, abs(d['feet'] - r['feet']), abs(d['top'] - r['top']))
        print('%-19s %d %-13s echelle %.4f (avant %.4f) bascule %.3f pieds %.3f sommet %.3f (valides %.3f %.3f)' % (
            r['nom'], r['sexe'], d['decor'], d['scale'], r['scale'], d['tilt'], d['feet'], d['top'], r['feet'], r['top']))
    for s, v in sorted(extra.items()):
        print('%s : oeil avance de %.2f (%.2f -> %.2f du milieu du corps)' % (s, math.hypot(*v['move'][:2]), *v['distance']))
    for s_, v in sorted(selects.items()):
        worst = max(worst, 0 if v['lowered'] else abs(v['got'][0] - v['want'][0]),
                    0 if v['capped'] or v['lowered'] else abs(v['got'][1] - v['want'][1]))
        print('%-32s %-18s (comme %-8s) oeil %.2f -> %.2f, pieds %.3f sommet %.3f (aujourd\'hui %.3f %.3f)' % (
            s_, v['race'], v['old'], *v['distance'], *v['got'], *v['want']))
    if worst > 0.005: sys.exit('ecart de cadrage %.4f > 0.005' % worst)
    print('ecart maximal pieds / sommet avec le cadrage valide : %.5f' % worst)
    print('44 cas ->', os.path.normpath(dst))


if __name__ == '__main__':
    main()
