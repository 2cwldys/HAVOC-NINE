// Combat shielding, an item of Apollo RP's that a player wears on roleplay and adventure maps (docs/ARP_SHIELDING.txt), as the monsters and their
// scripts meet it. The points are counted by the game's library (reTS dlls/h9_shielding.cpp). It is not the character's own shield (shield.h), which
// comes after it. With nobody's on, or a library that has none, every function here leaves things as they are.
#pragma once

typedef float (*shieldabsorb_f)(edict_t *pPlayer, entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType); // what is left of the damage
typedef float (*shieldpoints_f)(edict_t *pPlayer);																					   // what his has left; 0: none is on
// A katana's guard, or that of what is held as one (the club, the machete): reTS dlls/h9_blade.cpp counts its stamina
typedef float (*bladestops_f)(edict_t *pPlayer, edict_t *pStriker, float flDamage); // what his guard, or a knife held up, leaves of the blow
void MSBlade_SetReader(bladestops_f pfnStops);
void MSBlade_SetSkill(float (*pfnShare)(CBaseEntity *pPlayer)); // the share of a blow left to a guard by his skill with the weapon (equip.cpp)
bool MSBlow_IsMelee(CBaseEntity *pAttacker, struct damage_t &Damage); // struck with the body or what is in its hand: not thrown, shot or lasting harm
bool MSBlade_Stops(CBaseEntity *pVictim, CBaseEntity *pAttacker, float &flDamage); // a blow at a player that is melee: his guard took it whole; a knife held up lessens it

void MSShielding_SetReader(shieldabsorb_f pfnAbsorb, shieldpoints_f pfnPoints); // the plugin's, from the game's library; the harness has its own

bool MSShielding_On(CBaseEntity *pEntity); // a player whose shielding is on
// A blow at a player, before his armour, his class and his own shield (each host's MSHost_PlayerTakeDamage): what is left of it
float MSShielding_Take(edict_t *pPlayer, entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType);
// The blow pBy struck at him just now, with its body or with what it threw, was taken whole: nothing that comes with the blow takes hold
bool MSShielding_Took(CBaseEntity *pVictim, CBaseEntity *pBy);
// Health a script takes away without a blow: what is left of flLoss, and what his health becomes when a script sets it to flWanted
float MSShielding_Loss(CBaseEntity *pVictim, CBaseEntity *pBy, float flLoss);
float MSShielding_Health(CBaseEntity *pVictim, float flWanted);
