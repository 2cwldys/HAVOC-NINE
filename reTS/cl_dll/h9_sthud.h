// ---- H9 Strategy: the in-fight HUD clusters in the game (h9_sthud_v2.h draws them) ----------------------------------------------------------
// On a Strategy map with cl_h9_st_ui 1 the vitals, the weapon, the weapon bar and the objective cluster are drawn in the command look, in place of
// TS's boxes at the bottom, TS's select bar at the top, the match bar and the wave notice (h9_vgui.cpp asks H9StHud_ObjectiveShown).
#pragma once

// True while Strategy's clusters stand in for TS's boxes.
bool H9StHud_On();
// Roleplay and Adventure in the new look (h9_customvgui 1): their vitals, weapon and weapon bar are the same clusters.
bool H9StHud_Story();
// True where those three stand in for TS's boxes: H9StHud_On or H9StHud_Story.
bool H9StHud_Parts();
// What the clusters take of a story map's screen, for what TS's boxes had beside them: the vitals' right edge from the left, the weapon's
// left edge from the right, and the y both start at. False (and nothing written) where TS's own boxes are.
bool H9StHud_StoryEdges(int& left, int& right, int& top);
// Where the chat ends in the new look: the left edge and the top of what stands in the lower left (the vitals, a race's map, a story map's shield
// bar and event log). False with the old look.
bool H9StHud_ChatFloor(int& left, int& top);
// A thin bar over the health box (the class shield, a player's shielding): over the vitals there. Leaves x, y, w alone elsewhere.
void H9StHud_OverVitals(int& x, int& y, int& w, int h);
// The scoreboard is up in the new look: it covers the screen, so the clusters and the radar stay away.
bool H9StHud_UnderBoard();
// The map's name as the player reads it: "rustwater" for h9_st_rustwater.
void H9StHud_MapName(char* out, size_t cap);
// From CHudTSStatus::Draw, CHudTSAmmo::Draw and CHudTSWeaponBar::Draw, past their own tests of what may be drawn.
void H9StHud_Vitals(int health, int armour, int stance, int freeSlots, int cash);
void H9StHud_Weapon(int type, int clip, int reserve, const char* mode, const char* ammo, int equipped, int active, float melee);
// The rows of the weapon bar's grid. TS's own is 17 (0 to 16); H9's army guns (54 to 63) stand below them.
#define H9ST_BAR_ROWS 24
struct H9StBarCell
{
	int type, clip, reserve;
};
// a cell that is no weapon: his combat shield, while he has one (H9StNote op 16). Taking it sends st_shield; the weapon stays in hand.
const int H9ST_BAR_SHIELD = 1000;
bool H9StHud_ShieldMsg(const void* buf, int size);
bool H9StHud_ShieldHave();
void H9StHud_ShieldGone(); // a new map, until the server says
// The same cells while the bar is shut: TS's passive bar in the new look (cl_showequipment 1 to 3 the level), over the weapon's cluster.
void H9StHud_Carried(const H9StBarCell (*cells)[H9ST_BAR_ROWS], const int* counts, int heldType, const HSPRITE* icons, int level);
// The picture of the weapon a death notice names, for the kill feed; false when it has none. a 0: only asks.
bool H9StHud_KillPicture(const char* weapon, float cx, float cy, float w, float h, unsigned char r, unsigned char g, unsigned char b, int a);
void H9StHud_Bar(const H9StBarCell (*cells)[H9ST_BAR_ROWS], const int* counts, int selCol, int selRow, int heldType, const HSPRITE* icons);
// From Strategy's HUD element (h9_strategy_hud.cpp): the zones, the clock, the next wave, what wants the side.
void H9StHud_Objective();
// Whether the objective cluster shows (this frame or the last), and the y under it.
bool H9StHud_OwnsBar(); // the cluster or a vote's strip stands this frame where the match bar's notice would
bool H9StHud_ObjectiveShown();
int H9StHud_ObjectiveBottom();
// A side's vote (h9_vote_v2.h): its message, and F1 to F4 while its strip shows (true: the key was its).
bool H9StHud_VoteMsg(const void* buf, int size);
bool H9StHud_VoteKey(bool down, int keynum);
// The match's summary (h9_stsum_v2.h): its message; H9StHud_Objective draws it.
bool H9StHud_SummaryMsg(const void* buf, int size);
void H9StHud_SummaryGone(); // a new map
bool H9StHud_SummaryUp();   // while it shows: no markers over it, no popups beside it
// The commander's FORCE WAVE button (h9_force_v2.h), beside the next wave's clock: its message; its drawing, from the command view's; a press,
// by a click on it (true: the click was its) or by its key.
bool H9StHud_ForceMsg(const void* buf, int size);
void H9StHud_ForceDraw(int mx, int my);
bool H9StHud_ForceClick(int mx, int my);
bool H9StHud_ForceKey();
// Its rectangle, for what must stand clear of it; false while it does not show.
bool H9StHud_ObjectiveRect(int& x, int& y, int& w, int& h);
