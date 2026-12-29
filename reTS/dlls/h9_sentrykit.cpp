/***
 *
 *	HAVOC 9: Strategy's sentry kit, satchel and teleporter kit in the hands (weapons 50, 51 and 53; docs\STRATEGY.txt 5.1, 5.1b, 8.23).
 *
 *	The plugin st_sentry owns every rule of the kits (who carries them, how many, what a turret costs, where it may stand) and
 *	st_build shows the ghost and places the turret. This file only puts the kits in a player's arsenal: the weapon is his while he has
 *	one, its clip is how many. The plugins tell it with the server command:
 *	  h9_sentrykit_set <slot> <count>        he has count kits: the weapon is given, counted or (0) taken away
 *	  h9_sentrykit_set <slot> <count> select    and takes it in his hands
 *	  h9_sentrykit_set <slot> <count> place     he has just placed one and count are left: the view model lowers the turret to the ground,
 *	                                        then he has the weapon he held before; a kit that is left stays in the weapon bar
 *	The teleporter kit (weapon 53, TSW_TELEPORTER; docs\STRATEGY.txt 5.1b) is the same thing for the plugin st_tpad, with the same words:
 *	  h9_teleporter_set <slot> <count> [select|place]    and exists while its three models are on disk (the cvar h9_teleporter, set at each map)
 *	The satchel in the hand (weapon 51, TSW_SATCHEL; docs\STRATEGY.txt 8.23) is the same thing for the plugin st_antiveh:
 *	  h9_satchel_set <slot> <count> [select|place|fire|-] [<out>]     place: he has just stuck or thrown one, then the next one is drawn, or
 *	                                                        he has the weapon he held before when none is left; fire: the detonator's click;
 *	                                                        out: how many of his lie there, armed: with none on him the detonator stays in
 *	                                                        his hand until none is out (0, or not said: the weapon goes with the last one)
 *	and exists while its three models are on disk (the cvar h9_satchel, set at each map).
 *	The match mode's Combat Engineer has the turret's and the pad's kits too (h9_matchkits, ts_matchmode's THE ENGINEER'S KITS IN HIS HANDS).
 *	Nothing on any other map (TS_ToolHere), nor for a dead player. A bot is given none: it places nothing
 *	with its hands.
 *
 *	ASCII only.
 *
 ****/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "weapons.h"
#include "ts_gun.h"

#include <stdlib.h>
#include <string.h>

// What the two counted things in the hands have different
struct HandKit
{
	int weapon, most, seqDraw, seqPlace;
	float drawTime, placeTime;
};
static const HandKit kSentry = {TSW_SENTRYKIT, TS_SENTRYKIT_MOST, TS_SENTRYKIT_SEQ_DRAW, TS_SENTRYKIT_SEQ_PLACE, TS_SENTRYKIT_DRAW_TIME, TS_SENTRYKIT_PLACE_TIME};
static const HandKit kSatchel = {TSW_SATCHEL, TS_SATCHEL_MOST, TS_SATCHEL_SEQ_DRAW, TS_SATCHEL_SEQ_PLACE, TS_SATCHEL_DRAW_TIME, TS_SATCHEL_PLACE_TIME};
static const HandKit kTeleporter = {TSW_TELEPORTER, TS_TELEPORTER_MOST, TS_SENTRYKIT_SEQ_DRAW, TS_SENTRYKIT_SEQ_PLACE, TS_SENTRYKIT_DRAW_TIME, TS_SENTRYKIT_PLACE_TIME};

// When the placing sequence of each player's view model ends (server time) and whose it is; 0: none runs.
static float s_placeEnds[MAX_PLAYERS + 1];
static const HandKit* s_placeKit[MAX_PLAYERS + 1];
static bool s_bSatchel, s_bTeleporter; // its models are here
static bool s_bMatchKits; // a map of the match mode, which asked for the Engineer's two kits
static int s_out[MAX_PLAYERS + 1]; // his satchels that lie out there, armed

static void PlaySeq(CTSGun* gun, int seq, float idle)
{
	gun->m_ForceSendAnimations = true;
	gun->SendWeaponAnim(seq, gun->pev->body);
	gun->m_ForceSendAnimations = false;
	gun->m_flTimeWeaponIdle = UTIL_WeaponTimeBase() + idle;
}

// The kit leaves his hands: the weapon he held before (bare hands too), or his best one.
static void PutAway(CTSGun* gun, int kit)
{
	const int last = gun->m_lastType;
	if (last == TSW_MELEE || (last > TSW_MELEE && last < TSW_COUNT && last != kit && gun->m_items[last].owned))
		gun->SelectWeapon(last);
	else
		gun->GetBetterWeapon(kit);
}

static void SetCount(CTSGun* gun, int kit, int count)
{
	TSItem& it = gun->m_items[kit];
	const bool held = gun->m_weaponType == kit;
	if ((held ? gun->m_iClip : it.clip) == count && it.owned)
		return;
	it.clip = count;
	if (held)
	{
		gun->m_iClip = count;
		gun->m_iClientWeaponType = -1; // the next UpdateClientData sends WeaponInfo with the new count
	}
	gun->m_iClientWStatus[kit] = 0; // and the weapon bar's WStatus
}

// A placing sequence runs. A map change turns the clock back: a time far ahead is an old one.
static bool Placing(int slot) { return s_placeEnds[slot] > gpGlobals->time && s_placeEnds[slot] < gpGlobals->time + 5.0f; }

bool H9SentryKit_Think(CTSGun* gun)
{
	CBasePlayer* player = gun->m_pPlayer;
	const int slot = player ? player->entindex() : 0;
	if (slot < 1 || slot > MAX_PLAYERS || s_placeEnds[slot] == 0.0f)
		return false;
	if (Placing(slot))
		return true;
	s_placeEnds[slot] = 0.0f;
	const HandKit& kit = *s_placeKit[slot];
	if (gun->m_weaponType != kit.weapon)
		return false; // he took the other one meanwhile
	const bool alone = gun->m_iClip <= 0;
	if (&kit != &kSatchel || (alone && s_out[slot] <= 0))
	{
		PutAway(gun, kit.weapon); // after a turret or a pad always, also when a kit is left: it stays in the weapon bar
		if (alone)
			gun->m_items[kit.weapon] = TSItem();
		return true;
	}
	if (alone)
		PlaySeq(gun, TS_SATCHEL_SEQ_DRAW_ALONE, TS_SATCHEL_DRAW_ALONE_TIME);
	else
		PlaySeq(gun, kit.seqDraw, kit.drawTime);
	return true;
}

static void Set(const HandKit& kit)
{
	CBasePlayer* player = CMD_ARGC() > 2 ? (CBasePlayer*)UTIL_PlayerByIndex(atoi(CMD_ARGV(1))) : nullptr;
	if (player == nullptr || !TS_ToolHere(kit.weapon))
		return;
	const int slot = player->entindex();
	CTSGun* gun = GetPlayerTSGun(player);
	if (gun == nullptr || slot < 1 || slot > MAX_PLAYERS || !player->IsAlive() || player->IsObserver())
		return;
	if ((player->pev->flags & FL_FAKECLIENT) != 0)
	{
		gun->DropWeapon((tsweapon_t)kit.weapon, true); // nothing without one
		return;
	}
	int count = atoi(CMD_ARGV(2));
	count = count < 0 ? 0 : count > kit.most ? kit.most : count;
	const char* what = CMD_ARGC() > 3 ? CMD_ARGV(3) : "";
	const bool satchel = &kit == &kSatchel;
	if (satchel)
		s_out[slot] = CMD_ARGC() > 4 ? atoi(CMD_ARGV(4)) : 0;
	TSItem& it = gun->m_items[kit.weapon];
	const bool held = gun->m_weaponType == kit.weapon, placing = Placing(slot) && s_placeKit[slot] == &kit;

	if (held && 0 == strcmp(what, "place"))
	{
		SetCount(gun, kit.weapon, count);
		s_placeEnds[slot] = gpGlobals->time + kit.placeTime;
		s_placeKit[slot] = &kit;
		// longer than the sequence: the step after it is H9SentryKit_Think's, not the idle's of the client's prediction
		PlaySeq(gun, kit.seqPlace, kit.placeTime + 1.0f);
		return;
	}
	if (held && satchel && !placing && 0 == strcmp(what, "fire"))
	{
		PlaySeq(gun, gun->m_iClip > 0 ? TS_SATCHEL_SEQ_FIRE : TS_SATCHEL_SEQ_FIRE_ALONE, TS_SATCHEL_FIRE_TIME);
		if (gun->m_iClip <= 0)
		{
			s_placeEnds[slot] = gpGlobals->time + TS_SATCHEL_FIRE_TIME; // the thumb comes up again before it is put away
			s_placeKit[slot] = &kit;
		}
		return;
	}
	if (count <= 0 && satchel && it.owned && s_out[slot] > 0)
	{
		SetCount(gun, kit.weapon, 0); // the detonator
		return;
	}
	if (count <= 0)
	{
		if (!it.owned || (held && placing))
			return; // the last one is still being placed: H9SentryKit_Think takes the weapon when it stands
		if (placing)
			s_placeEnds[slot] = 0.0f;
		if (held)
			PutAway(gun, kit.weapon);
		it = TSItem();
		return;
	}
	if (!it.owned)
	{
		if (placing)
			s_placeEnds[slot] = 0.0f;
		if (!gun->TakeWeapon((tsweapon_t)kit.weapon))
			return;
	}
	SetCount(gun, kit.weapon, count);
	if (0 != strcmp(what, "select"))
		return;
	if (gun->m_weaponType == kit.weapon)
	{
		if (placing)
		{
			// asked for the next one while the last is still being lowered: it is drawn, the hands keep it
			s_placeEnds[slot] = 0.0f;
			PlaySeq(gun, kit.seqDraw, kit.drawTime);
		}
	}
	else
	{
		s_placeEnds[slot] = 0.0f;
		gun->SelectWeapon(kit.weapon);
	}
}

static void CmdSentryKit() { Set(kSentry); }
static void CmdSatchel()
{
	if (s_bSatchel)
		Set(kSatchel);
}
static void CmdTeleporter()
{
	if (s_bTeleporter)
		Set(kTeleporter);
}

bool H9MatchKits_Here() { return s_bMatchKits; }

static bool AllThere(const char* const (&models)[3])
{
	for (const char* model : models)
	{
		int length = 0;
		byte* file = g_engfuncs.pfnLoadFileForMe((char*)model, &length);
		if (file != nullptr)
			g_engfuncs.pfnFreeFile(file);
		if (file == nullptr || length < 1)
			return false;
	}
	return true;
}

// From CWorld::Precache, once a map: what ts_matchmode asked for as it loaded (its plugin_precache runs before the world's), kept for the
// whole map, since a weapon given later asks again and nothing may be precached then. The turret's models are the least it takes.
void H9MatchKits_MapStart()
{
	static const char* const sentry[3] = {"models/h9/v_sentrykit.mdl", "models/h9/p_sentrykit.mdl", "models/h9/w_sentrykit.mdl"};
	s_bMatchKits = !TS_StrategyToolsHere() && CVAR_GET_FLOAT("h9_matchkits") != 0.0f && AllThere(sentry);
	CVAR_SET_FLOAT("h9_matchkits", s_bMatchKits ? 1.0f : 0.0f);
}

// From PrecacheAllTSWeapons, before the models are precached: without all three of its own a kit's row wears the construction kit's
static bool ResolveKit(bool strategy, int weapon, const char* const (&models)[3], const char* cvar)
{
	const bool here = strategy && AllThere(models);
	s_weapon_info* row = (s_weapon_info*)get_weapon_info((tsweapon_t)weapon);
	const s_weapon_info* kit = get_weapon_info(TSW_BUILDKIT);
	row->pszViewModel = here ? models[0] : kit->pszViewModel;
	row->pszPlayerModel = here ? models[1] : kit->pszPlayerModel;
	row->pszWorldModel = here ? models[2] : kit->pszWorldModel;
	CVAR_SET_FLOAT(cvar, here ? 1.0f : 0.0f);
	return here;
}

void H9Satchel_ResolveAssets(bool strategy)
{
	static const char* const satchel[3] = {"models/h9/v_satchel.mdl", "models/h9/p_satchel.mdl", "models/h9/w_satchel.mdl"};
	static const char* const teleporter[3] = {"models/h9/v_teleporter.mdl", "models/h9/p_teleporter.mdl", "models/h9/w_teleporter.mdl"};
	s_bSatchel = ResolveKit(strategy, TSW_SATCHEL, satchel, "h9_satchel");
	s_bTeleporter = ResolveKit(strategy || s_bMatchKits, TSW_TELEPORTER, teleporter, "h9_teleporter");
}

// From TSPrecache, once a map and before the models are precached: on a Strategy map TS's frag, combat knife and katana wear H9's own models
// (export-weapons/fieldgear; h9_fieldgear 0: TS's), each when its three files are there. The rows are put back on every other map.
void H9FieldGear_ResolveAssets(bool strategy)
{
	static const struct { int weapon; const char *own[3], *ts[3], *name, *tsName; } gear[] = {
		{TSW_M61, {"models/h9/v_frag.mdl", "models/h9/p_frag.mdl", "models/h9/w_frag.mdl"}, {"models/v_m61.mdl", "models/p_m61.mdl", "models/w_m61.mdl"}, "Frag Grenade", "M61 Grenade"},
		{TSW_KNIFE, {"models/h9/v_trenchknife.mdl", "models/h9/p_trenchknife.mdl", "models/h9/w_trenchknife.mdl"}, {"models/v_knife.mdl", "models/p_knife.mdl", "models/w_knife.mdl"}, "Trench Knife", "Combat Knife"},
		{TSW_KATANA, {"models/h9/v_saber.mdl", "models/h9/p_saber.mdl", "models/h9/w_saber.mdl"}, {"models/v_katana.mdl", "models/p_katana.mdl", "models/w_katana.mdl"}, "Field Saber", "Katana"},
	};
	for (const auto& g : gear)
	{
		const bool own = strategy && CVAR_GET_FLOAT("h9_fieldgear") != 0.0f && AllThere(g.own);
		const char* const (&models)[3] = own ? g.own : g.ts;
		s_weapon_info* row = (s_weapon_info*)get_weapon_info((tsweapon_t)g.weapon);
		row->pszViewModel = models[0];
		row->pszPlayerModel = models[1];
		row->pszWorldModel = models[2];
		row->pszName = own ? g.name : g.tsName; // what a kill with it is called; the client has the same names (cl_dll/h9_fieldgear.cpp)
	}
}

// Whether a weapon of TS's has H9's own look on this map: its world model says it
bool H9FieldGear_Own(int weapon)
{
	const char* world = get_weapon_info((tsweapon_t)weapon)->pszWorldModel;
	return world != nullptr && strncmp(world, "models/h9/", 10) == 0;
}

// Called from GameDLLInit.
void H9SentryKit_Init()
{
	g_engfuncs.pfnAddServerCommand("h9_sentrykit_set", CmdSentryKit);
	g_engfuncs.pfnAddServerCommand("h9_satchel_set", CmdSatchel);
	g_engfuncs.pfnAddServerCommand("h9_teleporter_set", CmdTeleporter);
}
