// ---- H9 Strategy: the side's voice on the radio (docs\STRATEGY.txt 15.12) -------------------------------------------------------------------
// The server says who hears what and when (H9StNote op 19); the lines are the game's own files, sound\h9\strategy\radio
// (tools/strategy/radio_lines.py makes them). cl_h9_st_callouts is their volume, 0 none.
#pragma once

void H9Callouts_Init();                          // cl_h9_st_callouts
bool H9Callouts_Msg(int op, void* buf, int size); // op 19: byte voice (1 or 2), byte event, byte letter (1 = A, 0 none)
