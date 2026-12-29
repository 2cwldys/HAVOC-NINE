// ---- H9 Strategy: rounds that strike and rounds that pass (docs\STRATEGY.txt 10.2g; h9_stimpact_calc.h has the rules) ----------------------
#pragma once

void H9Imp_Init();                  // cl_h9_st_impacts
bool H9Imp_On();                    // a Strategy map with them on
char H9Imp_Thing(int ent, bool& rings); // what a vehicle, a building, a sentry is made of (they take no blood), 0 a man
bool H9Imp_Strike(const float* at, char material, int pitch); // the surface's sound; true when a ricochet is to follow
void H9Imp_Snap(const float* at, float miss, float from);     // a round past the listener, fired `from` units away
