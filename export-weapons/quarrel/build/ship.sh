#!/bin/bash
# ship.sh: builds the launcher, copies it into the game's folders, makes its team hands (modelling/team-hands.mjs) and writes the size and hash
# of the first-person model into the client's list of stock files (reTS/cl_dll/h9_ownweapons.cpp). GPL-3.0-or-later.
set -e
cd "$(dirname "$0")/../../.."
node export-weapons/quarrel/build/models.mjs
node export-weapons/smartpistol/build/hudsprite.mjs export-weapons/quarrel/ts/models/h9/p_quarrel.mdl export-weapons/quarrel/ts/sprites/weapons/quarrel.spr
for d in H9XASH/ts xash3d-h9-patches/overlay/ts; do
  mkdir -p $d/sound/h9/quarrel; cp export-weapons/quarrel/ts/models/h9/*.mdl $d/models/h9/; cp export-weapons/quarrel/ts/sound/h9/quarrel/*.wav $d/sound/h9/quarrel/
  cp export-weapons/quarrel/ts/sprites/weapons/quarrel.spr $d/sprites/weapons/
done
TS_MODELS="$(pwd -W 2>/dev/null || pwd)/H9XASH/ts/models" node modelling/team-hands.mjs --only v_quarrel | tail -1
rm -f H9XASH/ts/models/matchmode/prole*/h9/v_quarrel.mdl   # a roleplay map's, where it is not
git checkout -q -- modelling/out/team-hands/report.txt
python - <<'P'
import re
p='reTS/cl_dll/h9_ownweapons.cpp'; s=open(p,encoding='utf-8',newline='').read()
d=open('H9XASH/ts/models/h9/v_quarrel.mdl','rb').read(); h=0xcbf29ce484222325
for b in d: h=((h^b)*0x100000001b3)&(2**64-1)
s,n=re.subn(r'(h9/v_quarrel\.mdl", )\d+, 0x[0-9A-F]+ULL',lambda m:f'{m[1]}{len(d)}, 0x{h:016X}ULL',s); assert n==1
open(p,'w',encoding='utf-8',newline='').write(s)
P
