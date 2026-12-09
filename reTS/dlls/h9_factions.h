// H9: factions that players make, the game library's half (h9_factions.cpp).
#pragma once

static const int H9_FACTION_TEAM = 3;               // the index of the team they share, the fourth of mp_teamlist

void H9Factions_Init();                             // GameDLLInit: the command h9_faction
void H9Factions_Messages();                         // LinkUserMessages
void H9Factions_MapStart();                         // ServerActivate
void H9Factions_Join(edict_t* ent);                 // CHalfLifeTeamplay::InitHUD: the joiner hears of everybody
void H9Factions_Leave(int slot);                    // ClientDisconnect
int H9Factions_Of(int slot);                        // the faction's number, 0 for none
