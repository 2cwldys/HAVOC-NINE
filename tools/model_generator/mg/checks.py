"""The checks every make runs: one for each fault the owner has pointed at, each with a pass/fail limit. Written to
NAME_report.json ("checks") and the log; the command line and the MCP server print the failed ones plainly. The self-repair
judges its tries by scores of the same measures.

The limits were set on the test set: every hand-made TS playermodel measured the same way passes (D:/temp/mg_eval/truecal.py
during development: their deformation parts, their bones), and the results the owner rejected fail (the dune models of
6 December: fused arms, the coat split into trouser legs, over the triangle budget).

  webs            triangles joining an arm or a hand to the torso, coat or a leg below the armpit (body.webs)       0
  triangles       the mesh's triangles against the budget                                                         budget
  open edges      holes in the surface                                                                             0
  feet            open edges (holes) in the lowest 8% of the height                                               FEET
  flipped         the share of triangles turned inside out somewhere in the key animations                         FLIPS
  creases         the mean change of the angle between neighbouring triangles (deform.py's crease)               CREASE
  bloat           how much the body's bands swell or shrink in the key animations (deform.py's bloat)              BLOAT
  coat on calves  of a long garment's points, the share following a knee, calf or foot bone                         0
  hem flare       a long garment's width at its hem against the picture's, the worst view                         FLARE
  face profile    the head's side outline against the side view's: how far the nose tip falls short (voxels)       NOSE
  texture         the share of texels no view saw squarely enough (filled from around)                           FILLED
  face texture    the head drawn against the pictures: the share of its pixels far off their colour (a doubled    HEAD_BAD
                  eye, a face smeared over the head's sides)
  slits           where one sees through the model and the picture shows the figure, worst view             SEE_THROUGH
  texture used    texels two places of the body have in common: one is painted over the other              SHARED
  twice
  worn pieces     of the detail (belt, pouch, strap, badge) in a picture's worst patch, the share the       DETAIL_LOST
  lost            model does not show
  paint of        the arms' paint that is the body's, or the other way round, by colour and by the          FOREIGN
  another part    picture's pixels it came from
ASCII only.
"""
from __future__ import annotations

import numpy as np

WEBS = 15              # arm-to-body triangles: 11 of 14 hand-made TS models have at most 14 (HF_Officer 76, DGF_ncps_helmet 50
                       # and PMC1 34 join a sleeve to the body by design); the rejected dune models had 128 to 203
FEET = 0               # open edges (holes) at the feet: where the backdrop shows through a boot
FLIPS = 0.04           # share of triangles flipped
CREASE = 0.30
BLOAT = 0.20           # the hand-made models: at most 0.105
FLARE = 1.12           # hem width / the picture's
NOSE = 2.0             # voxels short
FILLED = 0.35            # three pictures see less squarely than five: 31% on fem_nh_dust (front, side, back)
GAP_FILLED = 0.15      # of the backdrop a picture shows between the figure's parts, the share the model covers (worst view)
GAP_LEAST = 0.004      # a view whose gaps are smaller than this share of its figure is not asked
BACK_PAINT = 0.003     # of the texture, the share that has the backdrop on it (backdrop_texels)
SEEN_TOL = 4.0         # a drawn pixel has the backdrop's colour when it is this near to it (levels; twice its spread when more) ...
SEEN_SPOT = 6          # ... in a spot of at least this many pixels
BACKGROUND = 0.01      # of a view's figure, the share the model covers where the picture shows the backdrop (past 2 pixels)
HAND_FUSED = 0.10      # of a hand's points, the share in one piece of the surface with the legs or the body (below the elbow)
SLIT_WIDE = 0.03       # see_through: a slit is at most this wide (of the figure's height); wider is a gap (gaps filled judges those)
DETAIL_ASIDE = 0.02    # detail_lost: how far aside a whole piece may stand (of the figure's height)
DETAIL_PATCH = 0.06    # detail_lost: the patch it is judged by (of the figure's height)
DETAIL_LEAST = 5.0     # detail_lost: detail stands at least this far off its surroundings (levels)
DETAIL_GOT = 0.35      # detail_lost: shown when the model goes this much of the way from the surroundings to the detail
SEE_THROUGH = 0.0015   # of a view's figure, the share that is a slit in the model (open arm seams had 0.0026 to 0.0097)
DETAIL_LOST = 0.5      # of the detail in the worst patch, the share the model does not show (a belt fading into the jacket: 0.75)
FOREIGN = 0.05         # of the arms' or the body's paint, the share that is the other's (a belt's colour on the hands: 0.18)
SHARED = 0.0005        # of the texture, the share two places of the body have in common (one is painted over the other)
HEAD_BAD = 0.06        # the head's pixels more than 90 off the pictures' colour (a doubled eye, a smeared face)


def _feet_edges(made):
    f, p = made.faces, made.pos
    key = np.round(p / 1e-4).astype(np.int64)
    _, wid = np.unique(key, axis=0, return_inverse=True)
    wid = wid.reshape(-1)
    wf = wid[f]
    e = np.sort(np.concatenate([wf[:, [0, 1]], wf[:, [1, 2]], wf[:, [2, 0]]]), axis=1)
    u, cnt = np.unique(e, axis=0, return_counts=True)
    zw = np.zeros(wid.max() + 1)
    zw[wid] = p[:, 2]
    low = (zw[u[:, 0]] < 0.08 * made.height) & (zw[u[:, 1]] < 0.08 * made.height)
    return int(((cnt == 1) & low).sum())


def _coat_on_calves(st):
    from mg import parts as PT
    from mg import rig as RG
    b = st.bound
    sk = b.skel
    dense, _ = RG._samples(b.pos[st.made.faces], np.zeros((len(st.made.faces), 3), dtype=np.int64), 4)
    _, hips, hem, _ = RG.coat_frame(sk, b.pos, dense)
    if hem is None:
        return None, None
    z = b.pos[:, 2]
    if getattr(st, "vparts", None) is not None:
        skirt = np.asarray(st.vparts) == PT.INDEX["skirt"]
        if not skirt.any():
            return None, None                 # the part outlines found no long garment: wide trousers that touch are none
    else:
        skirt = (z <= hips) & (z >= hem)
    if not skirt.any():
        return 0.0, hem
    roles = np.array([sk.role[x] for x in b.bone[skirt]])
    return float(np.isin(roles, ["calf", "foot", "toe"]).mean()), hem


def _flare(made, views, hem_frac):
    """The worst view's ratio of the mesh's width to the picture's in the band just above a long garment's hem."""
    from mg import paths
    paths.bmpgen()
    from core import fit as F
    worst = 0.0
    for v, ft in zip(views, made.fits):
        h, w = v.alpha.shape
        sil = F.silhouette(made.pos[made.faces], ft, w, h, with_warp=False)
        fig = v.alpha > 0.5
        H = v.bottom - v.top
        r1 = int(v.top + (1.0 - hem_frac) * H)
        r0 = max(int(v.top), r1 - max(2, int(0.03 * H)))
        ws, wp = [], []
        for r in range(r0, r1):
            a, b = np.nonzero(sil[r])[0], np.nonzero(fig[r])[0]
            if len(a) and len(b):
                ws.append(a.max() - a.min() + 1)
                wp.append(b.max() - b.min() + 1)
        if ws:
            worst = max(worst, float(np.median(ws)) / max(float(np.median(wp)), 1.0))
    return worst


def _nose(made, views, voxels):
    from mg import paths
    paths.bmpgen()
    from core import fit as F
    worst = None
    for i, v in enumerate(views):
        if round(v.angle) % 360 not in (90, 270):
            continue
        h, w = v.alpha.shape
        sil = F.silhouette(made.pos[made.faces], made.fits[i], w, h, with_warp=False)
        fig = v.alpha > 0.5
        k = v.height_px / float(voxels)
        short = []
        for r in range(int(v.top), int(v.top + 0.13 * (v.bottom - v.top))):
            a, b = np.nonzero(fig[r])[0], np.nonzero(sil[r])[0]
            if len(a) and len(b):
                short.append((a.max() - b.max()) if v.angle > 180 else (b.min() - a.min()))
        if short:
            x = max(short) / k
            worst = x if worst is None else max(worst, x)
    return worst


def gap_pixels(v):
    """The backdrop the picture shows between parts of the figure (an arm and the body, the two legs): the pixels off the figure
    that have the figure on both sides in their row, more than a pixel from it."""
    from mg import parts as PT
    fig = v.alpha > 0.5
    left = np.maximum.accumulate(fig, axis=1)
    right = np.maximum.accumulate(fig[:, ::-1], axis=1)[:, ::-1]
    return left & right & ~PT._dil(fig, 1)


def gaps_filled(made, views):
    """The worst view's share of its gaps (gap_pixels) that the model covers: 0 when every gap the pictures show is open.
    None when no view shows a gap worth the name."""
    from mg import paths
    paths.bmpgen()
    from core import fit as F
    worst = None
    for v, ft in zip(views, made.fits):
        g = gap_pixels(v)
        if g.sum() < GAP_LEAST * float((v.alpha > 0.5).sum()):
            continue
        h, w = v.alpha.shape
        sil = F.silhouette(made.pos[made.faces], ft, w, h, with_warp=False)
        x = float((sil & g).sum()) / float(g.sum())
        worst = x if worst is None else max(worst, x)
    return worst


def backdrop_texels(made, views):
    """Where the finished texture has the backdrop on it: (bool per texel, the share of the texture, per view the pixels of the
    cut-out to take out), or None when no view's backdrop was measured. Two ways, either is enough:
      painted   the paint is done once more as it was, with each picture replaced by a map of the pixels that have the
                backdrop's own colour (View.like, measured before the cut-out decides) in spots large enough to be a gap;
      seen      the finished model is drawn at each view's place: a pixel of it that has the backdrop's colour where the picture's
                figure has none of that colour within 3 pixels."""
    from mg import mesh as M
    from mg import paths
    paths.bmpgen()
    from core import cutout as CO
    from core import fit as F
    from core import generate as G
    from core import imgops as I
    from core import look as LK
    from core import project as PR
    if not any(v.back is not None for v in views):
        return None
    ntex = made.texture.shape[0] * made.texture.shape[1]
    pics, maps, cuts = [], [], []
    for v, p in zip(views, made.pictures):
        m = np.zeros(v.alpha.shape, dtype=bool)
        if v.like is not None:
            m, _ = CO._pieces(v.like, max(8.0, CO.PIECE * v.height_px ** 2))
        img = np.repeat((255 * m.astype(np.uint8))[..., None], 3, axis=2)
        pics.append(G.Picture(p.name, img, p.matte, p.fit))
        maps.append(img)
        cuts.append(m & (p.matte > 0.0))
    tex, _, _ = M.paint(made.subject, pics, made.power, made.fill, False, maps, lambda m: None,
                        own=None if made.own is None else (made.own[0][made.faces],) + tuple(made.own[1:]), blank=made.blank,
                        bends=made.bends)
    bad = tex.reshape(-1, 3)[:, 0] > 64
    P = made.subject.pos.reshape(-1, 3).astype(np.float64)
    for v, p in zip(views, made.pictures):
        if v.back is None:
            continue
        h, w = v.alpha.shape
        X, Y = p.fit.forward(P)
        _, _, dep = F.to_view(P, p.fit.angle)
        tri, bary, _ = F.zbuffer(X.reshape(-1, 3), Y.reshape(-1, 3), (dep - dep.min() + 1.0).reshape(-1, 3), w, h)
        on = tri >= 0
        if not on.any():
            continue
        uv = np.einsum("pk,pkc->pc", bary[on].astype(np.float64), made.subject.uv[tri[on]].astype(np.float64))
        col, flat = LK._texel_colour([made.texture], made.subject.tex[tri[on]], uv)
        tol = max(SEEN_TOL, 2.0 * float((v.matte or {}).get("spread", 2.0)))
        img = np.full((h, w), np.inf)
        img[on] = np.abs(col - v.back[on]).mean(axis=1)
        own = (v.alpha > 0.5) & (np.abs(v.rgb.astype(np.float64) - v.back).mean(axis=2) <= 2.0 * tol)
        m, _ = CO._pieces((img <= tol) & ~I.dilate(own, 3), SEEN_SPOT)
        bad[flat[m[on]]] = True
    on = np.zeros(ntex, dtype=bool)
    on[np.unique(PR.fragments(made.subject, 0).texel)] = True
    bad &= on
    return bad, float(bad.sum()) / max(1, int(on.sum())), cuts


def backdrop_painted(made, views):
    """The share of the finished texture that has the backdrop on it (backdrop_texels); None when no backdrop was measured."""
    r = backdrop_texels(made, views)
    return None if r is None else r[1]


def matte_left(views):
    """(the worst view's share of its figure that still has the backdrop's colour, the views never checked)."""
    got = [v.matte["left_share"] for v in views if v.matte and v.matte.get("how") == "measured"]
    return (max(got) if got else None), [v.label for v in views if not (v.matte and v.matte.get("how") == "measured")]


def matte_lines(views) -> list:
    """One line a view: its passes, what each removed, what is left."""
    from mg import paths
    paths.bmpgen()
    from core import cutout as CO
    return ["matte: %s: %s" % (v.label, CO.describe(v.matte)) for v in views]


def backdrop_line(r) -> str:
    """The backdrop's one plain line for a make's result: the passes, what they removed, what is left in the cut-outs and on the
    finished model. The command line, the MCP server and the window show it."""
    kinds, passes, back, left, spots = {}, 0, 0, 0, 0
    once, stopped, clear = [], [], []
    for v in r["views"]:
        m = v.matte or {}
        if m.get("how") == "own":
            clear.append(v.label)
            continue
        if m.get("how") != "measured":
            once.append("%s (%s)" % (v.label, m.get("why", "not measured")))
            continue
        passes += len(m["passes"])
        for p in m["passes"]:
            if p["kept"]:
                back += p["put_back"]
                for k, n in p["removed"].items():
                    kinds[k] = kinds.get(k, 0) + n
        if m.get("stopped_at_limit"):
            stopped.append(v.label)
        if not m["clean"]:
            left += m["left_pixels"]
            spots += m["left_spots"]
    chk = {c["name"]: c for c in (r.get("checks") or [])}
    bad = []
    if left:
        bad.append("%d pixels of its colour in %d spots of the cut-outs" % (left, spots))
    if stopped:
        bad.append("the last pass allowed was still finding some (%s)" % ", ".join(stopped))
    for name, what in (("backdrop on the texture", "on %.2f%% of the finished texture"), ("gaps filled", "%.0f%% of a gap the pictures show is filled")):
        if name in chk and not chk[name]["pass"]:
            bad.append(what % (100.0 * chk[name]["value"]))
    fixed = sum(1 for n, k, _ in ((r.get("repair") or {}).get("tried") or []) if k and n.startswith("backdrop taken off"))
    s = "backdrop: %d passes over %d views removed %d pixels%s" % (passes, len(r["views"]) - len(clear), sum(kinds.values()),
                                                                  (" (%s)" % ", ".join("%s %d" % kv for kv in kinds.items())) if kinds else "")
    if clear:
        own = "cut out by the pictures' own transparency: %s" % ", ".join(clear)
        s = "backdrop: " + own if len(clear) == len(r["views"]) else s + "; " + own
    if back:
        s += ", put back %d of the character" % back
    if fixed:
        s += "; then taken off the finished texture in %d round%s" % (fixed, "" if fixed == 1 else "s")
    s += "; LEFT: " + "; ".join(bad) if bad else ("; none found where it was checked" if once else "; none left")
    if once:
        s += "; NOT CHECKED: " + ", ".join(once)
    return s


def _background(made, views):
    """The worst view's share: the model's outline covering the picture's backdrop (where its cut-out has none), more than 2
    pixels in from the figure's own outline (gaps between the arms and the body, between the legs)."""
    from mg import paths
    paths.bmpgen()
    from core import fit as F
    from mg import parts as PT
    worst = 0.0
    for v, ft in zip(views, made.fits):
        h, w = v.alpha.shape
        sil = F.silhouette(made.pos[made.faces], ft, w, h, with_warp=False)
        fig = v.alpha > 0.5
        bg = ~PT._dil(fig, 2)
        worst = max(worst, float((sil & bg).sum()) / max(1, int(fig.sum())))
    return worst


def _hands_fused(st):
    """The worse hand's share of its points (the points the part outlines call that hand) that lie in one piece of the surface
    with the legs or the body below the elbow: a hand grown into the thigh or the hip. 0 when the hand is its own piece."""
    from mg import parts as PT
    from mg import rig as RG
    b = st.bound
    sk = b.skel
    vp = getattr(st, "vparts", None)
    if vp is None:
        return 0.0
    faces = st.made.faces
    wid, first, e = RG.welded(b.pos, faces)
    U = b.pos[first]
    part = np.asarray(vp)[first]
    worst = 0.0
    for side in ("L", "R"):
        fa = sk.bone("forearm", side)
        if fa is None:
            continue
        elbow = sk.org[fa][2]
        below = U[:, 2] < elbow
        hand = below & (part == PT.INDEX["hand %s" % side])
        if hand.sum() < 5:
            worst = 1.0                     # no hand of its own found: it went into the body, whatever its colour
            continue
        ok = below[e[:, 0]] & below[e[:, 1]]
        ee = e[ok]
        lab = np.where(below, np.arange(len(U)), -1)
        while True:
            m = lab.copy()
            np.minimum.at(m, ee[:, 0], lab[ee[:, 1]])
            if (m == lab).all():
                break
            lab = m
        body = below & np.isin(part, [PT.INDEX[x] for x in ("torso", "skirt", "leg L", "leg R", "foot L", "foot R")])
        body_pieces = np.unique(lab[body])
        counts = np.bincount(lab[body], minlength=len(U)) if body.any() else np.zeros(len(U))
        fused_pieces = body_pieces[counts[body_pieces] >= 20]
        worst = max(worst, float(np.isin(lab[hand], fused_pieces).mean()))
    return worst


def _class_drawn(made, ft, w, h, tri_limb):
    """(what the model covers of a view's crop, the limb class (0 the body, 1 and 2 the arms) drawn at each pixel, -1 for none)."""
    from mg import paths
    paths.bmpgen()
    from core import fit as F
    P = made.pos[made.faces].reshape(-1, 3)
    X, Y = ft.forward(P, with_warp=False)
    _, _, d = F.to_view(P, ft.angle)
    tri, _, _ = F.zbuffer(X.reshape(-1, 3), Y.reshape(-1, 3), (d - d.min() + 1.0).reshape(-1, 3), w, h)
    return tri >= 0, np.where(tri >= 0, tri_limb[np.maximum(tri, 0)], -1)


def _tri_limb(made, vparts):
    from mg import mesh as M
    t = M._limb_table()[np.asarray(vparts, dtype=np.int64)[made.faces]]
    return np.where((t == 1).sum(axis=1) >= 2, 1, np.where((t == 2).sum(axis=1) >= 2, 2, 0))


def _within(m, n, ax):
    """Whether m is set somewhere in the n places up to each place, along the axis."""
    c = np.cumsum(m.astype(np.int64), axis=ax)
    s = np.zeros_like(c)
    if ax == 1:
        s[:, n:] = c[:, :-n]
    else:
        s[n:] = c[:-n]
    return (c - s) > 0


def see_through(made, views):
    """Slits: the places where one sees through the model (it is on both sides, across or up and down, within SLIT_WIDE of the
    figure's height) while the picture shows the figure there, more than 2 pixels from any backdrop. Returns (the worst view's
    share of its figure, (that view, its mask at twice the size)). Asks nothing of the colours."""
    from mg import paths
    from mg import parts as PT
    paths.bmpgen()
    from core import fit as F
    worst, mask = -1.0, None
    for v, ft in zip(views, made.fits):
        h, w = v.alpha.shape
        # drawn twice as large: a slit half a pixel wide is seen in the game too
        f2 = F.Fit(ft.angle, 2.0 * ft.s, ft.theta, 2.0 * ft.tx, 2.0 * ft.ty)
        sil = np.asarray(F.silhouette(made.pos[made.faces], f2, 2 * w, 2 * h, with_warp=False)) > 0.5
        n = max(2, int(round(2 * SLIT_WIDE * v.height_px)))
        between = ((_within(sil, n, 1) & _within(sil[:, ::-1], n, 1)[:, ::-1]) | (_within(sil, n, 0) & _within(sil[::-1], n, 0)[::-1]))
        inside = ~PT._dil(~(v.alpha > 0.5), 2)
        bad = ~sil & between & np.repeat(np.repeat(inside, 2, 0), 2, 1)
        share = 0.25 * float(bad.sum()) / float(max(1, int((v.alpha > 0.5).sum())))
        if share > worst:
            worst, mask = share, (v.label, bad)
    return max(worst, 0.0), mask


def detail_lost(made, views, vparts=None):
    """Worn pieces (belt, pouch, strap, badge) missing from the model: the finished model drawn at each picture's side, against that
    picture. Of the picture's pixels that stand out from their surroundings, those the model does not show are lost: it goes less
    than DETAIL_GOT of the way from the surroundings' colour to the detail's, at the one shift up to DETAIL_ASIDE that suits its patch. How far detail stands
    out is counted against that picture's own contrast, so a black figure's straps count as well. The head has its own check. Judged
    by the worst patch (DETAIL_PATCH of the height across) that has enough detail: a strap broken in one place is a small share of
    the figure. Returns (the worst patch's share, (that view, the detail, what is lost of it, the patch's middle (row, column)),
    the share over each whole view); (None, None, {}) when no view shows detail."""
    from mg import mesh as M
    from mg import parts as PT
    from mg import paths
    paths.bmpgen()
    from core import fit as F
    from core import imgops as I
    from core import testmodel as TM
    worst, mask, each = None, None, {}
    for i, (v, ft) in enumerate(zip(views, made.fits)):
        h, w = v.alpha.shape
        H = float(v.height_px)
        sil = np.asarray(F.silhouette(made.pos[made.faces], ft, w, h, with_warp=False)) > 0.5
        fig = v.alpha > 0.9
        core = fig & ~PT._dil(~fig, 2) & ~PT._dil(~sil & ~fig, 2)
        core &= (np.arange(h) > v.bottom - (M.HEAD - 0.01) * H)[:, None]
        src = (made.evened[i] if made.evened else v.rgb).astype(np.float64)
        drawn = TM.render_unlit(made.subject, [made.texture], ft.angle, ft.s, ft.theta, ft.tx, ft.ty, w, h, bg=(0, 0, 0),
                                noise=0.0)[0].astype(np.float64)
        wf = np.maximum(I.blur(fig.astype(np.float64), 0.02 * H), 1e-3)
        around = np.stack([I.blur(src[..., q] * fig, 0.02 * H) / wf for q in range(3)], axis=-1)
        src = np.stack([I.blur(src[..., q], 0.7) for q in range(3)], axis=-1)
        drawn = np.stack([I.blur(drawn[..., q], 0.7) for q in range(3)], axis=-1)
        out = np.abs(src - around).mean(axis=2)
        det = core & (out > max(DETAIL_LEAST, 2.0 * float(np.median(out[core])) if core.any() else DETAIL_LEAST))
        if det.sum() < 60:
            continue
        way = src - around
        n2 = np.maximum((way ** 2).sum(axis=2), 1e-6)
        sig = 0.4 * DETAIL_PATCH * H
        b = I.blur(det.astype(np.float64), sig)
        # a piece may stand a little aside, whole: each patch is judged at the one shift that suits it best
        far = int(round(DETAIL_ASIDE * H))
        share, lost = np.full((h, w), np.inf), np.zeros((h, w), dtype=bool)
        for dy in range(-far, far + 1, 2):
            for dx in range(-far, far + 1, 2):
                got = ((np.roll(drawn, (dy, dx), (0, 1)) - around) * way).sum(axis=2) / n2
                miss = det & ((got < DETAIL_GOT) | ~np.roll(sil, (dy, dx), (0, 1)))
                a = np.where(b >= 0.12, I.blur(miss.astype(np.float64), sig) / np.maximum(b, 1e-6), 0.0)
                less = a < share
                share, lost = np.where(less, a, share), np.where(less, miss, lost)
        each[v.label] = float(lost.sum()) / float(det.sum())
        at = np.unravel_index(int(np.argmax(share)), share.shape)
        if worst is None or share[at] > worst:
            worst, mask = float(share[at]), (v.label, det, lost, (int(at[0]), int(at[1])))
    return worst, mask, each


def foreign_paint(made, views, vparts, labels):
    """The paint of one part on another, where the arms hang beside the body. Two measures, the worse of the arms' and the body's:
      by colour   the share of the part's texels whose colour is the neighbouring part's and not its own (parts.limb_colours)
      by source   the share of the part's paint that came from picture pixels the part outlines call another part's, or that lie on
                  the border between two parts; it needs no colours, so it judges a figure all in black
    Returns (by colour, by source, {"arms": (c, s), "body": (c, s)})."""
    from mg import mesh as M
    from mg import parts as PT
    from mg import paths
    paths.bmpgen()
    from core import generate as G
    from core import project as PR
    sub = made.subject
    fr = PR.fragments(sub, 0)
    tri_parts = np.asarray(vparts)[made.faces]
    mine = M.limb_of(fr, tri_parts)
    if not (mine > 0).any():
        return 0.0, 0.0, {}
    z = fr.P[:, 2]
    top = np.percentile(z[mine > 0], 75)
    zone = (z >= z[mine > 0].min()) & (z <= top)
    rgbs = made.evened if made.evened else [v.rgb for v in views]
    cols = PT.limb_colours(views, labels, rgbs)
    tex = made.texture.reshape(-1, 3)[fr.texel].astype(np.float64)
    part = np.asarray(tri_parts)[fr.tid][:, 0]
    alien = np.zeros(len(tex), dtype=bool)
    for k, side in ((1, "L"), (2, "R")):
        m = zone & (mine == k)
        if side in cols and m.any():
            alien[m] = PT.foreign(tex[m], part[m] == PT.INDEX["hand %s" % side], cols[side], True)
        m = zone & (mine == 0) & ((sub_side(fr.P, mine, k)))
        if side in cols and m.any():
            alien[m] = PT.foreign(tex[m], None, cols[side], False)
    L = [M._limb_table()[np.maximum(l, 0).astype(np.int64)] for l in labels]
    bad, tot = np.zeros(len(tex)), np.zeros(len(tex))
    for i, p in enumerate(made.pictures):
        own = made.own is not None and made.own[1][i] is not None
        _, w, X, Y = M.look_up(sub, fr, p, p.rgb, made.own[1][i] if own else None, np.asarray(made.own[0])[made.faces] if own else None,
                               made.own[2:] if own else (), None if made.bends is None else made.bends[i])
        h, wd = labels[i].shape
        r, c = np.clip(np.floor(Y).astype(np.int64), 0, h - 1), np.clip(np.floor(X).astype(np.int64), 0, wd - 1)
        fine = L[i][r, c] == mine
        for dr, dc in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            rr, cc = np.clip(r + dr, 0, h - 1), np.clip(c + dc, 0, wd - 1)
            fine &= (L[i][rr, cc] == mine) | (labels[i][rr, cc] == 0)
        bad += np.where(fine, 0.0, w)
        tot += w
    out = {}
    for name, m in (("arms", zone & (mine > 0)), ("body", zone & (mine == 0))):
        out[name] = (float(alien[m].mean()) if m.any() else 0.0, float(bad[m].sum() / max(tot[m].sum(), 1e-9)))
    return max(v[0] for v in out.values()), max(v[1] for v in out.values()), out


def shared_texels(made):
    """Of the texels the mesh uses, the share that belongs to two places of it more than a twentieth of the height apart."""
    from mg import paths
    paths.bmpgen()
    from core import project as PR
    fr = PR.fragments(made.subject, 0)
    n = made.size * made.size
    lo, hi = np.full((n, 3), np.inf), np.full((n, 3), -np.inf)
    for k in range(3):
        np.minimum.at(lo[:, k], fr.texel, fr.P[:, k])
        np.maximum.at(hi[:, k], fr.texel, fr.P[:, k])
    used = np.isfinite(lo[:, 0])
    return float((np.linalg.norm(hi[used] - lo[used], axis=1) > 0.05 * made.height).mean())


def sub_side(P, mine, k):
    """The fragments on the same side of the body as arm k."""
    mid = 0.5 * (np.median(P[mine == 1][:, 0]) + np.median(P[mine == 2][:, 0])) if (mine == 1).any() and (mine == 2).any() else np.median(P[:, 0])
    arm = np.median(P[mine == k][:, 0]) if (mine == k).any() else mid
    return (P[:, 0] - mid) * np.sign(arm - mid) > 0


def run(r, triangles: int) -> list:
    """[{"name", "value", "limit", "pass", "what"}] for a make's result r (pipeline.make)."""
    out = []

    def add(name, value, limit, ok, what):
        out.append({"name": name, "value": value, "limit": limit, "pass": bool(ok), "what": what})

    made = r["made"]
    rep = r.get("repair")
    st = rep["after"] if rep else None
    add("triangles", int(len(made.faces)), triangles, len(made.faces) <= triangles, "the mesh's triangles against the budget")
    if st is not None:
        sc = st.scores
        d = sc["deform"]
        add("webs", int(sc["webs"]), WEBS, sc["webs"] <= WEBS, "triangles joining an arm or hand to the body below the armpit")
        add("open edges", int(sc["holes"]), 0, sc["holes"] == 0, "holes in the surface")
        fe = _feet_edges(made)
        add("feet", fe, FEET, fe <= FEET, "open edges (holes) at the feet")
        add("flipped", round(float(d["flips"]), 4), FLIPS, d["flips"] <= FLIPS, "share of triangles turned inside out in the key animations")
        add("creases", round(float(d["crease"]), 4), CREASE, d["crease"] <= CREASE, "mean change of the angle between neighbouring triangles")
        add("bloat", round(float(d["bloat"]), 4), BLOAT, d["bloat"] <= BLOAT, "how much the body's bands swell or shrink")
        share, hem = _coat_on_calves(st)
        if share is not None:
            add("coat on calves", round(share, 4), 0.0, share <= 0.0, "a long garment's points following a knee, calf or foot")
            zl, zh = float(st.bound.pos[:, 2].min()), float(st.bound.pos[:, 2].max())
            fl = _flare(made, r["views"], (hem - zl) / max(zh - zl, 1e-9))
            add("hem flare", round(fl, 3), FLARE, fl <= FLARE, "a long garment's width at its hem against the picture's (worst view)")
    lp = r.get("loop")
    if lp:
        add("broken places", len(lp["broken"]) if not lp.get("failed") else -1, 0, bool(lp["repaired"]),
            "areas the repair loop could not bring within the limits of the game's own models: " + (", ".join(f["area"] for f in lp["broken"]) or "none"))
    bgc = _background(made, r["views"])
    add("background in the outline", round(bgc, 4), BACKGROUND, bgc <= BACKGROUND,
        "the model covering the picture's backdrop (between the arms and the body, between the legs), worst view")
    gf = gaps_filled(made, r["views"])
    if gf is not None:
        add("gaps filled", round(gf, 4), GAP_FILLED, gf <= GAP_FILLED,
            "of the backdrop a picture shows between the arms and the body or between the legs, the share the model covers")
    bp = backdrop_painted(made, r["views"])
    if bp is not None:
        add("backdrop on the texture", round(bp, 4), BACK_PAINT, bp <= BACK_PAINT, "share of the finished texture that has the backdrop on it")
    ml, unchecked = matte_left(r["views"])
    if ml is not None:
        from core import cutout as CO
        add("backdrop left in the cut-out", ml, CO.LEFT, ml <= CO.LEFT, "share of a figure that still has the backdrop's colour, worst view")
    if unchecked:
        add("cut-out not checked", len(unchecked), 0, all((v.matte or {}).get("why", "").startswith("the picture's own") for v in r["views"]
                                                          if v.label in unchecked),
            "views whose backdrop could not be measured, so leftover backdrop would not be seen: " + ", ".join(unchecked))
    if st is not None:
        hf = _hands_fused(st)
        add("hands on the legs", round(hf, 4), HAND_FUSED, hf <= HAND_FUSED,
            "a hand's points in one piece of the surface with a leg or the body (a hand grown into the thigh or hip)")
    slit, at = see_through(made, r["views"])
    add("slits", round(slit, 5), SEE_THROUGH, slit <= SEE_THROUGH,
        "share of a figure where one sees through the model and the picture shows none of it (worst view: %s)" % (at[0] if at else "-"))
    sh = shared_texels(made)
    add("texture used twice", round(sh, 5), SHARED, sh <= SHARED, "share of the texture two places of the body have in common")
    dl, at, _ = detail_lost(made, r["views"])
    if dl is not None:
        add("worn pieces lost", round(dl, 3), DETAIL_LOST, dl <= DETAIL_LOST,
            "of the belt, pouches, straps and badges in the worst patch of a picture, the share the model does not show (%s)" % at[0])
    vp = getattr(st, "vparts", None) if st is not None else None
    if vp is not None and st.labels is not None and len(vp) == len(made.pos):
        byc, bys, _ = foreign_paint(made, r["views"], vp, st.labels)
        add("paint of another part", round(max(byc, bys), 4), FOREIGN, max(byc, bys) <= FOREIGN,
            "share of the arms' paint that is the body's, or the other way round (by colour %.3f, by source %.3f)" % (byc, bys))
    from mg import depth as DP
    have = DP._has(r["views"])

    def skip(name, limit, need):
        out.append({"name": name, "value": None, "limit": limit, "pass": True, "skipped": "needs %s" % need, "what": "not asked: needs %s" % need})

    nose = _nose(made, r["views"], r["carved"].voxels)
    if not have["side"]:
        skip("face profile", NOSE, "a side picture")
    if nose is not None:
        add("face profile", round(nose, 2), NOSE, nose <= NOSE, "how far the nose tip falls short of the side picture's (voxels)")
    lk = r.get("look")
    if lk and "head" in lk:
        hb = float(lk["head"]["bad"])
        add("face texture", round(hb, 4), HEAD_BAD, hb <= HEAD_BAD, "share of the head's pixels far off the pictures' colour")
    filled = float(made.stats.get("filled", 0.0))
    if have["front"] and have["back"] and not DP.needed(r["views"]):
        add("texture", round(filled, 4), FILLED, filled <= FILLED, "share of texels no picture saw squarely (filled from around)")
    else:
        skip("texture", FILLED, "a front, a back and a side picture")
    return out


def summary(checks: list) -> str:
    bad = [c for c in checks if not c["pass"]]
    off = [c for c in checks if c.get("skipped")]
    n = len(checks) - len(off)
    more = "; not asked: %s" % ", ".join("%s (%s)" % (c["name"], c["skipped"]) for c in off) if off else ""
    if not bad:
        return "checks: all %d passed%s" % (n, more)
    return "checks: %d of %d FAILED: %s%s" % (len(bad), n, "; ".join("%s %s (limit %s)" % (c["name"], c["value"], c["limit"]) for c in bad), more)
