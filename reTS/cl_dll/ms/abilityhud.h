// ---- MS ability meters -----------------------------------------------------------------------------------------------------------
// On an adventure map (msscript, HAVOC 9's Master Sword Classic plugin) a character with a class has three abilities: a grenade, its
// class's ability and a super. A character without one, on an adventure or a roleplay map, has the grenades it carries: their meter
// shows how many. This draws a meter for each at the bottom middle of the HUD, in the manner of TS's melee bar: the
// cooldown filling, the super's charge, the effect while it runs, the key that uses it once it is ready.
//
// The server (msscript's abilities.cpp) sends the plugin-registered user message MSAbil only to a game that says it reads it in the
// userinfo key _msabil (the protocol, 2): an unknown user message drops a TS client. The keys run the console command
// "ms_ability grenade|class|super", which the server answers. The first time an adventure map shows the meters, a meter whose
// command has no key is given its default key (J, L, N) when the player's configs leave that key free; it is done once
// (cl_ms_abilitybinds 1 remembers it), and no key the player has bound is ever changed.
#pragma once

// From CHud::Init: hooks MSAbil, registers _msabil and cl_ms_abilitybinds, adds the HUD element.
void MSAbilityHud_Init();
// From CHud::VidInit, by name (the elements that register through AddHudElem are not walked there): a map starts, the meters go.
void MSAbilityHud_VidInit();
// What the server shows on this map (objpanel.cpp's key list names the keys then): 0 nothing, 1 the grenade alone, 2 all the meters.
int MSAbilityHud_Shown();
// Binds the key to the command when no key runs the command and the player's configs leave the key free. True when it did.
bool MSKeys_GiveFree(const char* key, const char* command);
// ---- end MS ability meters -------------------------------------------------------------------------------------------------------
