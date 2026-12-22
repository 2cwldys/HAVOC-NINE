// ---- H9 Strategy: the parachute as the games draw it (docs\STRATEGY.txt 8.24) ----------------------------------------------------------------
// The server says who hangs under one (H9Para, dlls/h9_parachute.cpp); this draws the canopy over him in his side's colour, and tells the
// player himself, while he falls high enough, which key opens it. The rules and the movement are pm_shared/h9_parachute.h.
#pragma once

struct alight_s;

void H9Para_ViewInit(); // H9Para
void H9Para_ViewVidInit();
void H9Para_CreateEntities();                                                // from HUD_CreateEntities
void H9Para_Tint(const struct cl_entity_s* ent, struct alight_s* lighting); // the canopy of a side without a skin of its own
void H9Para_DrawScreen();                                                    // "Hold SPACE: parachute"
