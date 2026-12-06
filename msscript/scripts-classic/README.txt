Master Sword Classic's own scripts, unchanged: only the 45 that msscript's scripts include or name (their bases,
effects, projectiles and the items of the starting stock). msscript/scripts (ours) is searched first, so a script
changed for HAVOC 9 lives there and the original stays here.

Where they come from: the scripts Master Sword Classic installs in its msc/sc.dll, unpacked by the owner's msr-web
tools (tools/scdll.py) and copied here byte for byte on 2026-12-06. Classic's scripts are published as
MSRevive/MSCScripts. They are not ours.

Licence: MSRevive/MSCScripts carries no licence yet. They are in this repository by the owner's decision, with that
stated in LICENSE.md, until MSRevive adds one; if they must go, delete this folder and point MSSCRIPT_SCRIPT_DIRS
(msscript/paths.mjs) at a checkout of Classic's scripts instead: the package, the harness and the tests read them
from there just the same.
