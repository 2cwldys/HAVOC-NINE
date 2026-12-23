// H9 gore, the server's half (h9_gore.cpp): the rule's inputs gathered, its answer kept as the body's state, the message.
// Nothing here changes damage, health, a kill, a score or an entity: the calls look on.
#pragma once

void H9Gore_Init();     // the cvars (game.cpp)
void H9Gore_Messages(); // H9Gore (UserMessages.cpp)
void H9Gore_MapStart(); // client.cpp, ServerActivate
void H9Gore_Frame();    // client.cpp, StartFrame: the physics key h9rd (h9_ragdoll) of every player

// A player's hit as the game counts it (CBasePlayer::TraceAttack), the blow it adds up to (TakeDamage, after the armour) and his death
void H9Gore_Hit(CBasePlayer* pPlayer, entvars_t* pevAttacker, float flDamage, const Vector& vecDir, const TraceResult* ptr, int bitsDamageType);
void H9Gore_Damage(CBasePlayer* pPlayer, entvars_t* pevInflictor, entvars_t* pevAttacker, float flDamage, int bitsDamageType);
void H9Gore_Died(CBasePlayer* pPlayer);
// The puff of a hit (TraceAttack, in place of PTakeDam): true when he is a machine, and it is done: oil for a droid, nothing for a mech, and for
// both the smoke off the armour
bool H9Gore_MachineHit(CBasePlayer* pPlayer, const Vector& vecAt, const Vector& vecDir, float flDamage, bool armored);
void H9Gore_Corpse(CBasePlayer* pPlayer, CBaseEntity* pCorpse); // his body takes over what he lost

// A bullet's or a blade's way, and a blast: bodies on the ground are not solid, so the game's own trace does not find them
bool H9Gore_ClientCommand(edict_t* pEntity); // client.cpp, ClientCommand: h9rp, where a game's ragdoll lies; true when it was that
void H9Gore_Line(const Vector& vecFrom, const Vector& vecTo, entvars_t* pevAttacker, float flDamage, int bitsDamageType);
// A cannon's or an artillery piece's shell, a rocket: whom it kills in this frame bursts. pDirect: what it struck itself, always; others within
// flInner of vecAt by flChance. Told before the damage is done
void H9Gore_Burst(const Vector& vecAt, float flInner, float flChance, CBaseEntity* pDirect);
void H9Gore_Blast(const Vector& vecAt, float flDamage, float flInner, float flOuter);

int H9Gore_Word(const edict_t* pEdict, bool player); // entity_state_t's iuser4 (client.cpp, AddToFullPack)

// ---- for a Metamod plugin with creatures of its own (msscript's src/plugin/gore.cpp) ------------------------------------------------
// The library exports  extern "C" const h9gore_api_t* H9Gore_GetInterface(int version)

#define H9GORE_API_VERSION 1

struct h9gore_victim_t
{
	edict_t* ent;
	float maxHealth;
	float chance; // times every chance for it; 0: nothing ever comes off
	int blood;    // 2 with a human shape is a droid. 0 red, 1 green, 2 a machine's oil, 3 none, 4 yellow
};

struct h9gore_api_t
{
	int version;
	int (*On)(); // h9_gore
	// before the damage is taken: what the hit really does, after every resistance and bonus. point and dir may be null (a blast, a burst),
	// hitgroup 0 when not known
	void (*Blow)(const h9gore_victim_t* victim, edict_t* attacker, edict_t* inflictor, const float* point, const float* dir, int hitgroup, float damage, int bits);
	void (*Died)(const h9gore_victim_t* victim); // as it dies, in the frame of the killing blow
	void (*Spray)(const h9gore_victim_t* victim, const float* point, const float* dir, float damage); // only the blood of a hit that Blow is not told of
	// a blast, before its blows: where it is, and the bodies on the ground near it
	void (*Blast)(const float* at, float damage, float inner, float outer);
};
