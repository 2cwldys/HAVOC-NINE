// ---- MS objective panel and the key list ------------------------------------------------------------------------------------------
// On an adventure map (msscript) the running objectives stand in a panel at the right, in the look of Apollo RP's HUD panels
// (h9_arphud.cpp), with a bar for a count; a new objective, a count that goes up and a finished one each come up as a popup at the
// top. cl_ms_objectives: 1 (default) the panel stays, 2 it shows for a while after a change or the command objective, 0 the server's
// plain text in its place.
//
// The same panel lists the keys of the mode for a short time, the first time an adventure or a roleplay map is played in a run of the
// game (cl_h9_keyhelp 0: not by itself); the command h9_keys shows it again, or takes it away.
//
// The server (msscript's strike.cpp) sends the user message MSObj only to a game that says it reads it in the userinfo key _msobj (the
// protocol, 1): an unknown user message drops a TS client. A game without it gets the objectives as HUD text, as before.
#pragma once

// From CHud::Init: hooks MSObj, registers _msobj, the cvars and h9_keys, adds the HUD element.
void MSObjPanel_Init();
// From CHud::VidInit, by name (the elements that register through AddHudElem are not walked there): a map starts, the panels empty.
void MSObjPanel_VidInit();
// The map's mode from the server (H9Adv, ms_charsel.cpp): 0 none, 1 adventure, 2 roleplay, 3 survival.
void MSObjPanel_Mode(int mode);
// A roleplay map (by its name, as Apollo RP has it) or one msscript plays: a player has a character there, not a team to pick.
bool MSObjPanel_CharacterMap();
// ---- end MS objective panel -------------------------------------------------------------------------------------------------------
