// H9: combat shielding, the game library's half (h9_shielding.cpp, docs\ARP_SHIELDING.txt). ASCII only.
#pragma once

void H9Shielding_Init();                 // GameDLLInit: the command h9_shielding
void H9Shielding_Messages();             // LinkUserMessages: H9Shld
void H9Shielding_MapStart();             // ServerActivate
void H9Shielding_Frame();                // StartFrame: the recharge, the end with a death, what the plugin and the games are told
void H9Shielding_Join(edict_t* ent);     // CHalfLifeTeamplay::InitHUD: the joiner hears who has one on
void H9Shielding_Leave(int slot);        // ClientDisconnect

// CBasePlayer::TraceAttack: a shot or a blow lands there. True: his shielding has it, so there is no blood, no sound of flesh and no cry
bool H9Shielding_Trace(edict_t* ent, const Vector& at, int bitsDamageType);

// CBasePlayer::TakeDamage, before the armour: what is left of the damage for the player. Also exported as H9Shielding_Absorb, for msscript,
// whose monsters' blows meet a class shield before they come to TakeDamage
float H9Shielding_Take(edict_t* ent, entvars_t* pevInflictor, entvars_t* pevAttacker, float flDamage, int bitsDamageType);
