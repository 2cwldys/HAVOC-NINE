/***
 *
 *	HAVOC 9: combat shielding, the game library's half: a shell that takes damage before armour and health.
 *
 *	The items are ARP_H9Shielding's (docs\ARP_SHIELDING.txt). It switches a player's shell on with the points his item has; from then on the points
 *	are counted here, where every source of damage comes by, and the plugin is told of each change so that the item keeps them.
 *
 *	The server command, from the plugin:
 *	  h9_shielding map <0|1>            the shells and their sounds may be used on this map (the plugin precached them); a map starts with 0
 *	  h9_shielding fall <0|1>           a fall is taken too
 *	  h9_shielding on <slot> <colour 1 yellow, 2 green, 3 blue, 4 violet> <points> <most> [<seconds without a hit> <points a second>]
 *	                                    the last two: it comes back by itself
 *	  h9_shielding off <slot>
 *	  h9_shielding hurt <slot> <damage> [<by>]   damage through TakeDamage, as a bullet's (a test)
 *	  h9_shielding list
 *	and the plugin's own, which is called from here at most once a frame for each player:
 *	  arp_h9_shield_ev <slot> <what: 1 hit, 2 came back, 3 broke, 4 off, he died, 5 off, as asked> <points left> <the player who did it, or 0>
 *	After 3, 4 and 5 nothing is on. The plugin takes an item for switched off only then: a shell that broke in the frame it was to go off broke.
 *
 *	The message H9Shld: a byte that says which, then
 *	  1 STATE  byte slot, byte colour (0: none), byte left (of 255), byte flags (1 coming back, 2 was on before)      everybody
 *	  2 HIT    byte slot, byte left, byte yaw, byte pitch (of 256), byte power                                        who can see him
 *	  3 BREAK  byte slot, byte colour, byte yaw, byte pitch                                                           everybody
 *	  4 MINE   byte colour (0: none), short points, short most, byte flags                                            its wearer
 *	A game that does not know it passes over it. Drowning is never taken: there is no blow.
 *	ASCII only.
 *
 ****/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "h9_shielding.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static const int MAX_SLOT = 128;
static const float LOW_SHARE = 0.25f;  // the warning sounds as it falls below this
static const float HIT_GAP = 0.07f;    // seconds between two HIT messages about one player
static const float SOUND_GAP = 0.12f;  // and between two sounds of a hit
static const float MINE_GAP = 0.10f;   // and between two MINE to one player

enum
{
	MSG_STATE = 1,
	MSG_HIT,
	MSG_BREAK,
	MSG_MINE
};
enum
{
	EV_NONE,
	EV_HIT,
	EV_BACK,
	EV_BROKE,
	EV_DIED,
	EV_OFF
};

static const char* const SND_ON = "h9_shield/on.wav";
static const char* const SND_OFF = "h9_shield/off.wav";
static const char* const SND_HIT[3] = {"h9_shield/hit1.wav", "h9_shield/hit2.wav", "h9_shield/hit3.wav"};
static const char* const SND_LOW = "h9_shield/low.wav";
static const char* const SND_BREAK = "h9_shield/break.wav";
static const char* const SND_RECHARGE = "h9_shield/recharge.wav";

struct ShieldSlot
{
	int colour; // 0: none is on
	float points, most;
	float delay, rate; // it comes back: after so many seconds without a hit, so many points a second; rate 0: never
	float lastHit;
	bool recharging;
	float toldBack; // the points the plugin was last told of while it came back
	Vector at;      // where the last shot or blow landed
	float atTime;
	float nextHit, nextSound, nextMine;
	bool mineDue;
	int event, by; // for the plugin, at the next frame
	float evPoints;
};

static ShieldSlot s_slot[MAX_SLOT + 1];
static int s_message;
static bool s_map, s_fall;
static cvar_t h9_shielding = {"h9_shielding_lib", "1"}; // present: this game library has the shells (ARP_H9Shielding looks for it)
static cvar_t h9_shielding_violet = {"h9_shielding_violet", "1"}; // present: it knows colour 4, violet (else ARP_H9Shielding sends violet as blue)

static edict_t* PlayerAt(int slot)
{
	if (slot < 1 || slot > gpGlobals->maxClients || slot > MAX_SLOT)
		return nullptr;
	edict_t* ent = INDEXENT(slot);
	return ent != nullptr && ent->free == 0 && ent->pvPrivateData != nullptr && (ent->v.flags & FL_CLIENT) != 0 ? ent : nullptr;
}

static int Share(const ShieldSlot& s)
{
	const int n = s.most > 0 ? (int)ceilf(s.points / s.most * 255.0f) : 0;
	return n < 0 ? 0 : n > 255 ? 255 : n;
}

static void SendState(int slot, edict_t* to, int flags)
{
	if (s_message == 0)
		return;
	const ShieldSlot& s = s_slot[slot];
	if (to != nullptr)
		MESSAGE_BEGIN(MSG_ONE, s_message, nullptr, to);
	else
		MESSAGE_BEGIN(MSG_ALL, s_message);
	WRITE_BYTE(MSG_STATE);
	WRITE_BYTE(slot);
	WRITE_BYTE(s.colour);
	WRITE_BYTE(Share(s));
	WRITE_BYTE(flags | (s.recharging ? 1 : 0));
	MESSAGE_END();
}

static void SendMine(int slot)
{
	ShieldSlot& s = s_slot[slot];
	edict_t* ent = PlayerAt(slot);
	s.mineDue = false;
	s.nextMine = gpGlobals->time + MINE_GAP;
	if (s_message == 0 || ent == nullptr || (ent->v.flags & FL_FAKECLIENT) != 0)
		return;
	MESSAGE_BEGIN(MSG_ONE, s_message, nullptr, ent);
	WRITE_BYTE(MSG_MINE);
	WRITE_BYTE(s.colour);
	WRITE_SHORT((int)ceilf(s.points));
	WRITE_SHORT((int)s.most);
	WRITE_BYTE(s.recharging ? 1 : 0);
	MESSAGE_END();
}

static void Sound(edict_t* ent, const char* name, float volume, int pitch)
{
	if (s_map)
		EMIT_SOUND_DYN(ent, CHAN_STATIC, name, volume, ATTN_NORM, 0, pitch);
}

// the plugin hears of it at the next frame. What matters more stays: a break over a hit, a hit over what came back
static void Report(int slot, int event, int by)
{
	ShieldSlot& s = s_slot[slot];
	s.event = event > s.event || event == EV_HIT ? (s.event >= EV_BROKE ? s.event : event) : s.event;
	if (by != 0)
		s.by = by;
	s.evPoints = s.points;
}

static void Clear(int slot)
{
	ShieldSlot& s = s_slot[slot];
	const int event = s.event, by = s.by;
	const float points = s.evPoints;
	s = ShieldSlot();
	s.event = event;
	s.by = by;
	s.evPoints = points;
}

static void Off(int slot, bool sound)
{
	if (s_slot[slot].colour == 0)
		return;
	Clear(slot);
	SendState(slot, nullptr, 0);
	SendMine(slot);
	edict_t* ent = PlayerAt(slot);
	if (sound && ent != nullptr)
		Sound(ent, SND_OFF, 0.7f, PITCH_NORM);
}

bool H9Shielding_Trace(edict_t* ent, const Vector& at, int bitsDamageType)
{
	const int slot = ENTINDEX(ent);
	if (slot < 1 || slot > MAX_SLOT || s_slot[slot].colour == 0 || ent->v.deadflag != DEAD_NO)
		return false;
	(void)bitsDamageType;
	s_slot[slot].at = at;
	s_slot[slot].atTime = gpGlobals->time;
	return true;
}

// where from, as the two bytes of a message
static void Direction(edict_t* ent, const ShieldSlot& s, entvars_t* pevInflictor, int& yaw, int& pitch)
{
	Vector d(0, 0, 0);
	if (s.atTime > 0 && s.atTime == gpGlobals->time)
		d = s.at - ent->v.origin;
	else if (pevInflictor != nullptr && pevInflictor != &ent->v && pevInflictor != VARS(INDEXENT(0)))
	{
		// a brush's origin says nothing of where it is
		const Vector from = pevInflictor->solid == SOLID_BSP ? (pevInflictor->absmin + pevInflictor->absmax) * 0.5f : pevInflictor->origin;
		d = from - ent->v.origin;
	}
	if (d.Length() < 1.0f)
	{
		UTIL_MakeVectors(Vector(0, ent->v.angles.y, 0));
		d = gpGlobals->v_forward + Vector(0, 0, 0.3f);
	}
	const Vector a = UTIL_VecToAngles(d);
	yaw = (int)floorf(a.y * 256.0f / 360.0f + 0.5f) & 255;
	pitch = (int)floorf(a.x * 256.0f / 360.0f + 0.5f) & 255;
}

float H9Shielding_Take(edict_t* ent, entvars_t* pevInflictor, entvars_t* pevAttacker, float flDamage, int bitsDamageType)
{
	const int slot = ent != nullptr ? ENTINDEX(ent) : 0;
	if (slot < 1 || slot > MAX_SLOT || s_slot[slot].colour == 0 || flDamage <= 0 || ent->v.deadflag != DEAD_NO || ent->v.takedamage == DAMAGE_NO ||
		(ent->v.flags & FL_GODMODE) != 0 || (bitsDamageType & DMG_DROWN) != 0 || ((bitsDamageType & DMG_FALL) != 0 && !s_fall))
		return flDamage;

	ShieldSlot& s = s_slot[slot];
	const float now = gpGlobals->time, before = s.points, taken = fminf(s.points, flDamage);
	float rest = flDamage - taken;
	if (rest < 1.0f) // health is counted in whole points
		rest = 0;
	s.points -= taken;
	s.lastHit = now;

	// who did it: the player himself, or whoever owns what hit
	int by = 0;
	if (pevAttacker != nullptr)
	{
		edict_t* who = ENT(pevAttacker);
		if (ENTINDEX(who) > gpGlobals->maxClients && pevAttacker->owner != nullptr)
			who = pevAttacker->owner;
		by = ENTINDEX(who);
		if (by < 1 || by > gpGlobals->maxClients || by == slot)
			by = 0;
	}

	int yaw, pitch;
	Direction(ent, s, pevInflictor, yaw, pitch);

	if (s.points < 0.01f)
	{
		const int colour = s.colour;
		s.points = 0;
		Report(slot, EV_BROKE, by);
		Clear(slot);
		if (s_message != 0)
		{
			MESSAGE_BEGIN(MSG_ALL, s_message);
			WRITE_BYTE(MSG_BREAK);
			WRITE_BYTE(slot);
			WRITE_BYTE(colour);
			WRITE_BYTE(yaw);
			WRITE_BYTE(pitch);
			MESSAGE_END();
		}
		SendMine(slot);
		Sound(ent, SND_BREAK, 1.0f, colour == 1 ? 108 : colour == 2 ? 100 : colour == 3 ? 92 : 86);
		return rest;
	}

	Report(slot, EV_HIT, by);
	s.mineDue = true;
	if (s.recharging)
	{
		s.recharging = false;
		SendState(slot, nullptr, 2);
	}
	if (now >= s.nextHit || s.nextHit > now + 1.0f)
	{
		s.nextHit = now + HIT_GAP;
		const int power = (int)(taken * 3.0f);
		if (s_message != 0)
		{
			MESSAGE_BEGIN(MSG_PVS, s_message, ent->v.origin);
			WRITE_BYTE(MSG_HIT);
			WRITE_BYTE(slot);
			WRITE_BYTE(Share(s));
			WRITE_BYTE(yaw);
			WRITE_BYTE(pitch);
			WRITE_BYTE(power > 255 ? 255 : power);
			MESSAGE_END();
		}
	}
	if (before > s.most * LOW_SHARE && s.points <= s.most * LOW_SHARE)
		Sound(ent, SND_LOW, 0.8f, PITCH_NORM);
	else if (now >= s.nextSound || s.nextSound > now + 1.0f)
	{
		s.nextSound = now + SOUND_GAP;
		Sound(ent, SND_HIT[RANDOM_LONG(0, 2)], 0.75f, RANDOM_LONG(94, 106));
	}
	return rest;
}

extern "C" DLLEXPORT float H9Shielding_Absorb(edict_t* ent, entvars_t* pevInflictor, entvars_t* pevAttacker, float flDamage, int bitsDamageType)
{
	return H9Shielding_Take(ent, pevInflictor, pevAttacker, flDamage, bitsDamageType);
}

// What his has left, for msscript: its monsters' scripts may ask whether one is on. 0: none
extern "C" DLLEXPORT float H9Shielding_Points(edict_t* ent)
{
	const int slot = ent != nullptr ? ENTINDEX(ent) : 0;
	return slot >= 1 && slot <= MAX_SLOT && s_slot[slot].colour != 0 && ent->v.deadflag == DEAD_NO ? s_slot[slot].points : 0.0f;
}

void H9Shielding_Frame()
{
	const float now = gpGlobals->time;
	for (int i = 1; i <= gpGlobals->maxClients && i <= MAX_SLOT; i++)
	{
		ShieldSlot& s = s_slot[i];
		if (s.colour != 0)
		{
			edict_t* ent = PlayerAt(i);
			if (ent == nullptr)
				Clear(i);
			else if (ent->v.deadflag != DEAD_NO || ent->v.health <= 0 || ent->v.iuser1 != 0)
			{
				Report(i, EV_DIED, 0);
				Off(i, false);
			}
			else if (s.rate > 0 && s.points < s.most && now >= s.lastHit + s.delay)
			{
				if (!s.recharging)
				{
					s.recharging = true;
					s.toldBack = s.points;
					SendState(i, nullptr, 2);
					Sound(ent, SND_RECHARGE, 0.45f, PITCH_NORM);
				}
				const float dt = gpGlobals->frametime < 0.1f ? gpGlobals->frametime : 0.1f; // a hitch in the frames is no refill
				s.points = fminf(s.most, s.points + s.rate * dt);
				s.mineDue = true;
				if (s.points >= s.most || s.points - s.toldBack >= 5.0f)
				{
					s.toldBack = s.points;
					Report(i, EV_BACK, 0);
					if (s.points >= s.most)
						s.recharging = false;
					SendState(i, nullptr, 2);
				}
			}
			if (s.mineDue && (now >= s.nextMine || s.nextMine > now + 1.0f))
				SendMine(i);
		}
		if (s.event != EV_NONE)
		{
			char line[96];
			snprintf(line, sizeof(line), "arp_h9_shield_ev %d %d %d %d\n", i, s.event, (int)floorf(s.evPoints + 0.001f), s.by);
			s.event = EV_NONE;
			s.by = 0;
			SERVER_COMMAND(line);
		}
	}
}

void H9Shielding_Join(edict_t* ent)
{
	for (int i = 1; i <= gpGlobals->maxClients && i <= MAX_SLOT; i++)
	{
		if (s_slot[i].colour != 0)
			SendState(i, ent, 2);
	}
}

void H9Shielding_Leave(int slot)
{
	if (slot < 1 || slot > MAX_SLOT)
		return;
	const bool on = s_slot[slot].colour != 0;
	s_slot[slot] = ShieldSlot();
	if (on)
		SendState(slot, nullptr, 0);
}

void H9Shielding_MapStart()
{
	for (ShieldSlot& s : s_slot)
		s = ShieldSlot();
	s_map = s_fall = false;
}

void H9Shielding_Messages()
{
	s_message = REG_USER_MSG("H9Shld", -1);
}

static float Arg(int n)
{
	return CMD_ARGC() > n ? (float)atof(CMD_ARGV(n)) : 0.0f;
}

static void CmdShielding()
{
	const char* what = CMD_ARGC() > 1 ? CMD_ARGV(1) : "";
	const int slot = (int)Arg(2);
	if (FStrEq(what, "map"))
	{
		s_map = slot > 0;
		for (int i = 1; !s_map && i <= MAX_SLOT; i++)
			Off(i, false);
		return;
	}
	if (FStrEq(what, "fall"))
	{
		s_fall = slot > 0;
		return;
	}
	if (FStrEq(what, "list"))
	{
		g_engfuncs.pfnServerPrint(UTIL_VarArgs("combat shielding: map %d, fall %d\n", s_map ? 1 : 0, s_fall ? 1 : 0));
		for (int i = 1; i <= MAX_SLOT; i++)
		{
			const ShieldSlot& s = s_slot[i];
			if (s.colour != 0)
				g_engfuncs.pfnServerPrint(UTIL_VarArgs("  slot %d colour %d points %.1f of %.0f%s\n", i, s.colour, s.points, s.most, s.recharging ? " coming back" : ""));
		}
		return;
	}
	edict_t* ent = PlayerAt(slot);
	if (FStrEq(what, "on") && CMD_ARGC() > 5)
	{
		const int colour = (int)Arg(3);
		const float points = Arg(4), most = Arg(5);
		if (ent == nullptr || !s_map || colour < 1 || colour > 4 || most < 1 || most > 30000 || points < 1 || ent->v.deadflag != DEAD_NO || ent->v.health <= 0)
			return;
		s_slot[slot] = ShieldSlot();
		ShieldSlot& s = s_slot[slot];
		s.colour = colour;
		s.most = most;
		s.points = fminf(points, most);
		s.delay = fmaxf(Arg(6), 0.0f);
		s.rate = fmaxf(Arg(7), 0.0f);
		s.lastHit = gpGlobals->time; // switching it on begins the wait, so switching it does not shorten one
		SendState(slot, nullptr, 0);
		SendMine(slot);
		Sound(ent, SND_ON, 0.8f, colour == 1 ? 106 : colour == 2 ? 100 : colour == 3 ? 94 : 88);
		return;
	}
	if (FStrEq(what, "off"))
	{
		if (ent != nullptr && s_slot[slot].colour != 0)
		{
			Report(slot, EV_OFF, 0);
			Off(slot, true);
		}
		return;
	}
	if (FStrEq(what, "hurt") && ent != nullptr)
	{
		edict_t* by = PlayerAt((int)Arg(4));
		entvars_t* from = by != nullptr ? &by->v : VARS(INDEXENT(0));
		CBaseEntity* player = CBaseEntity::Instance(ent);
		const float health = ent->v.health;
		if (player != nullptr)
			player->TakeDamage(from, from, Arg(3), CMD_ARGC() > 5 ? atoi(CMD_ARGV(5)) : DMG_BULLET);
		g_engfuncs.pfnServerPrint(UTIL_VarArgs("h9_shielding hurt %d: health %.0f to %.0f, points %.1f\n", slot, health, ent->v.health, s_slot[slot].points));
		return;
	}
	g_engfuncs.pfnServerPrint("h9_shielding map|fall <0|1> | on <slot> <colour> <points> <most> [<delay> <rate>] | off <slot> | hurt <slot> <damage> [<by>] [<bits>] | list\n");
}

void H9Shielding_Init()
{
	CVAR_REGISTER(&h9_shielding);
	CVAR_REGISTER(&h9_shielding_violet);
	g_engfuncs.pfnAddServerCommand("h9_shielding", CmdShielding);
}
