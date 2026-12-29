// ---- H9 Strategy: the radar, the world markers, the kill feed's place ----------------------------------------------------------------
// The Strategy mode's screen (docs\STRATEGY.txt 15.2, 15.3): a round radar at the top right (nodes, zones in their holders' colours, the
// side's players, vehicles, truck and buildings, the enemies it has spotted, the commander's marks), a glow on the ground and an icon over
// every zone and node, and the kill feed moved left of the radar. The server's feed is the message H9StRadar of st_radar.amxx
// (h9_strategy_calc.h says it byte by byte), sent to a game that says _h9st 1 in its userinfo.
//
// Everything here is inert until the server's HELLO says the mode is Strategy, and on a map that is not h9_st_: other modes look exactly as
// they did. h9_strategy_calc.h is the arithmetic, h9_strategy_draw.h the drawing (both tested without the game, tests\strategy_test.cpp);
// this is the engine's part. The cvars are in COMMANDS.txt (cl_h9_st_radar and the others).
#pragma once

// From CHud::Init: hooks H9StRadar, registers the cvars, the userinfo key _h9st and h9_st_radar_zoom, and adds the HUD element.
void H9Strategy_Init();

// From HUD_DrawTransparentTriangles: the glows on the ground under the zones and nodes (cl_h9_st_markers 1).
void H9Strategy_DrawWorld();

// True while the server has said this map plays Strategy (its HELLO) on an h9_st_ map: the team chat window, the fair haze.
bool H9Strategy_Active();
// True on an h9_st_ map, before its HELLO too (the side menu may come first).
bool H9Strategy_OnMap();

// A side's colour as the server gave it, on a Strategy map only; false (r g b untouched) when it gave none.
bool H9Strategy_TeamColour(int team, int& r, int& g, int& b);

// The x the kill feed's notices end at: left of the radar while it is drawn, else the screen's width (death.cpp).
int H9Strategy_FeedRight();

// The radar's square on the screen this frame (x y w h); false while it is not drawn. The Strategy notices stack under it (h9_stnote.cpp).
bool H9Strategy_RadarRect(int& x, int& y, int& w, int& h);

// True while the commander's top-down view is up (h9_commander_view.cpp sets it); the haze is thinned then, and the radar gives way to the
// view's minimap.
bool H9Strategy_TopDown();
void H9Strategy_SetTopDown(bool on);

namespace h9st
{
struct Overview;
}
// The full map's (h9_fullmap.cpp): the map's overview, its texture laid in a rectangle (false: none), the teammates the engine has put where it
// has them, and the ground under a point of the map (false: not found, the server finds it).
const h9st::Overview& H9Strategy_Overview();
bool H9Strategy_OverviewQuad(float x, float y, float w, float h, float u0, float v0, float u1, float v1);
// What the feed has said (the zones, nodes, buildings, units, marks): the commander's view draws its minimap from it.
namespace h9st
{
struct Model;
}
const h9st::Model& H9Strategy_Model();
void H9Strategy_SetKeyZone(int zone); // the key zone of a match by tickets, 0 none (h9_stnote.cpp reads it)
void H9Strategy_Live(h9st::Model& m);
bool H9Strategy_Ground(float wx, float wy, float& wz);

// The Strategy map (docs\STRATEGY.txt 15.6, 15.9) in a box of the screen: the map's overview under the radar's drawing, north up, the
// whole field; the player's own arrow where he stands. The Strategy window's map tab draws it (h9_sttab.cpp).
void H9Strategy_DrawMap(int x, int y, int w, int h);

// A click on that map (15.6): the world's point under the pixel (mx, my) of the box, and the ground's height there (haveZ: found by a trace;
// else the server finds the floor). False when the pixel is not on the map's disc.
bool H9Strategy_MapPick(int x, int y, int w, int h, int mx, int my, float& wx, float& wy, float& wz, bool& haveZ);
