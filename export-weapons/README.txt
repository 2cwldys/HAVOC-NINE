EXPORT-WEAPONS -- weapons made for H9 (The Specialists on H9XASH), one folder each
==================================================================================

Each folder holds a weapon's finished files laid out as they go in the game (ts\models\h9, ts\sound\h9\<weapon>,
ts\sprites), the scripts that make them (build\), its credits, and a README that says what the game needs besides
the files: the weapon's row in reTS's weapon table, the client's tables and effects, TSX's tables and the match
mode's class lines.

  entmover\     weapon 52, EntMod's phaser in the player's own right hand: EntMod's phaser on the Glock-18's v_ model
  laserrifle\   weapon 40, the laser rifle: an energy weapon (green plasma bolts) on the M4A1's own models
  quarrel\      weapon 41 on the Strategy maps, the S-4 Quarrel rocket launcher: made in Blender (source\), built on the M60's models
  smartpistol\  weapon 43, the smart pistol: modelled in Blender (source\), built on the Glock-18's own models
  smartsmg\     weapon 44, the smart SMG: modelled in Blender (source\), built on the MP7-PDW's own models

Every model here, and every model the game draws: the client has four attachment slots, so the attachments it uses (a muzzle,
a shell's ejection, a lens, an exhaust) are numbers 0 to 3. More are allowed after them for the server alone (seats, eyes, fx
points), and the client ignores them. python tools\studio_attachments_check.py checks it (docs\PITFALLS.txt, 1).
