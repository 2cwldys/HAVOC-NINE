// msscript: how hard an adventure map is, and what an ordinary kill leaves (the adventure mode only: adv_ maps).
//
// One cvar, msscript_difficulty (default 1.0, the baseline below), multiplies the table's enemy numbers:
//   - a monster's blow on a player (MSHost_PlayerTakeDamage, tsgame.cpp): times DIFF_DAMAGE, before the armour's, the
//     class's and the barrier's cuts, which still apply after it;
//   - a monster's health: a player's hit on a monster (TS's bullets, blades and blasts: tsgame.cpp's hooks) is divided by
//     DIFF_HEALTH, so the monster takes that many times the hits to bring down. Its health and the boss bar read as its
//     script says; only the damage that reaches it is less. More players add DIFF_HEALTH_PER_PLAYER each, unless the
//     monster scales itself for the players (the mech boss: its script's BOSS_PLAYERS);
//   - a strike wave's monster count (strike.cpp's SpawnAt): times DIFF_COUNT, and DIFF_COUNT_PER_PLAYER more for each
//     player past the first. A fraction left over is one more monster at that chance.
// At msscript_difficulty 2.0 each of those multipliers doubles; at 0.4 damage is TS's own and health and count are under
// the scripts'. Players are the humans in the adventure whose character is loaded (bots are left out, as strike.cpp does).
//
// What a kill drops (pickups.cpp asks): ammo stays ammo.cpp's (special and heavy, by the monster's kind), and health
// items come by s_HealthDrops below. Gear comes from the strike's bosses and its end chest only (pickups.cpp, strike.cpp).
// A monster's kind is ammo.cpp's (fodder, tough, boss: by its most health in its script).
//
// msscript_difficulty_show [<players>]: the multipliers as they stand, for that many players (default: those here).
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "Script.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>

CBaseEntity *MSHost_Entity(int idx);
int MSAmmo_KindOf(CMSMonster *pMonster); // ammo.cpp: 0 fodder, 1 tough, 2 boss

//
// The numbers: the owner's to change
//
#define DIFF_DAMAGE 2.5f			  // a monster's blow on a player, times this
#define DIFF_HEALTH 1.5f			  // a monster takes this many times the hits (its health, in effect)
#define DIFF_COUNT 1.0f				  // a strike wave's monsters, times this: the map's own numbers for one player (1.5 overwhelmed
									  // the players: the owner, 2026-12-15)
#define DIFF_HEALTH_PER_PLAYER 0.4f	  // each player past the first adds this to the health multiplier (x1.4 for two)
#define DIFF_COUNT_PER_PLAYER 0.25f	  // and this to the count's (x1.25 for two)
#define DIFF_COUNT_PLAYERS_MOST 2.0f  // but the players never more than double the count (5 players and up): more players bring
									  // more monsters, never a flood (the owner, 2026-12-15)
#define DIFF_COUNT_MAX 32			  // a wave spot never brings more than this
#define DIFF_KNOB_MIN 0.1f			  // the cvar is held between these
#define DIFF_KNOB_MAX 5.0f
#define DIFF_SELF_SCALED "BOSS_PLAYERS" // a monster script that sets this var scales its health for the players itself
// A kill's health item: the chance in 100 of one, by the monster's kind, and which item (by weight). The items are our
// health consumables (itemmodels.cpp's names): health_apple the Ration Bar, health_mpotion the Stim Injector,
// health_lpotion the Field Medkit, health_spotion the Trauma Kit. A boss leaves PerPlayer of them for each player
struct healthdrop_t
{
	int Chance;
	const char *Item[2];
	int Weight[2];
	bool PerPlayer;
};
static const healthdrop_t s_HealthDrops[3] = {
	/* fodder */ {15, {"health_apple", "health_mpotion"}, {2, 1}, false},
	/* tough  */ {45, {"health_mpotion", "health_lpotion"}, {1, 1}, false},
	/* boss   */ {100, {"health_spotion", "health_lpotion"}, {1, 0}, true}};

static cvar_t s_Knob = {"msscript_difficulty", "1.0", FCVAR_SERVER};
static cvar_t *s_pKnob; // the engine's own copy: the one it changes (Xash copies a plugin's cvar_t as it registers it)

static float KnobRaw() { return s_pKnob ? s_pKnob->value : CVAR_GET_FLOAT(s_Knob.name); }

// The adventure's mode only (adv_ maps): roleplay and survival maps keep the scripts' numbers
static bool On() { return MSHost_Mode() == MSMODE_ADVENTURE; }

static float Knob()
{
	float k = KnobRaw();
	return k < DIFF_KNOB_MIN ? DIFF_KNOB_MIN : k > DIFF_KNOB_MAX ? DIFF_KNOB_MAX : k;
}

// The humans in the adventure with a character loaded, at least one
int MSDifficulty_Players()
{
	int n = 0;
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBaseEntity *pEnt = MSHost_Entity(idx);
		if (!pEnt || !pEnt->IsPlayer())
			continue;
		CBasePlayer *pPlayer = (CBasePlayer *)pEnt;
		if (!FBitSet(pPlayer->pev->flags, FL_FAKECLIENT) && pPlayer->m_CharacterState == CHARSTATE_LOADED)
			n++;
	}
	return n > 0 ? n : 1;
}

static float DamageMult() { return DIFF_DAMAGE * Knob(); }
static float HealthMult(int Players, bool SelfScaled) { return DIFF_HEALTH * Knob() * (SelfScaled ? 1.0f : 1.0f + DIFF_HEALTH_PER_PLAYER * (Players - 1)); }
static float CountMult(int Players) { return DIFF_COUNT * Knob() * min(DIFF_COUNT_PLAYERS_MOST, 1.0f + DIFF_COUNT_PER_PLAYER * (Players - 1)); }

// Whether a monster's own script scales it for the players (its var DIFF_SELF_SCALED set)
static bool SelfScaled(CMSMonster *pMonster)
{
	IScripted *pScripted = pMonster ? pMonster->GetScripted() : NULL;
	for (int s = 0; pScripted && s < pScripted->m_Scripts.size(); s++)
		if (pScripted->m_Scripts[s]->FindVar(DIFF_SELF_SCALED))
			return true;
	return false;
}

// tsgame.cpp: a monster's blow on a player is multiplied by this (before armour and class)
float MSDifficulty_DamageToPlayer()
{
	return On() ? DamageMult() : 1.0f;
}

// tsgame.cpp: a player's hit on one of our monsters is multiplied by this (one over its health multiplier)
float MSDifficulty_HitOnMonster(CMSMonster *pMonster)
{
	if (!On() || !pMonster)
		return 1.0f;
	float h = HealthMult(MSDifficulty_Players(), SelfScaled(pMonster));
	return h > 0.01f ? 1.0f / h : 1.0f;
}

// strike.cpp: how many monsters a wave spot that asks for Count brings
int MSDifficulty_Count(int Count)
{
	if (!On() || Count < 1)
		return Count;
	int Players = MSDifficulty_Players();
	float Want = Count * CountMult(Players);
	int n = (int)Want;
	if (RANDOM_FLOAT(0, 1) < Want - n)
		n++;
	n = max(1, min(n, DIFF_COUNT_MAX));
	ALERT(at_console, "msscript: difficulty %.2f, %d player%s: a wave spot of %d brings %d\n", Knob(), Players, Players == 1 ? "" : "s", Count, n);
	return n;
}

// pickups.cpp: the health item a kill leaves, or NULL; Count how many
const char *MSDifficulty_HealthDrop(CMSMonster *pMonster, int &Count)
{
	Count = 0;
	if (!On() || !pMonster)
		return NULL;
	int Kind = MSAmmo_KindOf(pMonster);
	if (Kind < 0 || Kind > 2)
		return NULL;
	const healthdrop_t &D = s_HealthDrops[Kind];
	if (RANDOM_LONG(1, 100) > D.Chance)
		return NULL;
	int Total = D.Weight[0] + D.Weight[1];
	if (Total <= 0)
		return NULL;
	const char *pszItem = RANDOM_LONG(0, Total - 1) < D.Weight[0] ? D.Item[0] : D.Item[1];
	Count = D.PerPlayer ? MSDifficulty_Players() : 1;
	return pszItem;
}

static void Cmd_Show()
{
	int Players = CMD_ARGC() >= 2 ? max(1, atoi(CMD_ARGV(1))) : MSDifficulty_Players();
	SERVER_PRINT(UTIL_VarArgs("msscript_difficulty %.2f (held at %.2f), %d player%s: monster damage x%.2f, monster health x%.2f (x%.2f for one that scales itself), wave count x%.2f\n",
		KnobRaw(), Knob(), Players, Players == 1 ? "" : "s", DamageMult(), HealthMult(Players, false), HealthMult(Players, true), CountMult(Players)));
	static const char *s_Kind[3] = {"fodder", "tough", "boss"};
	for (int k = 0; k < 3; k++)
		SERVER_PRINT(UTIL_VarArgs("  %s: a health item %d%% of kills (%s %d, %s %d)%s\n", s_Kind[k], s_HealthDrops[k].Chance, s_HealthDrops[k].Item[0], s_HealthDrops[k].Weight[0],
			s_HealthDrops[k].Item[1], s_HealthDrops[k].Weight[1], s_HealthDrops[k].PerPlayer ? ", one for each player" : ""));
}

void MSDifficulty_Register()
{
	CVAR_REGISTER(&s_Knob);
	s_pKnob = CVAR_GET_POINTER(s_Knob.name);
	REG_SVR_COMMAND("msscript_difficulty_show", Cmd_Show);
}
