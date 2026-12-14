// H9: the local player's Smart Link locks on the client (h9_smartlink_client.cpp). ASCII only.
//
// msscript's lock message (the Smart Link implant, cl_dll/ms/smartlock*) hands the locks over with the setter; the fire core
// (ev_ts.cpp) reads them to bend the shooter's own predicted shots as the server bends them (dlls/h9_smartlink_calc.h).
// Entity indices, at most H9SMART_CLIENT_LOCKS of them; the rest are dropped. n 0 (or less) clears them.
#pragma once

#define H9SMART_CLIENT_LOCKS 3

void H9Smart_SetClientLocks(int n, const int *entindex, float scale);

// How many locks there are (0 to 3); entindex[3] and *scale filled when not NULL
int H9Smart_GetClientLocks(int *entindex /*[3]*/, float *scale);
