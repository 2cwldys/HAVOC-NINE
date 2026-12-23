// ---- H9 Strategy: the pilot's client-side prediction of his helicopter (client.dll item 220) ------------------------------------------
// dlls/h9_heli_move.h is the whole flight with no engine (the step the server runs too, the predictor, the wire); this is its engine
// half on the client, called from h9_vehicle_pred.cpp's entry points, which a helicopter (a vehicle type whose drive is DRIVE_AIR)
// takes over: the tag and the look put on each command, the step run from the engine's own prediction with pmove's traces, the
// server's word (H9HeliSt), and the pose the view and the model are drawn from. docs/STRATEGY.txt 8.11.
#pragma once

struct usercmd_s;
struct playermove_s;

void H9HeliPred_Init();                                  // the message and the cvars, once
void H9HeliPred_Seat(int ent, int type, bool pilot);     // the local player's seat changed (H9Veh)
bool H9HeliPred_CreateMove(struct usercmd_s* cmd);       // true: he flies a helicopter, and the command has its tag and his look
bool H9HeliPred_PlayerMove(struct playermove_s* ppmove); // true: his helicopter was stepped by this command (or would have been)
bool H9HeliPred_Pose(int ent, float origin[3], float angles[3], float* speed); // the pose it is shown at, while it is predicted
bool H9HeliPred_Debug(int* waiting, int* corrections, float* error);
bool H9HeliPred_IsAir(int type);                         // the type flies
bool H9HeliPred_Chase();                                 // cl_h9_heli_chase: the camera behind a helicopter (any seat)
void H9HeliPred_ToggleChase();
