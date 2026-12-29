/***
 *
 *	What the use key would do now, for the words beside the crosshair ("Press E to use", client.dll's h9_usehint.cpp).
 *
 *	Four times a second the search of CBasePlayer::PlayerUse itself (UseTarget) is asked what it would find, and that is sent when it
 *	changes: the buttons, chargers, wheels, mounted guns and use-only doors of a map, weapons and ammo on the ground, vehicles. Only
 *	what the player can see: PlayerUse reaches through a thin wall, and words about a thing behind it would only confuse.
 *	The message H9Use: byte who says it (0 this library, 1 Apollo RP's core, which knows the doors of properties, the NPCs, the packs
 *	and the terminals, and comes first), byte 0 nothing, 1 it can be used, 2 it is locked, string the words after the key ("to use").
 *
 *	h9_usehint 1 (default): on roleplay and adventure maps. 2: in every game mode. 0: nowhere.
 *
 ****/
#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"

static cvar_t s_cvHint = {"h9_usehint", "1", 0};
static int s_msgUse = 0;

struct UseSaid
{
	int userid;
	float next;
	const char* words; // of the table below, nullptr: nothing
};
static UseSaid s_said[MAX_PLAYERS + 1];

void H9UseHint_Init()
{
	CVAR_REGISTER(&s_cvHint);
}

void H9UseHint_Link()
{
	s_msgUse = REG_USER_MSG("H9Use", -1);
}

static bool HintMap()
{
	if (s_cvHint.value >= 2.0f)
		return true;
	if (s_cvHint.value <= 0.0f)
		return false;
	extern bool H9_StoryMap();
	return H9_StoryMap();
}

// The words for a thing, nullptr for one that answers to the key without doing anything a player would press it for
static const char* Words(CBaseEntity* e)
{
	static const struct
	{
		const char* begins;
		const char* words;
	} table[] = {
		{"func_healthcharger", "to heal"},
		{"func_recharge", "to charge"},
		{"func_pushable", "to push"},
		{"func_tank", "to man the gun"},
		{"momentary_rot_button", "to turn"},
		{"ts_groundweapon", "to pick up"},
		{"ts_groundammo", "to pick up"},
		{"WorldGun", "to pick up"},
		{"weapon_", "to pick up"},
		{"cycler", nullptr},
		{"player", nullptr},
	};
	const char* cls = STRING(e->pev->classname);
	for (const auto& row : table)
		if (!strnicmp(cls, row.begins, strlen(row.begins)))
			return row.words;
	return "to use";
}

// A clear line from the eyes to the thing: to the place of it that is nearest to them, or to its middle
static bool InView(CBasePlayer* player, CBaseEntity* e)
{
	const Vector eyes = player->pev->origin + player->pev->view_ofs;
	Vector nearest;
	for (int i = 0; i < 3; i++)
		nearest[i] = V_max(e->pev->absmin[i] + 1.0f, V_min(e->pev->absmax[i] - 1.0f, eyes[i]));
	const Vector spots[] = {nearest, VecBModelOrigin(e->pev)};
	for (const Vector& to : spots)
	{
		TraceResult tr;
		UTIL_TraceLine(eyes, to, ignore_monsters, ignore_glass, player->edict(), &tr);
		if (tr.flFraction >= 1.0f || tr.pHit == e->edict() || (tr.vecEndPos - to).Length() < 6.0f)
			return true;
	}
	return false;
}

void H9UseHint_Think(CBasePlayer* player)
{
	const int i = player->entindex();
	if (0 == s_msgUse || i < 1 || i > MAX_PLAYERS || (player->pev->flags & FL_FAKECLIENT) != 0)
		return;
	// a new map: the games have forgotten what they were told
	static float last = 0;
	if (gpGlobals->time < last)
		memset(s_said, 0, sizeof(s_said));
	last = gpGlobals->time;
	UseSaid& s = s_said[i];
	const int userid = GETPLAYERUSERID(player->edict());
	if (s.userid != userid)
	{
		s.userid = userid;
		s.next = 0;
		s.words = nullptr;
	}
	if (gpGlobals->time < s.next && s.next < gpGlobals->time + 1.0f)
		return;
	s.next = gpGlobals->time + 0.25f;

	const char* words = nullptr;
	if (player->IsAlive() && !player->IsObserver() && !player->m_pTank && (player->m_afPhysicsFlags & PFLAG_ONTRAIN) == 0 && HintMap())
		if (CBaseEntity* e = player->UseTarget())
			if (const char* w = Words(e))
				words = InView(player, e) ? w : nullptr;
	if (words == s.words)
		return;
	s.words = words;
	MESSAGE_BEGIN(MSG_ONE, s_msgUse, nullptr, player->pev);
	WRITE_BYTE(0);
	WRITE_BYTE(words ? 1 : 0);
	WRITE_STRING(words ? words : "");
	MESSAGE_END();
}
