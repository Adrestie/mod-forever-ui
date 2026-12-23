"""Lecteur CASC local minimal (lecture seule) du jeu moderne (copie de E:/atelier/modeles-forever/outils/casc_local.py,
fil des modeles Midnight, 23/12/2026 ; build_decors.py l'utilise pour lire les decors de selection et de creation).

Lit .build.info -> config de build -> encoding -> root (MFST), puis les
fichiers par FileDataID depuis Data/data/*.idx + data.NNN. Aucun fichier du
jeu n'est ecrit ni deplace.
"""
import os, struct, zlib, hashlib, glob

WOW = r"C:\Program Files (x86)\World of Warcraft"
DATA = os.path.join(WOW, "Data")


def build_info(product="wowf"):
    lines = open(os.path.join(WOW, ".build.info"), encoding="utf-8").read().splitlines()
    head = [h.split("!")[0] for h in lines[0].split("|")]
    for l in lines[1:]:
        row = dict(zip(head, l.split("|")))
        if row.get("Product") == product:
            return row
    raise KeyError(product)


def read_config(h):
    p = os.path.join(DATA, "config", h[:2], h[2:4], h)
    cfg = {}
    for l in open(p, encoding="utf-8"):
        if "=" in l and not l.startswith("#"):
            k, v = l.split("=", 1)
            cfg[k.strip()] = v.split()
    return cfg


class Blte(Exception):
    pass


ZERO_ENCRYPTED = False  # True : un bloc chiffre devient des zeros (db2 dont une section est chiffree)


def blte_decode(b):
    if b[:4] != b"BLTE":
        raise Blte("pas de BLTE")
    hsize = struct.unpack(">I", b[4:8])[0]
    out = []
    if hsize == 0:
        chunks = [(len(b) - 8, None)]
        pos = 8
    else:
        n = struct.unpack(">I", b"\0" + b[9:12])[0]
        chunks = []
        q = 12
        for _ in range(n):
            cs, ds = struct.unpack(">II", b[q:q + 8])
            chunks.append((cs, ds))
            q += 24
        pos = hsize
    for cs, ds in chunks:
        c = b[pos:pos + cs]
        pos += cs
        m = c[:1]
        if m == b"N":
            out.append(c[1:])
        elif m == b"Z":
            out.append(zlib.decompress(c[1:]))
        elif m == b"E":
            if ZERO_ENCRYPTED and ds:
                out.append(b"\0" * ds)
            else:
                raise Blte("chiffre")
        else:
            raise Blte("mode %r" % m)
    return b"".join(out)


class Casc:
    def __init__(self, product="wowf"):
        self.bi = build_info(product)
        self.cfg = read_config(self.bi["Build Key"])
        self._load_idx()
        self._load_encoding()
        self._load_root()

    # ---- index locaux
    def _load_idx(self):
        best = {}
        for p in glob.glob(os.path.join(DATA, "data", "*.idx")):
            n = os.path.basename(p)
            b, v = int(n[:2], 16), int(n[2:10], 16)
            if b not in best or v > best[b][0]:
                best[b] = (v, p)
        self.idx = {}
        for v, p in best.values():
            d = open(p, "rb").read()
            hhs = struct.unpack("<I", d[:4])[0]
            hdr = d[8:8 + hhs]
            ver, bucket, _, sb, ob, kb, bits = struct.unpack("<HBBBBBB", hdr[:8])
            pos = (8 + hhs + 15) & ~15
            esz = struct.unpack("<I", d[pos:pos + 4])[0]
            pos += 8
            step = kb + ob + sb
            for i in range(pos, pos + esz, step):
                k = d[i:i + kb]
                off = int.from_bytes(d[i + kb:i + kb + ob], "big")
                size = int.from_bytes(d[i + kb + ob:i + step], "little")
                arc = off >> bits
                self.idx.setdefault(k, (arc, off & ((1 << bits) - 1), size))

    def read_ekey(self, ekey):
        e = self.idx.get(ekey[:9])
        if e is None:
            raise KeyError("ekey absente des index locaux")
        arc, off, size = e
        with open(os.path.join(DATA, "data", "data.%03d" % arc), "rb") as f:
            f.seek(off)
            raw = f.read(size)
        return blte_decode(raw[30:])

    # ---- encoding
    def _load_encoding(self):
        ek = bytes.fromhex(self.cfg["encoding"][1])
        d = self.read_ekey(ek)
        assert d[:2] == b"EN"
        ckh, ekh = d[3], d[4]
        cps, eps = struct.unpack(">HH", d[5:9])
        cpc, epc = struct.unpack(">II", d[9:17])
        espec = struct.unpack(">I", d[18:22])[0]
        pos = 22 + espec + cpc * 32
        self.enc = {}
        self.size = {}
        for p in range(cpc):
            page = d[pos:pos + cps * 1024]
            pos += cps * 1024
            q = 0
            while q + 6 + ckh <= len(page):
                kc = page[q]
                if kc == 0:
                    break
                ck = page[q + 6:q + 6 + ckh]
                e0 = page[q + 6 + ckh:q + 6 + ckh + ekh]
                self.enc[ck] = e0
                self.size[ck] = int.from_bytes(page[q + 1:q + 6], "big")
                q += 6 + ckh + kc * ekh

    def read_ckey(self, ckey):
        return self.read_ekey(self.enc[ckey])

    # ---- root
    def _load_root(self):
        d = self.read_ckey(bytes.fromhex(self.cfg["root"][0]))
        self.root = {}  # fdid -> [(locale, flags, ckey)]
        pos = 0
        ver = 0
        if d[:4] == b"TSFM":
            hs, ver = struct.unpack("<II", d[4:12])
            if hs > 1000:  # ancien MFST sans version
                hs, ver = 12, 0
            pos = hs
        while pos < len(d):
            n = struct.unpack("<I", d[pos:pos + 4])[0]
            if ver >= 2:
                loc, u1, u2 = struct.unpack("<III", d[pos + 4:pos + 16])
                u3 = d[pos + 16]
                flags = u1 | u2 | (u3 << 17)
                pos += 17
            else:
                flags, loc = struct.unpack("<II", d[pos + 4:pos + 12])
                pos += 12
            deltas = struct.unpack("<%di" % n, d[pos:pos + 4 * n])
            pos += 4 * n
            ck0 = pos
            pos += 16 * n
            if not (flags & 0x10000000):
                pos += 8 * n
            fid = -1
            for i, dl in enumerate(deltas):
                fid += dl + 1
                self.root.setdefault(fid, []).append((loc, flags, d[ck0 + 16 * i:ck0 + 16 * i + 16]))

    def entries(self, fdid, prefer_loc=0x2 | 0x10):  # enUS / frFR
        return sorted(self.root[fdid], key=lambda e: (0 if e[0] & prefer_loc else 1, 1 if e[1] & 0x8000000 else 0))

    def local_size(self, fdid):
        """Taille du fichier s'il est sur le disque, sinon None."""
        if fdid not in self.root:
            return None
        for loc, fl, ck in self.entries(fdid):
            e = self.enc.get(ck)
            if e is not None and e[:9] in self.idx:
                return self.size.get(ck, 0)
        return None

    def read_fdid(self, fdid, prefer_loc=0x2 | 0x10):  # enUS / frFR
        ents = self.entries(fdid, prefer_loc)
        last = None
        for loc, fl, ck in ents:
            try:
                return self.read_ckey(ck)
            except (KeyError, Blte) as ex:
                last = ex
        raise last


def wowexport_listfile(kind):
    """Liste de wow.export deja sur la machine : {fdid: chemin}."""
    p = os.path.join(os.environ["LOCALAPPDATA"], "wow.export", "User Data", "Default", "casc", "listfile",
                     "listfile-pf-%s.dat" % kind)
    d = open(p, "rb").read()
    n = struct.unpack(">I", d[:4])[0]
    out, pos = {}, 4
    for _ in range(n):
        fid = struct.unpack(">I", d[pos:pos + 4])[0]
        end = d.index(b"\0", pos + 4)
        out[fid] = d[pos + 4:end].decode("utf-8", "replace")
        pos = end + 1
    return out
