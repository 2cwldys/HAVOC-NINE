// ---- H9 Strategy: the vehicle designer's window in the game (h9_vehdes_v2.h draws it) -----------------------------------------------------------
// The server opens it (st_factory: the Designer row of the Vehicles tab, .designer, .refit, the depot's E menu) and sends what a design is made
// of. Every click is worked out here at once; order, request, save, refit and delete go to the server as "st_des_do <what> <cells> [name]", which
// checks all of it again.
#pragma once

void H9VehDes_Init();
// H9StNote's ops 10 to 13; true when it was one of them.
bool H9VehDes_Msg(int op, const void* buf, int size);
// It is up: the cursor, the clicks and the keys are its own.
bool H9VehDes_IsUp();
void H9VehDes_HandleMouse(int buttons);
bool H9VehDes_KeyInput(bool down, int keynum);
// The vehicle type (h9_vehicle_calc.h TYPE_*) of a model the server named as a look or a host's own; 0 not one. missing: this game lacks the file.
int H9VehDes_LookType(const char* model, bool* missing);
// ---- end H9 vehicle designer ---------------------------------------------------------------------------------------------------------------------
