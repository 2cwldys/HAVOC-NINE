"""sprites/h9_ctxglow.spr, the soft round light of the contextual animations: one grey picture, added and coloured by the client (cl_dll/h9_ctxanim.cpp)."""
import struct, sys
N = 64
px = bytearray()
for y in range(N):
    for x in range(N):
        r = ((x - N / 2 + .5) ** 2 + (y - N / 2 + .5) ** 2) ** .5 / (N / 2 - 1)
        px.append(int(round(255 * max(0., 1 - r) ** 2)))
head = b'IDSP' + struct.pack('<iiifiiifi', 2, 2, 1, N * .7071, N, N, 1, 0., 1)  # version 2, always facing the eye, additive
pal = struct.pack('<h', 256) + bytes(v for i in range(256) for v in (i, i, i))
frame = struct.pack('<iiiii', 0, -N // 2, N // 2, N, N)
open(sys.argv[1], 'wb').write(head + pal + frame + bytes(px))
