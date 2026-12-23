"""Writes extension/src/FramingTable.hpp: the creation screen's framing (Maitre, 23/12/2026).

For each scene (UI_<scene>.m2, read from the client): camera 0 and attachment 0 (the character's
place); the vertical angle is 0.6 x the M2's (calibrated on Maitre's screenshots, 23/12/2026). The
view is lowered so the feet stand at FEET of the screen height, above the class frame (0.339):
first camera and target together (the angle stays), the eye kept 0.2 above the feet and the floor
met by a vertical ray under the camera; the rest by lowering the target alone.
For each race and sex (heights.json: feet and top of the model, measured by the Midnight thread
on the 3.3.5 models, copied here): a scale around the feet so the height on screen grows with
the measured height (CURVE: 0.53 to 0.64), feet at 0.33, top under 0.98.

    python framing_table.py <client Data folder>      (needs tools/foreverui, local)
"""
import json, math, os, struct, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
from foreverui import mpq  # noqa: E402

FEET, VF, HAIR, TOP_MAX = 0.33, 0.6, 1.0, 0.98
BAR = FEET - 0.005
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
    c = mpq.open_client(data, 'frFR')
    rows = json.load(open(os.path.join(HERE, 'heights.json'), encoding='utf-8'))
    scenes = {}
    for s in sorted(set(SCENE.values())):
        fov, P, T, A, floor = scene(c, s)
        want = lower_for_feet(fov, P, T, A, True)
        ground = max(A[2], floor if floor is not None else A[2])
        d = max(0.0, min(want, P[2] - ground - 0.2))
        P1 = (P[0], P[1], P[2] - d); T1 = (T[0], T[1], T[2] - d)
        t = lower_for_feet(fov, P1, T1, A, False) if d < want else 0.0
        T2 = (T1[0], T1[1], T1[2] - t)
        f, u = basis(P1, T2)
        depth = sum((A[i] - P1[i]) * f[i] for i in range(3))
        per = 2 * depth * math.tan(VF * fov / 2) / u[2]   # vertical units for one screen height, at the character
        scenes[s] = dict(P=P, T=T, A=A, fov=fov, d=d, t=t, P1=P1, T2=T2, eye=P1[2] - ground, per=per)
    races = []
    for r in rows:
        sc = scenes[SCENE[r['nom']]]
        y = lambda h, k: screen(sc['fov'], sc['P1'], sc['T2'], (sc['A'][0], sc['A'][1], sc['A'][2] + h * k))
        want, k = height_on_screen(r['sommet']), 1.0
        for _ in range(40):
            k *= want / max(1e-6, y(r['sommet'], k) - y(r['pieds'], k))
        races.append(dict(r, scene=SCENE[r['nom']], scale=k, feet=y(r['pieds'], k), top=y(r['sommet'], k), margin=y(r['sommet'] * HAIR, k)))
    return scenes, races


def main():
    data = sys.argv[1] if len(sys.argv) > 1 else r'E:\World of Warcraft 335a\Data'
    scenes, races = build(data)
    bad = [r for r in races if r['margin'] > TOP_MAX + 1e-3 or r['feet'] < BAR]
    if bad: sys.exit('hors cadre : %s' % [(r['nom'], r['sexe']) for r in bad])
    out = ['// Generated by extension/framing/framing_table.py from heights.json and the client\'s scenes: do not edit.',
           '#pragma once', '', '#include <cstdint>', '', 'namespace foreverui::framing', '{',
           '    /// The feet\'s height on screen the table is made for (0 bottom, 1 top).',
           '    constexpr float kFeet = %.3ff;' % FEET, '',
           '    /// A scene, known by its camera\'s place (camera 0 of UI_<scene>.m2): the common descent of camera and',
           '    /// target, then the target\'s own; perScreen: vertical units of one screen height at the character.',
           '    /// All in the M2\'s units: the game hands them back scaled with the scene (0.41 on 23/12/2026).',
           '    struct Scene { const char* name; float camera[3]; float target[3]; float descent; float targetDescent; float perScreen; };',
           '    constexpr Scene kScenes[] = {']
    for s, v in sorted(scenes.items()):
        out.append('        { "%s", { %.6ff, %.6ff, %.6ff }, { %.6ff, %.6ff, %.6ff }, %.4ff, %.4ff, %.4ff },  // eye %.2f above the ground' % (
            s, *v['P'], *v['T'], v['d'], v['t'], v['per'], v['eye']))
    out += ['    };', '', '    /// A race (ChrRaces id): its scale on the creation screen, male then female.',
            '    struct Race { uint32_t id; float scale[2]; };', '    constexpr Race kRaces[] = {']
    by = {}
    for r in races: by.setdefault((r['race'], r['nom']), {})[r['sexe']] = r
    for (rid, nom), v in sorted(by.items()):
        out.append('        { %d, { %.4ff, %.4ff } },  // %s: on screen %.2f-%.2f / %.2f-%.2f' % (
            rid, v[0]['scale'], v[1]['scale'], nom, v[0]['feet'], v[0]['top'], v[1]['feet'], v[1]['top']))
    out += ['    };', '}', '']
    dst = os.path.join(HERE, '..', 'src', 'FramingTable.hpp')
    open(dst, 'w', encoding='utf-8', newline='\n').write('\n'.join(out))
    for s, v in sorted(scenes.items()):
        print('%-8s descente %.2f + cible %.2f, oeil %.2f' % (s, v['d'], v['t'], v['eye']))
    print('44 cas dans le cadre ->', os.path.normpath(dst))


if __name__ == '__main__':
    main()
