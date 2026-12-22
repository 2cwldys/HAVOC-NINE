// ---- H9 Strategy: the client's half of the ground vehicles (dlls/h9_vehicle.cpp; docs\STRATEGY.txt 8) ----------------------------------
// A player in a vehicle's seat (the server says so with H9Veh) sees from his seat's eye with his own mouse look, worked out here from the
// vehicle's entity as the engine draws it (its interpolated origin and angles, the turret's controllers) and the type table of
// dlls/h9_vehicle_calc.h, so the view turns with no delay; cl_h9_veh_chase 1 (or R in a vehicle) looks from behind the vehicle instead.
// The number keys move him to seat 1..8 (h9_veh_seat); his movement is not sent (the buttons are: the server drives from them) and his
// own guns predict nothing. The crew's HUD (H9VehHud): hull and armour by facing, the seats, the guns' readiness, a crosshair and where
// the turret's gun points. Every vehicle in view puffs exhaust and, at speed, dust (cl_h9_veh_fx). Off a vehicle nothing here does anything.
#pragma once

struct ref_params_s;
struct cl_entity_s;

void H9Veh_Init();    // from CHud::Init: the messages H9Veh and H9VehHud, the cvars cl_h9_veh_chase, cl_h9_veh_hud, cl_h9_veh_fx, the HUD element
void H9Veh_VidInit(); // a map change: out of any seat, the sprites looked up again

// He is in a vehicle's seat now.
bool H9Veh_InSeat();
// "Gunner / Artillery" of the seat he sits in; false in none.
bool H9Veh_SeatTitle(char* out, int cap);

// From V_CalcRefdef after the normal refdef: his seat's eye (or the chase camera) and his own view angles, the screen's shake kept.
void H9Veh_ApplyCamera(struct ref_params_s* pparams);

// He watches somebody who sits in a vehicle: the camera follows the vehicle as it is drawn; first person is that seat's eye and that man's
// aim. False: his target sits in none.
bool H9Veh_SpectatorCamera(struct ref_params_s* pparams);

// From the slot commands (ammo.cpp TS_MenuTakesSlot): in a seat the number keys 1..8 change seat. True when it took the key.
bool H9Veh_TakesSlot(int slot);

// From TeamFortressViewport::KeyInput: R in a seat switches the chase camera. True when it took the key.
bool H9Veh_KeyInput(bool down, int keynum, const char* binding);

// From HUD_DrawTransparentTriangles: the track and tyre marks every vehicle in view left on the ground (cl_h9_veh_marks).
void H9Veh_DrawMarks();

// From HUD_AddEntity: a vehicle in view, for its exhaust, dust and marks.
void H9Veh_NoteEntity(struct cl_entity_s* ent, const char* modelname);

// From the studio renderer's bone controllers: his own vehicle's turret (when he lays it) and steered wheels (when he drives it) as he
// sees them this frame, in degrees, in place of the entity's bytes. True when `index` (0 turret, 1 gun, 2 and 3 the wheels) is one of those.
bool H9Veh_Controller(const struct cl_entity_s* ent, int index, float* degrees);

// He sits in this seat of this vehicle and looks out of his own eyes, not from behind it (h9_vehcrew.cpp does not draw him then).
bool H9Veh_LooksFrom(int vehicle, int seat);

// What a vehicle in view is ("Tank"; null: no vehicle), a seat of it in lower case ("driver"), and the seat he himself has in it (-1 none).
const char* H9Veh_TitleOf(int vehicle);
const char* H9Veh_SeatNameOf(int vehicle, int seat);
int H9Veh_SeatOf(int vehicle);

// Where a point of a vehicle in view (at rest, in its model's space; on: ON_ what it turns with) is drawn this frame, and which way the gun
// there points: the turret's gun as laid, any other along yaw and pitch in the hull's frame. False when it is not in view.
bool H9Veh_GunAt(int vehicle, int on, const float at[3], float yaw, float pitch, float pos[3], float dir[3]);
