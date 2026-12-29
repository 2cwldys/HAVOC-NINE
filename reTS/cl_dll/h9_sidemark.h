// ---- H9 Strategy: the side mark on soldiers (docs\STRATEGY.txt 15.2c, cl_h9_st_sidemark) --------------------------------------------------------
// A band or a sash of cloth in the side's colour on players, bots and AI soldiers, in another place of the body for each side (h9_sidemark_calc.h).
// On h9_st_ maps alone. It is drawn with the solid things of the world: walls, hills, smoke and fog cover it as they cover him.
#pragma once

struct cl_entity_s;
struct alight_s;

void H9SideMark_Init(); // CHud::Init: the cvar
// StudioModelRenderer, once a body's bones and light are set up. body: the bodyparts' number it is drawn with; kind 1 to 4 a side, 5 neutral, 0 none
void H9SideMark_Note(const struct cl_entity_s* ent, const void* studiohdr, int body, const float (*bones)[3][4], const struct alight_s* light, int kind, int frame);
int H9SideMark_OfPlayer(int slot); // his side while he lives, 0 none
int H9SideMark_OfSoldier(const struct cl_entity_s* ent); // what the server says of it (common/h9_sentside.h)
void H9SideMark_Draw(); // HUD_DrawNormalTriangles
