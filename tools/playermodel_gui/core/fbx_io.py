"""Reads an Autodesk FBX file (binary, any version from 6100 to 7700, and the plain text form) with no library.

What comes out is one SourceMesh: every mesh of the file, each placed by its model transforms, triangulated, with a picture for it.
When the file has several materials with pictures they are packed into one atlas (a GoldSrc model has one picture per mesh and
this program writes one picture per weapon). The up axis in the file's global settings is honoured so the mesh stands Z up.
ASCII only.
"""
from __future__ import annotations

import os
import re
import struct
import zlib

import numpy as np
from PIL import Image

from .meshy_io import SourceMesh, flatten_alpha, y_up_to_z_up

MAGIC = b"Kaydara FBX Binary  \x00"


class Node:
    __slots__ = ("name", "props", "kids")

    def __init__(self, name):
        self.name, self.props, self.kids = name, [], []

    def find(self, name):
        for k in self.kids:
            if k.name == name:
                return k
        return None

    def all(self, name):
        return [k for k in self.kids if k.name == name]

    def arr(self, name, default=None):
        k = self.find(name)
        return k.props[0] if k is not None and k.props else default


def _read_prop(d, p):
    t = chr(d[p])
    p += 1
    if t == "Y":
        return struct.unpack_from("<h", d, p)[0], p + 2
    if t == "C":
        return d[p] != 0, p + 1
    if t == "I":
        return struct.unpack_from("<i", d, p)[0], p + 4
    if t == "F":
        return struct.unpack_from("<f", d, p)[0], p + 4
    if t == "D":
        return struct.unpack_from("<d", d, p)[0], p + 8
    if t == "L":
        return struct.unpack_from("<q", d, p)[0], p + 8
    if t in "fdilb":
        n, enc, clen = struct.unpack_from("<3I", d, p)
        p += 12
        raw = d[p:p + clen]
        p += clen
        if enc == 1:
            raw = zlib.decompress(raw)
        dt = {"f": "<f4", "d": "<f8", "i": "<i4", "l": "<i8", "b": "u1"}[t]
        return np.frombuffer(raw, dtype=dt, count=n), p
    if t == "S":
        n = struct.unpack_from("<I", d, p)[0]
        return d[p + 4:p + 4 + n].decode("latin-1"), p + 4 + n
    if t == "R":
        n = struct.unpack_from("<I", d, p)[0]
        return bytes(d[p + 4:p + 4 + n]), p + 4 + n
    raise ValueError("unknown FBX property type %r" % t)


def _read_binary(d):
    ver = struct.unpack_from("<I", d, 23)[0]
    big = ver >= 7500
    hdr = 25 if big else 13
    root = Node("")

    def nodes(p, parent, end):
        while p < end:
            if big:
                eo, npr, plen, nl = struct.unpack_from("<QQQB", d, p)
                q = p + 25
            else:
                eo, npr, plen, nl = struct.unpack_from("<IIIB", d, p)
                q = p + 13
            if eo == 0:
                return p + hdr
            n = Node(d[q:q + nl].decode("latin-1"))
            q += nl
            pe = q + plen
            for _ in range(npr):
                v, q = _read_prop(d, q)
                n.props.append(v)
            q = pe
            if q < eo:
                q = nodes(q, n, eo)
            parent.kids.append(n)
            p = eo
        return p

    nodes(27, root, len(d))
    return root, ver


def _read_text(txt):
    root = Node("")
    stack = [root]
    tok = re.compile(r'\s*(?:(;[^\n]*)|("(?:[^"]*)")|([A-Za-z_][\w:|.]*:)|([{}])|(\*\d+)|([^\s,{}"]+)|(,))')
    # node lines look like  Name: prop, prop, {   with arrays as  a: 1,2,3
    pos = 0
    n = len(txt)
    cur = None
    while pos < n:
        m = tok.match(txt, pos)
        if not m or m.end() == pos:
            pos += 1
            continue
        pos = m.end()
        com, s, key, br, star, val, comma = m.groups()
        if com or comma or star:
            continue
        if key:
            if key == "a:":
                nums = []
                while pos < n:
                    m2 = re.compile(r"\s*(-?[\d.eE+\-]+)\s*(,?)").match(txt, pos)
                    if not m2:
                        break
                    nums.append(float(m2.group(1)))
                    pos = m2.end()
                cur.props.append(np.array(nums))
                continue
            cur = Node(key[:-1])
            stack[-1].kids.append(cur)
        elif br == "{":
            stack.append(cur)
        elif br == "}":
            if len(stack) > 1:
                stack.pop()
        elif cur is not None:
            if s is not None:
                cur.props.append(s[1:-1])
            else:
                try:
                    cur.props.append(int(val) if re.fullmatch(r"-?\d+", val) else float(val))
                except ValueError:
                    cur.props.append(val)
    # text arrays are stored under the array node as one numpy prop: hoist to the parent scalars
    return root, 7000


def parse(data: bytes) -> Node:
    if data.startswith(MAGIC):
        return _read_binary(data)[0]
    return _read_text(data.decode("latin-1"))[0]
