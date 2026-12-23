"""Builds patch-ForeverUI-decors.MPQ: the character screens' decors of the modern game, RAW.

    python build_decors.py [out folder]        (default: decors/out, kept out of git)

Decision of 23/12/2026 (Maitre's question « pourquoi une conversion ? les modules de WXL ne suffisent
pas ? »): no conversion. wxl-modern-m2 reads the MD21 files itself (cameras, particles, ribbons, lights)
and loads the skins by name; wxl-db2's TextureFilePath.db2 gives each TXID number its path. So:
  * every creation and selection decor of every race (ChrRaces CreateScreenFileDataID and
    SelectScreenFileDataID of the local modern game, read with casc_local.py) is copied as it is under
    our own name, <folder>\\<name>\\<name>.m2, with its skins as <name>00.skin, <name>01.skin...;
  * each texture its TXID cites is copied as it is under <textures>\\<file>.blp (our own folder; a
    file name used by two numbers gets _<number>);
  * the archive never holds a TextureFilePath.db2 or ModelFilePath.db2: the Midnight models thread adds
    our numbers to its own table, from the list written here:
    E:\\WoW-mods\\_work\\decors\\textures_decors.txt (number;path, one line each).
decors.json says the folders; decors/models.json (written here, in git) maps each decor to its file
for the Lua and the bench. The game files stay out of git.
"""
import io, json, os, struct, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..', 'tools'))
import casc_local as C  # noqa: E402
from foreverui import mpq  # noqa: E402

LIST = r'E:\WoW-mods\_work\decors'


def u32(b, o): return struct.unpack_from('<I', b, o)[0]


def chunks(d):
    out, pos = {}, 0
    while pos + 8 <= len(d):
        out[d[pos:pos + 4].decode('latin-1')] = d[pos + 8:pos + 8 + u32(d, pos + 4)]
        pos += 8 + u32(d, pos + 4)
    return out


# ChrRaces column values by race id (dbd read through the Midnight thread's db2nom, local copy of the layout)
def races(store):
    sys.path.insert(0, r'E:\atelier\modeles-forever\outils')
    from db2nom import table
    return table('ChrRaces', store)[0]


# a new MPQ v1 with only an empty (listfile); foreverui.mpq.patch_archive adds the files, zlib each
def write_archive(path, files):
    slots = 1024
    while slots < 4 * (len(files) + 2): slots *= 2
    table = [[0xFFFFFFFF, 0xFFFFFFFF, 0xFFFF, 0xFFFF, 0xFFFFFFFF] for _ in range(slots)]
    name = '(listfile)'
    table[mpq.hash_string(name, 0) & (slots - 1)] = [mpq.hash_string(name, 1), mpq.hash_string(name, 2), 0, 0, 0]
    raw = b''.join(struct.pack('<IIHHI', *r) for r in table)
    hashes = mpq.encrypt(raw, mpq.hash_string('(hash table)', 3))
    blocks = mpq.encrypt(struct.pack('<IIII', 32, 0, 0, 0x80000000 | 0x01000000), mpq.hash_string('(block table)', 3))
    head = struct.pack('<4sIIHHIIII', b'MPQ\x1a', 32, 32 + len(hashes) + len(blocks), 0, 3, 32, 32 + len(hashes), slots, 1)
    with open(path, 'wb') as f:
        f.write(head + hashes + blocks)
    mpq.patch_archive(path, files)


def main():
    cfg = json.load(io.open(os.path.join(HERE, 'decors.json'), encoding='utf-8'))
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, 'out')
    os.makedirs(out, exist_ok=True)
    store = C.Casc('wow')
    model_names = C.wowexport_listfile('models')
    tex_names = C.wowexport_listfile('textures')
    # each decor file and the races using it
    uses = {}
    for rid, r in sorted(races(store).items()):
        for column, screen in (('CreateScreenFileDataID', 'creation'), ('SelectScreenFileDataID', 'select')):
            if r.get(column):
                uses.setdefault(r[column], []).append({'race': rid, 'screen': screen})
    files, models, numbers, problems = {}, {}, {}, []
    for fdid, who in sorted(uses.items()):
        src = model_names.get(fdid, 'model_%d.m2' % fdid).replace('/', '\\')
        stem = 'ForeverUI_' + src.rsplit('\\', 1)[-1][:-3]
        base = '%s\\%s\\%s' % (cfg['folder'], stem, stem)
        raw = store.read_fdid(fdid)
        ch = chunks(raw)
        if 'MD21' not in ch:
            problems.append('%d %s : pas de MD21' % (fdid, src)); continue
        for bad in ('AFID', 'BFID', 'SKID'):
            if bad in ch: problems.append('%d %s : morceau %s' % (fdid, src, bad))
        files[base + '.m2'] = raw
        views = u32(ch['MD21'], 0x44)
        sfid = struct.unpack('<%dI' % (len(ch['SFID']) // 4), ch['SFID'])
        for v in range(views):
            files['%s%02d.skin' % (base, v)] = store.read_fdid(sfid[v])
        txid = [t for t in struct.unpack('<%dI' % (len(ch.get('TXID', b'')) // 4), ch.get('TXID', b'')) if t]
        for t in txid:
            numbers.setdefault(t, tex_names.get(t, 'texture_%d.blp' % t).replace('/', '\\'))
        models[stem] = {'source': fdid, 'source_name': src, 'file': base + '.m2', 'skins': views,
                        'textures': txid, 'chunks': sorted(ch), 'used_by': who}
    # our path of each texture: its file name in our folder; a name two numbers share gets _<number>
    by_name = {}
    for t, p in numbers.items():
        by_name.setdefault(p.rsplit('\\', 1)[-1].lower(), []).append(t)
    paths = {}
    for t, p in sorted(numbers.items()):
        n = p.rsplit('\\', 1)[-1].lower()
        paths[t] = cfg['textures'] + '\\' + (n if len(by_name[n]) == 1 else n[:-4] + '_%d.blp' % t)
        data = store.read_fdid(t)
        if data[:4] != b'BLP2':
            problems.append('texture %d %s : pas un BLP2' % (t, p))
        files[paths[t]] = data
    if any(n.lower().endswith(('texturefilepath.db2', 'modelfilepath.db2')) for n in files):
        sys.exit('une table de chemins dans l\'archive : refuse')
    arc = os.path.join(out, cfg['archive'])
    if os.path.exists(arc): os.remove(arc)
    write_archive(arc, files)
    # checks: every path is in the archive, every number of every model is covered
    a = mpq.Archive(arc)
    missing = [p for p in paths.values() if not a.has(p)] + [m['file'] for m in models.values() if not a.has(m['file'])]
    bad = [n for n, d in files.items() if a.read(n) != d]
    a.close()
    uncovered = [(s, t) for s, m in models.items() for t in m['textures'] if t not in paths]
    os.makedirs(LIST, exist_ok=True)
    io.open(os.path.join(LIST, 'textures_decors.txt'), 'w', encoding='utf-8', newline='\n').write(
        ''.join('%d;%s\n' % (t, paths[t]) for t in sorted(paths)))
    json.dump(models, io.open(os.path.join(HERE, 'models.json'), 'w', encoding='utf-8', newline='\n'), indent=1)
    print('%d decors, %d textures, %d fichiers, %d octets -> %s' % (len(models), len(paths), len(files), os.path.getsize(arc), arc))
    print('controle : %d chemin(s) absent(s) de l\'archive, %d numero(s) non couvert(s), %d relecture(s) fausse(s)' % (
        len(missing), len(uncovered), len(bad)))
    for p in problems: print('  ' + p)


if __name__ == '__main__':
    main()
