# Implants for the adventure mode (brainstorm, 2026-12-13)

The H9 maintainers asked for an implant system as the adventure's answer to magic. This is a brainstorm to pick from,
not a plan: we expect to drop some of it once we try it in the game. Each idea says what already exists in H9 to build
it on, so the cheap ones are easy to spot.

What should make implants feel different from more gear:

- **They work beside the gun.** No weapon switch. A key press, a hold, or a trigger (a dive, low health, a kill) while
  the gun stays raised.
- **They do what a gun cannot.** Bend time, see through fog and walls, hack machines, move in ways TS's stunts do not.
- **They cost something you manage.** A body has room for so many implants (capacity), and active ones heat your nervous
  system (neural load). Push it too far and you pay for it.
- **They cut across classes.** A Heavy and a Recon with the same Sandevistan still play differently.

## 1. How it works

### Body slots

Seven slots, one implant in each (Cyberpunk's layout, cut down):

| Slot | What goes there | Active or passive |
|---|---|---|
| Operating system | Sandevistan, Berserk, or a hacking deck. The "big" implant that defines a build. | Active |
| Optics | Scanner, thermal sight, zoom | Mostly passive, one active |
| Arms | Mantis blades, gorilla arms, an arm launcher, a monowire | Replaces the melee weapon |
| Legs | Double jump, charged jump, faster slide | Passive, triggered by moving |
| Nervous system | Kerenzikov, reflex tuner | Passive with a trigger |
| Circulatory | Blood pump, second heart | Active heal or a one-time save |
| Skeleton and skin | Subdermal plating, shock absorbers | Passive |

### Capacity

Each implant costs capacity points. A character's capacity grows with level, so a new character runs two or three
cheap implants and a high-level one can fill most slots. Implants are rolled gear like guns (Worn to Singular, with
perks), so a Prized implant can cost less capacity or do more than a Worn one.

### Neural load (the push-your-luck part)

One shared bar. Each active use adds load, and the load drains over time. Above 75% the screen starts to glitch (an
RGB split, a few dropped frames of the picture). At 100% you **overload**: a short stun, some damage that ignores the
shield, and every active implant locks for several seconds. Passive implants never add load. So the question in a fight
is "can I afford one more Sandevistan?", which no gun asks.

### Getting implants and installing them

- **Drops.** From mutant elites, mech bosses and strike chests, as items in the inventory like any rolled gear.
- **Installing, in the hub.** The maintainers' suggestion (Bob's): the Medical Division's **Cloning Officer** installs
  them. He already stands outside Alexandria's Midgar Lab in the Hive (`h9_tsrp_hive`), the Apollo RP city whose
  Adventure Gate leads to the adventure maps (docs/ARP_GATE.txt). The black market's Cybernetics lane could sell and
  install the illegal or high-tier ones. Installing costs credits; removing one gives it back to the inventory.
- **Installing, out on an adventure.** A field doctor NPC found inside some strikes (rescued, or at a supply cache)
  who can install or swap implants mid-run. It makes a strike's middle a place to change builds, and gives a reason to
  explore.
- **How it's saved.** A character's items are shared between the city and the adventure (gearshare.cpp): Apollo RP's
  database keeps them, each as `<script>#<roll>-<state>`. An installed implant can be the same item with an
  "installed" state bit, as "worn" already is, so implants need no new database and go wherever the character goes.
  The Cloning Officer is an Apollo RP NPC (Pawn), so installing there means his menu asks msscript to set that state.
- **Implants in the city.** Passive implants could work everywhere; active ones (the Sandevistan above all) are too
  strong for Apollo RP's PvP and should stay off on roleplay maps unless the maintainers want them there.

### Is a humanity stat needed?

Probably not as a separate number. Humanity comes from the tabletop game; Cyberpunk 2077 has no humanity stat in play,
and its 2.0 update limits cyberware with a capacity number instead. Here capacity (how much fits) and neural load (how hard you push in a fight) already do
the mechanical work. A third bar would mostly add something to explain.

What a humanity stat does well is make heavy chrome *mean* something in the world, and H9 has a place for that which
Cyberpunk lacked: the roleplay city. Ideas, from light to heavy:

- **Talk.** Citizens and guards remark on a heavily chromed character; the plaque shows a "chromed" mark past some
  capacity.
- **The Cloning Officer's price.** Cloning insurance costs more the more chrome a character carries. A clone has to be
  rebuilt with all of it.
- **Rejection.** Past a limit, overloads come faster and last longer. It's the "cyberpsychosis" idea as a mechanic of
  the neural load bar, without a new stat.

Our own take rather than a copy: chrome measured by capacity used, with consequences in the city and in the cloning
lab. Easy to add later if the first slice feels like it needs it.

### Optional lore hook: xenografts

A rare family of implants grown from mutant tissue: illegal, stronger, and adding more neural load. It gives the
mutants a place in the system and the black market something only it sells. Skip this if the maintainers want implants
purely mechanical.

## 2. Implant ideas

**A** = active (a key), **P** = passive, **T** = passive with a trigger. *Built on* names what H9 already has.

### Operating system

- **Sandevistan (A).** You stay at full speed while everything you can see slows down to about 20%: monsters, their
  projectiles, enemy players, bullets in the air. Lasts 3 to 6 seconds by tier, with heavy neural load. See section 4
  for how this works and what's hard about it.
  *Built on:* TS's slow motion is per entity, not engine time; msscript already slows monsters with it.
- **Berserk (A).** For 8 seconds: damage taken cut by half, melee hits knock enemies back, the shield doesn't break.
  A red tint on the screen.
  *Built on:* the Heavy's barrier, knockaway.cpp.
- **Hacking deck (A, several programs).** Aim at a machine within range, hold the key for a short upload, and the
  program runs on it. Mechs, turrets, robot grunts and doors are machines. Programs:
  - Overheat: Thermal damage over time.
  - Short circuit: a Shock burst that chains to the next machine.
  - Reboot optics: the target loses you for a few seconds.
  - Friendly fire: a turret or robot shoots its own side for a few seconds.

  Against mutants it does nothing, unless we add "bio-hacks" later. That's a real gap, since most adventure enemies
  are mutants today. It could also work as a reason for strike maps to have more machines.
  *Built on:* the element system (Thermal, Shock), the robot grunt and boss mech.

### Optics

- **Scanner (A, cheap).** Tap to mark every enemy in sight for 10 seconds: an outline through walls, and a card next to
  the crosshair with the target's name, level, and what element it's weak to. Marked enemies take a little more crit
  chance.
  *Built on:* the Recon's burst already draws orange shells on monsters; the new monster plaque.
- **Thermal sight (P).** Stealth Mutants are visible when they fade, and enemies show through fog and smoke.
  *Built on:* the cloak's shimmer, weather fog.
- **Zoom (P).** A scope zoom on any gun.

### Arms (in place of the melee weapon)

- **Mantis blades.** Fast slashes, and a leap at a target when you attack mid-air. Needs new first- and third-person
  models.
- **Gorilla arms.** Heavy punches that knock enemies back and can tear open some doors.
  *Built on:* martial.cpp, knockaway.cpp, the breacher's door rules.
- **Arm launcher (A).** A small rocket from the forearm, with its own ammo.
  *Built on:* the mech's rockets.
- **Monowire.** A whip that hits everything in an arc and chains Shock.

### Legs

- **Reinforced tendons (P).** A double jump.
- **Fortified ankles (P).** Hold jump to charge a high jump. Landing hard hurts nearby enemies.
  *Built on:* the mech's superjump flame for the effect.
- **Slide booster (P).** Faster dives and slides, which ties into Kerenzikov.

### Nervous system

- **Kerenzikov (T).** During a TS dive or stunt, time slows around you for 1 to 2 seconds. It's a small Sandevistan that
  rewards TS's own movement, which no other game mode can.
- **Reflex tuner (T).** When your health drops low, a short automatic slowdown so you can escape. Once a minute.

### Circulatory

- **Blood pump (A).** Heal 40% over two seconds.
- **Second heart (T).** The first death in a strike brings you back on the spot with some health. Then it's spent until
  the next checkpoint.
  *Built on:* cloning insurance, death.cpp.

### Skeleton and skin

- **Subdermal plating (P).** More shield capacity, slower movement.
- **Shock absorbers (P).** No fall damage, and none of upstream's fall gore.

## 3. Panels

| Panel | Where | What it shows | Built on |
|---|---|---|---|
| Implant slots | A new column on the left of H9's inventory window | A body outline with the seven slots. Drag an implant from the grid onto its slot (or right-click, Install) at a ripperdoc. Capacity used and the total at the bottom. | The inventory window's drag and drop, worn and wielded marks, MSInv |
| Ripperdoc | Opens from the Cloning Officer's (or a field doctor's) Use key | What they sell, the price to install or remove one, and the same body column | Apollo RP's NPC menu in the Hive; the shop window (salesmen.cpp) on an adventure |
| Implant meters | The HUD's ability row, to the right of grenade, class ability and super | One meter for each active implant (up to two), same style, with its key | abilityhud.cpp |
| Neural load bar | A thin arc above the ability row | The load, getting redder near 100%, flashing in overload | The shield bar's drawing |
| Scan card | Beside the crosshair while a target is marked | The name, level, health, weakness and resistances | The monster plaque, objpanel |
| Character sheet | The sheet's skills page (ts_stats) | The installed implants and their perks | statsheet.cpp |

## 4. The Sandevistan and its relatives

How TS does slow motion now (reTS `CBasePlayer::SlowMotionFlow`): the slow-motion powerup slows the user to 0.6 and
every player in their sight to 0.35, twice a second. The rates are per player and per object (a thrown grenade, a knife,
a dropped gun, bullets with `m_bSlowBullets`). msscript's `host/slowmo.cpp` applies the same rate to monsters'
animation, movement and projectiles. So **"only the others slow down" is supported by what's there**: the user's own
rate stays at 1.0 and the others' rate goes down. The engine's time is never touched.

What needs work:

- **Who gets slowed.** TS's flow slows every player in sight. For co-op the Sandevistan should slow monsters and enemy
  players only, never teammates. That means a separate flow, not TS's powerup.
- **Monsters' script timers keep running at full speed** (noted in slowmo.cpp). A slowed monster could still start its
  next attack on its normal schedule. The timers need to follow the monster's rate, or the attack timing will look off.
- **The user's sound and screen.** TS's client sets the slow-motion pitch and look from the player's *own* slow rate,
  which stays at 1.0 here. The client needs to know a Sandevistan is running, so it can lower the world's sounds, add a
  tint and the trail effect.
- **Two Sandevistans at once** in co-op: each user is at full speed, and a monster takes the strongest slow. Fine.
- **Balance in PvP** (if implants ever leave the adventure): slowing other players to 20% is brutal. That would need
  a much weaker version or none at all.

Kerenzikov and the reflex tuner are the same mechanism with a different trigger and a shorter time.

## 5. Animations and effects

### Effects (code, mostly in client.dll)

| Effect | For | How |
|---|---|---|
| Afterimages | Sandevistan, Kerenzikov | Others see coloured, fading copies of your player model along your path (temporary entities with your model and pose). You see a colour trail at the screen's edges. |
| Screen tint and pitch | Sandevistan | A green tint, world sounds pitched down |
| Glitch | Neural load above 75%, overload, being hacked | An RGB split and frame tearing using `h9_screencopy` (OpenGL only, not the web build) |
| Upload line | Hacking | A thin beam from your hand to the target, and a progress ring at the target |
| Outlines through walls | Scanner, thermal | Glow shells (the cloak and the Recon's burst already draw them), drawn through walls |
| Hacked machine | Overheat, short circuit | A heat glow and sparks on the target, the element's colour |
| Implant rarity | Mantis blades and other arms | The rarity sheen that guns already have |

### Animations

- **First person, casting with the left hand:** the quick throw (`h9_quickthrow`, the J grenade) already moves the left
  arm up while the gun stays in the right hand. Short new left-hand gestures could reuse that: touch the temple (scan),
  open palm toward the target (hack), clench a fist (Berserk), press the chest (blood pump). These are bone poses in
  code, not new model files.
- **Third person:** `h9_gestures` plays arm gestures on player models; the same gestures for others to see.
- **Arm implants need real model work:** mantis blades, gorilla arms, the arm launcher and the monowire each need a first-person
  model (draw, idle, attack animations) and a third-person model, on the existing skeletons.

### What Blender would be needed for

In rough order of priority:

1. **Implant item models:** small world models and inventory icons for each implant (a chip, an eye, a spine piece, an
   arm part). Simple meshes; many could share one model with different skins.
2. **Mantis blades:** first-person and third-person models with their animations. The most visible arm implant.
3. **Ripperdoc chair and clinic props** for the towns.
4. **Gorilla arms, arm launcher, monowire** later, if their gameplay survives testing.

## 6. Keys

Upstream now uses J for the quick throw. Our ability meters use J, L and N. Almost every letter is taken in the stock
config. Two active implant keys are needed: the extra mouse buttons (MOUSE4, MOUSE5) or Alt are the likely candidates.
They get entries in the Controls menu under ADVENTURE, like the abilities.

## 7. Where to start

A first slice that proves the system without much art:

1. The slot column and capacity in the inventory window, the "installed" state on the shared item, and installing at
   the Cloning Officer. Plain implant items, a shared placeholder model.
2. The neural load bar and the two implant meters on the HUD.
3. Three implants that cover the range: the **Sandevistan** (an active one, and the one people will want to see),
   the **scanner** (a cheap active, mostly reuse), and **subdermal plating** (a passive).
4. The Sandevistan's afterimages and tint.

Then Kerenzikov, the hacking deck (once strikes have enough machines), and the arm implants once Blender models exist.

## 8. The protocol (S4, 2026-12-13): what IM1 to IM6 share

Written before the first wave so the server and client agents can work at the same time. The numbers are first
guesses for play-testing; each lives in one table at the top of its file.

### The item

An implant is an item script under `msscript/scripts/items/implant_<name>.script`, read like any item
(`inventory.h`, `msitemkind_t`). New type `MSITEM_IMPLANT`, set when the script has `IMPLANT_SLOT`. Its constants:

| Constant | Meaning |
|---|---|
| `IMPLANT_SLOT` | `os`, `optics`, `arms`, `legs`, `nervous`, `circulatory` or `skeleton` (slots 0 to 6, in that order) |
| `IMPLANT_COST` | Capacity points it takes, before its tier (a rolled copy's tier lowers it: Worn 0, Sound 0, Fine -1, Prized -1, Singular -2, never under 1) |
| `IMPLANT_ACTIVE` | 1: it has a key. 0: passive (or triggered) |
| `IMPLANT_EFFECT` | The effect the plugin runs: `sandevistan`, `scanner`, `plating` in the first slice |
| `IMPLANT_LOAD` | Neural load a use adds, in percent of the bar (actives only) |
| `IMPLANT_COOLDOWN` | Seconds between uses (actives only) |
| `IMPLANT_DURATION` | Seconds its effect runs (actives with a running effect) |

Implants roll like gear (`ROLL_*`), so a tier can raise the duration or cut the load through the existing stats and
perks; IM1 adds the stats it needs to `rolls.h`.

### Installed: the item's state

A cell's state is 8 bits, and Apollo RP stores the same 8 bits in the item's key (`<script>#<roll>-<state>`,
gearshare.cpp masks `& 255`). Bits 0 to 3 are a gun's attachments and bits 4 to 7 its wear. An implant has neither, so
for an implant:

- `MSSTATE_INSTALLED 0x01`: bit 0 set means installed. Meaningful only for `MSITEM_IMPLANT`; `MSState_Text` says
  "Installed." for it, never "Silencer".
- Implants don't wear. Their wear bits stay 0.

Installing or removing changes the state through `MSGear_Turn`, as wear does, so the installed flag is saved by Apollo RP
with the item and follows the character between the Hive and the adventure. Apollo RP itself needs no change for this.
Only one installed implant per slot: installing into a taken slot removes the old one first (back to the cells,
uninstalled). An installed implant can't be dropped, given or sold until removed.

### Capacity and neural load

- Capacity: `10 + level / 2` points, a table in `implants.cpp` so it can follow H9's level curve once tested. When
  capacity drops below what is installed (a cvar change), every implant stays, but actives don't work until it fits.
- Neural load: 0 to 100. Each active use adds `IMPLANT_LOAD`. It drains 4 a second, starting 2 s after the last use.
  At 100: overload, 3 s of stun (TS's own stun if reTS has it, else the speed cut to a crawl), 15 damage that goes past
  the shield, and every active locked for 8 s; the load then drops to 50 and drains.

### Commands

| Command | Who | What |
|---|---|---|
| `ms_implant use 1` / `ms_implant use 2` | Player (keys) | The first and the second active installed, in slot order. Refusals go to the event log. |
| `ms_implant install <cell>` | The inventory window | Installs the cell's implant. Refused unless a doctor's window is open for the player (below) or `msscript_implant_anywhere 1`. |
| `ms_implant remove <slot>` | The inventory window | Back to the cells, uninstalled. Same rule. |
| `msscript_implant status\|test\|give <player> <script> [tier]\|doctor <player> <0\|1>\|load <player> <n>` | Server console | For tests. `doctor` opens and closes the install mode without an NPC. |

A doctor (the Cloning Officer in wave 2, a field doctor) calls `MSImplant_Doctor(pPlayer, true)`; closing the window,
walking away (over 160 units) or dying calls it with false. Actives are refused on roleplay maps unless
`msscript_implant_rp_actives 1`.

### Messages to the client

A client says it reads them with the userinfo key `_msimp 1` (as `_msabil`, `_msinv`). An older client is sent
nothing, so it is never dropped by an unknown message.

**MSInv (the inventory window), two additions.** `MSI_MARKS` gets flag 4 (`MSI_MARK_INSTALLED`). New op
`MSI_IMPLANTS` (7), sent after `MSI_MARKS` and when anything below changes:

```
byte doctor (1: install mode, the window may drag into the slots)
byte capacity, byte used
7 times, one per slot: short cell (-1: empty), short item number (0: empty)
```

**MSImp (the HUD), a new user message.** Ops:

```
1 SHOW:  byte load (0-100), byte flags (1 overload, 2 above 75), short tenths of overload left,
         byte n actives (0-2), n times:
           byte slot, string name (short, for the meter), byte flags (AB_FLAG_* of abilities.cpp: ready, active, blocked),
           short tenths left until ready, short tenths of the whole cooldown, short tenths left of the running effect
2 HIDE:  nothing (no implants installed, not an adventure map)
3 FX:    byte effect (1 sandevistan), byte on (0/1), byte rate (percent the others run at), short tenths it lasts
```

SHOW is sent on change and every 5 s otherwise (as MSAbil). The client counts the times down between sends. The
meters show the key bound to `ms_implant use 1` and `use 2`, as the ability meters do. FX goes to the user only and
starts or stops the Sandevistan's tint, pitch and screen trail; the afterimages others see are driven by the server
(IM4 decides between temporary entities and a flag on the player's entity).

`MSI_FITS` (9), sent after `MSI_IMPLANTS` while the doctor's own window is open (`msscript_implant_open <player> clinic`):
byte n, then n of short cell, byte slot, byte cost: every implant he carries, installed or not. The window orders through
Apollo RP's shop (`h9shop install`, `h9shop remove`), which asks msscript (`msscript_implant_clinic`) and takes the fee
only when it is done.

### Files each task owns

- IM1: `msscript/src/character/implants.{h,cpp}` (the rules above, host-free for the harness),
  `msscript/src/plugin/implants.cpp` (commands, messages, load, the doctor hook), the MSITEM_IMPLANT lines in
  `inventory.{h,cpp}`, the MSI_ additions in `invwindow.cpp`.
- IM2: the client side of MSInv's additions (`h9_arpinv*`), `reTS/cl_dll/ms/implanthud*` for MSImp SHOW/HIDE.
- IM3: `ms_implant use` for `sandevistan` calls into `msscript/src/plugin/sandevistan.cpp`.
- IM4: MSImp FX on the client.
- IM5: `scanner` and `plating` effects.
- IM6: the item scripts with the constants above.
