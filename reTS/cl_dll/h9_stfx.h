// ---- H9 Strategy: the Orbital Lance and the map's pings, drawn (docs\STRATEGY.txt 9, 15.6) ------------------------------------------
// st_lance.amxx's H9StLance and st_menu.amxx's H9StPing (h9_stfx_calc.h has their bytes and the shapes' arithmetic): the warning's red
// ring on the ground for both sides (its closing ring, turning dashes, chevrons, the sweep and the thin red beam at its middle), the
// beams falling from the sky with their flash, light, shock ring and embers, the banner "ORBITAL STRIKE" with the seconds left for a player
// inside a ring, and the pings on the world and the radars. Inert until the server speaks: off a Strategy map nothing is drawn or sent.
// The game says "st_lance_hello 1" once Strategy's HELLO comes; a game without this file gets the engine's own effects from the server.
#pragma once

#include "h9_stfx_calc.h"

// From CHud::Init: hooks H9StLance and H9StPing, adds the HUD element (the banner and the pings' dots).
void H9StFx_Init();
// From HUD_DrawTransparentTriangles: the rings, the beams, the flashes on the world.
void H9StFx_DrawWorld();
// What the server said: the strikes, the beams, the pings and the side's Lance (for the radars, the window's mark menu, the view's button).
const h9fx::Fx& H9StFx_Get();
// The commander's view with the Lance in hand: its ring at the point under the cursor (the Lance's red, dashed), or none (on false).
void H9StFx_Preview(bool on, float x, float y, float z, float ring);
