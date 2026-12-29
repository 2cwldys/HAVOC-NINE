// ---- H9 Strategy: its own frag, sword, knife and rocket launcher on the client (docs\STRATEGY.txt 10.2a) ------------------------------------------------------------
#pragma once

bool H9FieldGear_Here();                   // this map has them
const char* H9FieldGear_Name(int weapon);  // what weapon 24, 25, 34 or 41 is called then; nullptr: as the weapon table says
int H9FieldGear_ByKill(const char* name);  // the weapon a death notice's name means ("HR-7 Halcyon", "S-9 Warden Stock", "Throwing Trench Knife"); -1 none
bool H9FieldGear_Tube();                   // Strategy's own rocket launcher is on this map
bool H9FieldGear_InHand();                 // and in his hands now (its view model, a hands copy of it or his own)
