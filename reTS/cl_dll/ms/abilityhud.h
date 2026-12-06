// ---- MS ability meters -----------------------------------------------------------------------------------------------------------
// On an adventure map (msscript, HAVOC 9's Master Sword Classic plugin) a character with a class has three abilities: a grenade, its
// class's ability and a super. This draws a meter for each at the bottom middle of the HUD, in the manner of TS's melee bar: the
// cooldown filling, the super's charge, the effect while it runs, the key that uses it once it is ready.
//
// The server (msscript's abilities.cpp) sends the plugin-registered user message MSAbil only to a game that says it reads it in the
// userinfo key _msabil (the protocol, 1): an unknown user message drops a TS client. The keys run the console command
// "ms_ability grenade|class|super", which the server answers. The first time an adventure map shows the meters, a meter whose
// command has no key is given its default key (J, L, N) when the player's configs leave that key free; it is done once
// (cl_ms_abilitybinds 1 remembers it), and no key the player has bound is ever changed.
#pragma once

// From CHud::Init: hooks MSAbil, registers _msabil and cl_ms_abilitybinds, adds the HUD element.
void MSAbilityHud_Init();
// From CHud::VidInit, by name (the elements that register through AddHudElem are not walked there): a map starts, the meters go.
void MSAbilityHud_VidInit();
// ---- end MS ability meters -------------------------------------------------------------------------------------------------------
