HR-7 HALCYON -- the MSR's assault rifle on Strategy maps: its models, made in Blender and built onto the M4A1's with SMAK
=================================================================================================

An original design (no real gun or other game's gun copied): pale armour plates over a dark core, navy panels, a blue light line
along the receiver, a raked magazine with an amber window and an open sight with a blue ring.
This folder holds only the art and the scripts that make it; the weapon's code and tables are in reTS\dlls\ts_weapon_info.cpp.

WHAT IS HERE
  ts/models/h9/{v,p,w}_halcyon.mdl   first person, in another player's hand, on the floor
  ts/sound/h9/halcyon/fire.wav       the shot, synthesised (build/make_sounds.py; stored four times too slow, as TS plays it)
  ts/sound/h9/halcyon/{magout,pouch,magin,bolt,handle}.wav   the hands' sounds in the reload and the draw (build/make_reload_sounds.py)
  ts/sprites/weapons/halcyon.spr     the weapon bar and buy menu picture
  source/                            the Blender sources (Python, no hand edits), the painted pictures, the exported triangles
  build/                             models.mjs (SMAK; no studiomdl), anims.mjs (the first person's 16 animations), the two sound scripts
  source/sound/                      the CC0 recordings laid under the reload's sounds, with authors and links (SOURCES.md)
  Shared, in ../smartpistol: source/blocks.py, paint.py, uvexport.py and build/refkit.mjs, smartgun.mjs, hudsprite.mjs.
  Shared, in tools/viewanim: what plays the animations' keys onto the arms, the contact sheets, the sound bodies (README.txt there).

THE PARTS AND THE BONES (v_m4 at idle frame 0)
  HC_frame, HC_glow -> m4   HC_mag, HC_magglow -> car   HC_bolt -> ott   HC_trigger -> grill

HOW TO MAKE THEM AGAIN (from the repository's root, Git Bash; no window opens)
  "/c/Program Files/Blender Foundation/Blender 5.3/blender.exe" --background --factory-startup --python export-weapons/halcyon/source/run_halcyon.py
  node export-weapons/halcyon/build/models.mjs
  python export-weapons/halcyon/build/make_sounds.py export-weapons/halcyon/ts/sound
  python export-weapons/halcyon/build/make_reload_sounds.py export-weapons/halcyon/ts/sound      (needs pysdt, numpy and ffmpeg)

SHIPPING (after any change to the v_ model)
  1. Copy ts/ over H9XASH/ts and xash3d-h9-patches/overlay/ts.
  2. The team hands: TS_MODELS=<repo>/H9XASH/ts/models node modelling/team-hands.mjs --only v_halcyon
     It also writes three matchmode/prole*/h9 copies, which this gun does not ship: delete them.
  3. The v_ model's size and FNV-1a 64 in reTS/cl_dll/h9_ownweapons.cpp, and a client build; then the handsgen_test target (0 failed).

THE ANIMATIONS (build/anims.mjs; frames at the sequence's own rate)
  Sequence numbers, names and the reload's length (96 frames at 35, 2.71 s of the 2.8 s the game waits) are the M4A1's.
  Reload  the gun comes up and rolls to show its well, the magazine is pulled (17), the bolt opens by itself (19), the hand goes to
          the pouch, the new magazine finds its lip (50.5) and seats (53.5), the palm sends the bolt home (71), hands back by 82.
          The game sends one reload for a dry gun and a half-full one, so this one is right for both.
  Shots   the kick is over by the next shot (0.085 s). Sequences 3 and 5 are equal and the table uses only the first: the client blends
          0.2 s between two different sequences, which hid the kick when one of two was drawn at random. The last round leaves the bolt open.
  Idle    a loop of exactly 3 s, the time after which the game starts it again.
  Raised   the reload comes down to the hip before the lift and goes back after it, so the near plane never cuts the stock
           (tools/viewanim/cut.mjs shows it).

WHAT IS ORIGINAL
  The gun's shape, pictures and sound. So are the animations and the reload's sounds, but for
  the recordings in source/sound (CC0). The arms and bones are the M4A1 model's.
