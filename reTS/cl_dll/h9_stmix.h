// ---- H9 Strategy: the mix (docs\STRATEGY.txt 10.2h; h9_stmix_calc.h has the rules) -------------------------------------------------------------
#pragma once

void H9Mix_Init();                                                    // cl_h9_st_mix
void H9Mix_View(const float* origin, const float* angles, int entity); // where he hears from: the view of this frame
void H9Mix_Frame();                                                   // on or off with the map and the cvar
