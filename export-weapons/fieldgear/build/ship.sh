#!/bin/bash
# ship.sh: builds the frag, the sabre and the trench knife, copies them into the game's folders, makes their team hands (modelling/team-hands.mjs)
# and writes the size and hash of each first-person model into the client's list of stock files (reTS/cl_dll/h9_ownweapons.cpp). GPL-3.0-or-later.
set -e
cd "$(dirname "$0")/../../.."
node export-weapons/fieldgear/build/models.mjs
for d in H9XASH/ts xash3d-h9-patches/overlay/ts; do
  mkdir -p $d/sound/h9/frag; cp export-weapons/fieldgear/ts/models/h9/*.mdl $d/models/h9/; cp export-weapons/fieldgear/ts/sound/h9/frag/*.wav $d/sound/h9/frag/
done
TS_MODELS="$(pwd -W 2>/dev/null || pwd)/H9XASH/ts/models" node modelling/team-hands.mjs --only v_frag,v_saber,v_trenchknife | tail -1
rm -f H9XASH/ts/models/matchmode/prole*/h9/v_{frag,saber,trenchknife}.mdl   # a roleplay map's, where these are not
git checkout -q -- modelling/out/team-hands/report.txt
python - <<'P'
import re
p='reTS/cl_dll/h9_ownweapons.cpp'; s=open(p,encoding='utf-8',newline='').read()
for g in ('frag','saber','trenchknife'):
    d=open(f'H9XASH/ts/models/h9/v_{g}.mdl','rb').read(); h=0xcbf29ce484222325
    for b in d: h=((h^b)*0x100000001b3)&(2**64-1)
    s,n=re.subn(r'(h9/v_'+g+r'\.mdl", )\d+, 0x[0-9A-F]+ULL',lambda m:f'{m[1]}{len(d)}, 0x{h:016X}ULL',s); assert n==1
open(p,'w',encoding='utf-8',newline='').write(s)
P
