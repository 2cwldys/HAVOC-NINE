// H9 quick throw (h9_quickthrow.cpp): the key J (ms_ability grenade) throws a grenade while the weapon stays in the hands, in every mode.
// The grenade is TS's own (CM61Grenade, as TS's hand throw: its overhand force, its 3 s fuse, its blast). His model plays TS's throw
// (TSA_GRENADE), the view of an H9 game shows his left arm toss it beside the raised weapon (H9QThrow) and the grenade leaves from that hand.
#pragma once

void H9QuickThrow_Init();     // the cvar h9_grenade_enemiesonly (game.cpp)
void H9QuickThrow_Messages(); // H9QThrow (UserMessages.cpp)

// TS's grenade going off (CM61Grenade::WaitThink, around its TSExplosion): who it spares. Begin: the grenade, where it goes off; a plugin's
// own creatures take their damage from the plugin then (SetGrenadeHooks). Spares: whether TSExplosion leaves that one alone: on the
// plugin's roleplay and adventure maps (H9QT_BLAST_ENEMIESONLY) with h9_grenade_enemiesonly 1 the thrower, a player of his team (the game
// rules' PlayerRelationship) and one of his squad (the physics key h9grp that Apollo RP's ARP_H9Tags sets, the same number not 0); a
// creature of the plugin's. End: after TSExplosion
class CBaseEntity;
void H9Grenade_BlastBegin(CBaseEntity* grenade, const Vector& at);
bool H9Grenade_Spares(CBaseEntity* victim, entvars_t* inflictor); // false for any other blast (inflictor: TSExplosion's)
void H9Grenade_BlastEnd();
// client.cpp, ClientCommand: ms_ability grenade where no Metamod plugin has taken it (msscript takes it on its maps): the grenade he
// carries. True when it was that command
bool H9QuickThrow_ClientCommand(edict_t* pEntity);

// ---- for a Metamod plugin (msscript's src/plugin/abilities.cpp, which keeps a copy of what follows) ---------------------------------
// The library exports  extern "C" const h9quickthrow_api_t* H9QuickThrow_GetInterface(int version)

#define H9QUICKTHROW_API_VERSION 2 // 2 appended SetGrenadeHooks; a plugin that asks for 1 is served the same table

struct h9quickthrow_api_t
{
	int version; // H9QUICKTHROW_API_VERSION

	// The TS grenade he carries (TS's grenade weapon, in his weapon slots) thrown, one of them used up. 1 thrown; 0 he carries
	// none; -1 not now (dead, a Mech, a grenade of his own hand in the throw, the last throw not over)
	int (*ThrowCarried)(edict_t* player);

	// TS's own grenade thrown from his hand, as the quick throw throws it, not taken from his weapons (the caller has taken it from
	// an inventory). 1 thrown; -1 not now, as above
	int (*ThrowTS)(edict_t* player);

	// Only the quick throw's look (his model's throw, his view's left arm) and where the grenade leaves his hand
	// (hand[3]): for a grenade of the caller's own. 1, or -1 not now, as above
	int (*Show)(edict_t* player, float* hand);

	// Version 2. TS's grenade on the plugin's own creatures: when a thrown M61 goes off, blast(thrower, at) deals the plugin's damage to its
	// creatures near (thrower: the player who threw it, or NULL), and TS's blast then leaves every entity owns(ent) answers 1 for alone. NULLs:
	// none. The hooks hold until they are set again
	void (*SetGrenadeHooks)(int (*blast)(edict_t* thrower, const float* at), int (*owns)(edict_t* ent));
};

// What blast answers, bits: it dealt its damage to its creatures (TS's blast leaves those owns names alone); this map's grenades hurt
// enemies only (h9_grenade_enemiesonly: not the thrower, his team or his squad). 0: TS's own blast, for everything
#define H9QT_BLAST_CREATURES 1
#define H9QT_BLAST_ENEMIESONLY 2
