// msscript: TS's slow motion on a monster or on what it throws (host/slowmo.cpp)
#ifndef MSSLOWMO_H
#define MSSLOWMO_H

struct edict_s;
class CBaseEntity;

// Kept by each entity (CBaseEntity::m_Slow)
struct slowmo_t
{
	float Rate = 0;		// 0: not slowed
	int By = 0;			// the player whose slow motion it is
	float NextLook = 0; // when it is looked for again
	float Gravity = 0;	// its own, given back at the end
};

// At each think: the rate now, 1 when not slowed. A change of rate changes the flight
float MSSlow_Update(CBaseEntity *pEnt);
// The rate at the last think
float MSSlow_Rate(const CBaseEntity *pEnt);
// Who reads a player's slow motion: the rate he slows others to (0: none), and the rate he is at himself
typedef void (*slowread_f)(edict_s *pPlayer, float &Others, float &Own);
void MSSlow_SetReader(slowread_f pfnRead);
// A slow of others the plugin runs itself for a player (the Sandevistan, plugin/sandevistan.cpp): the monsters he sees and what
// they throw go to Rate, as with his slow motion, until it is set to 0. Not gated by msscript_slowmonsters
void MSSlow_SetSource(int Player, float Rate);
float MSSlow_Source(int Player);

#endif
