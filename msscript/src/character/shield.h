// msscript: the players' shield on adventure maps, the genre's: a bar of points over the health that takes a monster's
// blow first, and comes back by itself a few seconds after the last damage. Health does not come back by itself (only
// health pickups and the Engineer's heal station and pulse give it). Host-free: the harness and the plugin share it
// (src/character/shieldcore.cpp: the numbers and the rules); what the plugin adds in TS (the HUD message, the break's
// sound and flash, the console command) is src/plugin/shield.cpp.
#pragma once

class CBasePlayer;

// A class's shield: the numbers are the table at the top of shieldcore.cpp
struct msshieldnums_t
{
	float Max;		// points when full
	float Delay;	// seconds after the last damage before it starts to come back
	float FullTime; // seconds it takes to come back from empty to full (the rate is Max / FullTime)
};
const msshieldnums_t &MSShield_Nums(int Class); // the class's, or the table's own for a player without a class
// The class's numbers with the worn armour's recovery (its rolled regen stat, rolls.h MSRSTAT_REGEN: 0.5 to 3 by tier) on
// an adventure map: the delay shorter and the recharge faster, by the table at the top of shieldcore.cpp
msshieldnums_t MSShield_NumsWith(int Class, float Recovery);
// What a recovery does, as the windows say it: seconds sooner and percent faster (whatever the class)
void MSShield_RecoveryParts(float Recovery, float &Sooner, float &FasterPercent);

// What happened since the plugin last asked (msshield_t::Events)
enum
{
	MSSHIELD_EV_HIT = 1,	   // it lost points to a blow
	MSSHIELD_EV_BROKE = 2,	   // a blow took the last of it
	MSSHIELD_EV_RECHARGE = 4, // it started to come back
	MSSHIELD_EV_FULL = 8,	   // it is full again
};

struct msshield_t
{
	void *pBound;	   // the stand-in this state is for: a new one (a player who joined) starts afresh
	int Class;		   // the class its numbers are from (-1: none)
	bool On;		   // the player has a shield now: alive, on an adventure map
	bool WasAlive;	   // to tell a new life
	bool Broken;	   // emptied by a blow and not yet coming back
	bool Recharging;   // coming back now
	float Points, Max; // what it holds, and the most
	float Delay, Rate; // the class's wait after damage, and points a second it comes back at (with the recovery)
	float Recovery;	   // the worn armour's recovery (its regen stat), set by equip.cpp
	float LastHit;	   // the time of the last damage (to the shield or to the health)
	float LastHealth;  // the health last seen, to tell damage that went past the shield (a fall, TS's own)
	float LastStep;	   // the time it was last brought up to date
	int Events;		   // MSSHIELD_EV_ bits not yet taken by the plugin
};

// The rules alone, on a state and a clock (no player): what the tests and the per-player calls below run
void MSShield_Setup(msshield_t &S, int Class, float Now, float Recovery = 0); // full, with the class's numbers and the recovery
void MSShield_Recover(msshield_t &S, float Recovery);		   // a new recovery (armour put on or off): delay and rate, the points kept
float MSShield_Take(msshield_t &S, float Damage, float Now);	   // a blow: the points it takes, and what goes past (returned)
void MSShield_Step(msshield_t &S, float Now);				   // the recharge, up to the time Now
float MSShield_RechargeLeft(const msshield_t &S, float Now);   // seconds until it starts coming back (0: coming back or full)

// Per player (the plugin's and the harness's)
msshield_t *MSShield_Of(CBasePlayer *pPlayer);			   // the player's shield, NULL when they have none now
float MSShield_Absorb(CBasePlayer *pPlayer, float Damage); // a monster's blow: what is left for the health
void MSShield_Heal(CBasePlayer *pPlayer, float Amount);	   // the Engineer's heals fill it as well
void MSShield_Update(CBasePlayer *pPlayer);				   // every frame: a new life is full, damage past it waits the delay, the recharge
void MSShield_SetRecovery(CBasePlayer *pPlayer, float Recovery); // the worn armour's regen stat (equip.cpp, 4 times a second)
void MSShield_Forget(int idx);							   // a player left
void MSShield_ForgetAll();								   // a map starts or ends

// The hit's glow on the player's model (shield.cpp): a thin, faint blue shell for a moment at a blow the shield takes, so
// that teammates see who still has one. At most one every MSSHIELD_GLOW_GAP; never over a look the entity already has
// (poison's green shell, the Engineer's barrier, a script's glow, a render mode): those come first. The look from before
// is given back exactly, and if another effect took the entity meanwhile and later gives back our shell, ours is taken
// off then (so a shell saved over ours never stays for good).
#define MSSHIELD_GLOW_TIME 0.2f // seconds a glow lasts
#define MSSHIELD_GLOW_GAP 0.3f	// seconds between two glows at the least
#define MSSHIELD_GLOW_AMT 4		// the shell's thickness (renderamt): thin
#define MSSHIELD_GLOW_R 50		// its colour: a faint, dim blue (the barrier's is 80 160 255, thickness 12)
#define MSSHIELD_GLOW_G 110
#define MSSHIELD_GLOW_B 210
struct msshieldglow_t
{
	void *pBound;	  // the stand-in it is for
	bool On;		  // our shell is on the entity
	bool Orphan;	  // another look took the entity while ours was on: ours is taken off if it comes back
	float Until;	  // when ours ends
	float LastStart;  // when the last one started
	int OldFx, OldMode, OldAmt;
	Vector OldColor;
};
bool MSShieldGlow_Hit(msshieldglow_t &G, entvars_t &v, float Now); // a blow the shield took: true when the shell went on
void MSShieldGlow_Step(msshieldglow_t &G, entvars_t &v, float Now); // every frame: the end, the look given back
bool MSShieldGlow_Ours(const entvars_t &v);						 // the entity wears our shell now
