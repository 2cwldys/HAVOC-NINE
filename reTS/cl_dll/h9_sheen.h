// ---- H9 rarity sheen ---------------------------------------------------------------------------------------------------------------
// A rolled weapon (msscript's gear: Worn, Sound, Fine, Prized, Singular) in someone's hands has now and then a brief pass of light along
// it in its tier's colour, fainter and rarer the more worn it is: on the view model and on the weapon model others see, bots included.
// The server (msscript's sheen.cpp) says what each player holds in MSSlots op 3 (h9_sheen_calc.h has the bytes and the timing). This
// file marks the weapon's entity for the renderer for the one draw (curstate.fuser4 and vuser4; gl_studio.c R_StudioSheenBegin draws
// it: colour only, nothing moves). cl_h9_rarity_sheen (saved, 1): 0 none, more or less than 1 stronger or fainter (up to 3).
#pragma once

struct cl_entity_s;

// From MSSlots_Init and MSSlots_VidInit (ms/weaponslots.cpp): the cvar; a new map forgets what everyone held.
void H9Sheen_Init();
void H9Sheen_VidInit();
// MSSlots op 3 (ms/weaponslots.cpp hands it over). False: not one this client reads.
bool H9Sheen_Message(const void* buf, int size);
// Around the draw of a weapon model held by player (1..): marks ent while his weapon's pass runs. True: H9Sheen_End(ent) after the draw.
bool H9Sheen_Begin(struct cl_entity_s* ent, int player, double time);
void H9Sheen_End(struct cl_entity_s* ent);
// The player whose weapon the view model is: the local player, or the one watched in first person.
int H9Sheen_ViewPlayer();
// ---- end H9 rarity sheen ---------------------------------------------------------------------------------------------------------
