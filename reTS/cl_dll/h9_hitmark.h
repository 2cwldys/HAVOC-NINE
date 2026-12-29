// ---- H9 Strategy: the hit marker (docs\STRATEGY.txt 10.2c) -------------------------------------------------------------------------------
// st_hitmark.amxx says what a shot of this player's really did (H9StNote op 17); this draws it at his crosshair and plays a short quiet
// sound. cl_h9_st_hitmark 0 neither; cl_h9_st_hitmark_volume 0 the marker alone. h9_hitmark_calc.h has the rules and the shapes.
#pragma once

void H9Hitmark_Init(); // from CHud::Init: the cvars and the HUD element
// From H9StNote's handler, before anything else of it: true when the message was a marker's.
bool H9Hitmark_Msg(int op, const void* buf, int size);
