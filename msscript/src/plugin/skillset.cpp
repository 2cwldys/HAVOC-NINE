// msscript_skill <player index> <skill> <level>: sets a skill of a loaded character, for testing and for admins. Every part
// of the skill (Proficiency, Balance, Power) becomes <level>, 0 to 100, and the character is saved. No career XP comes of it.
// <skill>: a name as the skill sheet has it or its start, with or without the space ("martial", "Martial Arts", "martialarts"),
// or all. Without a level it only shows the character's skills. Adventure maps only: a character has its skills there.
//
// A server command: the console, rcon and the server's plugins give it, never a player. ARP_H9Central's arp_central_skill is
// the players' way, for central admins. The answer for a plugin is in msscript_skill_got: 1 done, 0 no such skill, -1 no
// character in play, -2 not an adventure map, -3 not a level.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "Stats/Stats.h"
#include "Stats/statdefs.h"
#include "../character/character.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>

CBaseEntity *MSHost_Entity(int idx);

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
	int idx = atoi(CMD_ARGV(1));
	CBaseEntity *pEnt = idx >= 1 && idx <= gpGlobals->maxClients ? MSHost_Entity(idx) : NULL;
	CBasePlayer *pPlayer = pEnt && pEnt->IsPlayer() ? (CBasePlayer *)pEnt : NULL;
	if (!pPlayer || pPlayer->m_CharacterState != CHARSTATE_LOADED)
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
		CStat *pStat = SkillIsShown(i) && (All || Starts(GetSkillName(i), szSkill)) ? pPlayer->FindStat(i) : NULL;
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
			if (SkillIsShown(i))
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
}
