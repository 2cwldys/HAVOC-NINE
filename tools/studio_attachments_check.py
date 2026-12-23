#!/usr/bin/env python3
"""studio_attachments_check.py -- a model with more attachments than an entity has slots must not close the game, nor lose an
attachment the client draws with (docs\\PITFALLS.txt, 1).

    python tools/studio_attachments_check.py [FOLDER_OR_MDL ...]     (default: H9XASH/ts/models)
    python tools/studio_attachments_check.py --self-test

cl_entity_t has four attachment slots (common/cl_entity.h, attachment[4]; the engine's, ref_gl's and client.dll's one struct). The
SDK's CStudioModelRenderer::StudioCalcAttachments ended the process with exit(-1) for a model with more than four, and Strategy's
vehicles have 8 to 15 (the server reads them all; the client keeps the first four): the first client to draw a truck closed at once,
and Windows named easy_http_amxx.dll, whose teardown at that exit was where the process faulted (2026-12-18, client.dll item 231).

FAILS (exit 1) when:
  1. reTS\\cl_dll\\StudioModelRenderer.cpp's StudioCalcAttachments calls exit, abort or Sys_Error, or its loop is not held to four;
  2. a model puts an attachment the client draws with (its name says muzzle, exhaust, flash, lens, light, smoke, flame, tracer,
     spark or eject) at number 4 or later, where the client never sees it.
Lists every model with more than four attachments and the names of those past the fourth (the server's alone). A git-lfs pointer
(a checkout without LFS) is skipped. Standard library only.
"""
import os
import re
import struct
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
RENDERER = os.path.join(ROOT, "reTS", "cl_dll", "StudioModelRenderer.cpp")
CLIENT_SLOTS = 4
HDR_NUMATTACH = 0xd4            # studiohdr_t.numattachments, attachmentindex follows
ATTACH_SIZE = 88                # mstudioattachment_t: name[32], type, bone, org[3], vectors[3][3]
CLIENT_WORDS = re.compile(r"muzzle|exhaust|flash|lens|light|smoke|flame|tracer|spark|eject", re.I)


def strip_comments(s):
    s = re.sub(r"/\*.*?\*/", "", s, flags=re.S)
    return re.sub(r"//[^\n]*", "", s)


def function_body(text, name):
    m = re.search(r"void\s+CStudioModelRenderer::" + name + r"\s*\(\s*\)\s*\{", text)
    if not m:
        return None
    i, depth = m.end() - 1, 0
    for j in range(i, len(text)):
        depth += {"{": 1, "}": -1}.get(text[j], 0)
        if depth == 0:
            return text[i:j + 1]
    return None


def check_renderer(text):
    """What is wrong with StudioCalcAttachments: a list of sentences, empty when it is right."""
    fn = function_body(strip_comments(text), "StudioCalcAttachments")
    if fn is None:
        return ["StudioCalcAttachments not found in StudioModelRenderer.cpp"]
    bad = []
    for call in ("exit", "abort", "Sys_Error"):
        if re.search(r"\b" + call + r"\s*\(", fn):
            bad.append("StudioCalcAttachments calls %s(): a model with more than four attachments closes the game" % call)
    loop = re.search(r"for\s*\(([^;]*);([^;]*);", fn)
    cond = loop.group(2) if loop else ""
    held = re.search(r"\b4\b", cond) and "numattachments" in cond
    if not held:
        bound = re.search(r"(\w+)\s*=[^;]*numattachments[^;]*\b4\b[^;]*;", fn) or re.search(r"(\w+)\s*=[^;]*\b4\b[^;]*numattachments[^;]*;", fn)
        held = bound and re.search(r"\b" + bound.group(1) + r"\b", cond)
    if not held:
        bad.append("StudioCalcAttachments' loop is not held to the entity's four attachment slots")
    return bad


def attachments(data):
    """The attachments' names of a studio model's bytes, or None for anything else (a texture or sequence file, an LFS pointer)."""
    if len(data) < HDR_NUMATTACH + 8 or data[:4] != b"IDST":
        return None
    n, index = struct.unpack_from("<ii", data, HDR_NUMATTACH)
    if n < 0 or index < 0 or index + n * ATTACH_SIZE > len(data):
        return None
    return [data[index + i * ATTACH_SIZE:index + i * ATTACH_SIZE + 32].split(b"\0")[0].decode("latin-1") for i in range(n)]


def check_model(names):
    """(the names past the client's slots, the ones of those the client would draw with)."""
    extra = names[CLIENT_SLOTS:]
    return extra, [x for x in extra if CLIENT_WORDS.search(x)]


def models(paths):
    for p in paths:
        if os.path.isfile(p):
            yield p
        else:
            for dirpath, _, files in os.walk(p):
                for f in sorted(files):
                    if f.lower().endswith(".mdl"):
                        yield os.path.join(dirpath, f)


def self_test():
    bad = 0

    def expect(name, got, want):
        nonlocal bad
        ok = got == want
        bad += not ok
        print("%-4s %s%s" % ("ok" if ok else "FAIL", name, "" if ok else " (got %r, expected %r)" % (got, want)))

    old = "void CStudioModelRenderer::StudioCalcAttachments()\n{\n\tif (m_pStudioHeader->numattachments > 4)\n\t{\n\t\texit(-1);\n\t}\n" \
          "\tfor (i = 0; i < m_pStudioHeader->numattachments; i++)\n\t\tVectorTransform(a, b, c);\n}\n"
    new = "void CStudioModelRenderer::StudioCalcAttachments()\n{\n\t// exit(-1) was here\n\tconst int count = m_pStudioHeader->numattachments < 4 ? " \
          "m_pStudioHeader->numattachments : 4;\n\tfor (i = 0; i < count; i++)\n\t\tVectorTransform(a, b, c);\n}\n"
    expect("the SDK's exit(-1) fails", len(check_renderer(old)), 2)
    expect("the loop held to four passes", check_renderer(new), [])

    def mdl(names):
        head = bytearray(0x100)
        head[:4] = b"IDST"
        struct.pack_into("<ii", head, HDR_NUMATTACH, len(names), len(head))
        body = b"".join(n.encode().ljust(32, b"\0") + bytes(ATTACH_SIZE - 32) for n in names)
        return bytes(head) + body

    truck = ["mg_muzzle", "exhaust", "gunner_eye", "driver_eye", "driver_seat", "gunner_seat", "fx_engine"]
    expect("server-only names past four pass", check_model(attachments(mdl(truck)))[1], [])
    expect("a muzzle past four fails", check_model(attachments(mdl(truck[:4] + ["seat", "commander_muzzle"])))[1], ["commander_muzzle"])
    expect("an LFS pointer is skipped", attachments(b"version https://git-lfs.github.com/spec/v1\n"), None)
    print("self-test: %s" % ("PASS" if not bad else "%d FAILED" % bad))
    return 1 if bad else 0


def main(argv):
    if "--self-test" in argv:
        return self_test()
    bad = []
    with open(RENDERER, encoding="utf-8", errors="replace") as h:
        bad += check_renderer(h.read())
    paths = [a for a in argv if not a.startswith("--")] or [os.path.join(ROOT, "H9XASH", "ts", "models")]
    many = skipped = 0
    for p in models(paths):
        with open(p, "rb") as h:
            names = attachments(h.read())
        if names is None:
            skipped += 1
            continue
        if len(names) <= CLIENT_SLOTS:
            continue
        many += 1
        extra, client = check_model(names)
        print("  %2d attachments  %s   server only: %s" % (len(names), os.path.relpath(p, ROOT), ", ".join(extra)))
        for x in client:
            bad.append("%s: attachment %d \"%s\" is one the client draws with, past its four slots: move it into the first four"
                       % (os.path.relpath(p, ROOT), names.index(x), x))
    print("%d model(s) with more than %d attachments (%d file(s) not studio models or LFS pointers)" % (many, CLIENT_SLOTS, skipped))
    for b in bad:
        print("FAIL " + b)
    print("PASS" if not bad else "FAILED")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
