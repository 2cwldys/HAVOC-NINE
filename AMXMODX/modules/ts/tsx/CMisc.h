// vim: set ts=4 sw=4 tw=99 noet:
//
// AMX Mod X, based on AMX Mod by Aleksander Naszko ("OLO").
// Copyright (C) The AMX Mod X Development Team.
// Copyright (C) 2004 Lukasz Wlasinski.
//
// This software is licensed under the GNU General Public License, version 3 or higher.
// Additional exceptions apply. For full license details, see LICENSE.txt or visit:
//     https://alliedmods.net/amxmodx-license

//
// TSX Module
//

#ifndef CMISC_H
#define CMISC_H

#include "amxxmodule.h"
#include "CRank.h"

// Player slots TSX keeps a CPlayer for, by edict index 1 to TSX_MAX_PLAYERS, and each one's
// attacker and victim tables (H9 builds AMX Mod X for 128).
#define TSX_MAX_PLAYERS 128

#define TSMAX_CUSTOMWPNS		5
#define TSMAX_WEAPONS			65 + TSMAX_CUSTOMWPNS

// The Specialists 3.0 weapon ids run 0 (kung fu) to 37; TSX adds the thrown knife, which is no game weapon, at 38.
// H9's reTS has the PPSh-41 at 39, the laser rifle at 40, the Mech rocket launcher at 41, the red laser MG42 at 42, the
// smart pistol at 43, the smart SMG at 44, the mining laser at 45, the held flashlight at 46 and Strategy's Sapper's Torch,
// construction kit, medpack, sentry kit and satchel at 47 to 51 and EntMod's entity mover at 52 and Strategy's teleporter kit at 53, so no game weapon has the thrown knife's number. The stats keep every weapon's totals
// in slot 0, so kung fu's own stats go in a slot of their own, after the game's weapons (64 since Strategy's army guns; 54 since the teleporter kit; 53 since the entity mover; 52 since the satchel; 50 since the
// medpack, 49 since Strategy's first two tools, 47 before them); the custom weapon slots follow it (65 to 69; 55 to 59 before the army guns; 54 to 58 before the teleporter kit; 51 to 55 before the
// sentry kit: rank data kept by slot moves).
#define TSWEAPON_KUNGFU			0
#define TSWEAPON_TKNIFE			38
#define TSWEAPON_PPSH41			39
#define TSWEAPON_LASERRIFLE		40
#define TSWEAPON_MECHROCKET		41
#define TSWEAPON_MG42			42
#define TSWEAPON_SMARTPISTOL	43
#define TSWEAPON_SMARTSMG		44
#define TSWEAPON_MININGLASER	45
#define TSWEAPON_FLASHLIGHT		46
#define TSWEAPON_SAPPERSTORCH	47
#define TSWEAPON_BUILDKIT		48
#define TSWEAPON_MEDPACK		49
#define TSWEAPON_SENTRYKIT		50
#define TSWEAPON_SATCHEL		51
#define TSWEAPON_ENTMOVER		52
#define TSWEAPON_TELEPORTER		53
#define TSWEAPON_HALCYON		54
#define TSWEAPON_KUNGFU_STATS	64 // 55 to 63: Strategy's other army guns


#if defined(_WIN32)
#define TSKNIFE_OFFSET			31 // owner offset in knife entity
#else
#define TSKNIFE_OFFSET			35
#endif

#define TS_SPEED_ENTITIES		32 // CBasePlayer's slowed entities

#define TSPWUP_SLOWMO			1
#define TSPWUP_INFAMMO			2
#define TSPWUP_KUNGFU			4
#define TSPWUP_SLOWPAUSE		8
#define TSPWUP_DFIRERATE		16
#define TSPWUP_SJUMP			256

#define TSITEM_KUNGFU			1<<0
#define TSITEM_SUPERJUMP		1<<1

#define TSKF_STUNTKILL			1<<0
#define TSKF_SLIDINGKILL		1<<1
#define TSKF_DOUBLEKILL			1<<2
#define TSKF_ISSPEC				1<<3 // is specialist
#define TSKF_KILLEDSPEC			1<<4 // killed specialist

// *****************************************************
// class CPlayer
// *****************************************************

struct CPlayer {

	edict_t* pEdict;
	char ip[32];
	int index;
	int teamId;
	int aiming;
	int current;

	int space;
	int money;
	int PwUp;
	int PwUpValue;
	int items; // "stale" przedmioty , super jump i kung fu bonus

	//
	int killingSpree; // the game's streak (player+0x744): kills since spawn, up to 255
	int killFlags;
	int lastFrag; // oblicz ostatni frag, sprawdza czy poprawna jest detekcja broni i bonusow 
	float lastKill;  // the game's last kill time (player+0x748), 0 after a double kill
	//
	int frags; // suma dla kontroli ostatniego fraga, to - v.frags = lastfrag
	// The game's DeathMsg for this player's last death: who killed him, whether it names kung fu,
	// and the TSKF_ stunt flag the killer's movement earned then. With it, what PlayerKilled
	// read when it scored the kill: whether it was a double kill, this player's streak and the
	// killer's streak counting this kill.
	int deathKiller;
	bool deathKungFu;
	int deathStunt;
	bool deathDouble;
	int deathSpree;
	int deathKillerSpree;
	bool deathScores; // the kill was worth points (no team kill, and in The One mode a kill by the One)
	bool died; // since his last spawn, which is when the game clears his streak
	bool theOne; // The One mode: he is the One (his team is "The ONE")

	bool ingame;
	float clearStats;

	int checkstate;
	int state;
	int oldstate;

	// ts_set_speed: this player's time scale and how far around him it reaches, until speedEnd;
	// speedBy is the player whose ts_set_speed scales this one now.
	bool speedActive;
	float speedEnd;
	float speedValue;
	float speedAura;
	int speedBy;
	// The grenades, thrown knives and dropped guns his ts_set_speed scales now (entity index and
	// serial number), at most as many as the game's own slow motion keeps per player.
	struct SpeedEntity {
		int index;
		int serial;
	} speedEntities[TS_SPEED_ENTITIES];
	int speedEntityCount;
	
	struct PlayerWeapon : public Stats {
		char*		name;
		int			ammo;
		int			clip;
		int			mode; // burst , full auto ..
		int			attach; // scope ,laser
	};

	PlayerWeapon	weapons[TSMAX_WEAPONS];
	PlayerWeapon	attackers[TSX_MAX_PLAYERS + 1];
	PlayerWeapon	victims[TSX_MAX_PLAYERS + 1];
	Stats			weaponsRnd[TSMAX_WEAPONS]; // DEC-Weapon (Round) stats
	Stats			life;

	RankSystem::RankStats*	rank;
	RankSystem::RankStats*	FindRank(); // H9: his entry, found now when he has none (NULL: not ranked)

	void Init(  int pi, edict_t* pe );
	void Connect( const char* ip );
	void PutInServer();
	void Disconnect();
	void saveKill(CPlayer* pVictim, int weapon, int hs, int tk);
	void saveHit(CPlayer* pVictim, int weapon, int damage, int aiming);
	void saveShot(int weapon);
	void restartStats(bool all = true);

	inline bool IsBot(){
		const char* auth= (*g_engfuncs.pfnGetPlayerAuthId)(pEdict);
		if ( !auth )
			return false;
		if ( !strcmp( auth , "BOT" ) )
			return true;
		// Xash3D FWGS names its bots ID_BOT; host_ver exists only there.
		return ( (*g_engfuncs.pfnCVarGetPointer)("host_ver") && !strcmp( auth , "ID_BOT" ) );
	}
	inline bool IsAlive(){
		return ((pEdict->v.deadflag==DEAD_NO)&&(pEdict->v.health>0));
	}
};

#endif // CMISC_H

