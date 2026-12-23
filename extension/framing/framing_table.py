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
    races = []
    for r in rows:
        s = scene_of[r['nom']]; sc = scenes[s]; v = sc['v']
        frozen = r['race'] in cal['figes']['races']
        g = gap.get((r['nom'], r['sexe'])) or gap.get((cal['parente'].get(r['nom'], ''), r['sexe'])) or 1.0
        if frozen:
            k = old['echelles'][str(r['race'])][r['sexe']]
        else:
            want = cal['taille_ecran'].get(r['nom'], cal['taille_ecran']['defaut'])[r['sexe']]
            want = min(want, cal['sommet_max'].get(r['nom'], cal['sommet_max']['defaut']) - y(v, r['pieds'], 1))
            k = 1.0
            for _ in range(60):
                k *= want / max(1e-6, (y(v, r['sommet'], k) - y(v, r['pieds'], k)) * g)
        pf = y(v, r['pieds'], k)
        races.append(dict(r, scene=s, scale=k, gap=g, feet=pf, top=pf + (y(v, r['sommet'], k) - pf) * g, fixed=frozen))
    return scenes, races


def lower_for_feet_at(fov, P, T, A, feet):
    lo, hi = -5.0, 5.0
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
    bad = [r for r in races if not r['fixed'] and (r['top'] > 0.98 + 1e-3 or r['feet'] < 0.22)]
    if bad: sys.exit('hors cadre : %s' % [(r['nom'], r['sexe']) for r in bad])
    out = ['// Generated by extension/framing/framing_table.py from heights.json and the client\'s scenes: do not edit.',
           '#pragma once', '', '#include <cstdint>', '', 'namespace foreverui::framing', '{',
           '    /// The feet\'s height on screen the table is made for (0 bottom, 1 top).',

           '    /// A scene, known by its camera\'s place (camera 0 of UI_<scene>.m2): the common descent of camera and',
           '    /// target, descent: the camera lowered (frozen scenes only); tilt: the target lowered, the camera kept; perScreen: target descent for one screen height; feet: their height on screen; frozen: validated by Maitre, no tilt ever.',
           '    /// All in the M2\'s units: the game hands them back scaled with the scene (0.41 on 23/12/2026).',
           '    struct Scene { const char* name; float camera[3]; float target[3]; float descent; float tilt; float perScreen; float feet; bool frozen; float attach[3]; float tanHalf; };',
           '    /// attach: where the character stands (attachment 0); tanHalf: tangent of half the vertical view angle (VF x the M2\'s).',
           '    constexpr Scene kScenes[] = {']
    for s, v in sorted(scenes.items()):
        out.append('        { "%s", { %.6ff, %.6ff, %.6ff }, { %.6ff, %.6ff, %.6ff }, %.4ff, %.4ff, %.4ff, %.3ff, %s, { %.6ff, %.6ff, %.6ff }, %.5ff },  // tilt %.1f deg' % (
            s, *v['P'], *v['T'], v['d'], v['t'], v['per'], v['feet'], 'true' if v['frozen'] else 'false', *v['A'], math.tan(VF * v['fov'] / 2), v['tilt']))
    out += ['    };', '', '    /// A race (ChrRaces id): its scale on the creation screen, male then female; for the zoom, at scale 1:',
            '    /// aim, the height of the eyes above the feet; view, the height seen at full zoom (head and shoulders),',
            '    /// both through the gap measured on Maitre\'s screenshots.',
            '    struct Race { uint32_t id; float scale[2]; float aim[2]; float view[2]; };', '    constexpr Race kRaces[] = {']
    by = {}
    for r in races: by.setdefault((r['race'], r['nom']), {})[r['sexe']] = r
    for (rid, nom), v in sorted(by.items()):
        aim = [v[x]['pieds'] + (v[x]['tete'] - v[x]['pieds']) * (1 - EYES) * v[x]['gap'] for x in (0, 1)]
        view = [(v[x]['tete'] - v[x]['pieds']) * FULL_VIEW * v[x]['gap'] for x in (0, 1)]
        out.append('        { %d, { %.4ff, %.4ff }, { %.4ff, %.4ff }, { %.4ff, %.4ff } },  // %s: on screen %.3f-%.3f / %.3f-%.3f' % (
            rid, v[0]['scale'], v[1]['scale'], aim[0], aim[1], view[0], view[1], nom, v[0]['feet'], v[0]['top'], v[1]['feet'], v[1]['top']))
    out += ['    };', '}', '']
    dst = os.path.join(HERE, '..', 'src', 'FramingTable.hpp')
    open(dst, 'w', encoding='utf-8', newline='\n').write('\n'.join(out))
    for s, v in sorted(scenes.items()):
        print('%-8s descente %.4f, cible %.3f, bascule %.1f deg, pieds %.3f%s' % (s, v['d'], v['t'], v['tilt'], v['feet'], ' (fige)' if v['frozen'] else ''))
    for r in races: print('%-19s %d %-8s echelle %.4f ecart %.2f pieds %.3f sommet %.3f%s' % (r['nom'], r['sexe'], r['scene'], r['scale'], r['gap'], r['feet'], r['top'], ' (fige)' if r['fixed'] else ''))
    print('44 cas ->', os.path.normpath(dst))


if __name__ == '__main__':
    main()
