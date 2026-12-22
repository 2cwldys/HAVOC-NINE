// ---- H9 Strategy: the people in the vehicles' seats, drawn in them (cl_h9_veh_crew; docs\STRATEGY.txt 8.1) -----------------------------
// The server hides a seated player and says who sits where (the message H9VehCrew, dlls/h9_vehicle.cpp SendCrew). For every vehicle in
// view each rider whose seat can be seen from outside is drawn as his own player model, posed on the seat with his hands on what he
// works (h9_vehcrew_calc.h), from the vehicle's own bones of the same frame, so he turns with the turret and never lags behind.
#pragma once

struct cl_entity_s;

void H9VehCrew_Init();    // from H9Veh_Init: the message and the cvar
void H9VehCrew_VidInit(); // a map change

// From H9Veh_NoteEntity: this vehicle is drawn this frame. standIns: its model has stock figures of its own (its body number), put away
// while its crew is drawn.
void H9VehCrew_NoteVehicle(struct cl_entity_s* ent, bool standIns);

// From HUD_CreateEntities: the riders of the vehicles noted this frame.
void H9VehCrew_CreateEntities();

// One of the entities H9VehCrew_CreateEntities added; drawn by CStudioModelRenderer::StudioDrawCrew (h9_vehcrew.cpp).
bool H9VehCrew_IsCrew(const struct cl_entity_s* ent);

// From StudioDrawModel: the bones a vehicle is drawn with this frame.
void H9VehCrew_NoteBones(const struct cl_entity_s* ent, const void* studiohdr, const float (*bones)[3][4], int frame);

// An MG Tower's gun (dlls/h9_towerman.cpp) has its man in the same message, and is drawn by the same code. AtTower: this player stands at one
// (its ground entity's number, 0 none), and his own entity is not drawn beside the man at the grips.
int H9VehCrew_AtTower(int player);

// Who sits in seat 0..7 of this vehicle: a player's number, -1 an AI driver, 0 nobody or not known.
int H9VehCrew_Rider(int vehicle, int seat);

// From TS_AimNames, whose trace ended `seen` units off on the entity hitEnt (0 none): the man in a seat the crosshair is on, by name; else,
// for a vehicle of his own side, what it is and who is in it ("Tank: Ada (driver), Boris (gunner)"). False: neither.
bool H9VehCrew_AimText(const float* eye, const float* dir, float seen, int hitEnt, char* out, int cap, bool* enemy);
