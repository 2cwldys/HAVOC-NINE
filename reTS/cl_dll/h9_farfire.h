// ---- H9 Strategy: gunfire and explosions from far away (docs\STRATEGY.txt 10.2d) -----------------------------------------------------------
// The dull, late, rolling report of a gun or a blast past a few hundred units, blended with its own sound by distance. On h9_st_ maps only;
// cl_h9_st_farfire 0 turns it off, more or less than 1 its volume. h9_farfire_calc.h has the arithmetic, tools/strategy/far_sounds.py the files.
#pragma once

void H9Far_Init(); // cl_h9_st_farfire, cl_h9_st_gunfx
bool H9Far_On();   // a Strategy map with the layer on
void H9Far_Shot(int ent, int weapon, const float* origin, float slow); // a gun in hand, from EV_TSFire; not a silenced one
void H9Far_Vehicle(int ent, int kind);                                  // from H9VehFire
void H9Far_Blast(const float* origin, int magnitude, float slow);      // from TSP_Explosion
bool H9Far_Msg(int op, void* buf, int size);                            // H9StNote op 18: a sentry or a tower fires, far away (st_farfire.inc)
void H9Far_Frame();                                                     // plays what has arrived
