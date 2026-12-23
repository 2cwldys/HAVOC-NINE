// msscript: the rarity sheen. A rolled weapon in someone's hands now and then has a brief pass of light along it in its tier's colour
// (rolls.h g_MSTiers), drawn by the H9 client (reTS cl_dll/h9_sheen.cpp) on the view model and on the weapon model others see. The server
// tells each H9 client, for every player, what the weapon in his hands is: its tier and its wear (inventory.h MSSTATE_WEAR). Wear makes the
// pass fainter and rarer.
//   - a player: the gear in his hands (equip.cpp MSEquip_HandCell), its roll and its state; the bare hands, a TS weapon of his own or a
//     plain item: none;
//   - a bot (RCBot's soldiers and citizens): each TS gun it holds is rolled the first time it is seen in its hands in a life, by the odds
//     of a gun found on the ground (below). When it dies its gun is left on the ground (tsrp_roambots), and the roll goes with it: a player
//     who picks that gun up on a roleplay map near where the bot died within SHEEN_DROP_KEEP seconds gets the item of that tier and wear
//     (equip.cpp AdoptThink, MSSheen_Found). Only guns that become an item when picked up (MSEquip_Adoptable) are rolled.
// The message: MSSlots (equip.cpp's, so no message is registered for it), op 3, only to a game that says _msslots 2 or more in its
// userinfo:  byte 3; byte flags (1: the whole list, every player not in it holds nothing rolled); byte n tiers; n x {byte r, g, b};
// byte count; count x {byte player, byte what}  (what: 0 nothing rolled; else the tier + 1 in the low 4 bits, the wear 0..15 in the high 4).
// A game is sent the whole list SHEEN_FIRST_AFTER seconds after it joins, then only what changes, every SHEEN_STEP seconds, in one
// message (more than SHEEN_PER_MSG players: several).
//
// The odds of what is found: a gun that a player picks up on a roleplay map and that becomes an item of his inventory, and a bot's gun.
//   msscript_sheen 0|1                  (default 1) 0: nothing is sent, and no game draws a sheen
//   msscript_found_tiers "w w w w w"    (default "60 28 9 3 0") the weights of Worn, Sound, Fine, Prized and Singular
//   msscript_found_wear "from to"       (equip.cpp, default "3 12") how worn, 0 as new, 15 broken
//   msscript_found_wear_draws n         (default 2) the wear is drawn so many times between from and to, and the lowest kept: low wear
//                                       is more common. 1: every wear between them as likely
//   msscript_drop_draws n               (default 2) the tier of a rolled piece of gear that a monster drops off an adventure map
//                                       (pickups.cpp, rolls.cpp's table) is drawn so many times and the lowest kept. 1: the table's odds
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "../character/inventory.h"
#include "../character/rolls.h"
#include "rets_api.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
#include "mshost.h"
#include "h9_uinfo.h" // the one-flag userinfo keys, packed in _h9f or not

CBaseEntity *MSHost_Entity(int idx);
const rets_interface_t *MSPlugin_ReTS();
int MSEquip_HandCell(CBasePlayer *pPlayer); // equip.cpp
bool MSEquip_Adoptable(int Weapon);
int MSEquip_SlotsMsg();

#define SHEEN_PROTOCOL 2	   // _msslots: a game that reads op 3
#define SHEEN_OP 3
#define SHEEN_STEP 0.25f
#define SHEEN_FIRST_AFTER 1.5f // after ClientPutInServer: the game reads messages by then
#define SHEEN_PER_MSG 60	   // players a message names (a user message holds 192 bytes)
#define SHEEN_WEAPONS 64	   // TS weapon ids a bot's rolls are kept for
#define SHEEN_DROPS 64		   // the guns of dead bots kept
#define SHEEN_DROP_KEEP 180.0f // seconds a dead bot's gun keeps its roll
#define SHEEN_DROP_NEAR 400.0f // units from where the bot died that the gun is taken up

static cvar_t s_Sheen = {"msscript_sheen", "1", FCVAR_SERVER}; // the H9 games are told the grade and wear of the weapon in each player's hands, for its rarity sheen; 0: none
static cvar_t s_FoundTiers = {"msscript_found_tiers", "60 28 9 3 0", FCVAR_SERVER | FCVAR_UNLOGGED}; // the weights of Worn, Sound, Fine, Prized and Singular for a gun picked up on a roleplay map and a bot's gun
static cvar_t s_FoundWearDraws = {"msscript_found_wear_draws", "2", FCVAR_SERVER | FCVAR_UNLOGGED}; // the wear of a found gun is drawn so many times and the lowest kept; 1: every wear as likely
static cvar_t s_DropDraws = {"msscript_drop_draws", "2", FCVAR_SERVER | FCVAR_UNLOGGED}; // a monster's rolled drop off an adventure map: the lowest grade of so many rolls; 1: the drop table's odds

struct sheenplayer_t
{
	int What;				// as last sent (the message's byte)
	int Now;				// as it is now
	int UserId;				// the game told: its userid, 0 none
	float FullAt;			// the whole list is due then, 0: sent
	bool Alive;				// a bot: alive at the last look
	int HeldWeapon, HeldWhat; // a bot: the gun in its hands then, and its roll
	unsigned char Roll[SHEEN_WEAPONS]; // a bot: each gun's roll in this life, 0 not yet
};
struct sheendrop_t
{
	float Time; // 0: free
	int Weapon, What;
	Vector Origin;
};
static sheenplayer_t s_Players[MAXPLAYERS + 1];
static sheendrop_t s_Drops[SHEEN_DROPS];
static float s_Next;

static int Pack(int Tier, int Wear)
{
	if (Tier < 0 || Tier >= MSTIERS)
		return 0;
	return (Tier + 1) | (max(0, min(Wear, (int)MSSTATE_WEAR_MAX)) << 4);
}

// a new roll's tier and wear by the odds of a found gun
static void RollFound(int &Tier, int &Wear)
{
	float W[MSTIERS] = {60, 28, 9, 3, 0}, Total = 0;
	sscanf(CVAR_GET_STRING(s_FoundTiers.name), "%f %f %f %f %f", &W[0], &W[1], &W[2], &W[3], &W[4]);
	for (int t = 0; t < MSTIERS; t++)
		Total += W[t] = max(0.0f, W[t]);
	Tier = MSTIER_SOUND; // no weight above 0: Sound
	if (Total > 0)
	{
		float Pick = RANDOM_FLOAT(0, Total);
		for (int t = 0; t < MSTIERS; t++)
		{
			if (W[t] <= 0)
				continue;
			Tier = t; // the last with a weight, should the sum's rounding leave Pick over
			if (Pick < W[t])
				break;
			Pick -= W[t];
		}
	}
	int From = 3, To = 12;
	sscanf(CVAR_GET_STRING("msscript_found_wear"), "%d %d", &From, &To);
	From = max(0, min(From, (int)MSSTATE_WEAR_MAX)), To = max(From, min(To, (int)MSSTATE_WEAR_MAX));
	int Draws = max(1, min((int)CVAR_GET_FLOAT(s_FoundWearDraws.name), 8));
	Wear = To;
	for (int d = 0; d < Draws; d++)
		Wear = min(Wear, (int)RANDOM_LONG(From, To));
}

// equip.cpp AdoptThink: the tier and wear of a gun a player has just picked up. The roll of a dead bot's gun of that weapon that lay near
// him, or a new one. The record's index (-1: a new roll), for MSSheen_Taken once the item is his
int MSSheen_Found(edict_t *pEdict, int Weapon, int &Tier, int &Wear)
{
	int Best = -1;
	float BestDist = SHEEN_DROP_NEAR;
	for (int i = 0; pEdict && i < SHEEN_DROPS; i++)
	{
		sheendrop_t &d = s_Drops[i];
		if (!d.Time || d.Weapon != Weapon || gpGlobals->time > d.Time + SHEEN_DROP_KEEP || gpGlobals->time < d.Time)
			continue;
		float Dist = (pEdict->v.origin - d.Origin).Length();
		if (Dist < BestDist)
			Best = i, BestDist = Dist;
	}
	if (Best >= 0)
	{
		Tier = (s_Drops[Best].What & 15) - 1;
		Wear = s_Drops[Best].What >> 4;
		return Best;
	}
	RollFound(Tier, Wear);
	return -1;
}

void MSSheen_Taken(int Drop)
{
	if (Drop >= 0 && Drop < SHEEN_DROPS)
		s_Drops[Drop].Time = 0;
}

// pickups.cpp: a rolled piece of gear a monster drops off an adventure map: the lowest tier of msscript_drop_draws rolls
unsigned MSSheen_DropRoll(const msitemkind_t *pKind, int Power)
{
	unsigned Roll = MSRoll_New(pKind, Power);
	int Draws = max(1, min((int)CVAR_GET_FLOAT(s_DropDraws.name), 8));
	for (int d = 1; d < Draws && Roll; d++)
	{
		unsigned Other = MSRoll_New(pKind, Power);
		if (Other && MSRoll_Tier(Other) < MSRoll_Tier(Roll))
			Roll = Other;
	}
	return Roll;
}

static bool Alive(edict_t *pEdict)
{
	return pEdict->v.health > 0 && pEdict->v.deadflag == DEAD_NO && !FBitSet(pEdict->v.flags, FL_SPECTATOR);
}

// a bot's gun in its hands: rolled the first time it is seen there in this life
static int BotWhat(edict_t *pEdict, sheenplayer_t &P)
{
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	bool Living = Alive(pEdict);
	if (Living && !P.Alive)
		memset(P.Roll, 0, sizeof(P.Roll)); // a new life, new guns
	if (!Living && P.Alive && P.HeldWeapon > 0 && P.HeldWhat)
	{
		// it died: its gun lies where it fell, with the roll
		int Free = 0;
		for (int i = 0; i < SHEEN_DROPS; i++)
		{
			if (!s_Drops[i].Time || gpGlobals->time > s_Drops[i].Time + SHEEN_DROP_KEEP || gpGlobals->time < s_Drops[i].Time)
			{
				Free = i;
				break;
			}
			if (s_Drops[i].Time < s_Drops[Free].Time)
				Free = i; // all in use: the oldest goes
		}
		s_Drops[Free].Time = gpGlobals->time;
		s_Drops[Free].Weapon = P.HeldWeapon;
		s_Drops[Free].What = P.HeldWhat;
		s_Drops[Free].Origin = pEdict->v.origin;
	}
	P.Alive = Living;
	P.HeldWeapon = P.HeldWhat = 0;
	if (!Living || !pReTS || pReTS->version < 7 || !pReTS->GetActiveWeapon)
		return 0;
	int Weapon = pReTS->GetActiveWeapon(pEdict);
	if (Weapon <= 0 || Weapon >= SHEEN_WEAPONS || !MSEquip_Adoptable(Weapon))
		return 0;
	if (!P.Roll[Weapon])
	{
		int Tier, Wear;
		RollFound(Tier, Wear);
		P.Roll[Weapon] = (unsigned char)Pack(Tier, Wear);
	}
	P.HeldWeapon = Weapon;
	P.HeldWhat = P.Roll[Weapon];
	return P.HeldWhat;
}

static int PlayerWhat(int idx, edict_t *pEdict)
{
	CBaseEntity *pEnt = MSHost_Entity(idx);
	if (!pEnt || !pEnt->IsPlayer() || !Alive(pEdict))
		return 0;
	CBasePlayer *pPlayer = (CBasePlayer *)pEnt;
	int Cell = MSEquip_HandCell(pPlayer);
	if (Cell < 0)
		return 0;
	unsigned Roll = MSInv_Roll(pPlayer, Cell);
	return Roll ? Pack(MSRoll_Tier(Roll), MSSTATE_WEAR(MSInv_State(pPlayer, Cell))) : 0;
}

static bool Reads(edict_t *pEdict)
{
	if (MSEquip_SlotsMsg() <= 0 || !pEdict || pEdict->free || FBitSet(pEdict->v.flags, FL_FAKECLIENT) || !FBitSet(pEdict->v.flags, FL_CLIENT))
		return false;
	char *pInfo = g_engfuncs.pfnGetInfoKeyBuffer(pEdict);
	const char *psz = pInfo ? H9UInfo_Get(pInfo, "_msslots") : "";
	return psz && atoi(psz) >= SHEEN_PROTOCOL;
}

// one game is told: the players in List (Count of them, as index and byte); Whole: the whole list, the tiers' colours with it
static void Send(edict_t *pTo, const int *List, int Count, bool Whole)
{
	int At = 0;
	do
	{
		int n = min(Count - At, SHEEN_PER_MSG);
		bool First = At == 0;
		MESSAGE_BEGIN(MSG_ONE, MSEquip_SlotsMsg(), NULL, pTo);
		WRITE_BYTE(SHEEN_OP);
		WRITE_BYTE(Whole && First ? 1 : 0);
		WRITE_BYTE(Whole && First ? MSTIERS : 0);
		for (int t = 0; Whole && First && t < MSTIERS; t++)
		{
			WRITE_BYTE(g_MSTiers[t].R);
			WRITE_BYTE(g_MSTiers[t].G);
			WRITE_BYTE(g_MSTiers[t].B);
		}
		WRITE_BYTE(n);
		for (int i = 0; i < n; i++)
		{
			WRITE_BYTE(List[At + i]);
			WRITE_BYTE(s_Players[List[At + i]].Now);
		}
		MESSAGE_END();
		At += n;
	} while (At < Count);
}

void MSSheen_MapStart()
{
	static bool s_Registered;
	if (!s_Registered)
	{
		s_Registered = true;
		CVAR_REGISTER(&s_Sheen);
		CVAR_REGISTER(&s_FoundTiers);
		CVAR_REGISTER(&s_FoundWearDraws);
		CVAR_REGISTER(&s_DropDraws);
	}
	memset(s_Players, 0, sizeof(s_Players));
	memset(s_Drops, 0, sizeof(s_Drops));
	s_Next = 0;
}

// plugin.cpp ClientPutInServer: the whole list goes to him a moment later
void MSSheen_Joined(edict_t *pEdict)
{
	int idx = pEdict ? ENTINDEX(pEdict) : 0;
	if (idx < 1 || idx > MAXPLAYERS)
		return;
	s_Players[idx].UserId = 0;
	s_Players[idx].FullAt = gpGlobals->time + SHEEN_FIRST_AFTER;
}

void MSSheen_Left(edict_t *pEdict)
{
	int idx = pEdict ? ENTINDEX(pEdict) : 0;
	if (idx >= 1 && idx <= MAXPLAYERS)
	{
		int What = s_Players[idx].What;
		memset(&s_Players[idx], 0, sizeof(sheenplayer_t));
		s_Players[idx].What = What; // so the others are told he holds nothing
	}
}

void MSSheen_Think()
{
	if (gpGlobals->time < s_Next && s_Next < gpGlobals->time + 1.0f)
		return;
	s_Next = gpGlobals->time + SHEEN_STEP;
	bool On = MSHost_Adventure() && CVAR_GET_FLOAT(s_Sheen.name) != 0;
	int Max = min(gpGlobals->maxClients, MAXPLAYERS);

	int Changed[MAXPLAYERS], nChanged = 0, All[MAXPLAYERS], nAll = 0;
	for (int idx = 1; idx <= Max; idx++)
	{
		edict_t *pEdict = INDEXENT(idx);
		sheenplayer_t &P = s_Players[idx];
		bool InGame = pEdict && !pEdict->free && FBitSet(pEdict->v.flags, FL_CLIENT) && pEdict->v.netname && STRING(pEdict->v.netname)[0];
		if (!InGame)
			P.Now = 0, P.Alive = false, P.HeldWeapon = P.HeldWhat = 0;
		else if (FBitSet(pEdict->v.flags, FL_FAKECLIENT))
			P.Now = BotWhat(pEdict, P);
		else
			P.Now = PlayerWhat(idx, pEdict);
		if (!On)
			P.Now = 0;
		if (P.Now != P.What)
			Changed[nChanged++] = idx;
		if (P.Now)
			All[nAll++] = idx;
	}

	for (int idx = 1; idx <= Max; idx++)
	{
		edict_t *pEdict = INDEXENT(idx);
		sheenplayer_t &P = s_Players[idx];
		if (!Reads(pEdict))
		{
			P.UserId = 0;
			continue;
		}
		int UserId = g_engfuncs.pfnGetPlayerUserId(pEdict);
		if (P.UserId != UserId && !P.FullAt)
			P.FullAt = gpGlobals->time + SHEEN_FIRST_AFTER; // a game that was not told yet
		if (P.FullAt)
		{
			if (gpGlobals->time < P.FullAt && P.FullAt < gpGlobals->time + SHEEN_FIRST_AFTER + 1.0f)
				continue;
			P.FullAt = 0;
			P.UserId = UserId;
			Send(pEdict, All, nAll, true);
		}
		else if (nChanged)
			Send(pEdict, Changed, nChanged, false);
	}
	for (int i = 0; i < nChanged; i++)
		s_Players[Changed[i]].What = s_Players[Changed[i]].Now;
}
