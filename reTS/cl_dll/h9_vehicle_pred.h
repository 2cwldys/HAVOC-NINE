// ---- H9 Strategy: the driver's client-side prediction of his vehicle ---------------------------------------------------------------
// dlls/h9_vehicle_move.h is the whole of it with no engine (the step the server runs too, the predictor, the wire); this is its
// engine half on the client: the tag put on each command, the step run from the engine's own prediction (HUD_PlayerMove) with
// pmove's traces, the server's word (H9VehSt), and the pose the view and the vehicle's model are drawn from. Inert unless the
// server has put the local player in a driver's seat (h9_vehicle_view.cpp says so). docs/STRATEGY.txt 8.10.3.
#pragma once

struct usercmd_s;
struct playermove_s;

void H9VehPred_Init();                                    // the message and the cvars, once
void H9VehPred_Seat(int ent, int type, bool driver);      // the local player's seat changed (H9Veh): starts or stops predicting
void H9VehPred_CreateMove(struct usercmd_s* cmd);         // CL_CreateMove: the command's tag while he drives
void H9VehPred_PlayerMove(struct playermove_s* ppmove);   // HUD_PlayerMove, the client's: steps his vehicle by this command
// The pose his vehicle is shown at, when it is being predicted now (false: draw it as anyone else's). angles: pitch, yaw, roll.
bool H9VehPred_Pose(int ent, float origin[3], float angles[3], float* steer, float* speed);
// for the debug line (cl_h9_veh_debug): commands the server has not answered, corrections so far, what is left of the last (units)
bool H9VehPred_Debug(int* waiting, int* corrections, float* error);
// The other vehicles and wrecks in pmove's physents but `self` (h9_vehicle_move.h World::Others), for this file's and the
// helicopter's prediction: they are met hull against hull, as on the server (client.dll item 260).
namespace h9veh
{
struct V3;
struct Other;
}
int H9VehPred_Others(struct playermove_s* pm, int self, const h9veh::V3& at, float reach, h9veh::Other* out, int max);
// the vehicles alone (no set pieces)
int H9VehPred_OthersOfVehicles(struct playermove_s* pm, int self, const h9veh::V3& at, float reach, h9veh::Other* out, int max);
// whether a physent is a vehicle or a vehicle's wreck, by its model's name
struct physent_s;
bool H9VehPred_IsVehicle(const struct physent_s* pe);
bool H9VehPred_IsFootprinted(const struct physent_s* pe); // a Strategy building met by its footprint (client.dll item 264)
