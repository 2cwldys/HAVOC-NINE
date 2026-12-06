# Classic's client effects in HAVOC 9 (CS research, 2026-12-06)

Research only; the code paths are in the agent's report (kept here in short). Scanner: C:\tmp\CS\scan.mjs.

## The main finding

Most of what is missing is not client scripts at all: it is the SERVER command `effect`, which msscript stubs
completely (msscript/src/host/host.cpp:85-95 prints "not made yet"). In Classic it is server code sending standard TE_
messages (msr-web/msc/game/server/Effects/mseffects.cpp:457-927: sprite trails, model breaks, sprays, beams, screenshake,
screenfade, glow shells), which every TS client draws. It is GPLv3 (BerntA's tree), so it may go into msscript.
Uses in Classic's scripts: glow 202, beam update 148, beam ents 75, beam point 69, screenshake 63, screenfade 54,
tempent gibs 28, tempent trail 20, beam follow 20. The spider's spit trail and the poison glow are this.

## What runs on Classic's client

- Server to client: NETMSG_CLDLLFUNC sub-id 17 (new/update/remove a client script, with parameters), to all, to those in
  sight, or to one player; `clientevent persist` is resent to each player joining (MSR shared/ms/script.cpp:5802-5845,
  5975-5983; client/ms/hudscript.cpp:169-239).
- Also started by model animation events 8000-8002, per-frame hooks (game_prerender, game_render,
  game_render_transparent with `setcallback render enable`), and client variables read every frame
  (game.cleffect.view*, move_scale/ofs, screenfade.*).
- `cleffect` (MSR client/entity.cpp:959-1670): tempents (sprite, model, with many properties), frameent, light,
  beams, spark, decal, bleed, `ce` (an event back to the server) and `clientcmd` (ANY console command on the client:
  never port it).
- msscript already emulates client scripts on the server (msscript/src/host/clientscripts.cpp): new/update/remove,
  lights as TE_DLIGHT, tempent sprite as server sprites, $getcl from server edicts. Missing: tempent model, beams,
  spark, decal, game_prerender, screenfade variables, the client player script.

## What our monsters (and the Mars ones) use, by what a player sees

1. Server `effect` (missing): spit trail, poison glow shell, monster glows, screenshake, beams; rockets the same.
2. Projectile ghost trail (effects/sfx_motionblur from proj_base): needs game_prerender, tempent model, $getcl.
3. Poison and disease screen tint (game.cleffect.screenfade.* set every 0.2 s).
4. Spawn flares: the plain one works; the fancy one's light needs game_prerender.
5. Summon circle, webs (tempent model, missing); repulse burst (mostly works).
6. Lights that follow an entity (monsters/lighted_cl, effects/sfx_follow_glow_cl): drone and robot lamps, the mech's eyes.

## Options

(a) A client script runner in reTS/cl_dll ported from MasterSwordRebirth (Half-Life SDK licence; do NOT port
shared/ms/crc, angelscript, spdlog, SDL2; drop clientcmd, guard ce; 64-bit iuser2 cast; Emscripten for the web client):
about 15-25 files, 12-15k lines. Needs Classic's scripts on every client, which their missing licence blocks for H9's
own distribution. Exact Classic effects for every script.
(b) A fixed set of client effects in C++ (MSFx message gated on `_msfx`): server table from client-script name to
effect (~300 lines), client ~700-900 lines in the style of h9_rallyfx.cpp: ghost trail, following light, sprite burst,
temporary model, screen tint. The server's fallback copies must be hidden from flagged clients (needs an AddToFullPack
hook). No scripts on clients.
(c) Server-only approximations: port Classic's ScriptedEffect into host.cpp, add tempent model and the screenfade
variables to clientscripts.cpp, run game_prerender at a throttled rate (~800 lines). Works for every client (web, Wine,
old) but moves at server tick (choppy trails), and each sprite costs an edict: ghost trails need a cap.

## Recommended plan

1. Phase 1, (c), mostly the server `effect` command: biggest gain, no client change. Acceptance: no "effect ... is not
   made yet" for tempent trail or glow in the harness (spider, proj_poison), counters show the TE messages, dedicated
   check clean, owner sees the poisoned glow and tint and the spit's trail.
2. Phase 2, (b), MSFx with `_msfx`: ghost trail, following light, sprite burst, temporary model, screen tint; unit tests,
   gating checked, webclient-sync passes, LINUX_SUPPORT line.
3. Phase 3, (a), only if the Mars enemies and boss send many client scripts outside phase 2's set, and only once
   Classic's scripts may be distributed.

Owner's decisions: phase 1 now; (b) rather than (a) for now; the key `_msfx`; a cap on projectile ghost trails.

## The owner's decision (2026-12-06)

Phase 1 now, phase 2 after the Mars enemies and the boss. No phase 3: the owner prefers not to depend on Classic's old
client code; our own effects can be better and lighter. Phase 2's set is ours to design (optimized C++ in reTS), not a
port of Classic's client.
