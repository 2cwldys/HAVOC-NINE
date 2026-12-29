VIEWANIM -- first-person animations for a gun on The Specialists' view-model arms, keyed in plain JavaScript
============================================================================================================

What it is: a clip keys the GUN (where it goes, how it turns), the MAGAZINE, the LEFT HAND (what it holds and when), its fingers
and the bolt. The right hand is fixed to the gun; both forearms are found from the shoulders; SMAK writes the frames into the
.mdl over the donor's sequence. No Blender and no studiomdl: a build takes seconds, so the loop is change a key, draw, look.
First gun made with it: export-weapons/halcyon (build/anims.mjs is the worked example, read it beside this).

LICENCE. GPL-3.0-or-later (tools/LICENSE-GPLV3.txt). The easing (curves.mjs), the way the arms are solved (rig.mjs) and the struck
bodies (soundkit.py) come from the same author's FreeMSC (GPL-3.0): assets/src/lib/curves.js and kin.js, assets/src/view/twoarms.js,
assets/src/sound/sdt/kit.py. Tool side only: none of this code may go into reTS/. What it makes (.mdl, .wav) is data.

THE FILES
  curves.mjs    vectors, clampedKeys (Blender's auto-clamped easing), ring (a struck thing's damped swing)
  rig.mjs       the arms: bone names (TS_ARMS, and MAX_ARMS for the UMP's skeleton), shoulders fitted to the donor's idle, the two-bone solve, a frame's bone values
  clip.mjs      play(rig, gunDef, clip) -> frames; judge(clip, facts) -> its measures as lines (wrist, twist, reach, a lone jump)
  apply.mjs     applyClips(file, { gun, gunDef, clips, names }): used by a gun's build/models.mjs after buildGun
  sheet.mjs     contact sheets by the game's eye, close-ups from the side (--orbit), frames for a film (--film)
  shapes.mjs    lay (a hand on a place), rocked (a magazine about its lip), breath (an idle), seenAt (a direction as the eye sees it)
  cut.mjs       the frames in which the near plane cuts the gun open, and by how much (--gun <its bone>; look at 16:9 and 4:3);
                with --arms, the frames in which a forearm's open elbow comes into sight
  soundkit.py   struck bodies, scrapes, a slap, recordings laid in, loudness and brightness (needs pysdt, numpy, ffmpeg)

THE SPACE. The model's own, which is the eye's: the eye at 0 0 0, x ahead, y left, z up, one game unit. "Rest" is the donor's idle at
frame 0; every place on the gun is given where it is at rest (the numbers in source/model_<gun>.py are already those). Turns are
[pitch: muzzle up, yaw: muzzle left, roll: the magazine swings left], degrees, about gunDef.pivot (near the grip).

HOW A KEY RIDES. A left hand's hold is on "gun", "mag" or "eye"; a magazine key is on "gun" or "eye". Every key is carried to where
its thing is at the frame being made before easing, so a hand on the magazine stays on it while the magazine moves, and lets go with no pop.

A GUN, STEP BY STEP
  1. Read the donor: node SMAK/bin/smak.mjs info <v_ model> (sequences, frames, fps, events), its row and animBlock in
     reTS/dlls/ts_weapon_info.cpp (block 0 idle, 1 reload, 2 draw, 3-5 shots, 6 the last round, 7 change; the Hold block the raised stance),
     flReloadTime (the clip fills then: the hands are to be back on the gun by it), flFireRate, and draw the donor's sequences (sheet.mjs).
  2. build/anims.mjs: gunDef (pivot, mag bone + centre + axis, bolt bone, trigger bone, the holds with lay(place, palm faces, fingers
     along), the finger grips) and the clips by sequence number. Copy the Halcyon's and change places and frames.
  3. build/models.mjs: applyClips after buildGun.
  4. Look: sheet.mjs (the game's eye) at --fov 80 (TS's default_fov) and 90, 16:9 and 4:3, then --orbit 130,10,2.2 on the frames
     where a hand holds something. Do several rounds. The measures find a broken wrist; only the picture finds a dull pose.
  5. build/make_reload_sounds.py on the clip's own frames; the events are the clips' `sounds`. View-model sounds (event 5004) play at their
     own speed: only the shots are stored four times slow.
  6. Ship: README.txt of the gun, "SHIPPING".

WHAT WAS LEARNT ON THE HALCYON (it holds for all)
  - TS's reloads happen under the screen's edge. Lift the gun 2 to 2.5 units, muzzle up 13 to 17, muzzle left 12, roll 24: the well comes into view.
  - The near plane cuts at 4 units. A stock is cut open there: keep it off the screen's right edge (y of the gun -5.7 or beyond at 16:9),
    and look at every frame of the lift at 16:9 90 degrees.
  - A shot is started again by every shot: only its first rate * fps frames are seen in a burst. Put the kick on frames 0 to 2, let the frame
    at which the next shot comes match frame 0, and play one sequence for every shot: the client blends 0.2 s between two DIFFERENT
    sequences (StudioModelRenderer), so a gun that draws one of two at random never shows more than four tenths of its kick at 85 ms.
  - The idle is started again every 3 s by the server: a loop of exactly 3 s (91 frames at 30) hides it.
  - One reload serves a dry gun and a half-full one (TS sends one). The Halcyon's bolt opens by itself when the magazine leaves, which is
    right for both.
  - Give each contact a ring (the gun answers the hand): the pull, the lip, the seat, the slap. Without them the hands look like ghosts.
  - While the hand is off the screen the gun must live: let it sink and turn, then come up to meet the new magazine.

  - A stance's change and a lift at once swing the stock through the near plane. Down to the hip first, then up; lift, then back (cut.mjs).
  - A hand that comes back from the far side of a half turn flips the forearm over in one frame (judge says so): give a key between,
    turned the way it should go.

SHARED, AND PER GUN
  Shared (nothing to do): this folder; the arms' bones are the same names in ripsaw, kestrel, monsoon, mauler, meridian, vulture, warden and
  breaker; the grips "mag" and "open"; the idle, the draw and the shot's shape; the sound bodies.
  Per gun: gunDef's places, the reload's clip and its sounds, the shot's size and length for its rate, the raised stance if the donor has one.
    ripsaw (v_ak47)          done: a magazine rocked in by its front lip, the handle yanked by the left hand
    kestrel (v_mp5k)         done: quick and light, the empty magazine thrown out
    warden (v_mk23)          a pistol: two stances, the slide locked open, the left hand supports the right                 middle
    meridian, vulture (v_m82) one rig for both: long magazine, a heavy single shot (all of it is seen), 1.0 and 1.4 s       middle
    monsoon, mauler (v_m60)  one rig for both: cover, belt of seven bullet bones, a box                                    long
    breaker (v_m3)           shell by shell (three reload sequences that must meet) and a pump                             long
    jackal (v_ump)           done: another skeleton (Left Arm, right arm, Box and Bone names): pass names: MAX_ARMS. Its gun hangs from no
                             hand, so it is written in the model's own space, and its fingers curl about another axis (rig.mjs)
