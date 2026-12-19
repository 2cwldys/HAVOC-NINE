#!/usr/bin/env python3
"""Checks that a model with more attachments than an entity has slots cannot close the game.

    python check_attachments.py [models folder]

cl_entity_t has four attachment slots (common/cl_entity.h, attachment[4]). The SDK's CStudioModelRenderer::StudioCalcAttachments ended
the process with exit(-1) for a model with more than four, and Strategy's vehicles have 8 to 15 (the rest are the server's: seats,
eyes, fx points): the first client to draw a truck closed at once, and the crash report named easy_http_amxx.dll, whose teardown
at that exit was where the process faulted (2026-12-18, h9_st_rustwater).

FAILS (exit 1) when StudioCalcAttachments calls exit, abort or Sys_Error, or when its loop does not stop at four. Then lists the
shipped models with more than four attachments (H9XASH\\ts\\models by default), which the client must draw without them.
"""
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
CL = os.path.abspath(os.path.join(HERE, ".."))
ROOT = os.path.abspath(os.path.join(CL, "..", ".."))
MODELS = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "H9XASH", "ts", "models")


def strip_comments(s):
    s = re.sub(r"/\*.*?\*/", "", s, flags=re.S)
    return re.sub(r"//[^\n]*", "", s)


def body(text, name):
    m = re.search(r"void\s+CStudioModelRenderer::" + name + r"\s*\(\s*\)\s*\{", text)
    if not m:
        return None
    i, depth = m.end() - 1, 0
    for j in range(i, len(text)):
        depth += {"{": 1, "}": -1}.get(text[j], 0)
        if depth == 0:
            return text[i:j + 1]
    return None


src = strip_comments(open(os.path.join(CL, "StudioModelRenderer.cpp"), encoding="utf-8", errors="replace").read())
fn = body(src, "StudioCalcAttachments")
bad = []
if fn is None:
    bad.append("StudioCalcAttachments not found in StudioModelRenderer.cpp")
else:
    for call in ("exit", "abort", "Sys_Error"):
        if re.search(r"\b" + call + r"\s*\(", fn):
            bad.append("StudioCalcAttachments calls %s(): a model with more than four attachments closes the game" % call)
    # the loop that writes m_pCurrentEntity->attachment[i] must be bounded by four, not by numattachments alone
    loop = re.search(r"for\s*\(([^;]*);([^;]*);", fn)
    if not loop or ("numattachments" in loop.group(2) and "4" not in loop.group(2)):
        bound = re.search(r"(\w+)\s*=\s*[^;]*numattachments[^;]*\?[^;]*4[^;]*;", fn) or re.search(r"(\w+)\s*=\s*[^;]*\b4\b[^;]*numattachments[^;]*;", fn)
        if not (loop and bound and re.search(r"\b" + bound.group(1) + r"\b", loop.group(2))):
            bad.append("StudioCalcAttachments' loop is not held to the entity's four attachment slots")

many = []
for dirpath, _, files in os.walk(MODELS):
    for f in files:
        if not f.lower().endswith(".mdl"):
            continue
        p = os.path.join(dirpath, f)
        with open(p, "rb") as h:
            head = h.read(0xd8)
        if len(head) < 0xd8 or head[:4] != b"IDST":
            continue  # a sequence group, a texture file or a git-lfs pointer
        n = struct.unpack_from("<i", head, 0xd4)[0]
        if n > 4:
            many.append((n, os.path.relpath(p, MODELS)))

for n, p in sorted(many, reverse=True):
    print("  %2d attachments  %s" % (n, p))
print("%d model(s) with more than four attachments under %s" % (len(many), MODELS))
for b in bad:
    print("FAIL " + b)
print("PASS" if not bad else "FAILED")
sys.exit(1 if bad else 0)
