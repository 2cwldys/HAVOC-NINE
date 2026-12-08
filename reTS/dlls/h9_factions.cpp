/***
 *
 *	HAVOC 9: factions that players make, the game library's half.
 *
 *	They all share the fourth team of Apollo RP's team play (ARP_H9Factions, docs\ARP_FACTIONS.txt). Here is who is in which:
 *	on that team only members of one faction are teammates (CHalfLifeTeamplay::PlayerRelationship), and every game is told
 *	each member's faction title, which its scoreboard groups and names that team's players by.
 *
 *	The server command, from the plugin:
 *	  h9_faction <slot> <number> "<title>"   the player is in that faction; 0: in none
 *	  h9_faction list
 *	The message H9Fac: byte slot, string title (empty: none). To everybody when it changes, and to a joiner for everybody.
 *	ASCII only.
 *
 ****/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "h9_factions.h"

#include <stdlib.h>
#include <string.h>

static const int MAX_SLOT = 128;
static const int TITLE_LEN = 28;

struct FactionSlot
{
	int number;
	char title[TITLE_LEN];
};

static FactionSlot s_slot[MAX_SLOT + 1];
static int s_message;
static cvar_t h9_factions = {"h9_factions", "1"}; // present: this game library knows them (ARP_H9Factions looks for it)

int H9Factions_Of(int slot)
{
	return slot >= 1 && slot <= MAX_SLOT ? s_slot[slot].number : 0;
}

static void Send(int slot, edict_t* to)
{
	if (s_message == 0)
		return;
	if (to != nullptr)
		MESSAGE_BEGIN(MSG_ONE, s_message, nullptr, to);
	else
		MESSAGE_BEGIN(MSG_ALL, s_message);
	WRITE_BYTE(slot);
	WRITE_STRING(s_slot[slot].title);
	MESSAGE_END();
}

void H9Factions_Join(edict_t* ent)
{
	for (int i = 1; i <= gpGlobals->maxClients && i <= MAX_SLOT; i++)
	{
		if (s_slot[i].number != 0)
			Send(i, ent);
	}
}

void H9Factions_Leave(int slot)
{
	if (slot < 1 || slot > MAX_SLOT || s_slot[slot].number == 0)
		return;
	memset(&s_slot[slot], 0, sizeof(s_slot[slot]));
	Send(slot, nullptr);
}

void H9Factions_MapStart()
{
	memset(s_slot, 0, sizeof(s_slot));
}

void H9Factions_Messages()
{
	s_message = REG_USER_MSG("H9Fac", -1);
}

static void CmdFaction()
{
	if (CMD_ARGC() > 1 && FStrEq(CMD_ARGV(1), "list"))
	{
		for (int i = 1; i <= MAX_SLOT; i++)
		{
			if (s_slot[i].number != 0)
				g_engfuncs.pfnServerPrint(UTIL_VarArgs("  %d is in faction %d, %s\n", i, s_slot[i].number, s_slot[i].title));
		}
		return;
	}
	const int slot = CMD_ARGC() > 2 ? atoi(CMD_ARGV(1)) : 0;
	if (slot < 1 || slot > gpGlobals->maxClients || slot > MAX_SLOT)
	{
		g_engfuncs.pfnServerPrint("h9_faction <slot> <number> \"<title>\" | list\n");
		return;
	}
	const int number = V_max(0, atoi(CMD_ARGV(2)));
	if (number == 0)
	{
		H9Factions_Leave(slot);
		return;
	}
	edict_t* ent = INDEXENT(slot);
	if (ent == nullptr || ent->free != 0 || ent->pvPrivateData == nullptr || (ent->v.flags & FL_CLIENT) == 0)
		return;
	s_slot[slot].number = number;
	strncpy(s_slot[slot].title, CMD_ARGC() > 3 ? CMD_ARGV(3) : "", TITLE_LEN - 1);
	s_slot[slot].title[TITLE_LEN - 1] = '\0';
	Send(slot, nullptr);
}

void H9Factions_Init()
{
	CVAR_REGISTER(&h9_factions);
	g_engfuncs.pfnAddServerCommand("h9_faction", CmdFaction);
}
