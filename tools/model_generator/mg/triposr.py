"""TripoSR (optional): a 3D guess of the body from the front picture, on the CPU.

TripoSR (VAST AI Research and Stability AI, MIT licence, code and weights) turns one picture into a density field. setup.cmd /
setup.sh install it on request: CPU torch and a few small packages into the tool's .venv, and TripoSR's code (at a pinned
commit), its weights and two configs into model\\triposr (h9modelgen.py --fetch-triposr; mg/triposr_files.json lists every file
with its size and hash). Nothing of it is in the repository.

TripoSR's code imports a few packages this tool does not install (transformers for its image encoder, huggingface_hub, trimesh,
imageio, rembg, torchmcubes). They are replaced here before its code is imported:
  - the image encoder (a ViT-B/16, DINO's shape) is written below and takes its weights from TripoSR's own checkpoint;
  - huggingface_hub answers with the files in model\\triposr;
  - the others are empty: the parts of TripoSR that use them (its mesh export, its cut-out, videos) are not called. The surface
    is made by this tool from the density field (carve.surface_nets), the cut-out is the BMP Generator's.

The density comes back on a grid in TripoSR's own frame; carve.fuse puts it in the carving's frame and cuts it to the views.
Runs at below-normal priority on 4 threads (paths.gentle); on the graphics card when setup installed the CUDA build of torch,
capped at GPU_SHARE of the card's memory.
ASCII only.
"""
from __future__ import annotations

import importlib.machinery
import json
import math
import os
import sys
import time
import types
from pathlib import Path

import numpy as np

from mg import paths

ROOT = paths.HERE / "model" / "triposr"
MANIFEST = Path(__file__).resolve().parent / "triposr_files.json"
RADIUS = 0.87          # TripoSR's box: (-RADIUS, RADIUS) on every axis
THRESHOLD = 25.0       # TripoSR's own surface level of the density
RESOLUTION = 256
PACKAGES = ("torch", "einops", "omegaconf", "yaml")
SIZE_TEXT = "about 3.0 GB on disk (CPU torch and its packages about 1.3 GB, TripoSR's weights 1.7 GB)"


def manifest() -> list:
    return json.loads(MANIFEST.read_text(encoding="ascii"))["files"]


def missing_packages() -> list:
    import importlib.util
    return [p for p in PACKAGES if importlib.util.find_spec(p) is None]


def files_present() -> bool:
    from mg import fetch
    return fetch.present(ROOT, manifest())


def status() -> str:
    miss = missing_packages()
    have = files_present()
    if not miss and have:
        return "installed (%s)" % ROOT
    parts = []
    if miss:
        parts.append("packages missing: " + ", ".join(miss))
    if not have:
        parts.append("files missing in %s (h9modelgen.py --fetch-triposr)" % ROOT)
    return "not installed (%s); setup.cmd / setup.sh --with-triposr installs it" % "; ".join(parts)


def available() -> bool:
    return not missing_packages() and files_present()


def fetch_files(log=print) -> bool:
    from mg import fetch
    return fetch.fetch_all(ROOT, manifest(), log)


# ---- stand-ins for the packages TripoSR imports and this tool does not install ---------------------------------------------------
def _module(name: str, package: bool = False, **attrs):
    m = types.ModuleType(name)
    m.__spec__ = importlib.machinery.ModuleSpec(name, None, is_package=package)
    if package:
        m.__path__ = []
    for k, v in attrs.items():
        setattr(m, k, v)
    sys.modules[name] = m
    return m


def _hf_hub_download(repo_id: str = "", filename: str = "", **_kw) -> str:
    sub = {"facebook/dino-vitb16": "weights/dino-vitb16", "stabilityai/TripoSR": "weights"}.get(repo_id)
    if sub is None:
        raise FileNotFoundError("TripoSR asked for %s/%s, which is not part of model\\triposr" % (repo_id, filename))
    p = ROOT / sub / filename
    if not p.is_file():
        raise FileNotFoundError("%s is missing: run h9modelgen.py --fetch-triposr" % p)
    return str(p)


def _vit_classes():
    """A ViT-B/16 laid out like transformers' ViTModel (the same parameter names, so TripoSR's checkpoint loads into it), with
    the position table resized to the picture as transformers 4.35 does it (TripoSR's pinned version)."""
    import torch
    from torch import nn
    import torch.nn.functional as F

    class ViTConfig:
        def __init__(self, **kw):
            self.hidden_size = 768
            self.num_hidden_layers = 12
            self.num_attention_heads = 12
            self.intermediate_size = 3072
            self.image_size = 224
            self.patch_size = 16
            self.num_channels = 3
            self.layer_norm_eps = 1e-12
            self.__dict__.update(kw)

        @classmethod
        def from_pretrained(cls, path, **_kw):
            return cls(**json.loads(Path(path).read_text(encoding="utf-8")))

    class PatchEmbeddings(nn.Module):
        def __init__(self, c):
            super().__init__()
            self.projection = nn.Conv2d(c.num_channels, c.hidden_size, kernel_size=c.patch_size, stride=c.patch_size)

        def forward(self, x):
            return self.projection(x).flatten(2).transpose(1, 2)

    class Embeddings(nn.Module):
        def __init__(self, c):
            super().__init__()
            self.c = c
            n = (c.image_size // c.patch_size) ** 2
            self.cls_token = nn.Parameter(torch.zeros(1, 1, c.hidden_size))
            self.position_embeddings = nn.Parameter(torch.zeros(1, n + 1, c.hidden_size))
            self.patch_embeddings = PatchEmbeddings(c)

        def _positions(self, emb, h, w):
            n = emb.shape[1] - 1
            m = self.position_embeddings.shape[1] - 1
            if n == m and h == w:
                return self.position_embeddings
            cls_pos = self.position_embeddings[:, 0]
            patch = self.position_embeddings[:, 1:]
            dim = emb.shape[-1]
            h0, w0 = h // self.c.patch_size + 0.1, w // self.c.patch_size + 0.1
            side = int(math.sqrt(m))
            patch = patch.reshape(1, side, side, dim).permute(0, 3, 1, 2)
            patch = F.interpolate(patch, scale_factor=(h0 / math.sqrt(m), w0 / math.sqrt(m)), mode="bicubic", align_corners=False)
            patch = patch.permute(0, 2, 3, 1).reshape(1, -1, dim)
            return torch.cat((cls_pos.unsqueeze(0), patch), dim=1)

        def forward(self, x, interpolate_pos_encoding=False):
            b, _, h, w = x.shape
            emb = self.patch_embeddings(x)
            emb = torch.cat((self.cls_token.expand(b, -1, -1), emb), dim=1)
            return emb + self._positions(emb, h, w)

    class SelfAttention(nn.Module):
        def __init__(self, c):
            super().__init__()
            self.heads = c.num_attention_heads
            self.query = nn.Linear(c.hidden_size, c.hidden_size)
            self.key = nn.Linear(c.hidden_size, c.hidden_size)
            self.value = nn.Linear(c.hidden_size, c.hidden_size)

        def forward(self, x):
            b, n, d = x.shape
            q, k, v = (t(x).view(b, n, self.heads, d // self.heads).transpose(1, 2) for t in (self.query, self.key, self.value))
            return F.scaled_dot_product_attention(q, k, v).transpose(1, 2).reshape(b, n, d)

    class Dense(nn.Module):
        def __init__(self, i, o):
            super().__init__()
            self.dense = nn.Linear(i, o)

    class Attention(nn.Module):
        def __init__(self, c):
            super().__init__()
            self.attention = SelfAttention(c)
            self.output = Dense(c.hidden_size, c.hidden_size)

        def forward(self, x):
            return self.output.dense(self.attention(x))

    class Layer(nn.Module):
        def __init__(self, c):
            super().__init__()
            self.attention = Attention(c)
            self.intermediate = Dense(c.hidden_size, c.intermediate_size)
            self.output = Dense(c.intermediate_size, c.hidden_size)
            self.layernorm_before = nn.LayerNorm(c.hidden_size, eps=c.layer_norm_eps)
            self.layernorm_after = nn.LayerNorm(c.hidden_size, eps=c.layer_norm_eps)

        def forward(self, x):
            x = x + self.attention(self.layernorm_before(x))
            return x + self.output.dense(F.gelu(self.intermediate.dense(self.layernorm_after(x))))

    class Encoder(nn.Module):
        def __init__(self, c):
            super().__init__()
            self.layer = nn.ModuleList([Layer(c) for _ in range(c.num_hidden_layers)])
            self.gradient_checkpointing = False

        def forward(self, x):
            for blk in self.layer:
                x = blk(x)
            return x

    class Output:
        def __init__(self, last, pooled):
            self.last_hidden_state, self.pooler_output = last, pooled

    class ViTModel(nn.Module):
        config_class = ViTConfig

        def __init__(self, config, add_pooling_layer=True):
            super().__init__()
            self.config = config
            self.embeddings = Embeddings(config)
            self.encoder = Encoder(config)
            self.layernorm = nn.LayerNorm(config.hidden_size, eps=config.layer_norm_eps)
            self.pooler = Dense(config.hidden_size, config.hidden_size) if add_pooling_layer else None

        def forward(self, pixel_values, interpolate_pos_encoding=False, **_kw):
            x = self.layernorm(self.encoder(self.embeddings(pixel_values, interpolate_pos_encoding)))
            pooled = torch.tanh(self.pooler.dense(x[:, 0])) if self.pooler is not None else None
            return Output(x, pooled)

    return ViTConfig, ViTModel


def _install_stand_ins():
    if "tsr" in sys.modules:
        return
    for name in ("trimesh", "imageio", "rembg", "torchmcubes"):
        if name not in sys.modules:
            _module(name, Trimesh=None, marching_cubes=None, new_session=None, remove=None)
    _module("huggingface_hub", hf_hub_download=_hf_hub_download)
    ViTConfig, ViTModel = _vit_classes()
    _module("transformers", package=True)
    _module("transformers.models", package=True)
    _module("transformers.models.vit", package=True)
    _module("transformers.models.vit.modeling_vit", ViTModel=ViTModel, ViTConfig=ViTConfig)
    code = str(ROOT / "code")
    if code not in sys.path:
        sys.path.insert(0, code)


# ---- running it ----------------------------------------------------------------------------------------------------------------------
def peak_memory_gb() -> float:
    """The process's peak working set in GB (Windows), or its peak resident size (Linux / macOS)."""
    try:
        if os.name == "nt":
            import ctypes
            from ctypes import wintypes

            class PMC(ctypes.Structure):
                _fields_ = [("cb", wintypes.DWORD), ("PageFaultCount", wintypes.DWORD),
                            ("PeakWorkingSetSize", ctypes.c_size_t), ("WorkingSetSize", ctypes.c_size_t),
                            ("QuotaPeakPagedPoolUsage", ctypes.c_size_t), ("QuotaPagedPoolUsage", ctypes.c_size_t),
                            ("QuotaPeakNonPagedPoolUsage", ctypes.c_size_t), ("QuotaNonPagedPoolUsage", ctypes.c_size_t),
                            ("PagefileUsage", ctypes.c_size_t), ("PeakPagefileUsage", ctypes.c_size_t)]
            c = PMC()
            c.cb = ctypes.sizeof(PMC)
            k = ctypes.WinDLL("kernel32")
            k.GetCurrentProcess.restype = wintypes.HANDLE
            ps = ctypes.WinDLL("psapi")
            ps.GetProcessMemoryInfo.argtypes = [wintypes.HANDLE, ctypes.POINTER(PMC), wintypes.DWORD]
            if ps.GetProcessMemoryInfo(k.GetCurrentProcess(), ctypes.byref(c), c.cb):
                return c.PeakWorkingSetSize / 1e9
        import resource
        r = resource.getrusage(resource.RUSAGE_SELF).ru_maxrss
        return r / (1e9 if sys.platform == "darwin" else 1e6)
    except Exception:  # noqa: BLE001
        return 0.0


def prepare(rgb: np.ndarray, alpha: np.ndarray, ratio: float = 0.85, bg=(0.5, 0.5, 0.5)) -> np.ndarray:
    """The picture as TripoSR's run.py hands it over: the figure centred in a square, ratio of its side, on a plain backdrop
    (mid grey, TripoSR's own; or bg); float 0..1."""
    m = alpha > 0.5
    ys, xs = np.nonzero(m)
    y1, y2, x1, x2 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
    rgba = np.concatenate([rgb[y1:y2, x1:x2].astype(np.float32) / 255.0, alpha[y1:y2, x1:x2, None].astype(np.float32)], axis=2)
    side = max(rgba.shape[0], rgba.shape[1])
    big = int(side / ratio)
    out = np.zeros((big, big, 4), np.float32)
    oy, ox = (big - rgba.shape[0]) // 2, (big - rgba.shape[1]) // 2
    out[oy:oy + rgba.shape[0], ox:ox + rgba.shape[1]] = rgba
    a = out[..., 3:4]
    return out[..., :3] * a + (1.0 - a) * np.asarray(bg, np.float32)


BACKDROPS = (("grey", (0.5, 0.5, 0.5)), ("white", (1.0, 1.0, 1.0)), ("black", (0.0, 0.0, 0.0)))
LOUD = (("magenta", (1.0, 0.0, 1.0)), ("green", (0.0, 1.0, 0.0)), ("blue", (0.0, 0.45, 1.0)), ("orange", (1.0, 0.55, 0.0)))


def backdrops(rgb: np.ndarray, alpha: np.ndarray, n: int = 4) -> list:
    """[(name, colour)]: TripoSR's own mid grey first, then white and black, then the loud colour farthest from any of the
    figure's main colours (so the outline stands out in at least one), n in all."""
    fig = rgb[alpha > 0.5].astype(np.float64) / 255.0
    if len(fig) > 20000:
        fig = fig[np.random.default_rng(0).choice(len(fig), 20000, replace=False)]
    far = max(LOUD, key=lambda kv: float(np.percentile(np.linalg.norm(fig - np.asarray(kv[1]), axis=1), 5)))
    return (list(BACKDROPS) + [far])[:max(1, n)]
class Guess:
    """TripoSR's density on a res^3 grid: density[i, j, k] at (xs[i], xs[j], xs[k]), xs = linspace(-RADIUS, RADIUS, res), in
    TripoSR's own frame."""

    def __init__(self, density, res, seconds, memory_gb, picture):
        self.density, self.res, self.seconds, self.memory_gb, self.picture = density, res, seconds, memory_gb, picture

    @property
    def xs(self):
        return np.linspace(-RADIUS, RADIUS, self.res)

    def inside(self):
        return self.density > THRESHOLD


GPU_SHARE = 0.5        # the most of the graphics card's memory this process may take (torch's own cap, set before anything
                       # is loaded): 4 GB of an 8 GB card, the rest stays the desktop's


DEVICES = ("auto", "gpu", "cpu")


def _device(want, log):
    """cuda or cpu for --device want: auto takes the graphics card when a CUDA build of torch finds one (the memory cap set),
    else the processor; gpu takes the card or fails; cpu takes the processor."""
    import torch
    want = (want or "auto").lower()
    if want not in DEVICES:
        raise ValueError("--device is auto, gpu or cpu (given: %s)" % want)
    if want != "cpu" and torch.cuda.is_available():
        torch.cuda.set_per_process_memory_fraction(GPU_SHARE, 0)
        torch.cuda.reset_peak_memory_stats(0)
        total = torch.cuda.get_device_properties(0).total_memory / 1e9
        log("triposr: graphics card %s, %.1f GB; this process may take at most %.1f GB of it"
            % (torch.cuda.get_device_name(0), total, total * GPU_SHARE))
        return "cuda"
    if want == "gpu":
        raise RuntimeError("--device gpu: torch finds no CUDA card (no NVIDIA card, or the CPU build of torch: setup.cmd "
                           "--with-triposr installs the CUDA build when it finds a card)")
    if want == "auto":
        log("triposr: no CUDA card (or the CPU build of torch): on the processor")
    return "cpu"


def _density(model, codes, resolution, device, chunk):
    import torch
    xs = torch.linspace(-RADIUS, RADIUS, resolution)
    out = np.empty((resolution, resolution, resolution), np.float32)
    gy, gz = torch.meshgrid(xs, xs, indexing="ij")
    yz = torch.stack([gy.reshape(-1), gz.reshape(-1)], dim=1).to(device)
    step = max(1, chunk // (resolution * resolution))
    for i0 in range(0, resolution, step):
        i1 = min(resolution, i0 + step)
        px = xs[i0:i1].to(device).repeat_interleave(len(yz))[:, None]
        pos = torch.cat([px, yz.repeat(i1 - i0, 1)], dim=1)
        d = model.renderer.query_triplane(model.decoder, pos, codes[0])["density_act"]
        out[i0:i1] = d.float().reshape(i1 - i0, resolution, resolution).cpu().numpy()
    return out


_MODEL = []


def _load():
    """TripoSR's model, loaded once a process (kept on the processor between runs; a run moves it to the card and back)."""
    if _MODEL:
        return _MODEL[0]
    import torch
    _install_stand_ins()
    from omegaconf import OmegaConf
    from tsr.system import TSR
    cfg = OmegaConf.load(str(ROOT / "weights" / "config.yaml"))
    OmegaConf.resolve(cfg)
    model = TSR(cfg)
    state = torch.load(str(ROOT / "weights" / "model.ckpt"), map_location="cpu", weights_only=True)
    model.load_state_dict(state)
    del state
    model.eval()
    _MODEL.append(model)
    return model


def run(rgb: np.ndarray, alpha: np.ndarray, resolution: int = RESOLUTION, log=print, device: str = "auto",
        backgrounds: int = 1) -> Guess:
    """TripoSR on one picture (the front view's crop and alpha): its density field at `resolution` per side. On the graphics
    card when a CUDA build of torch finds one (at most GPU_SHARE of its memory, half precision where TripoSR's numbers allow
    it), else on the processor; when the card runs out of its share or fails, on the processor again, said in the log
    (device "auto"; "gpu" fails instead, "cpu" never tries the card).
    backgrounds > 1: the figure on that many backdrops (backdrops()), TripoSR on each in turn, and the guess is the median
    of their densities: a voxel is inside where most runs have it."""
    if not available():
        raise RuntimeError("TripoSR is " + status())
    paths.gentle()
    import torch
    torch.set_num_threads(int(os.environ.get("OMP_NUM_THREADS", "4") or 4))
    asked = device
    device = _device(asked, log)
    t0 = time.time()
    model = _load()
    bds = backdrops(rgb, alpha, backgrounds) if backgrounds > 1 else [BACKDROPS[0]]
    pictures = [prepare(rgb, alpha, bg=c) for _, c in bds]
    gpu_peak = 0.0
    outs = None
    t1 = time.time()
    if device == "cuda":
        try:
            model.to("cuda")
            log("triposr: model loaded in %.1f s (graphics card; processor %d threads, %s priority)"
                % (time.time() - t0, torch.get_num_threads(), paths.priority()))
            outs = []
            for (name, _), pic in zip(bds, pictures):
                t1 = time.time()
                with torch.no_grad(), torch.autocast("cuda", dtype=torch.float16):
                    codes = model([pic], device="cuda")
                    torch.cuda.empty_cache()
                    outs.append(_density(model, codes.float(), resolution, "cuda", 1 << 18))
                    del codes
                torch.cuda.empty_cache()
                log("triposr: on %s, %.1f s" % (name, time.time() - t1))
            gpu_peak = torch.cuda.max_memory_allocated(0) / 1e9
        except Exception as e:  # noqa: BLE001
            if asked == "gpu":
                raise
            if isinstance(e, torch.cuda.OutOfMemoryError):
                log("triposr: the graphics card's share (%.0f%%) was not enough: on the processor instead" % (100 * GPU_SHARE))
            else:
                log("triposr: the graphics card failed (%s): on the processor instead" % str(e).splitlines()[0][:200])
            outs = None
        finally:
            model.to("cpu")
            torch.cuda.empty_cache()
    if outs is None:
        device = "cpu"
        log("triposr: model loaded in %.1f s (CPU, %d threads, %s priority)" % (time.time() - t0, torch.get_num_threads(), paths.priority()))
        outs = []
        for (name, _), pic in zip(bds, pictures):
            t1 = time.time()
            with torch.no_grad():
                codes = model([pic], device="cpu")
                outs.append(_density(model, codes, resolution, "cpu", 1 << 18))
            log("triposr: on %s, %.1f s" % (name, time.time() - t1))
    if len(outs) == 1:
        out = outs[0]
    else:
        ins = [int((o > THRESHOLD).sum()) for o in outs]
        # TripoSR was taught on a grey backdrop: on another it sometimes takes the backdrop for part of the figure (a slab many
        # times the figure's volume). A run whose volume is far from the grey run's is left out.
        keep = [i for i, n in enumerate(ins) if 0.6 * ins[0] <= n <= 1.6 * ins[0]]
        out = np.median(np.stack([outs[i] for i in keep]), axis=0).astype(np.float32)
        log("triposr: %d backdrops (%s): inside %s voxels; kept %s; most agree on %d"
            % (len(outs), ", ".join(n for n, _ in bds), ", ".join(str(n) for n in ins), ", ".join(bds[i][0] for i in keep),
               int((out > THRESHOLD).sum())))
        bds = [bds[i] for i in keep]
    del outs
    t3 = time.time()
    mem = peak_memory_gb()
    log("triposr: %d^3 grid on the %s; %.1f%% of the box inside; peak memory %.1f GB%s; total %.1f s"
        % (resolution, "graphics card" if device == "cuda" else "processor", 100.0 * float((out > THRESHOLD).mean()), mem,
           ", on the card %.2f GB" % gpu_peak if device == "cuda" else "", t3 - t0))
    g = Guess(out, resolution, t3 - t0, mem, pictures[0])
    g.device, g.gpu_peak_gb, g.backdrops = device, gpu_peak, [n for n, _ in bds]
    return g
