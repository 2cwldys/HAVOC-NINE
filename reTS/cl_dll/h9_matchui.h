// ---- H9 match modes: the UI v2 look, who gets it (h9_matchhud_v2.h has the rule and draws the match bar) --------------------------------------
// cl_h9_match_ui 1 (default): every map the match mode plays on, and h9_tdm_, has its bar, marks, notices, scoreboard, side window, vitals, weapon, weapon
// bar, kill feed, chat and watcher's strip in the command UI's look, in the colour the player gives the panels. 0: as they were.
// A race and a rally wear it with them (h9_racehud_v2.h).
// TS's own modes, deathmatch, team deathmatch and Capture the Briefcase, and the EntMod maps (h9_entmod_v2.h has EntMod's own words) wear it too.
// h9_customvgui (h9_customvgui.h) is the one switch over all of them: 1 the new look, 2 as they were in H9's purple, 0 as they were in TS 3.0's colours. Strategy, Roleplay and Adventure have cl_h9_st_ui and cl_h9_arp_ui.
#pragma once

// From CHud::Init: the cvar.
void H9MatchUi_Init();
// This map's HUD is drawn in the new look.
bool H9MatchUi_On();
// TS's own deathmatch, team deathmatch or Capture the Briefcase plays here, whatever look it has.
bool H9MatchUi_TsMode();
// It is an EntMod map, and drawn so.
bool H9MatchUi_EntMod();
// It is one with no sides of its own (a race, an EntMod map, a deathmatch), and drawn so: the scoreboard is one list where nobody plays in teams.
bool H9MatchUi_Open();
// A line for the engine's notify corner: true when it is EntMod's about an entity and stands on the card instead.
bool H9MatchUi_EntLine(const char* text);
// The server's own word (H9Look): the match mode plays on this map.
void H9MatchUi_Heard(bool plays);
// The local player's side, 1 up; 0 none.
int H9MatchUi_Side();
// From h9_vgui.cpp, which has the server's words: the short name of side 1 or 2 as the match bar last said it, "" before it has.
const char* H9Vgui_MatchTag(int side);
// The match bar and what hangs under it, where it is drawn in the top of the screen; false while it is not.
bool H9Vgui_MatchBar(int& x, int& y, int& w, int& h);
// print_center's text as a notice of the new look; false: not here, the engine shows it.
bool H9Vgui_CentreText(const char* text);
