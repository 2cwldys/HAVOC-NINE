// ---- H9 Strategy: the name plates and the commander's star in the game (h9_stplates_v2.h draws them) ------------------------------------------
// cl_h9_st_plates 1 (default): over every teammate and own vehicle in view a plate with the name, his class's icon left of it and the health, the
// full one under the crosshair; it stands in for TS's green name, its green dots, the server's aim plaque and the class icon that floats over
// everybody of the side, with a plate or without (sudden death's markers over the other side stay). 0: those again. The star has no switch here: the server's st_cmd_star. The other side's people get none, and the server sends nothing of their health or of who commands them.
#pragma once

struct cl_entity_s;

void H9StPlates_Init(); // from CHud::Init, before the radar's: every other element is drawn over them
void H9StPlates_VidInit(); // from CHud::VidInit: the last map is forgotten
// The plates stand in for the aim name, the dots and the aim plaque.
bool H9StPlates_On();
// From H9Veh_NoteEntity: this vehicle is drawn this frame.
void H9StPlates_NoteVehicle(const struct cl_entity_s* ent);
// From HUD_AddEntity: ts_matchmode's class icon over a man of one's own side while the plates are on (true: not drawn).
bool H9StPlates_HideIcon(struct cl_entity_s* ent, const char* modelname);
// From TS_AimNames: the entity under the crosshair, 0 none.
void H9StPlates_Aimed(int ent);
