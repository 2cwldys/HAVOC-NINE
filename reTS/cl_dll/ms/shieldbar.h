// ---- MS shield bar ----------------------------------------------------------------------------------------------------------------
// On an adventure map (msscript, HAVOC 9's Master Sword Classic plugin) a player has a shield over the health: it takes a monster's
// blow first and comes back by itself a few seconds after the last damage. This draws it as a thin bar just above TS's health box
// (bottom left), in a shield blue: it flashes red when the shield breaks, brightens for a moment at each hit, and pulses while it
// comes back. The recharge runs on the client's own clock between messages, from the rate the server sends.
//
// The server (msscript's shield.cpp) sends the plugin-registered user message MSShield only to a game that says it reads it in the
// userinfo key _msshield (the protocol, 1): an unknown user message drops a TS client.
#pragma once

// From CHud::Init: hooks MSShield, registers _msshield, adds the HUD element.
void MSShieldBar_Init();
// From CHud::VidInit, by name (the elements that register through AddHudElem are not walked there): a map starts, the bar goes.
void MSShieldBar_VidInit();
// Whether this player has a class shield now, so that its bar stands over the health box (h9_shielding.cpp places its own by it)
bool MSShieldBar_Shown();
// ---- end MS shield bar -----------------------------------------------------------------------------------------------------------
