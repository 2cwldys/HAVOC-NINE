"""Where the person's joints are in a picture (optional): Google's BlazePose models run with Google's LiteRT runtime.

The models are the two inside MediaPipe's Pose Landmarker (full) file, pose_landmarker_full.task (a zip; Apache-2.0 by its model
card, "BlazePose GHUM 3D"): a person detector and a landmark model. MediaPipe itself is not used (its library reports usage to
Google); its pipeline is done here instead, the way MediaPipe documents it:

  1. DETECT     the picture fitted into 224 x 224 (kept in proportion, padded), values -1..1; the detector's 2254 boxes
                (SSD anchors: strides 8, 16, 32, 32, 32; two anchors a place) decoded, the best one taken. Its first two
                key points are the middle of the hips and a point on the circle around the whole body.
  2. CROP       a square around the hips' middle, 2.5 times as wide as that circle's radius, turned so the body stands
                upright (the line from the hips' middle to the circle's point at 90 degrees), sampled into 256 x 256,
                values 0..1.
  3. LANDMARKS  the landmark model's 39 points (the first 33 are the body's, LANDMARKS) back in the picture's pixels, each with
                its visibility (0..1).

setup.cmd / setup.sh install it on request: ai-edge-litert (Apache-2.0) with pip --no-deps and flatbuffers, and the model file
into model\\pose (h9modelgen.py --fetch-pose; mg/pose_files.json gives its size and hash). Processor only; no network.
ASCII only.
"""
from __future__ import annotations

import importlib.util
import json
import math
import zipfile
from pathlib import Path

import numpy as np

from mg import paths

ROOT = paths.HERE / "model" / "pose"
MANIFEST = Path(__file__).resolve().parent / "pose_files.json"
TASK = "pose_landmarker_full.task"
LANDMARKS = ("nose", "left eye inner", "left eye", "left eye outer", "right eye inner", "right eye", "right eye outer",
             "left ear", "right ear", "mouth left", "mouth right", "left shoulder", "right shoulder", "left elbow",
             "right elbow", "left wrist", "right wrist", "left pinky", "right pinky", "left index", "right index",
             "left thumb", "right thumb", "left hip", "right hip", "left knee", "right knee", "left ankle", "right ankle",
             "left heel", "right heel", "left foot index", "right foot index")
SIZE_TEXT = "about 28 MB on disk (ai-edge-litert 18.6 MB with flatbuffers, the model file 9.4 MB)"
DETECT = 224
CROP = 256
_STATE = {}


def manifest() -> list:
    return json.loads(MANIFEST.read_text(encoding="ascii"))["files"]


def files_present() -> bool:
    from mg import fetch
    return fetch.present(ROOT, manifest())


def runtime_present() -> bool:
    return importlib.util.find_spec("ai_edge_litert") is not None


def available() -> bool:
    return runtime_present() and files_present()


def status() -> str:
    if available():
        return "installed (%s)" % ROOT
    bits = []
    if not runtime_present():
        bits.append("the LiteRT runtime (ai-edge-litert) is missing")
    if not files_present():
        bits.append("its model file is missing in %s (h9modelgen.py --fetch-pose)" % ROOT)
    return "not installed (%s); setup.cmd / setup.sh --with-pose installs it" % "; ".join(bits)


def fetch_files(log=print) -> bool:
    from mg import fetch
    return fetch.fetch_all(ROOT, manifest(), log)


def _interpreters():
    if "det" not in _STATE:
        paths.gentle()
        from ai_edge_litert.interpreter import Interpreter
        z = zipfile.ZipFile(str(ROOT / TASK))
        for key, name in (("det", "pose_detector.tflite"), ("lmk", "pose_landmarks_detector.tflite")):
            it = Interpreter(model_content=z.read(name), num_threads=4)
            it.allocate_tensors()
            _STATE[key] = it
        _STATE["anchors"] = _anchors()
    return _STATE["det"], _STATE["lmk"]


def _anchors() -> np.ndarray:
    """The detector's SSD anchors (centres, 0..1): strides 8, 16, 32, 32, 32, two a place, a layer's anchors per place
    together when layers share a stride."""
    strides = (8, 16, 32, 32, 32)
    out = []
    i = 0
    while i < len(strides):
        j = i
        while j < len(strides) and strides[j] == strides[i]:
            j += 1
        n = 2 * (j - i)
        fm = int(math.ceil(DETECT / float(strides[i])))
        for y in range(fm):
            for x in range(fm):
                for _ in range(n):
                    out.append(((x + 0.5) / fm, (y + 0.5) / fm))
        i = j
    return np.array(out)


def _sample(img, X, Y):
    """Bilinear samples of img (h, w, 3) float at pixel centres X, Y (any shape); outside: mid grey."""
    h, w = img.shape[:2]
    x = X - 0.5
    y = Y - 0.5
    x0 = np.floor(x).astype(np.int64)
    y0 = np.floor(y).astype(np.int64)
    fx, fy = (x - x0)[..., None], (y - y0)[..., None]
    out = np.zeros(X.shape + (3,))
    for dx, wx in ((0, 1 - fx), (1, fx)):
        for dy, wy in ((0, 1 - fy), (1, fy)):
            xi, yi = x0 + dx, y0 + dy
            ok = (xi >= 0) & (xi < w) & (yi >= 0) & (yi < h)
            v = np.where(ok[..., None], img[np.clip(yi, 0, h - 1), np.clip(xi, 0, w - 1)], 0.5)
            out += wx * wy * v
    return out


def _sigmoid(x):
    return 1.0 / (1.0 + np.exp(-np.asarray(x, dtype=np.float64)))


def detect(rgb: np.ndarray):
    """(score, hips' middle (2,), the body circle's point (2,)) in the picture's pixels, or None."""
    det, _ = _interpreters()
    img = rgb.astype(np.float64) / 255.0
    h, w = img.shape[:2]
    k = DETECT / float(max(h, w))
    ox, oy = (DETECT - w * k) / 2.0, (DETECT - h * k) / 2.0
    u = np.arange(DETECT) + 0.5
    X, Y = np.meshgrid((u - ox) / k, (u - oy) / k)
    inp = (_sample(img, X, Y) * 2.0 - 1.0).astype(np.float32)[None]
    det.set_tensor(det.get_input_details()[0]["index"], inp)
    det.invoke()
    outs = {d["name"]: det.get_tensor(d["index"]) for d in det.get_output_details()}
    raw = outs["Identity"][0]
    score = _sigmoid(np.clip(outs["Identity_1"][0, :, 0], -100, 100))
    i = int(np.argmax(score))
    if score[i] < 0.3:
        return None
    a = _STATE["anchors"][i]
    kp = raw[i, 4:12].reshape(4, 2) / DETECT + a
    pts = kp * DETECT
    pts = np.stack([(pts[:, 0] - ox) / k, (pts[:, 1] - oy) / k], axis=1)
    return float(score[i]), pts[0], pts[1]


def landmarks(rgb: np.ndarray):
    """The person's 33 joints in the picture (rgb (h, w, 3) uint8): (33, 4) x, y (pixels), visibility, presence (0..1); or None."""
    d = detect(rgb)
    if d is None:
        return None
    _, c, p = d
    _, lmk = _interpreters()
    r = float(np.hypot(*(p - c)))
    side = 2.5 * r
    rot = math.radians(90.0) - math.atan2(-(p[1] - c[1]), p[0] - c[0])
    rot = (rot + math.pi) % (2 * math.pi) - math.pi
    cs, sn = math.cos(rot), math.sin(rot)
    u = (np.arange(CROP) + 0.5) / CROP - 0.5
    U, V = np.meshgrid(u * side, u * side)
    X = c[0] + cs * U - sn * V
    Y = c[1] + sn * U + cs * V
    inp = _sample(rgb.astype(np.float64) / 255.0, X, Y).astype(np.float32)[None]
    lmk.set_tensor(lmk.get_input_details()[0]["index"], inp)
    lmk.invoke()
    outs = {o["name"]: lmk.get_tensor(o["index"]) for o in lmk.get_output_details()}
    flag = float(outs["Identity_1"][0, 0])
    if not 0.0 <= flag <= 1.0:
        flag = float(_sigmoid(flag))
    if flag < 0.3:                      # the landmark model's own "a person is here"
        return None
    L = outs["Identity"][0].reshape(39, 5)[:33]
    du = (L[:, 0] / CROP - 0.5) * side
    dv = (L[:, 1] / CROP - 0.5) * side
    x = c[0] + cs * du - sn * dv
    y = c[1] + sn * du + cs * dv
    return np.stack([x, y, _sigmoid(L[:, 3]), _sigmoid(L[:, 4])], axis=1)
