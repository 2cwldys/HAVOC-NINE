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

#include "CMisc.h"
#include "tsx.h"

// *****************************************************
// class CPlayer
// *****************************************************

void CPlayer::Disconnect()
{
	if ( ignoreBots(pEdict) || !isModuleActive() ) // ignore if he is bot and bots rank is disabled or module is paused
		return;
	if ( FindRank() ) // H9: a player (a bot) put in before the map's ServerActivate has no rank entry yet
		rank->updatePosition( &life );
	ingame = false;
}

// H9: his rank entry, found now when he has none: a bot that joined while the map was still loading was put in before
// ServerActivate_Post read tsstats_rankbots (so it was skipped) and Init'ed the table (which forgets the entry; the rank table
// itself is cleared at the end of each map, so an entry kept from the last map is never used). NULL when he is not ranked
// (a bot with tsstats_rankbots 0) or the table has no room.
RankSystem::RankStats* CPlayer::FindRank()
{
	if ( rank || !ingame || !pEdict || ignoreBots(pEdict) )
		return rank;
	const char* unique;
	const char* name = STRING(pEdict->v.netname);
	bool isip = false;
	switch((int)tsstats_rank->value) {
	case 1:
		if ( (unique = GETPLAYERAUTHID(pEdict)) == 0 )
			unique = name; // failed to get authid
		break;
	case 2:
		unique = ip;
		isip = true;
		break;
	default:
		unique = name;
	}
	rank = g_rank.findEntryInRank( unique , name , isip);
	return rank;
}
void CPlayer::PutInServer()
{
	restartStats();
	ingame = true;

	// The game tells a newcomer about his weapon, powerup and state only when they change, so what
	// the last player in this slot had must not carry over.
	current = TSWEAPON_KUNGFU;
	aiming = 0;
	money = 0;
	space = 0;
	PwUp = 0;
	PwUpValue = 0;
	killFlags = 0;
	deathKiller = 0;
	died = false;
	state = oldstate = checkstate = 0;

	speedActive = false;
	speedBy = 0;
	speedEntityCount = 0;

	killingSpree = 0;
	items = 0;
    lastFrag = 0;
    lastKill = 0.0;

	//debug
	frags = 0;

	rank = 0; // H9: a new entry for whoever this slot holds now (FindRank)
	if ( ignoreBots(pEdict) )
		return;

	if ( FindRank() == 0 )
		ingame = false;
}
void CPlayer::Connect(const char* ippp)
{
	theOne = false;
	strncpy(ip, ippp, sizeof(ip) - 1); // H9: an IPv6 address with its port is up to 47 letters
	ip[sizeof(ip) - 1] = '\0';
	// Strip the port from the ip
	for (size_t i = 0; i < sizeof(ip); i++)
	{
		if (ip[i] == ':')
		{
			ip[i] = '\0';
			break;
		}
	}

}

void CPlayer::restartStats(bool all)
{
	if ( all ) memset(&weapons,0,sizeof(weapons));
	memset(&weaponsRnd,0,sizeof(weaponsRnd));   //DEC-Weapon (Round) stats
	memset(&attackers,0,sizeof(attackers));
	memset(&victims,0,sizeof(victims));
	life = {};
}

void CPlayer::Init( int pi, edict_t* pe )
{
    pEdict = pe;
    index = pi;
	rank = 0; // H9: a new map's table: FindRank finds the entry again (the last map's were freed with it)
	current = 0;
	clearStats = 0.0f;
	ingame = false;
	theOne = false;
	speedActive = false;
	speedBy = 0;
	speedEntityCount = 0;
}

void CPlayer::saveKill(CPlayer* pVictim, int wweapon, int hhs, int ttk)
{

	if ( ignoreBots(pEdict,pVictim->pEdict) )
		return;

	pVictim->attackers[index].name = (char*)weaponData[wweapon].name;
	int vw = pVictim->current == TSWEAPON_KUNGFU ? TSWEAPON_KUNGFU_STATS : pVictim->current;
	pVictim->attackers[index].kills++;
	pVictim->attackers[index].hs += hhs;
	pVictim->attackers[index].tks += ttk;
	pVictim->attackers[0].kills++;
	pVictim->attackers[0].hs += hhs;
	pVictim->attackers[0].tks += ttk;
	pVictim->weapons[vw].deaths++;
	pVictim->weapons[0].deaths++;
	pVictim->life.deaths++;
	
	
	pVictim->weaponsRnd[vw].deaths++; // DEC-Weapon (round) stats
	pVictim->weaponsRnd[0].deaths++;                   // DEC-Weapon (round) stats
	
	int vi = pVictim->index;
	victims[vi].name = (char*)weaponData[wweapon].name;
	victims[vi].deaths++;
	victims[vi].hs += hhs;
	victims[vi].tks += ttk;
	victims[0].deaths++;
	victims[0].hs += hhs;
	victims[0].tks += ttk;
	
	
	weaponsRnd[wweapon].kills++;                // DEC-Weapon (round) stats
	weaponsRnd[wweapon].hs += hhs;         // DEC-Weapon (round) stats
	weaponsRnd[wweapon].tks += ttk;     // DEC-Weapon (round) stats
	weaponsRnd[0].kills++;                     // DEC-Weapon (round) stats
	weaponsRnd[0].hs += hhs;              // DEC-Weapon (round) stats
	weaponsRnd[0].tks += ttk;          // DEC-Weapon (round) stats
	
	weapons[wweapon].kills++;
	weapons[wweapon].hs += hhs;
	weapons[wweapon].tks += ttk;
	weapons[0].kills++;
	weapons[0].hs += hhs;
	weapons[0].tks += ttk;
	life.kills++;
	life.hs += hhs;
	life.tks += ttk;
}

void CPlayer::saveHit(CPlayer* pVictim, int wweapon, int ddamage, int bbody)
{

	if ( ignoreBots(pEdict,pVictim->pEdict) )
		return;

	pVictim->attackers[index].hits++;
	pVictim->attackers[index].damage += ddamage;
	pVictim->attackers[index].bodyHits[bbody]++;
	pVictim->attackers[0].hits++;
	pVictim->attackers[0].damage += ddamage;
	pVictim->attackers[0].bodyHits[bbody]++;

	int vi = pVictim->index;
	victims[vi].hits++;
	victims[vi].damage += ddamage;
	victims[vi].bodyHits[bbody]++;
	victims[0].hits++;
	victims[0].damage += ddamage;
	victims[0].bodyHits[bbody]++;

	weaponsRnd[wweapon].hits++;              // DEC-Weapon (round) stats
	weaponsRnd[wweapon].damage += ddamage;    // DEC-Weapon (round) stats
	weaponsRnd[wweapon].bodyHits[bbody]++;   // DEC-Weapon (round) stats
	weaponsRnd[0].hits++;                   // DEC-Weapon (round) stats
	weaponsRnd[0].damage += ddamage;         // DEC-Weapon (round) stats
	weaponsRnd[0].bodyHits[bbody]++;        // DEC-Weapon (round) stats

	weapons[wweapon].hits++;
	weapons[wweapon].damage += ddamage;
	weapons[wweapon].bodyHits[bbody]++;
	weapons[0].hits++;
	weapons[0].damage += ddamage;
	weapons[0].bodyHits[bbody]++;

	life.hits++;
	life.damage += ddamage;
	life.bodyHits[bbody]++;
}

void CPlayer::saveShot(int weapon)
{

	if ( ignoreBots(pEdict) )
		return;

	victims[0].shots++;
	weapons[weapon].shots++;
	weapons[0].shots++;
	life.shots++;
	weaponsRnd[weapon].shots++;       // DEC-Weapon (round) stats
	weaponsRnd[0].shots++;            // DEC-Weapon (round) stats
}


