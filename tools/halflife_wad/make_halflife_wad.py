"""Makes H9XASH\\valve\\halflife.wad: the textures that maps borrow from Half-Life by name, painted for HAVOC 9.

    python make_halflife_wad.py OUT.wad [--sheet=SHEET.png] [--table=TABLE.md] [--only=name,name]

The first 36 entries (the tool textures, the flat colours and the drawn ones that TS's own maps use) are carried over byte for byte from the
wad the repo holds. The others are painted here: names.json lists them with the size and the maps that ask for them, the t_*.py say what each
is and how it is painted (reg.py: tx), texkit.py is the painting kit. It reads HAVOC 9's own wads and this PC's Windows fonts, nothing else.
About 3 minutes; needs numpy and Pillow. It never writes over the wad in use: check OUT.wad, then put it in its place.

  python make_halflife_wad.py --check=OTHER.wad     the first 36 are the repo's, every name asked for is there in its size, no name twice
  python make_halflife_wad.py --need                which names maps\\*.bsp ask halflife.wad for and do not get, looked up as the engine does
  python make_night_skies.py FOLDER                 the skies neb1 and aurora, which two of those maps name"""
import glob, hashlib, json, os, re, struct, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
ROOT = os.environ.setdefault("H9_ROOT", os.path.dirname(os.path.dirname(HERE)))
NOW = os.path.join(ROOT, "H9XASH", "valve", "halflife.wad")
FAMILIES = [("t_out", "Outside: ground, rock, plaster"), ("t_arch", "Walls, floors, trims, doors"), ("t_crate", "Crates and boxes"), ("t_lab", "Machines, screens, furniture"),
            ("t_veh", "The tank and the cars"), ("t_sign", "Signs, posters, maps"), ("t_xeno", "The alien world"), ("t_match", "Known from copies inside other maps we ship")]
SAME = {"stripes2": "H9XASH/ts/h9_meridian.wad"}  # adv_mars names both wads and gets it from this one: the very same, so that the map keeps its look
FIRST = 36
FIRST_SHA = "d1d4669ca3b8ab127e80c54d177673cea24579539433898205e5247ca7980c41"


def entries(path):
    b = open(path, "rb").read()
    magic, n, o = struct.unpack_from("<4sii", b)
    assert magic == b"WAD3", path
    for i in range(n):
        off, size, _, kind, _, _, name = struct.unpack_from("<iiibbh16s", b, o + 32 * i)
        yield name.split(b"\0")[0].decode("latin1"), kind, b[off:off + size]


def first36():
    e = list(entries(NOW))[:FIRST]
    assert hashlib.sha256(b"".join(n.encode() + d for n, _, d in e)).hexdigest() == FIRST_SHA, "the first 36 entries are not the ones HAVOC 9 shipped"
    return e


def write(path, e):
    body = head = b""
    for n, kind, d in e:
        head += struct.pack("<iiibbh16s", 12 + len(body), len(d), len(d), kind, 0, 0, n.encode("latin1"))
        body += d
    with open(path, "xb") as f:
        f.write(b"WAD3" + struct.pack("<ii", len(e), 12 + len(body)) + body + head)


def check(path):
    e = list(entries(path))
    names = [n.lower() for n, _, _ in e]
    need = json.load(open(os.path.join(HERE, "names.json")))
    assert e[:FIRST] == first36(), "the first 36 differ"
    assert len(set(names)) == len(names), "a name is there twice"
    for n, kind, d in e[FIRST:]:
        nm, w, h, o0, _, _, o3 = struct.unpack_from("<16sIIIIII", d)
        assert kind == 67 and nm.split(b"\0")[0].decode("latin1") == n and [w, h] == need[n.lower()][1:3] and len(d) == o3 + w * h // 64 + 2 + 768 + 2, n
    assert set(names[FIRST:]) == set(need), "not the names asked for"
    print(f"{path}: {len(e)} textures; the first {FIRST} as shipped, {len(need)} asked for and there")


def need():
    def names(p):
        return {n.lower() for n, _, _ in entries(p)}
    wads = {os.path.basename(p).lower(): names(p) for p in glob.glob(ROOT + "/H9XASH/valve/*.wad") + glob.glob(ROOT + "/H9XASH/ts/*.wad")}
    for p in sorted(glob.glob(ROOT + "/H9XASH/ts/maps/*.bsp")):
        b = open(p, "rb").read()
        l = struct.unpack_from("<30i", b, 4)
        m = re.search(r'"wad"\s+"([^"]*)"', b[l[0]:l[0] + l[1]].decode("latin1"))
        asked = [os.path.basename(x.replace("\\", "/")).lower() for x in (m[1] if m else "").split(";") if x.strip()]  # the engine looks only in the wads a map names
        miss = []
        for i in range(struct.unpack_from("<i", b, l[4])[0]):
            o = struct.unpack_from("<i", b, l[4] + 4 + 4 * i)[0]
            if o >= 0:
                n, w, h, o0 = struct.unpack_from("<16sIII", b, l[4] + o)
                n = n.split(b"\0")[0].decode("latin1")
                if not o0 and not any(n.lower() in wads.get(a, ()) for a in asked):
                    miss.append(f"{n} {w}x{h}")
        if miss:
            print(os.path.basename(p), "asks" if "halflife.wad" in asked else "(does not name halflife.wad)", len(miss), miss)


def main():
    opt = dict((a[2:].split("=", 1) + [""])[:2] for a in sys.argv[1:] if a.startswith("--"))
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    if "check" in opt:
        return check(opt["check"])
    if "need" in opt:
        return need()
    if len(args) != 1:
        sys.exit(__doc__)
    if os.path.exists(args[0]):
        sys.exit(args[0] + " is there already: name a new file")
    e = first36()
    import texkit
    texkit.VALVE36 = {n.lower() for n, _, _ in e}  # what is painted here is never a source for the rest
    import reg
    for m, _ in FAMILIES:
        __import__(m)
    assert set(reg.D) == set(reg.NEED), sorted(set(reg.D) ^ set(reg.NEED))
    only, t0, rows, made = [x.lower() for x in opt.get("only", "").split(",") if x], time.time(), [], []
    for k in reg.D:
        if only and k not in only:
            continue
        n = reg.D[k][0]
        t = reg.paint(k)
        rgb, a = t.done()
        levels, pal = texkit.mipset(rgb, a if a is not None else texkit.np.ones(rgb.shape[:2]), n[0] == "{")
        assert levels[0].shape == (reg.NEED[k][2], reg.NEED[k][1]), n
        tex = texkit.miptex(n, levels, pal)
        if k in SAME:
            tex = next(d for a, _, d in entries(os.path.join(ROOT, SAME[k])) if a.lower() == k)
            assert struct.unpack_from("<II", tex, 16) == (reg.NEED[k][1], reg.NEED[k][2])
        made.append((n, 67, tex))
        rows.append((k, n, pal[levels[0]], t.src))
    write(args[0], e + sorted(made, key=lambda x: x[0].lower()))
    print(f"{len(made)} painted in {time.time() - t0:.0f} s, {args[0]}")
    if "table" in opt:
        table(opt["table"], reg, rows)
    if "sheet" in opt:
        sheet(opt["sheet"], reg, rows)
    if not only:
        check(args[0])


def table(path, reg, rows):
    by = {k: (n, src) for k, n, _, src in rows}
    g = sum(bool(reg.D[k][4]) for k in by)
    out = ["# The textures of `halflife.wad` that maps ask for by name", "",
           f"{len(rows)} names, in the order of the picture `shots\\entmod_textures.png` (number = place there). Each has the same name and size as the map asks for and the same kind of material, main colour,",
           "pattern and use; none is a copy. **Guess** marks the names whose look I could not see anywhere and worked out from the name, the size and where the map uses it "
           f"({g} of them). \"Taken from\" is the texture of ours that its material comes from; \"drawn\" means painted from nothing.", ""]
    i = 0
    for m, title in FAMILIES:
        ks = [k for k in by if reg.OF[k] == m]
        if not ks:
            continue
        out += [f"## {title} ({len(ks)})", "", "| No. | Name | Size | What it is | Material and colour | Taken from | |", "| --- | --- | --- | --- | --- | --- | --- |"]
        for k in ks:
            i += 1
            _, w, h, _ = reg.NEED[k]
            src = ", ".join(f"`{s}`" for s in by[k][1]) or "drawn"
            out.append(f"| {i} | `{by[k][0]}` | {w}x{h} | {reg.D[k][1]} | {reg.D[k][2]} | {src} | {'guess' if reg.D[k][4] else ''} |")
        out.append("")
    open(path, "w", encoding="utf8", newline="\n").write("\n".join(out))


def sheet(path, reg, rows):
    from PIL import Image, ImageDraw, ImageFont
    f, big = ImageFont.truetype("arial.ttf", 12), ImageFont.truetype("arialbd.ttf", 22)
    W, y, pos, i = 2400, 8, [], 0
    for m, title in FAMILIES:
        rs = [r for r in rows if reg.OF[r[0]] == m]
        if not rs:
            continue
        pos.append((title + f"  ({len(rs)})", 8, y))
        x, y, high = 8, y + 34, 0
        for k, n, im, _ in rs:
            i += 1
            s = 2 if max(im.shape[:2]) <= 64 else 1
            w, h = im.shape[1] * s, im.shape[0] * s
            cell = max(w, int(f.getlength(f"{i} {n} ?")) + 4)
            if x + cell > W - 8:
                x, y, high = 8, y + high + 24, 0
            pos.append((im, x, y, s, f"{i} {n}" + (" ?" if reg.D[k][4] else ""), bool(reg.D[k][4])))
            x += cell + 8
            high = max(high, h)
        y += high + 34
    S = Image.new("RGB", (W, y), (24, 26, 32))
    d = ImageDraw.Draw(S)
    for p in pos:
        if len(p) == 3:
            d.text(p[1:], p[0], (255, 190, 90), big)
        else:
            im, x, y, s, label, guess = p
            S.paste(Image.fromarray(im).resize((im.shape[1] * s, im.shape[0] * s), 0), (x, y))
            d.text((x, y + im.shape[0] * s + 3), label, (255, 170, 120) if guess else (215, 220, 228), f)
    S.save(path)


if __name__ == "__main__":
    main()
