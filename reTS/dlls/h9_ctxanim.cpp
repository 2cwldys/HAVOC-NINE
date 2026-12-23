/***
 *
 *	HAVOC 9: contextual animations, the game library's half: which player shows which, and who is told.
 *
 *	The others see a player's animation as a number in the playerclass of his state (AddToFullPack; 4 bits, sent only when it
 *	changes and only about players in view). It is a state, not an event: who joins or comes into view later sees it too, and
 *	a game that does not know it ignores it. The player's own game reads the physinfo key h9an (common/h9_ctxanim_kinds.h).
 *
 *	What he shows comes from his game ("h9anim <kind>", once it has said it has the animations by sending one), or, for a game
 *	without them, from the plugin that saw a menu go up for him. Either is held to the rules here: off until a plugin turns it
 *	on; never a Mech (the match mode's mark in pev->fuser4, the one the weapons read), a dead player, a watcher, a car, anyone a
 *	plugin holds (handcuffs, rope), nobody in a stunt; not while he fires or reloads, nor just after that or a hit; and what
 *	the others see changes at most every MIN_GAP seconds, whatever his game sends.
 *
 *	The server command, from a plugin or the console:
 *	  h9_anim on <0|1>                  the animations on this map (a map starts with them off)
 *	  h9_anim menu <slot> <0|1>         a menu of Apollo RP is on the player's screen
 *	  h9_anim hold <slot> <0|1>         his hands are not free
 *	  h9_anim play <slot> <kind> [secs] an animation the server starts: for secs, or until kind 0
 *	  h9_anim list                      who shows what
 *	ASCII only.
 *
 ****/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "h9_rally_srv.h"
#include "h9_vehicle.h" // H9 Strategy: H9Veh_Rides, who sits in a vehicle
#include "h9_ctxanim.h"
#include "h9_ctxanim_kinds.h"

#include <stdlib.h>
#include <string.h>

static const int MAX_SLOT = 128;
static const float MIN_GAP = 0.4f;      // seconds between two changes the others see
static const float AFTER_SHOT = 1.2f;   // the hand stays down this long after a shot or a reload
static const float AFTER_HIT = 0.8f;    // and after a hit
static const float MENU_MAX = 30.0f;     // a game without the animations cannot say that its player has put a menu away unanswered
static const int STUNT = 0x130c30;      // pev->iuser4: a dive, a roll, a wall move, a kick (view.cpp reads the same bits)

struct AnimSlot
{
	bool client;     // his game has the animations: it says what it shows
	int asked;       // the kind it asked for
	bool menu;       // a menu of Apollo RP is on his screen
	float menuAt;    // since when
	bool held;
	int play;        // the kind the server started
	float playUntil; // 0: until it is ended
	float downUntil; // fired, reloaded or hit
	float health;
	int shown;
	float nextChange;
	int told;        // the value his physinfo holds
};

static AnimSlot s_slot[MAX_SLOT + 1];
static cvar_t h9_ctxanim = {"h9_ctxanim", "1"}; // present: this game library has the animations (ARP_H9Anim looks for it)
static bool s_on;

static void Tell(edict_t* ent, AnimSlot& s, int value)
{
	if (value == s.told)
		return;
	s.told = value;
	char text[8];
	if (value != 0)
		snprintf(text, sizeof(text), "%d", value);
	else
		text[0] = '\0';
	g_engfuncs.pfnSetPhysicsKeyValue(ent, H9CA_KEY, text);
}

static bool Blocked(edict_t* ent, const AnimSlot& s)
{
	const entvars_t& v = ent->v;
	return v.deadflag != DEAD_NO || v.health <= 0.0f || v.iuser1 != 0 || (v.flags & FL_SPECTATOR) != 0 || v.fuser4 != 0.0f || s.held ||
		(v.iuser4 & STUNT) != 0 || H9RallyIsCar(ent) || H9Veh_Rides(CBaseEntity::Instance(const_cast<edict_t*>(ent)));
}

void H9CtxAnim_Frame()
{
	static bool s_was;
	if (!s_on && !s_was)
		return;
	s_was = s_on;
	const float now = gpGlobals->time;
	for (int i = 1; i <= gpGlobals->maxClients && i <= MAX_SLOT; i++)
	{
		edict_t* ent = INDEXENT(i);
		AnimSlot& s = s_slot[i];
		if (ent == nullptr || ent->free != 0 || ent->pvPrivateData == nullptr || (ent->v.flags & FL_CLIENT) == 0)
			continue;
		if (!s_on)
		{
			s.shown = H9CA_NONE;
			Tell(ent, s, 0);
			continue;
		}

		if ((ent->v.button & (IN_ATTACK | IN_ATTACK2 | IN_RELOAD)) != 0)
			s.downUntil = now + AFTER_SHOT;
		if (ent->v.health < s.health)
			s.downUntil = fmaxf(s.downUntil, now + AFTER_HIT);
		s.health = ent->v.health;
		if (s.play != H9CA_NONE && s.playUntil > 0.0f && now >= s.playUntil)
			s.play = H9CA_NONE;

		const bool blocked = Blocked(ent, s);
		int want = H9CA_NONE;
		if (!blocked && now >= s.downUntil)
			want = s.play != H9CA_NONE ? s.play : (s.client ? s.asked : (s.menu && now < s.menuAt + MENU_MAX ? (int)H9CA_WRIST : (int)H9CA_NONE));
		if (want != s.shown && now >= s.nextChange)
		{
			s.shown = want;
			s.nextChange = now + MIN_GAP;
		}
		// a hit blocks his own game too; his shots it sees itself
		const bool hit = now < s.downUntil && (ent->v.button & (IN_ATTACK | IN_ATTACK2 | IN_RELOAD)) == 0;
		Tell(ent, s, H9CA_ON | (blocked || hit ? H9CA_BLOCKED : 0) | (s.menu ? H9CA_MENU : 0) | (s.play << H9CA_SHIFT));
	}
}

int H9CtxAnim_Shown(int slot)
{
	return (s_on && slot >= 1 && slot <= MAX_SLOT) ? s_slot[slot].shown : (int)H9CA_NONE;
}

void H9CtxAnim_ClientCommand(edict_t* ent)
{
	const int slot = ENTINDEX(ent);
	if (!s_on || slot < 1 || slot > MAX_SLOT || CMD_ARGC() < 2)
		return;
	const int kind = atoi(CMD_ARGV(1));
	AnimSlot& s = s_slot[slot];
	s.client = true;
	s.asked = (kind > H9CA_NONE && kind < H9CA_COUNT && H9CA_ClientMayAsk(kind)) ? kind : (int)H9CA_NONE;
}

void H9CtxAnim_Leave(int slot)
{
	if (slot < 1 || slot > MAX_SLOT)
		return;
	memset(&s_slot[slot], 0, sizeof(s_slot[slot]));
	s_slot[slot].told = -1; // whatever the slot's physinfo holds, he is told again
}

void H9CtxAnim_MapStart()
{
	s_on = false;
	for (int i = 1; i <= MAX_SLOT; i++)
		H9CtxAnim_Leave(i);
}

static void CmdAnim()
{
	const char* what = CMD_ARGC() > 1 ? CMD_ARGV(1) : "";
	const int a = CMD_ARGC() > 2 ? atoi(CMD_ARGV(2)) : 0;
	const int b = CMD_ARGC() > 3 ? atoi(CMD_ARGV(3)) : 0;
	if (FStrEq(what, "on") && CMD_ARGC() > 2)
	{
		s_on = a != 0;
		return;
	}
	if (FStrEq(what, "list"))
	{
		g_engfuncs.pfnServerPrint(UTIL_VarArgs("contextual animations: %s\n", s_on ? "on" : "off"));
		for (int i = 1; i <= gpGlobals->maxClients && i <= MAX_SLOT; i++)
		{
			edict_t* ent = INDEXENT(i);
			const AnimSlot& s = s_slot[i];
			if (ent != nullptr && ent->free == 0 && ent->pvPrivateData != nullptr && (ent->v.flags & FL_CLIENT) != 0)
				g_engfuncs.pfnServerPrint(UTIL_VarArgs("  %d shows %d: game %s asked %d, menu %d, held %d, server %d, blocked %d, told %d\n", i, s.shown,
					s.client ? "has them," : "without,", s.asked, s.menu ? 1 : 0, s.held ? 1 : 0, s.play, Blocked(ent, s) ? 1 : 0, s.told));
		}
		return;
	}
	if (a >= 1 && a <= MAX_SLOT && CMD_ARGC() > 3)
	{
		AnimSlot& s = s_slot[a];
		if (FStrEq(what, "menu"))
		{
			s.menu = b != 0;
			s.menuAt = gpGlobals->time;
			return;
		}
		if (FStrEq(what, "hold"))
		{
			s.held = b != 0;
			return;
		}
		if (FStrEq(what, "play") && b >= H9CA_NONE && b < H9CA_COUNT)
		{
			const float secs = CMD_ARGC() > 4 ? (float)atof(CMD_ARGV(4)) : 0.0f;
			s.play = b;
			s.playUntil = secs > 0.0f ? gpGlobals->time + secs : 0.0f;
			return;
		}
	}
	g_engfuncs.pfnServerPrint("h9_anim on <0|1> | menu <slot> <0|1> | hold <slot> <0|1> | play <slot> <kind> [seconds] | list\n");
}

void H9CtxAnim_Init()
{
	CVAR_REGISTER(&h9_ctxanim);
	g_engfuncs.pfnAddServerCommand("h9_anim", CmdAnim);
}
