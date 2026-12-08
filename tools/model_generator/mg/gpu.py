"""The graphics card for the heavy numpy steps, when the CUDA build of torch is installed (setup --with-triposr on a PC with an
NVIDIA card); otherwise nothing changes: the base install is numpy and Pillow only, and every step keeps its numpy code.

What runs on the card (each gives the numpy code's answer, within the tolerance named):
    zbuffer     the nearest triangle per pixel (the BMP generator's core.fit.zbuffer: the painting's depth maps, the look's and
                the previews' renders): the same triangles win, depth to 1e-4 units; where two triangles are equally near
                (within float32) either may win
    seg_dist    a point's distance to a bone's segment (mg.skel.seg_dist, on big point sets: the voxel measures): to 1e-4

Its memory is capped at GPU_SHARE of the card (torch's own cap, set before the first use). H9MODELGEN_DEVICE=cpu keeps
everything on the processor. use() installs the card's zbuffer in the BMP generator's core.fit for this process (that module's
file is not changed).
ASCII only.
"""
from __future__ import annotations

import os

import numpy as np

GPU_SHARE = 0.5
_STATE = {}


def available() -> bool:
    if "ok" in _STATE:
        return _STATE["ok"]
    ok = False
    if os.environ.get("H9MODELGEN_DEVICE", "auto").lower() != "cpu":
        try:
            import importlib.util
            if importlib.util.find_spec("torch") is not None:
                import torch
                if torch.cuda.is_available():
                    torch.cuda.set_per_process_memory_fraction(GPU_SHARE, 0)
                    ok = True
        except Exception:  # noqa: BLE001
            ok = False
    _STATE["ok"] = ok
    return ok


def use(log=None) -> bool:
    """The card's versions put in place for this process, when there is a card. Returns whether they are."""
    if _STATE.get("used"):
        return True
    if not available():
        return False
    from mg import paths
    paths.bmpgen()
    from core import fit as F
    _STATE["numpy_zbuffer"] = F.zbuffer
    F.zbuffer = zbuffer
    _STATE["used"] = True
    if log:
        import torch
        log("graphics card: %s (at most %.0f%% of its memory) for the depth maps and the voxel measures"
            % (torch.cuda.get_device_name(0), 100 * GPU_SHARE))
    return True


_CHUNK = 4_000_000        # candidate pixels a batch (memory: about 60 bytes each)


def zbuffer(sx, sy, depth, w: int, h: int):
    """core.fit.zbuffer on the card: (tri (h, w), bary (h, w, 3), zb (h, w))."""
    import torch
    dev = "cuda"
    sx = torch.as_tensor(np.asarray(sx, dtype=np.float64), device=dev)
    sy = torch.as_tensor(np.asarray(sy, dtype=np.float64), device=dev)
    dz = torch.as_tensor(np.asarray(depth, dtype=np.float64), device=dev)
    x0, x1, x2 = sx[:, 0], sx[:, 1], sx[:, 2]
    y0, y1, y2 = sy[:, 0], sy[:, 1], sy[:, 2]
    area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
    ok = (dz.min(dim=1).values > 1e-3) & (area.abs() > 1e-9)
    minx = torch.floor(torch.minimum(torch.minimum(x0, x1), x2) - 0.5).long().clamp(min=0)
    maxx = torch.ceil(torch.maximum(torch.maximum(x0, x1), x2) - 0.5).long().clamp(max=w - 1)
    miny = torch.floor(torch.minimum(torch.minimum(y0, y1), y2) - 0.5).long().clamp(min=0)
    maxy = torch.ceil(torch.maximum(torch.maximum(y0, y1), y2) - 0.5).long().clamp(max=h - 1)
    bw, bh = maxx - minx + 1, maxy - miny + 1
    ok &= (bw > 0) & (bh > 0)
    ids = torch.nonzero(ok).flatten()
    zb = torch.full((w * h,), float("inf"), device=dev, dtype=torch.float64)
    best = torch.full((w * h,), -1, device=dev, dtype=torch.long)
    if len(ids):
        cnt = (bw[ids] * bh[ids])
        csum = torch.cumsum(cnt, 0)
        start = 0
        total = int(csum[-1])
        lo_i = 0
        while start < total:
            hi_i = int(torch.searchsorted(csum, torch.tensor(start + _CHUNK, device=dev), right=True))
            hi_i = max(hi_i, lo_i + 1)
            sel = ids[lo_i:hi_i]
            c = cnt[lo_i:hi_i]
            rep = torch.repeat_interleave(torch.arange(len(sel), device=dev), c)
            first = torch.cumsum(c, 0) - c
            k = torch.arange(len(rep), device=dev) - first[rep]
            t = sel[rep]
            px = minx[t] + k % bw[t]
            py = miny[t] + torch.div(k, bw[t], rounding_mode="floor")
            fx, fy = px.double() + 0.5, py.double() + 0.5
            ax, ay = x0[t], y0[t]
            ar = area[t]
            w1 = ((fx - ax) * (y2[t] - ay) - (x2[t] - ax) * (fy - ay)) / ar
            w2 = ((x1[t] - ax) * (fy - ay) - (fx - ax) * (y1[t] - ay)) / ar
            w0 = 1.0 - w1 - w2
            inside = (w0 >= -1e-6) & (w1 >= -1e-6) & (w2 >= -1e-6)
            t, px, py, w0, w1, w2 = t[inside], px[inside], py[inside], w0[inside], w1[inside], w2[inside]
            z = w0 * dz[t, 0] + w1 * dz[t, 1] + w2 * dz[t, 2]
            pid = py * w + px
            zb.scatter_reduce_(0, pid, z, reduce="amin")
            del rep, first, k, fx, fy, ax, ay, ar, inside
            start = int(csum[hi_i - 1])
            lo_i = hi_i
        # the winner per pixel: the triangle whose depth there is the least (the lowest id on an exact tie)
        lo_i, start = 0, 0
        while start < total:
            hi_i = int(torch.searchsorted(csum, torch.tensor(start + _CHUNK, device=dev), right=True))
            hi_i = max(hi_i, lo_i + 1)
            sel = ids[lo_i:hi_i]
            c = cnt[lo_i:hi_i]
            rep = torch.repeat_interleave(torch.arange(len(sel), device=dev), c)
            first = torch.cumsum(c, 0) - c
            k = torch.arange(len(rep), device=dev) - first[rep]
            t = sel[rep]
            px = minx[t] + k % bw[t]
            py = miny[t] + torch.div(k, bw[t], rounding_mode="floor")
            fx, fy = px.double() + 0.5, py.double() + 0.5
            ax, ay = x0[t], y0[t]
            ar = area[t]
            w1 = ((fx - ax) * (y2[t] - ay) - (x2[t] - ax) * (fy - ay)) / ar
            w2 = ((x1[t] - ax) * (fy - ay) - (fx - ax) * (y1[t] - ay)) / ar
            w0 = 1.0 - w1 - w2
            inside = (w0 >= -1e-6) & (w1 >= -1e-6) & (w2 >= -1e-6)
            t, px, py, w0, w1, w2 = t[inside], px[inside], py[inside], w0[inside], w1[inside], w2[inside]
            z = w0 * dz[t, 0] + w1 * dz[t, 1] + w2 * dz[t, 2]
            pid = py * w + px
            win = z <= zb[pid]
            cand = torch.full((w * h,), np.iinfo(np.int64).max, device=dev, dtype=torch.long)
            cand.scatter_reduce_(0, pid[win], t[win], reduce="amin")
            has = cand < np.iinfo(np.int64).max
            best = torch.where(has & ((best < 0) | (cand < best)), cand, best)
            start = int(csum[hi_i - 1])
            lo_i = hi_i
    # barycentric weights of the winner at each pixel's centre
    tri = best
    bary = torch.zeros((w * h, 3), device=dev, dtype=torch.float32)
    pix = torch.nonzero(tri >= 0).flatten()
    if len(pix):
        t = tri[pix]
        fx = (pix % w).double() + 0.5
        fy = torch.div(pix, w, rounding_mode="floor").double() + 0.5
        ax, ay = x0[t], y0[t]
        ar = area[t]
        w1 = ((fx - ax) * (y2[t] - ay) - (x2[t] - ax) * (fy - ay)) / ar
        w2 = ((x1[t] - ax) * (fy - ay) - (fx - ax) * (y1[t] - ay)) / ar
        bary[pix, 0] = (1.0 - w1 - w2).float()
        bary[pix, 1] = w1.float()
        bary[pix, 2] = w2.float()
    out = (tri.reshape(h, w).cpu().numpy(), bary.reshape(h, w, 3).cpu().numpy(), zb.reshape(h, w).cpu().numpy())
    return out


def seg_dist(P: np.ndarray, a: np.ndarray, b: np.ndarray):
    """skel.seg_dist on the card: (distances (n,), where along the segment (n,))."""
    import torch
    Pt = torch.as_tensor(np.asarray(P, dtype=np.float64), device="cuda")
    at = torch.as_tensor(np.asarray(a, dtype=np.float64), device="cuda")
    ab = torch.as_tensor(np.asarray(b, dtype=np.float64), device="cuda") - at
    L2 = float((ab * ab).sum())
    if L2 > 1e-12:
        t = (((Pt - at) @ ab) / L2).clamp(0.0, 1.0)
    else:
        t = torch.zeros(len(Pt), device="cuda", dtype=torch.float64)
    d = torch.linalg.norm(Pt - (at + t[:, None] * ab), dim=1)
    return d.cpu().numpy(), t.cpu().numpy()
