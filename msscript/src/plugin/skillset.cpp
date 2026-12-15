// msscript_skill <player index> <skill> <level>: sets a skill of a loaded character, for testing and for admins. Every part
// of the skill (Proficiency, Balance, Power) becomes <level>, 0 to 100, and the character is saved. No career XP comes of it.
// <skill>: a name as the skill sheet has it or its start, with or without the space ("martial", "Martial Arts", "martialarts"),
// or all. Without a level it only shows the character's skills. Adventure maps only: a character has its skills there.
//
// msscript_skill_lose <player index> <levels>: takes a level from so many of his trained skills, picked by chance, each at most
// once while others are left. His event log says which, and the character is saved. ARP_H9CombatLog gives it to a character
// that left in the middle of a fight. The answer: 1 done, 0 he has no trained skill, -1 and -2 as below.
//
// msscript_craft <player index> <experience>: Apollo RP's crafting benches (ARP_H9Craft): so much experience for his Crafting skill, 0 for none, on
// a roleplay or an adventure map. The answer is his level and how far he is in it, level x 1000 + percent; -1 and -2 as below.
//
// msscript_kill_xp <killer index> <victim index> <base> <per level> <weapon>: Apollo RP's word for a player who killed a player (ARP_H9Ranks, which
// decides whether the kill counts): base and so much for each level of the victim's character, in the skill of the weapon (the death message's name for
// it), shared out over its parts as a monster's is. A part rises by one level at most. The answer is the experience; -1 and -2 as below.
//
// msscript_stat <player index> <stat>: a natural stat of his character, by its name in stats.cpp ("Strength", "Agility", ...). Apollo RP's ARP_H9Carry
// reads Strength for what a player can carry on an adventure map. The answer: the stat, 0 and up; -1 and -2 as below, -4 no such stat.
//
// Server commands: the console, rcon and the server's plugins give them, never a player. ARP_H9Central's arp_central_skill is
// the players' way, for central admins. The answer for a plugin is in msscript_skill_got: 1 done, 0 no such skill, -1 no
// character in play, -2 not an adventure map, -3 not a level.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "Stats/Stats.h"
#include "Stats/statdefs.h"
#include "../character/character.h"
#include "eventlog.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>

CBaseEntity *MSHost_Entity(int idx);
int MSEquip_HitSkill(CBasePlayer *pPlayer, int bitsDamageType); // equip.cpp

static cvar_t s_Got = {"msscript_skill_got", "0", 0};

// The start of a skill's name, without regard to case and spaces
static bool Starts(const char *pszName, const char *pszStart)
{
	for (;; pszName++, pszStart++)
	{
		while (*pszName == ' ')
			pszName++;
		while (*pszStart == ' ')
			pszStart++;
		if (!*pszStart)
			return true;
		if (tolower((unsigned char)*pszName) != tolower((unsigned char)*pszStart))
			return false;
	}
}
static void Answer(int Got) { CVAR_SET_FLOAT(s_Got.name, (float)Got); }

long double GetExpNeeded(int StatValue); // MSMonsterShared.cpp

static CBasePlayer *InPlay(int idx)
{
	CBaseEntity *pEnt = idx >= 1 && idx <= gpGlobals->maxClients ? MSHost_Entity(idx) : NULL;
	CBasePlayer *pPlayer = pEnt && pEnt->IsPlayer() ? (CBasePlayer *)pEnt : NULL;
	return pPlayer && pPlayer->m_CharacterState == CHARSTATE_LOADED ? pPlayer : NULL;
}

static void Cmd_SkillLose()
{
	if (CMD_ARGC() < 3)
	{
		SERVER_PRINT("usage: msscript_skill_lose <player index> <levels>\n");
		return;
	}
	int idx = atoi(CMD_ARGV(1)), Levels = atoi(CMD_ARGV(2));
	if (!MSHost_Adventure())
	{
		Answer(-2);
		return;
	}
	CBasePlayer *pPlayer = InPlay(idx);
	if (!pPlayer)
	{
		Answer(-1);
		return;
	}
	int Was[SKILL_MAX_STATS], Lost = 0;
	bool Used[SKILL_MAX_STATS] = {};
	for (int i = 0; i < SKILL_MAX_STATS; i++)
		Was[i] = SkillIsShown(SKILL_FIRSTSKILL + i) && pPlayer->FindStat(SKILL_FIRSTSKILL + i) ? pPlayer->GetSkillStat(SKILL_FIRSTSKILL + i) : 0;
	for (Levels = Levels > 50 ? 50 : Levels; Lost < Levels;)
	{
		int List[SKILL_MAX_STATS], Count = 0;
		for (int Round = 0; Round < 2 && !Count; Round++)
		{
			for (int i = 0; i < SKILL_MAX_STATS; i++)
				if (Was[i] > 0 && !Used[i] && pPlayer->GetSkillStat(SKILL_FIRSTSKILL + i) > 0)
					List[Count++] = i;
			if (!Count)
				memset(Used, 0, sizeof(Used));
		}
		if (!Count)
			break;
		int Pick = List[RANDOM_LONG(0, Count - 1)];
		CStat *pStat = pPlayer->FindStat(SKILL_FIRSTSKILL + Pick);
		for (int r = 0; r < (signed)pStat->m_SubStats.size(); r++)
			if ((int)pStat->m_SubStats[r].Value > 0)
			{
				pStat->m_SubStats[r].Value = (int)pStat->m_SubStats[r].Value - 1;
				pStat->m_SubStats[r].Exp = 0;
			}
		Used[Pick] = true;
		Lost++;
	}
	if (Lost)
	{
		MSEventLog_Send(pPlayer->edict(), MSLOG_UNABLE, "You logged out during PVP. You have lost skill:");
		for (int i = 0; i < SKILL_MAX_STATS; i++)
		{
			int Now = Was[i] > 0 ? pPlayer->GetSkillStat(SKILL_FIRSTSKILL + i) : 0;
			if (Now == Was[i])
				continue;
			char szLine[96];
			_snprintf(szLine, sizeof(szLine) - 1, "%s: %d, was %d", GetSkillName(SKILL_FIRSTSKILL + i), Now, Was[i]);
			szLine[sizeof(szLine) - 1] = 0;
			MSEventLog_Send(pPlayer->edict(), MSLOG_UNABLE, szLine);
			SERVER_PRINT(UTIL_VarArgs("msscript_skill_lose: %s: %s\n", pPlayer->m_DisplayName.c_str(), szLine));
		}
		MSHost_CharacterSave(pPlayer);
	}
	Answer(Lost ? 1 : 0);
}

static void Cmd_Craft()
{
	if (CMD_ARGC() < 2)
	{
		SERVER_PRINT("usage: msscript_craft <player index> <experience>\n");
		return;
	}
	int idx = atoi(CMD_ARGV(1)), Exp = CMD_ARGC() > 2 ? atoi(CMD_ARGV(2)) : 0;
	if (!MSHost_Adventure())
	{
		Answer(-2);
		return;
	}
	CBasePlayer *pPlayer = InPlay(idx);
	CStat *pStat = pPlayer ? pPlayer->FindStat(SKILL_CRAFTING) : NULL;
	if (!pStat || !pStat->m_SubStats.size())
	{
		Answer(-1);
		return;
	}
	// the save that keeps it is the character's own: ARP_Inventory writes him after each thing made
	// LearnSkill goes up one level at a time and what is over is lost: it is given what each level takes
	for (int Left = min(Exp, 100000), Turns = 0; Left > 0 && Turns < 200; Turns++)
	{
		double Over = (double)GetExpNeeded(pStat->m_SubStats[0].Value) - pStat->m_SubStats[0].Exp;
		int Part = Over < 1 ? 1 : Over >= Left ? Left : (int)ceil(Over);
		Left -= Part;
		pPlayer->LearnSkill(SKILL_CRAFTING, STATPROP_SKILL, Part);
	}
	int Level = pStat->m_SubStats[0].Value;
	double Needed = (double)GetExpNeeded(Level);
	int Percent = Needed > 0 ? (int)(pStat->m_SubStats[0].Exp * 100.0 / Needed) : 0;
	Answer(Level * 1000 + max(0, min(Percent, 99)));
}

static void Cmd_KillXP()
{
	if (CMD_ARGC() < 5)
	{
		SERVER_PRINT("usage: msscript_kill_xp <killer index> <victim index> <base> <per level> [weapon]\n");
		return;
	}
	int By = atoi(CMD_ARGV(1)), Victim = atoi(CMD_ARGV(2)), Base = atoi(CMD_ARGV(3)), PerLevel = atoi(CMD_ARGV(4));
	msstring Weapon = CMD_ARGC() > 5 ? CMD_ARGV(5) : "";
	if (!MSHost_Adventure())
	{
		Answer(-2);
		return;
	}
	CBasePlayer *pPlayer = InPlay(By), *pVictim = InPlay(Victim);
	if (!pPlayer || pPlayer == pVictim)
	{
		Answer(-1);
		return;
	}
	int Exp = max(0, min(Base, 100000)) + max(0, min(PerLevel, 10000)) * (pVictim ? max(0, pVictim->SkillAvg()) : 0);
	// "Kung Fu" and a gun's "... Stock" are blows of the body, "Throwing ..." a blade that flew; else what is in his hands
	int Skill = -1;
	if (Weapon.contains("Kung Fu") || Weapon.contains(" Stock"))
		Skill = SKILL_MARTIALARTS;
	else if (Weapon.contains("Throwing"))
		Skill = SKILL_SMALLARMS;
	else if ((Skill = MSEquip_HitSkill(pPlayer, DMG_BULLET)) < 0 && (Skill = MSEquip_HitSkill(pPlayer, DMG_SLASH)) < 0)
		Skill = SKILL_MARTIALARTS;
	CStat *pStat = pPlayer->FindStat(Skill);
	int Parts = pStat ? (int)pStat->m_SubStats.size() : 0;
	if (Parts < 1 || Exp < 1)
	{
		Answer(0);
		return;
	}
	for (int r = 0; r < Parts; r++)
		pPlayer->LearnSkill(Skill, r, Exp / Parts + (r < Exp % Parts ? 1 : 0));
	MSEventLog_Notice(pPlayer->edict(), MSLOG_GOOD, UTIL_VarArgs("Player killed: %d experience, %s", Exp, GetSkillName(Skill)));
	ALERT(at_console, "msscript: %s killed a player: %d experience in %s\n", pPlayer->m_DisplayName.c_str(), Exp, GetSkillName(Skill));
	Answer(Exp);
}

// msscript_stat <player index> <stat>: what a natural stat of his character is now (MSMonsterShared.cpp works it out of his skills)
static void Cmd_Stat()
{
	if (CMD_ARGC() < 3)
	{
		SERVER_PRINT("usage: msscript_stat <player index> <Strength|Agility|Concentration|Awareness|Fitness|Wisdom>\n");
		return;
	}
	if (!MSHost_Adventure())
	{
		Answer(-2);
		return;
	}
	CBasePlayer *pPlayer = InPlay(atoi(CMD_ARGV(1)));
	if (!pPlayer)
	{
		Answer(-1);
		return;
	}
	int Stat = GetNatStatByName(CMD_ARGV(2));
	if (Stat < 0)
	{
		SERVER_PRINT("msscript_stat: no such stat\n");
		Answer(-4);
		return;
	}
	int Value = pPlayer->GetNatStat(Stat);
	Answer(Value < 0 ? 0 : Value);
}

static void Cmd_Skill()
{
	char szSkill[32], szLevel[16]; // the arguments do not outlive another command
	_snprintf(szSkill, sizeof(szSkill) - 1, "%s", CMD_ARGC() > 2 ? CMD_ARGV(2) : "");
	_snprintf(szLevel, sizeof(szLevel) - 1, "%s", CMD_ARGC() > 3 ? CMD_ARGV(3) : "");
	szSkill[sizeof(szSkill) - 1] = szLevel[sizeof(szLevel) - 1] = 0;
	if (CMD_ARGC() < 2)
	{
		SERVER_PRINT("usage: msscript_skill <player index> <skill|all> <0-100>   (without a level: shows the skills)\n");
		return;
	}
	if (!MSHost_Adventure())
	{
		SERVER_PRINT("msscript_skill: only on an adventure map\n");
		Answer(-2);
		return;
	}
	CBasePlayer *pPlayer = InPlay(atoi(CMD_ARGV(1)));
	if (!pPlayer)
	{
		SERVER_PRINT("msscript_skill: that player has no character in play\n");
		Answer(-1);
		return;
	}
	bool Set = szLevel[0] != 0, All = !szSkill[0] || !stricmp(szSkill, "all");
	int Level = atoi(szLevel), Found = 0;
	for (const char *p = szLevel; *p; p++)
		if (*p < '0' || *p > '9')
			Level = -1;
	if (Set && (Level < 0 || Level > (int)STATPROP_MAX_VALUE))
	{
		SERVER_PRINT("msscript_skill: the level is a whole number from 0 to 100\n");
		Answer(-3);
		return;
	}
	for (int i = SKILL_FIRSTSKILL; i < SKILL_FIRSTSKILL + SKILL_MAX_STATS; i++)
	{
		CStat *pStat = SkillIsListed(i) && (All || Starts(GetSkillName(i), szSkill)) ? pPlayer->FindStat(i) : NULL;
		if (!pStat)
			continue;
		Found++;
		int Was = pPlayer->GetSkillStat(i);
		for (int r = 0; Set && r < (signed)pStat->m_SubStats.size(); r++)
		{
			pStat->m_SubStats[r].Value = Level;
			pStat->m_SubStats[r].Exp = 0;
		}
		if (Set)
			SERVER_PRINT(UTIL_VarArgs("msscript_skill: %s: %s %d, was %d\n", pPlayer->m_DisplayName.c_str(), GetSkillName(i), pPlayer->GetSkillStat(i), Was));
		else
			SERVER_PRINT(UTIL_VarArgs("msscript_skill: %s: %s %d\n", pPlayer->m_DisplayName.c_str(), GetSkillName(i), Was));
	}
	if (!Found)
	{
		SERVER_PRINT("msscript_skill: no such skill. They are:");
		for (int i = SKILL_FIRSTSKILL; i < SKILL_FIRSTSKILL + SKILL_MAX_STATS; i++)
			if (SkillIsListed(i))
				SERVER_PRINT(UTIL_VarArgs(" \"%s\"", GetSkillName(i)));
		SERVER_PRINT("\n");
	}
	else if (Set)
		MSHost_CharacterSave(pPlayer);
	Answer(Found ? 1 : 0);
}

void MSSkillSet_Register()
{
	CVAR_REGISTER(&s_Got);
	REG_SVR_COMMAND("msscript_skill", Cmd_Skill);
	REG_SVR_COMMAND("msscript_skill_lose", Cmd_SkillLose);
	REG_SVR_COMMAND("msscript_craft", Cmd_Craft);
	REG_SVR_COMMAND("msscript_kill_xp", Cmd_KillXP);
	REG_SVR_COMMAND("msscript_stat", Cmd_Stat);
}
