// ---- MS boss bar -----------------------------------------------------------------------------------------------------------------
// On an adventure map (msscript, HAVOC 9's Master Sword Classic plugin) a strike's boss shows its name and a health bar at the top
// middle of the HUD, in TS's HUD colour, while the player stands in the boss's arena; the health just lost shows a moment longer
// as a trail. It goes when the boss dies or the player leaves the arena.
//
// The server (msscript's strike.cpp) sends the plugin-registered user message MSBoss only to a game that says it reads it in the
// userinfo key _msboss (the protocol, 1): an unknown user message drops a TS client.
#pragma once

// From CHud::Init: hooks MSBoss, registers _msboss, adds the HUD element.
void MSBossBar_Init();
// From CHud::VidInit, by name (the elements that register through AddHudElem are not walked there): a map starts, the bar goes.
void MSBossBar_VidInit();
// ---- end MS boss bar -------------------------------------------------------------------------------------------------------------
