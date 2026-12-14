// msscript: reTS's own dlls/rets_api.h (HAVOC 9's reTS), copied unchanged below this line: the player-state interface
// the game library exports, as AMX Mod X's reTSX keeps its copy. Change it only with reTS's.
/***
*  rets_api.h -- the interface reTS exports for AMX Mod X's TSX module (reTSX).
*
*  Plugins written for the original TS reach player state by member offset. reTS's member layout
*  matches the original nowhere, differs between i386 and 64-bit, and some original fields are not
*  stored at all (free slots are computed, the item bits are separate members), so TSX reads and
*  writes reTS's state through these functions instead. The game library exports
*
*      extern "C" const rets_interface_t *ReTS_GetInterface(int version);
*
*  which returns NULL for any version but RETS_INTERFACE_VERSION, plus 5 to 11: v6 only appended
*  PowerUpTouch, v7 GetActiveWeapon, v8 KnockWeapon, v9 the weapon states, v10 BindWeapons, Spectate and SetHitScale, v11 BindWeaponsFor and v12 SetSmartLocks, so a module that asks for 5 to 11 is served the same table
*  with that version (see dlls/rets_api.cpp). Any change to this struct bumps the version. An entry is NULL when reTS
*  has no such state; the caller then refuses.
*  Every function but GetAmmoMaxCarry, GetKnifeThrower and PowerUpTouch takes the player's edict and
*  does nothing (returns 0) for a non-player.
*
*  reTS (dlls/rets_api.h) and AMX Mod X (modules/ts/tsx/rets_api.h) keep identical copies. Change
*  both together.
***/
#ifndef RETS_API_H
#define RETS_API_H

#define RETS_INTERFACE_VERSION 12

// what WeaponState, TakeWeapon and PutWeapon hand over: one weapon as it is
enum
{
	RETS_WS_CLIP,     // rounds in it (of a pair, both together; of a grenade or a knife, how many)
	RETS_WS_LEFT,     // a pair's left and right clip
	RETS_WS_RIGHT,
	RETS_WS_MODE,     // the fire mode
	RETS_WS_ATTACH,   // what is mounted: silencer 1, laser 2, flashlight 4, scope 8
	RETS_WS_ACTIVE,   // what of it is switched on
	RETS_WS_BARRELS,  // a pair's barrels in use
	RETS_WS_RESERVE,  // spare rounds of its caliber
	RETS_WS_COUNT
};

#define RETS_PUT_ASWAS 1 // PutWeapon: without the weight and duplicate rules, for a loadout handed back whole
#define RETS_PUT_HOLD  2 // PutWeapon: and into the hands
#define RETS_GETINTERFACE_NAME "ReTS_GetInterface"

struct edict_s;

typedef struct rets_interface_s
{
	int version; // RETS_INTERFACE_VERSION

	int (*GetCash)(struct edict_s *player);
	void (*SetCash)(struct edict_s *player, int cash);

	// The original keeps free slots as a counter (0x548, 81 on spawn) that pickups, drops, the flag
	// and kevlar move. reTS derives them from the arsenal; SetFreeSlots stores the difference to the
	// derived count, which then moves with the loadout as the counter would, until the next spawn.
	// Neither one changes the move speed: that is GetSpeedBySlots and SetPlayerSpeed below.
	int (*GetFreeSlots)(struct edict_s *player);
	void (*SetFreeSlots)(struct edict_s *player, int slots);

	int (*GetKevlar)(struct edict_s *player); // the original's item bit 0x10
	void (*SetKevlar)(struct edict_s *player, int kevlar);

	float (*GetSlowMotionGo)(struct edict_s *player);
	void (*SetSlowMotionGo)(struct edict_s *player, float value);
	float (*GetClientSlowAmt)(struct edict_s *player);
	void (*SetClientSlowAmt)(struct edict_s *player, float value);
	float (*GetSlowMotionTarget)(struct edict_s *player);
	void (*SetSlowMotionTarget)(struct edict_s *player, float value);
	float (*GetNextSlowFlow)(struct edict_s *player);
	void (*SetNextSlowFlow)(struct edict_s *player, float value);
	float (*GetSlowMotionScale)(struct edict_s *player);
	void (*SetSlowMotionScale)(struct edict_s *player, float value);
	float (*GetSlowMotionRamp)(struct edict_s *player);
	void (*SetSlowMotionRamp)(struct edict_s *player, float value);

	int (*GetPowerups)(struct edict_s *player);
	void (*SetPowerups)(struct edict_s *player, int powerups);
	int (*GetHeldPowerup)(struct edict_s *player);
	void (*SetHeldPowerup)(struct edict_s *player, int powerup);
	float (*GetPowerupExpireTime)(struct edict_s *player);
	void (*SetPowerupExpireTime)(struct edict_s *player, float time);
	int (*GetPowerupTime)(struct edict_s *player); // whole seconds, an int as the original's 0x730
	void (*SetPowerupTime)(struct edict_s *player, int time);

	int (*GetAward)(struct edict_s *player); // the award/status byte
	void (*SetAward)(struct edict_s *player, int award);

	float (*GetMeleeBar)(struct edict_s *player);
	void (*SetMeleeBar)(struct edict_s *player, float value);
	float (*GetLungeTime)(struct edict_s *player);
	void (*SetLungeTime)(struct edict_s *player, float value);
	float (*GetLungeForce)(struct edict_s *player);
	void (*SetLungeForce)(struct edict_s *player, float value);

	int (*GetAmmoReserve)(struct edict_s *player, int caliber); // the player's weapon_tsgun, 0..16 (TS_NUM_CALIBERS - 1)
	void (*SetAmmoReserve)(struct edict_s *player, int caliber, int rounds);

	// The original's s_weapon_status[weapon] (weapon_tsgun + 0x114, weapon 0..37). The grenade and
	// the knives count in their clip; reTS computes free slots from those counts.
	int (*GetWeaponOwned)(struct edict_s *player, int weapon);
	void (*SetWeaponOwned)(struct edict_s *player, int weapon, int owned);
	int (*GetWeaponClip)(struct edict_s *player, int weapon);
	void (*SetWeaponClip)(struct edict_s *player, int weapon, int clip);

	int (*GetSlowBullets)(struct edict_s *player); // orig 0x175, the bullet-time flag sent as TSBTime
	void (*SetSlowBullets)(struct edict_s *player, int slow);
	int (*GetKungFu)(struct edict_s *player); // orig 0x74e, the kung fu powerup
	void (*SetKungFu)(struct edict_s *player, int kungfu);
	int (*GetLowGravity)(struct edict_s *player); // orig 0x74f, the superjump powerup
	void (*SetLowGravity)(struct edict_s *player, int lowgravity);

	// The game's own GetSpeedBySlots (the move speed for the free slots) and CBasePlayer::SetPlayerSpeed
	// (clamps to 0..330 and sends it to the client), which the game runs after every slot change.
	float (*GetSpeedBySlots)(struct edict_s *player);
	void (*SetPlayerSpeed)(struct edict_s *player, float speed);

	// s_ammo_info[caliber].iMaxCarry, the most CTSGun::AddAmmo lets a caliber's reserve hold; it
	// follows the ammocount cvar. 0 for a caliber out of range.
	int (*GetAmmoMaxCarry)(int caliber);

	// The player who threw a knife (classname "knife"), which the original keeps in the knife's
	// private data (Linux pointer index 35) and not in pev->owner. NULL for anything else, or when
	// nobody threw it.
	struct edict_s *(*GetKnifeThrower)(struct edict_s *knife);

	// CTSPowerUp::WaitTouch, the game's pickup of a powerup (classname "ts_powerup") by the player, called
	// directly: the powerup's own touch is set only once it has landed, and never with nopowerup 1 or in
	// the objective modes. Does nothing for anything else.
	void (*PowerUpTouch)(struct edict_s *powerup, struct edict_s *player);

	// Version 7. The weapon in hand now (tsweapon_t, as WeaponInfo's first byte), or -1 without a weapon_tsgun.
	// WeaponInfo tells it a frame after a change, and the clip only with a change of weapon or reserve.
	int (*GetActiveWeapon)(struct edict_s *player);

	// Version 8. The weapon in hand out of it, as a melee blow disarms, whatever the pressure so far: the bare hands stay.
	// The weapon on the ground (classname "WorldGun"; of two, the last thrown), or NULL when nothing was let go of (bare
	// hands, the flag, a weapon without a world model, a Mech).
	struct edict_s *(*KnockWeapon)(struct edict_s *player);

	// Version 9. A weapon the player carries, as it is: 1 and state[RETS_WS_COUNT] filled, or 0.
	int (*WeaponState)(struct edict_s *player, int weapon, int *state);

	// The weapon out of the player's arsenal, with no weapon on the ground; a pair goes whole, also when one of the two is
	// named. Its spare rounds go with it when no other weapon he carries fires them (else state's reserve is 0). Returns the
	// weapon taken (the pair's number for a pair), or 0: not carried, the flag, a Mech, a dead player.
	int (*TakeWeapon)(struct edict_s *player, int weapon, int *state);

	// The weapon into the player's arsenal in that state, every number held to what the weapon allows. 1, or 0 and nothing
	// changed: he has it already (two singles that make a pair become one), no room for it, a weapon this server does not
	// have, the flag, the Mech's launcher, a Mech, a dead player. flags: RETS_PUT_*.
	int (*PutWeapon)(struct edict_s *player, int weapon, const int *state, int flags);

	// Version 10. The weapons that belong to items of the player's inventory, a bit for each (low: 0 to 31, high: 32 and up).
	// Such a weapon never lies on the ground: its owner does not drop it, is not disarmed of it, and TakeWeapon refuses it; when
	// he dies it is gone. Holds until it is set again, also for the next player of that slot.
	void (*BindWeapons)(struct edict_s *player, unsigned int low, unsigned int high);

	// Version 10. The player spectates, as somebody who has just joined: not drawn, no weapons and nothing dropped, and back in play
	// by the respawn command once the respawn time is over. 1, or 0 for one who spectates already.
	int (*Spectate)(struct edict_s *player);

	// Version 10. What the player's bullets and blades do to other players, as a share of it (1: all of it): a worn weapon.
	// Kung fu is not touched. Holds until it is set again, also for the next player of that slot.
	void (*SetHitScale)(struct edict_s *player, float scale);

	// Version 11. BindWeapons for one of several owners, each with a mask of its own: a weapon is bound while any owner binds it.
	// Owner 0 is the one BindWeapons sets (msscript's gear); 1 is AMX Mod X's (TSX's ts_bindweapons: Apollo RP's guns held by
	// their items). RETS_BIND_OWNERS of them; another number does nothing.
	void (*BindWeaponsFor)(struct edict_s *player, int owner, unsigned int low, unsigned int high);

	// Version 12. A smart gun's locks (msscript's Smart Link): the player's shots from a smart gun (TS_IsSmartWeapon) that would
	// miss go to the lock nearest the shot's line instead, for scale of the damage. At most RETS_SMART_LOCKS targets, the rest
	// ignored; a player is never a target. n 0 clears them. Holds until set again; cleared when the player dies or the slot
	// changes hands.
	void (*SetSmartLocks)(struct edict_s *player, int n, struct edict_s *const *targets, float scale);
} rets_interface_t;

#define RETS_BIND_OWNERS 2
#define RETS_SMART_LOCKS 3

typedef const rets_interface_t *(*RETS_GETINTERFACE_FN)(int version);

#endif // RETS_API_H
