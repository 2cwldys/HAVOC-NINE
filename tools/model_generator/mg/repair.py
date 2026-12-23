"""The self-repair: the made model's mesh, rig and texture, each try kept only when it makes its score better (by MIN_GAIN or
more) and does not make the others worse beyond their allowance. The same rule as the BMP generator's core/repair.py.

Scores:
    deformation   mg/deform.py: how much the model stretches, bloats, creases and flips through key frames of the skeleton's
                  animations (idle, walk, run, crouch walk, jump, a shooting stance); lower is better
    look          the BMP generator's look check against the pictures (core/look.py score: 2 x (head bad + 3 x head shape off)
                  + body bad + 3 x body shape off); lower is better
    webs          triangles joining an arm to the torso or a leg below the armpit (mg/body.py); 0 is the goal
    asymmetry     the torso's voxels that differ from their mirror (a piece missing on one side)
    joints        the mean distance from the skeleton's joints to the middle of the mesh's limbs there, in units
    holes         open (or more than doubly used) edges of the surface; 0 is the goal

Tries, in order:
    rig       bones by the bone segments; the skirt rule; bones smoothed and kept in one piece; the other attach poses
    mesh      the torso made whole (mirrored); a gap opened between each arm and the body; the surface relaxed; the limbs
              moved onto the joints; extra points along the seams between bones
    texture   each view's place searched again on the final mesh; the most square-on view weighted to win (cos^6); the arms
              and the body painted each from its own outline; backdrop found on the finished texture taken off (the cut-out
              refined there, the spot spread from around)
A try that changes the shape is painted again from the pictures before it is judged.
ASCII only.
"""
from __future__ import annotations

import copy
import time

import numpy as np

from mg import body as BD
from mg import carve as C
from mg import deform as DF
from mg import mesh as M
from mg import rig as RG

MIN_GAIN = 0.01
ARMS_BY_WEBS = True     # the gap between the arms and the body is kept when the webs drop (deformation +5%, look +15% allowed)
PARTS_BIND = True       # each point bound only to its own part's bones (parts.py), when the part outlines are given
LIMBS = False           # the arms rebuilt as tubes along the skeleton (body.limbs): measured worse on dune (webs, look); off
GRID_GAPS = False       # the arms parted along the voxels' parts (body.part_gaps): cut holes in the coat; off
COAT = True             # the coat rules (rig.coat_bones, body.coat_slit) are tried
SEAM_BUDGET = True      # the seam split keeps to the triangle budget (the mesh cut down further first)
BACKDROP_ROUNDS = 3     # at most this many rounds of taking the backdrop off the finished texture
POINTS_MOST = 2000      # a try that leaves more points than this is refused (the engine holds 2048 a submodel)


class State:
    def __init__(self, carved, made, rows, pick, recipe, mdl, views, triangles, log):
        self.carved, self.made, self.rows, self.pick, self.recipe = carved, made, rows, pick, dict(recipe)
        self.mdl, self.views, self.triangles, self.log = mdl, views, triangles, log
        self.bound = None
        self.scores = {}
        self.labels = None         # the views' part outlines (parts.outlines), or None
        self.vgrid = None          # the carving's voxels' parts (body.part_voxels), once the limbs are parted by them
        self.fixed = False         # True once the limbs were moved onto the joints: the mesh's placement on the skeleton stays

    def copy(self):
        n = copy.copy(self)
        n.recipe = dict(self.recipe)
        n.scores = dict(self.scores)
        return n


def _rows_for(mdl, rows, made):
    """The poses kept, each fitted again to this version of the mesh (its transform), so any mesh is placed alike."""
    out = []
    for r in rows:
        xf = RG.fit_xf(made.pos, r.facing, r.tris.reshape(-1, 3))
        out.append(RG.PoseFit(r.overlap, r.spec, r.label, r.seq, xf, r.tris, r.bones, r.facing))
    return out


def evaluate(st: State, look: bool = True, shape: bool = True) -> State:
    """Binds the state's mesh by its recipe and pose and measures it (look and the voxel measures only when asked)."""
    if not st.fixed:
        st.rows = _rows_for(st.mdl, st.rows, st.made)
    vparts, parted = None, []
    if PARTS_BIND and st.vgrid is not None:
        vparts = BD.grid_parts(st.vgrid, st.carved, st.made)
    elif PARTS_BIND and st.labels is not None:
        from mg import parts as PT
        vparts = PT.vertex_parts(st.views, st.labels, st.made)
        if st.carved.seams and st.made.limb is not None:
            vparts, parted = BD.seam_parts(st.carved, st.made, vparts)
        if getattr(st.carved, "worn", None):
            from mg import worn as WN
            vparts = WN.parts(st.carved, st.made, vparts)
        if st.carved.legs:
            vparts = BD.leg_parts(st.carved, st.made, vparts)
            st.recipe["cloth"] = True
    if PARTS_BIND and st.labels is not None:
        # an arm the shape has parted from the body (a slit, a gap) is bound as its own piece of the surface
        b0 = RG.make_bound(st.mdl, st.rows, st.pick, st.made.pos, st.made.faces, st.recipe, vparts)
        vparts, more = BD.piece_parts(b0, st.made.faces, vparts, tuple(parted))
        st.parted = parted + more
    st.vparts = vparts
    b = RG.make_bound(st.mdl, st.rows, st.pick, st.made.pos, st.made.faces, st.recipe, vparts)
    b.faces = st.made.faces
    st.bound = b
    sk = b.skel
    meas = DF.Measure(st.mdl, b.seq, st.made.faces, b.pos)
    d = meas(b.pos, b.bone)
    st.scores["deform"] = d
    st.scores["webs"] = BD.webs(b, sk)
    st.scores["joints"] = BD.joint_report(b, sk)
    st.scores["holes"], st.scores["pinched"] = M.edges(st.made.faces, st.made.pos)
    st.scores["points"] = int(len(np.unique(np.round(st.made.pos / 1e-4).astype(np.int64), axis=0)))
    st.scores["coverage"] = BD.coverage(b, sk)
    from mg import checks as CK
    st.scores["background"] = CK._background(st.made, st.views)
    st.scores["hands"] = CK._hands_fused(st)
    if shape:
        st.scores["asym"] = BD.asymmetry(st.carved, sk, b, st.made)
    if look:
        st.scores["look"] = M.look(st.made)
    return st


def line(st: State) -> str:
    s = st.scores
    lk = s.get("look")
    return ("deformation %.3f, webs %d, joints %.2f units off, asymmetry %.3f, open edges %d, pinched edges %d, limb bones with "
            "points %d, look %s" % (s["deform"]["score"], s["webs"], BD.joint_mean(s["joints"]), s.get("asym", float("nan")),
                                    s["holes"], s["pinched"], s["coverage"], "%.4f" % lk["score"] if lk else "-"))


def _better(new, old, key, gain=MIN_GAIN):
    return new < old * (1.0 - gain) - 1e-12 if old > 0 else new < old


def _rule(target, gain_key, allow: dict, why_fmt=None):
    """A keep rule: the target score (lower is better) falls by MIN_GAIN or more, and each score named in allow rises by at most
    that share (look, deform); the limbs' bones keep their points; the points stay in the budget."""
    def get(st, key):
        if key == "look":
            return st.scores["look"]["score"]
        if key == "deform":
            return st.scores["deform"]["score"]
        if key == "joints":
            return BD.joint_mean(st.scores["joints"])
        return float(st.scores[key])

    def rule(c, s):
        a, b = get(c, target), get(s, target)
        ok = _better(a, b, target) if target != "webs" else (a < b)
        why = ["%s %.4g against %.4g" % (NAMES[target], a, b)]
        for key, share in allow.items():
            x, y = get(c, key), get(s, key)
            ok &= x <= y * (1.0 + share) + 1e-12
            why.append("%s %.4g against %.4g" % (NAMES[key], x, y))
        if c.scores["coverage"] < s.scores["coverage"]:
            ok = False
            why.append("limb bones with points %d against %d" % (c.scores["coverage"], s.scores["coverage"]))
        # no try may make a check the owner set worse: the model over the picture's backdrop, hands grown into the legs
        from mg import checks as CK
        for key, lim, slack in (("background", CK.BACKGROUND, 0.003), ("hands", CK.HAND_FUSED, 0.05)):
            if key in c.scores and key in s.scores and c.scores[key] > max(s.scores[key], lim) + slack:
                ok = False
                why.append("%s %.3f against %.3f" % (key, c.scores[key], s.scores[key]))
        if c.scores["points"] > POINTS_MOST:
            ok = False
            why.append("%d points: over the budget" % c.scores["points"])
        return ok, ", ".join(why)
    return rule


ARM_WEBS = 12           # the most webs a step wanted for its own sake may bring
ARM_FREE = {"deform": 0.35, "look": 0.15}       # what freeing stuck arms may cost: the later steps mend bends and webs, none can free an arm


def _arms_rule(allow: dict):
    """The keep rule of the arms' cut: the webs fall; or, where the arms are stuck to the body (not all of the limbs' bones carry points:
    an arm that hangs on the chest has no webs and hardly deforms, it just never moves), the cut gives them their bones."""
    falls = _rule("webs", "webs", allow)

    def rule(c, s):
        ok, why = falls(c, s)
        if ok or c.scores["coverage"] <= s.scores["coverage"]:
            return ok, why
        ok, why = _rule("webs", "webs", ARM_FREE)(c, _with(s, webs=c.scores["webs"] + 1))
        return ok, why.replace("webs %d against %d" % (c.scores["webs"], c.scores["webs"] + 1), "webs %d against %d" % (
            c.scores["webs"], s.scores["webs"])) + ", limb bones with points %d against %d: the arms were stuck to the body" % (
            c.scores["coverage"], s.scores["coverage"])
    return rule


HUNG_COST = 1.15        # of the deformation: what is hung on the head stretches the one seam to the body more and no longer smears; the sweep after
#                         this step settles that seam, and the finished model's own checks stay as they are


def _unless_worse(c, s, cost=1.08):
    """For what is wanted for its own sake, since no score here sees it (a tank is no hump as wide as the back, an arm no board as deep as
    the chest): kept unless it costs the look, the bend, webs or a hole."""
    a, b, d0, d1 = s.scores["look"]["score"], c.scores["look"]["score"], s.scores["deform"]["score"], c.scores["deform"]["score"]
    # (webs are counted because they stretch: where the stretch itself is no worse, their number says nothing)
    ok = b <= a * 1.05 and d1 <= d0 * cost and (d1 <= d0 or c.scores["webs"] <= s.scores["webs"] + ARM_WEBS) and c.scores["holes"] <= s.scores["holes"] \
        and c.scores["coverage"] >= s.scores["coverage"]
    return ok, "look %.4g against %.4g, deformation %.4g against %.4g, webs %d against %d" % (b, a, d1, d0, c.scores["webs"], s.scores["webs"])


def _with(st, **scores):
    n = copy.copy(st)
    n.scores = dict(st.scores, **scores)
    return n


LIMB_BONES = 12         # upper arm, forearm, hand, thigh, calf, foot, each side (body.coverage)
NAMES = {"look": "look", "deform": "deformation", "joints": "joints off (units)", "webs": "webs", "asym": "asymmetry"}
POSE_NEAR = 0.02        # an attach pose is tried only when its outline overlap is within this of the best


def run(carved, made, bound, mdl, views, triangles: int, log=print, labels=None) -> dict:
    """Returns {"before": State, "after": State, "tried": [(name, kept, note)], "seconds"}. labels: the views' part outlines."""
    t0 = time.time()
    st = State(carved, made, bound.rows, bound.pick, bound.recipe, mdl, views, triangles, log)
    st = evaluate(st)
    before0 = st.copy()
    if labels is not None:
        c = st.copy()
        c.labels = labels
        judge0 = evaluate(c)
        log("self-repair: points bound by their parts: deformation %.3f against %.3f, webs %d against %d"
            % (judge0.scores["deform"]["score"], st.scores["deform"]["score"], judge0.scores["webs"], st.scores["webs"]))
        st = judge0
    before = st.copy()
    log("self-repair: before: " + line(st))
    log("  " + DF.summary(st.scores["deform"]))
    tried = []

    def judge(name, cand, rule, note=""):
        nonlocal st
        ok, why = rule(cand, st)
        tried.append((name, ok, "%s%s" % (why, (" (" + note + ")") if note else "")))
        log("self-repair: %s -- %s (%s)" % (name, "kept" if ok else "not kept", why))
        if ok:
            st = cand

    # ---- rig: only the bones change, so the shape, the texture and the look stay
    for name, change in (("bones by the bone segments", {"method": "segments"}), ("skirt rule", {"skirt": True}),
                         ("bones smoothed and in one piece", {"smooth": True})):
        c = st.copy()
        c.recipe.update(change)
        judge(name, evaluate(c, look=False, shape=False), _rule("deform", "deform", {}))
    if COAT:
        c = st.copy()
        c.recipe.update({"coat": True})
        judge("coat: the band under the hips on the pelvis, each half on its thigh, none on the calves",
              evaluate(c, look=False, shape=False), _rule("deform", "deform", {}))
    best = max(r.overlap for r in st.rows)
    for i, r in enumerate(st.rows):
        if i == st.pick:
            continue
        if r.overlap < best - POSE_NEAR:
            continue
        c = st.copy()
        c.pick = i
        judge("attach pose %s (outlines overlap %.3f)" % (r.label, r.overlap), evaluate(c, look=False, shape=False),
              _rule("deform", "deform", {}))

    # ---- mesh, on the voxels: a new closed surface, cut down, laid out and painted again from the pictures
    def remade(s, F, votes=None, unwarp=None, smooth=None, tris=None, grid=None):
        c = s.copy()
        if grid is not None:
            c.vgrid = grid
        car = copy.copy(s.carved)
        if smooth is not None:
            car.smooth = smooth
        if votes is not None:
            car.votes = votes
        if unwarp is not None:
            car.unwarp = unwarp
        car = C.resurface(car, F, log=lambda m: None)
        c.carved = car
        c.made = M.build(car, views, s.made.name, s.made.height, tris or triangles, s.made.size, s.made.even_light, s.made.fill,
                         log=lambda m: None, evened=s.made.evened, unwarp=getattr(car, "unwarp", None))
        c.made.power = s.made.power
        return evaluate(c)

    # the arms off the body first: every later step of the mesh then has free arms
    seams = False
    if st.labels is not None:
        car, F, n = BD.arm_seams(st.carved, st.bound.skel, st.bound, st.made, views, st.labels, log)
        if n and (st.scores["webs"] > 0 or (st.scores["hands"] or 0.0) > 0 or st.scores["coverage"] < LIMB_BONES):
            was, s0 = st, st.copy()
            s0.carved = car
            judge("arms taken off the body along the pictures' line", remade(s0, F),
                  _arms_rule({"deform": 0.05, "look": 0.15}), "%d voxels cut" % n)
            seams = st is not was
        elif car.seams:
            s0 = st.copy()                  # the arms hang free already: the line is noted, and the mesh made with its arms marked
            s0.carved = car
            st = remade(s0, F)
            seams = True
        if seams:
            st.labels = BD.seam_labels(st.carved, views, st.labels)
        F, n = BD.trim_arms(st.carved, st.bound.skel, st.bound, st.made, views, st.labels, log)
        if n:
            # an arm cut off the body with the body's whole depth is a board: the trim is wanted for its own sake, unless it costs something
            judge("arms and hands as deep as the side view shows them", remade(st, F),
                  _unless_worse if seams else _rule("look", "look", {"deform": 0.05}), "%d voxels" % n)
        # a tank or a pack on the back: as wide as the back picture shows it, and a piece of its own
        from mg import worn as WN
        segs, _ = BD._vox_segments(st.bound.skel, st.bound, st.made)
        neck = [p[2] for b, p, _ in segs if st.bound.skel.role[b] == "neck"] or [p[2] for b, p, _ in segs if st.bound.skel.role[b] == "head"]
        item = WN.find(st.carved, views, st.labels, float(min(neck)), log) if neck else None
        if item is not None:
            s0 = st.copy()
            s0.carved = copy.copy(st.carved)
            s0.carved.worn = item
            F, n = WN.cut(s0.carved, item, views)
            s0.labels = WN.labels_of(s0.carved, views, st.labels)
            judge("the thing on the back as wide as the back picture shows it", remade(s0, F),
                  _unless_worse, "%d voxels" % n)
        if seams:
            from mg import shape as SH
            F, n = SH.shoulder_quarters(st.carved, views, log)
            if n:
                judge("the shoulders' square corners rounded", remade(st, F), _unless_worse, "%d voxels" % n)
            # hands: built ones wherever the pictures show a human hand. A rule, not a try: the outlines cannot give a hand's shape,
            # and no score here sees a split or flat hand
            from mg import hand as HD
            st.labels = HD.regrow(views, HD.wrists(st.carved, views, st.labels, log), log)
            hands, notes = HD.fit(st.carved, views, st.labels, log)
            for s in notes:
                tried.append((s.split(":")[0], ": built" in s, s.split(": ", 1)[1]))
            if hands:
                c = st.copy()
                c.carved = copy.copy(st.carved)
                c.carved.hands = hands
                st = remade(c, st.carved.occupancy)
                log("self-repair: hands built -- " + line(st))

    fw = BD.fit_width(st.carved, st.bound.skel, st.bound, st.made, log)
    if fw is not None:
        F, votes, unwarp, k = fw
        judge("body fitted to the skeleton's width", remade(st, F, votes, unwarp), _rule("joints", "joints", {"deform": 0.05, "look": 0.05}),
              "scaled across by %.3f; painted from where each point was in the pictures" % k)
    else:
        tried.append(("body fitted to the skeleton's width", False, "the arms already sit on the bones, or were not found"))

    F, n = BD.fill_torso(st.carved, st.bound.skel, st.bound, st.made, log)
    if n:
        judge("torso made whole", remade(st, F), _rule("asym", "asym", {"deform": 0.03, "look": 0.02}), "%d voxels" % n)
    else:
        tried.append(("torso made whole", False, "nothing missing"))
        log("self-repair: torso made whole -- nothing to put back")

    if GRID_GAPS and st.labels is not None:
        F, info = BD.part_gaps(st.carved, st.bound.skel, st.bound, st.made, views, st.labels, log)
        if info["voxels"]:
            judge("arms parted from the body by the part outlines", remade(st, F, grid=info["grid"]),
                  _rule("webs", "webs", {"deform": 0.05, "look": 0.15}), "%d voxels cut" % info["voxels"])
    if LIMBS:
        F, info = BD.limbs(st.carved, st.bound.skel, st.bound, st.made, log)
        if info:
            judge("arms rebuilt as limbs along the skeleton", remade(st, F), _rule("webs", "webs", {"deform": 0.05, "look": 0.15}),
                  ", ".join("%s %d voxels" % (k, v[0]) for k, v in info.items()))
    # more cutting round the arms only where no seam has freed them: after it these cuts went through the shoulders and the thighs, and the few
    # triangles left between an armpit and the body are the sweep's work
    joined = not seams and st.scores["webs"] > 0
    rings = False
    if st.labels is not None and joined:
        F, n = BD.arm_rings(st.carved, st.bound.skel, st.bound, st.made, views, st.labels, log)
        if n:
            before_rings = st
            # the look may lose up to a quarter here: the arms fused to the coat are the owner's first complaint, and the
            # parted arm's inner sides are surfaces no picture shows squarely (HF_Officer: webs 132 -> 13, deformation
            # 1.06 -> 0.57, look +15.2%)
            judge("arms parted from the body along their outlines", remade(st, F),
                  _rule("webs", "webs", {"deform": 0.05, "look": 0.25}), "%d voxels cut round the arms" % n)
            rings = st is not before_rings
    # the older slit (from where the pictures show a gap) only when the arms were not parted along their outlines: on top of
    # them it cut more of the coat for no fewer webs
    F, n = BD.open_arms(st.carved, st.bound.skel, st.bound, st.made, log) if not rings and joined else (None, 0)
    if n:
        judge("gap between the arms and the body", remade(st, F),
              _rule("webs", "webs", {"deform": 0.05, "look": 0.15}) if ARMS_BY_WEBS else
              _rule("deform", "deform", {"webs": 0.0, "look": 0.15}),
              "%d voxels cut" % n)
    else:
        tried.append(("gap between the arms and the body", False,
                      "the arms are parted along their outlines" if rings else
                      "the arms are free of the body already" if not joined else "no arm found beside the body"))

    if COAT and st.recipe.get("coat"):
        for name, kw in (("coat slit up the back", {"back": True}), ("coat slit up the front too", {"back": True, "front": True})):
            F, n = BD.coat_slit(st.carved, st.bound.skel, st.bound, st.made, log=log, **kw)
            if not n:
                break
            judge(name, remade(st, F), _rule("deform", "deform", {"look": 0.05}), "%d voxels cut" % n)
    judge("surface relaxed", remade(st, st.carved.occupancy, smooth=2 * st.carved.smooth), _rule("deform", "deform", {"look": 0.02}),
          "Taubin %d rounds on the full surface" % (2 * st.carved.smooth))

    # ---- mesh, on the triangles
    c = st.copy()
    newp = BD.fit_joints(st.bound, st.bound.skel)
    m2 = copy.copy(st.made)
    m2.pos_paint = st.made.paint_pos()
    m2.pos = RG.to_work(newp, st.bound.fit.xf)
    c.made = M.repaint(m2, views, log=lambda m: None)
    c.fixed = True
    judge("limbs moved onto the joints", evaluate(c), _rule("joints", "joints", {"deform": 0.05, "look": 0.05}),
          "painted from where each point was in the pictures")

    depth = np.array([_depth(mdl, i) for i in range(mdl.nbones)])

    def seamed(s):
        c = s.copy()
        m2, _ = M.split_seams(s.made, s.bound.bone, depth)
        c.made = M.repaint(m2, views, log=lambda m: None)
        return evaluate(c)

    c = seamed(st)
    # the split adds triangles: the mesh is cut down further first (and its limbs put on the joints again when they were), so
    # the split mesh keeps to the triangle budget
    base = st
    for _ in range(2 if SEAM_BUDGET else 0):
        over = len(c.made.faces) - triangles
        if over <= 0:
            break
        want = max(200, len(base.made.faces) - over - 20)
        base = remade(st, st.carved.occupancy, tris=want)
        if st.fixed:
            b2 = base.copy()
            m2 = copy.copy(base.made)
            m2.pos_paint = base.made.paint_pos()
            m2.pos = RG.to_work(BD.fit_joints(base.bound, base.bound.skel), base.bound.fit.xf)
            b2.made = M.repaint(m2, views, log=lambda m: None)
            b2.fixed = True
            base = evaluate(b2)
        c = seamed(base)
    judge("points along the seams between bones", c, _rule("deform", "deform", {"look": 0.02}),
          "%d triangles after the split (budget %d)" % (len(c.made.faces), triangles))

    # ---- texture: the shape and the rig stay
    if seams and st.carved.seams and getattr(st, "vparts", None) is not None:
        # arms that came off the body are painted from their own pixels and the body from its own, always: the look cannot judge
        # it (a belt's black on a black glove is no error to it, until the arm swings)
        c = st.copy()
        m2 = copy.copy(st.made)
        from mg import hand as HD
        from mg import parts as PT
        c.labels = st.labels = HD.follow(views, st.labels, st.made, st.vparts)
        m2.own = (np.asarray(st.vparts), PT.sure_labels(views, st.labels, st.made.evened or None), BD.seam_tops(st.carved, st.made))
        c.made = M.repaint(m2, views, log=lambda m: None)
        c.scores["look"] = M.look(c.made)
        why = "look %.4g against %.4g; a rule, not a try" % (c.scores["look"]["score"], st.scores["look"]["score"])
        tried.append(("the arms and the body painted each from its own pixels", True, why))
        log("self-repair: the arms and the body painted each from its own pixels -- %s" % why)
        st = c
    fits, ovs = M.refit(st.made, views)
    c = st.copy()
    c.made = M.repaint(st.made, views, log=lambda m: None, fits=fits)
    c.scores["look"] = M.look(c.made)
    judge("views placed again", c, _rule("look", "look", {}), "outlines %s" % ", ".join("%.3f" % o for o in ovs))

    c = st.copy()
    c.made = M.repaint(st.made, views, log=lambda m: None, power=6.0)
    c.scores["look"] = M.look(c.made)
    judge("the most square-on view wins (cos^6)", c, _rule("look", "look", {}))

    if st.labels is not None and getattr(st, "vparts", None) is not None and st.made.own is None:
        c = st.copy()
        m2 = copy.copy(st.made)
        m2.own = (np.asarray(st.vparts), st.labels)
        c.made = M.repaint(m2, views, log=lambda m: None)
        c.scores["look"] = M.look(c.made)
        judge("the arms and the body painted each from its own outline", c, _rule("look", "look", {}))

    c = st.copy()
    c.recipe["hung"] = True
    c = evaluate(c, look=False, shape=False)
    if (c.bound.bone != st.bound.bone).any():
        judge("what hangs on the head (a mask's lower half, a hose) goes with the head", c, lambda c, s: _unless_worse(c, s, HUNG_COST),
              "%d points" % int((c.bound.bone != st.bound.bone).sum()))

    st = clean_backdrop(st, views, tried, log)

    log("self-repair: after: " + line(st))
    log("  " + DF.summary(st.scores["deform"]))
    return {"before": before, "after": st, "tried": tried, "seconds": time.time() - t0}


def clean_backdrop(st, views, tried, log=print):
    """The backdrop on the finished texture taken off: the cut-outs refined where it came from, those texels spread from around, up to
    BACKDROP_ROUNDS rounds, each kept only when less is left and the look holds. Returns the state."""
    from mg import checks as CK
    for n in range(BACKDROP_ROUNDS):
        found = CK.backdrop_texels(st.made, views)
        if found is None or found[1] <= 0.0:
            break
        bad, share, cuts = found
        c = st.copy()
        m2 = copy.copy(st.made)
        m2.blank = bad if st.made.blank is None else (bad | st.made.blank)
        vs2 = []
        for v, cut in zip(views, cuts):
            v2 = copy.copy(v)
            v2.alpha = np.where(cut, 0.0, v.alpha).astype(np.float32)
            vs2.append(v2)
        c.made = M.repaint(m2, vs2, log=lambda m: None)
        c.scores["look"] = M.look(c.made)
        after = CK.backdrop_texels(c.made, views)[1]
        lk, lk0 = c.scores["look"]["score"], st.scores["look"]["score"]
        ok = after < share and lk <= lk0 * 1.02
        why = "backdrop on %.2f%% of the texture against %.2f%%, look %.4g against %.4g" % (100 * after, 100 * share, lk, lk0)
        tried.append(("backdrop taken off the texture, round %d" % (n + 1), ok, why))
        log("self-repair: backdrop taken off the texture, round %d -- %s (%s)" % (n + 1, "kept" if ok else "not kept", why))
        if not ok:
            break
        st = c
    return st


def rescore(st, made, bound, vparts=None):
    """The state with another finished mesh and binding (the sweep's bones, the Blender mend's points), measured as they are: nothing is
    bound again."""
    c = st.copy()
    c.made, c.bound = made, bound
    if vparts is not None:
        c.vparts = vparts
    sk = bound.skel
    c.scores["deform"] = DF.Measure(c.mdl, bound.seq, made.faces, bound.pos)(bound.pos, bound.bone)
    c.scores["webs"] = BD.webs(bound, sk)
    c.scores["joints"] = BD.joint_report(bound, sk)
    c.scores["holes"], c.scores["pinched"] = M.edges(made.faces, made.pos)
    c.scores["points"] = int(len(np.unique(np.round(made.pos / 1e-4).astype(np.int64), axis=0)))
    c.scores["coverage"] = BD.coverage(bound, sk)
    c.scores["look"] = M.look(made)
    return c


def _depth(mdl, i):
    d = 0
    while mdl.bones[i].parent >= 0:
        i = mdl.bones[i].parent
        d += 1
    return d


def public(r: dict) -> dict:
    def one(s):
        sc = s.scores
        from core import look as LK
        return {"deformation": DF.public(sc["deform"]), "webs": sc["webs"], "asymmetry": round(sc.get("asym", 0.0), 4),
                "open_edges": sc["holes"], "pinched_edges": sc["pinched"], "limb_bones_with_points": sc["coverage"], "points": sc["points"], "joints": [[n, side, None if d is None else round(d, 3)]
                                                                         for n, side, d in sc["joints"]],
                "joints_mean": round(BD.joint_mean(sc["joints"]), 3), "look": LK.public(sc["look"]) if sc.get("look") else None,
                "recipe": s.recipe, "pose": s.rows[s.pick].label, "triangles": int(len(s.made.faces)),
                "texture_power": s.made.power}
    return {"before": one(r["before"]), "after": one(r["after"]), "tried": [[n, k, w] for n, k, w in r["tried"]],
            "seconds": round(r["seconds"], 1)}
