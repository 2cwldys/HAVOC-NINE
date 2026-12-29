// ---- H9 Strategy: a helicopter's damage and flight, seen and heard (docs\STRATEGY.txt 8.25) ----------------------------------------------
// Drawn and played by each client from what the vehicle's entity says: its skin (the damage), its rotor's rate, body 1 (it burns), its
// movement. Smoke from the engines, light under two thirds of its health, thick and dark with sparks under a third, black with fire near
// its end, left behind along its way; a turbine under the rotor's beat, a start and a run-down, a rough engine under a third, a tone for
// those inside near its end. cl_h9_veh_fx 0 draws nothing, cl_h9_heli_sounds 0 leaves the rotor alone (the server's loop).
#pragma once

struct cl_entity_s;

void H9HeliFx_Init();
void H9HeliFx_VidInit();
// From H9Veh_NoteEntity: a helicopter in view, drawn there. type: TYPE_*, its own places and voices. inside: he sits in it. blades: its rotor's loop
void H9HeliFx_Note(const struct cl_entity_s* ent, int type, const float origin[3], const float angles[3], bool inside, const char* blades);
void H9HeliFx_Frame(); // once a frame: one that is gone falls silent
