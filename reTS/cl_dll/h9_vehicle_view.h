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
// The seat he is in, of which vehicle, as one number: another number, another seat. -1 none.
int H9Veh_SeatNow();
// "Gunner / Artillery" of the seat he sits in; false in none.
bool H9Veh_SeatTitle(char* out, int cap);

// From V_CalcRefdef after the normal refdef: his seat's eye (or the chase camera) and his own view angles, the screen's shake kept.
void H9Veh_ApplyCamera(struct ref_params_s* pparams);

// At an MG Tower's gun the camera is the gun's own: 0 its ring sight, 1 from behind; -1: he is at none (in_camera.cpp CL_IsThirdPerson).
int H9Veh_TowerView();

// How fast the mouse turns the view now: 1, at a vehicle's gun cl_h9_veh_sens.
float H9Veh_MouseScale();

// With every command: which line his crosshair is on, the seat's or the camera's behind the vehicle (usercmd_t::impact_position[2]).
void H9Veh_AimToCmd(struct usercmd_s* cmd);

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

// From the studio renderer, as a model is drawn: its attachments are right only now; a vehicle's exhausts (1, and 2 on the tank) are kept.
void H9Veh_NoteDrawn(const struct cl_entity_s* ent, int attachments);

// From the studio renderer's bone controllers: his own vehicle's turret (when he lays it) and steered wheels (when he drives it) as he
// sees them this frame, in degrees, in place of the entity's bytes. True when `index` (0 turret, 1 gun, 2 and 3 the wheels) is one of those.
bool H9Veh_Controller(const struct cl_entity_s* ent, int index, float* degrees);

// The gunship's gun under its nose turns by its bones (chin_yaw, chin_pitch), as its model has no controller left: its aim in degrees,
// yaw + left, pitch + up; `between` 0..1 from the entity's last state to this one. False: no gunship.
bool H9Veh_ChinGun(const struct cl_entity_s* ent, const char* modelname, float between, float* yaw, float* pitch);

// He sits in this seat of this vehicle and looks out of his own eyes, not from behind it (h9_vehcrew.cpp does not draw him then).
bool H9Veh_LooksFrom(int vehicle, int seat);

// What a vehicle in view is ("Tank"; null: no vehicle), a seat of it in lower case ("driver"), and the seat he himself has in it (-1 none).
const char* H9Veh_TitleOf(int vehicle);
const char* H9Veh_SeatNameOf(int vehicle, int seat);
int H9Veh_SeatOf(int vehicle);

// Where a point of a vehicle in view (at rest, in its model's space; on: ON_ what it turns with) is drawn this frame, and which way the gun
// there points: the turret's gun as laid, any other along yaw and pitch in the hull's frame. False when it is not in view.
bool H9Veh_GunAt(int vehicle, int on, const float at[3], float yaw, float pitch, float pos[3], float dir[3]);
