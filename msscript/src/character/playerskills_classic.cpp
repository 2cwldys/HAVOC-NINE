// msscript: a TS player learning Classic skills from the monsters it fights, copied whole by tools/extract.mjs.
#include "inc_weapondefs.h"
#include "Stats/Stats.h"
#include "Stats/statdefs.h"
#include "Global.h"
#include "logfile.h"
bool MSNote_Banner(edict_t *pEdict, const char *pszSlot, const char *pszText, int Colour, float Hold, int y); // statsheet.cpp
bool MSNote_Quiet(edict_t *pEdict); // statsheet.cpp
// A character gained a level by play: h9_compete tells havoc9.org, which gives the player's account career experience. The
// name goes through the server's console, so only plain characters of it do
static void MSCareer_Level(CBasePlayer *pPlayer, int Level)
{
	if (pPlayer->m_CharacterState != CHARSTATE_LOADED || (MSHost_Mode() != MSMODE_ADVENTURE && MSHost_Mode() != MSMODE_RP))
		return;
	if (FBitSet(pPlayer->pev->flags, FL_FAKECLIENT) || CVAR_GET_FLOAT("h9_compete") <= 0)
		return;
	char Name[40];
	int n = 0;
	for (const char *p = pPlayer->m_DisplayName.c_str(); *p && n < (int)sizeof(Name) - 1; p++)
		if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == ' ' || *p == '-' || *p == '_' || *p == '.')
			Name[n++] = *p;
	Name[n] = 0;
	if (n)
		SERVER_COMMAND(UTIL_VarArgs("h9_career_level %d %d \"%s\"\n", pPlayer->entindex(), Level, Name));
}

// From Classic's server/Player/playerstats.cpp:74
bool CBasePlayer::LearnSkill(int iStat, int iStatType, int EnemySkillLevel)
{
	if (!MSHost_Adventure()) // a match with mutants in it: nobody has a character there
		return false;
	//A calling's passive (the Commoner's): so many hundredths more of all that is learnt. A part of a point is the
	//chance of a whole one, as giveexp counts it: most of what is paid is a few points at a time
	float Learn = CallingPassive("learn", iStat);
	if (Learn > 0 && EnemySkillLevel > 0)
	{
		float flMore = EnemySkillLevel * (1.0f + Learn / 100.0f);
		EnemySkillLevel = (int)flMore;
		if (RANDOM_FLOAT(0, 1) < flMore - EnemySkillLevel)
			EnemySkillLevel++;
	}
	int Level = SkillAvg();
	bool fSuccess = CMSMonster::LearnSkill(iStat, iStatType, EnemySkillLevel);
	if (fSuccess && SkillAvg() > Level)
		MSCareer_Level(this, SkillAvg());
	int iStatIdx = iStat - SKILL_FIRSTSKILL;

	//Thoth DEC2008a level cap
	if (GetSkillStat(iStat, iStatType) >= CHAR_LEVEL_CAP) //the whole stat number: the list index read another skill
		return false;

	msstring stat_name = SkillStatList[iStatIdx].Name;
	bool is_spell_stat = stat_name.contains("Spell");
	if (is_spell_stat)
		ALERT(at_console, "Gained XP: %i in skill %s %s \n", EnemySkillLevel, SkillStatList[iStatIdx].Name, GetSubSkillName(iStat, iStatType)); //Thothie returns XP gained by monsters
	else
		ALERT(at_console, "Gained XP: %i in skill %s %s \n", EnemySkillLevel, SkillStatList[iStatIdx].Name, GetSubSkillName(iStat, iStatType)); //Thothie returns XP gained by monsters
	if (fSuccess)
	{
		startdbg;
		hudtextparms_t htp;
		memset(&htp, 0, sizeof(hudtextparms_t));
		htp.x = 0.02;
		htp.y = 0.6;
		htp.effect = 2;
		htp.r1 = 0;
		htp.g1 = 128;
		htp.b1 = 0;
		htp.r2 = 178;
		htp.g2 = 119;
		htp.b2 = 0;
		htp.fadeinTime = 0.02;
		htp.fadeoutTime = 3.0;
		htp.holdTime = 2.0;
		htp.fxTime = 0.6;
		dbg("HudMessage");

		if (!is_spell_stat)
		{
			if (MSNote_Quiet(edict()))
				CLIENT_PRINTF(edict(), print_console, UTIL_VarArgs("You become more adept at %s.\n", SkillStatList[iStatIdx].Name)); // H9: the banner says it
			else
				SendInfoMsg("You become more adept at %s.\n", SkillStatList[iStatIdx].Name);
			if (!MSNote_Banner(edict(), "ms.skill", UTIL_VarArgs("%s %s +1\n", SkillStatList[iStatIdx].Name, GetSubSkillName(iStat, iStatType)), 0x78DC78, 3.0f, 600))
				UTIL_HudMessage(this, htp, UTIL_VarArgs("%s %s +1\n", SkillStatList[iStatIdx].Name, GetSubSkillName(iStat, iStatType)));
		}
		else
		{
			if (MSNote_Quiet(edict()))
				CLIENT_PRINTF(edict(), print_console, UTIL_VarArgs("You become more adept at %s.\n", SkillStatList[iStatIdx].Name)); // H9: the banner says it
			else
				SendInfoMsg("You become more adept at %s.\n", SkillStatList[iStatIdx].Name);
			if (!MSNote_Banner(edict(), "ms.skill", UTIL_VarArgs("%s %s +1\n", SkillStatList[iStatIdx].Name, GetSubSkillName(iStat, iStatType)), 0x78DC78, 3.0f, 600))
				UTIL_HudMessage(this, htp, UTIL_VarArgs("%s %s +1\n", SkillStatList[iStatIdx].Name, GetSubSkillName(iStat, iStatType)));
		}

		dbg("game_learnskill");
		msstringlist Params;
		Params.add(SkillStatList[iStatIdx].Name);
		if (!is_spell_stat)
			Params.add(GetSubSkillName(iStat, iStatType));
		else
			Params.add(GetSubSkillName(iStat, iStatType));
		Params.add(UTIL_VarArgs("%i", GetSkillStat(iStat, iStatType))); //the whole stat number: the list index read a natural stat
		Params.add(""); //the script prints a fourth word, and printed its name when there was none
		CallScriptEvent("game_learnskill", &Params);
		enddbg;
	}
	return fSuccess;
}

// From Classic's server/Player/playerstats.cpp:144
bool CBasePlayer::LearnSkill(int iStat, int EnemySkillLevel)
{
	//Exp is added to a random property of the skill
	CStat *pStat = FindStat(iStat);
	if (!pStat)
		return false;

	int iSubStat = RANDOM_LONG(0, (pStat->m_SubStats.size() - 1));
	//SendInfoMsg( "You gain %d XP", EnemySkillLevel ); //thothie - XP report - no workie

	return LearnSkill(iStat, iSubStat, EnemySkillLevel);
}

// From Classic's server/Player/playershared.cpp:991
void CBasePlayer::SetNewCharSkills(calling_t *pCalling)
{
	for (int i = 0; i < m_Stats.size(); i++)
		for (int r = 0; r < m_Stats[i].m_SubStats.size(); r++)
		{
			m_Stats[i].m_SubStats[r].Value = 0;
			m_Stats[i].m_SubStats[r].Exp = 0;
		}

	//Give 1 skill to each stat
	for (int i = 0; i < m_Stats.size(); i++)
	{
		CStat &Stat = m_Stats[i];
		if (!SkillIsClassic(i))
			continue; //the newer skills begin at nothing
		if (Stat.m_SubStats.size() == 1) //Parry - Only give 1 to proficiency
			Stat.m_SubStats[0].Value = 1;
		else if (Stat.m_SubStats.size() <= STATPROP_TOTAL) //Weapon Skills - Give 1 to power
			Stat.m_SubStats[STATPROP_POWER].Value = 1;
		else if (Stat.m_SubStats.size() > STATPROP_TOTAL) //Spellcasting - Give 1 to each spell category
			for (int r = 0; r < Stat.m_SubStats.size(); r++)
				Stat.m_SubStats[r].Value = 1;
	}

	if (!pCalling)
		return;
	calling_t &Calling = *pCalling;
	//"skill:level" sets every part of the skill, "skill.part:level" one part; the rest stay as a new character's
	for (int i = 0; i < Calling.Skills.size(); i++)
	{
		msstringlist Parts;
		TokenizeString(Calling.Skills[i], Parts, ":");
		if (Parts.size() < 2)
			continue;
		int Level = max(0, min(atoi(Parts[1]), (int)STATPROP_MAX_VALUE)), Skill = -1, Prop = -1;
		msstring SkillName = Parts[0].thru_char(".");
		Skill = GetSkillStatByName(SkillName);
		CStat *pStat = (Skill > -1) ? FindStat(Skill) : NULL;
		if (!pStat)
			continue;
		if (SkillName.len() < Parts[0].len()) //one part
		{
			Prop = GetSubSkillByName(Parts[0].substr(SkillName.len() + 1));
			if (Prop > -1 && Prop < (signed)pStat->m_SubStats.size())
				pStat->m_SubStats[Prop].Value = Level;
		}
		else
			for (int r = 0; r < pStat->m_SubStats.size(); r++)
				pStat->m_SubStats[r].Value = Level;
	}
}

// From Classic's server/Half-life/util.cpp:1012
static unsigned short FixedUnsigned16(float value, float scale)
{
	int output;

	output = value * scale;
	if (output < 0)
		output = 0;
	if (output > 0xFFFF)
		output = 0xFFFF;

	return (unsigned short)output;
}

// From Classic's server/Half-life/util.cpp:1025
static short FixedSigned16(float value, float scale)
{
	int output;

	output = value * scale;

	if (output > 32767)
		output = 32767;

	if (output < -32768)
		output = -32768;

	return (short)output;
}

// From Classic's server/Half-life/util.cpp:1146
void UTIL_HudMessage(CBaseEntity *pEntity, const hudtextparms_t &textparms, const char *pMessage)
{
	if (!pEntity || !pEntity->IsNetClient())
		return;

	MESSAGE_BEGIN(MSG_ONE, SVC_TEMPENTITY, NULL, pEntity->edict());
	WRITE_BYTE(TE_TEXTMESSAGE);
	WRITE_BYTE(textparms.channel & 0xFF);

	WRITE_SHORT(FixedSigned16(textparms.x, 1 << 13));
	WRITE_SHORT(FixedSigned16(textparms.y, 1 << 13));
	WRITE_BYTE(textparms.effect);

	WRITE_BYTE(textparms.r1);
	WRITE_BYTE(textparms.g1);
	WRITE_BYTE(textparms.b1);
	WRITE_BYTE(textparms.a1);

	WRITE_BYTE(textparms.r2);
	WRITE_BYTE(textparms.g2);
	WRITE_BYTE(textparms.b2);
	WRITE_BYTE(textparms.a2);

	WRITE_SHORT(FixedUnsigned16(textparms.fadeinTime, 1 << 8));
	WRITE_SHORT(FixedUnsigned16(textparms.fadeoutTime, 1 << 8));
	WRITE_SHORT(FixedUnsigned16(textparms.holdTime, 1 << 8));

	if (textparms.effect == 2)
		WRITE_SHORT(FixedUnsigned16(textparms.fxTime, 1 << 8));

	if (strlen(pMessage) < 512)
	{
		WRITE_STRING(pMessage);
	}
	else
	{
		char tmp[512];
		strncpy(tmp, pMessage, 511);
		tmp[511] = 0;
		WRITE_STRING(tmp);
	}
	MESSAGE_END();
}

#ifdef MSSCRIPT
// msscript: before the gun skills, a gun's bullets trained Archery; a character from then keeps that training as
// Primaries (each part, Proficiency, Balance and Power, where Archery's is the higher), and Archery is as a new
// character's again (Power 1). Archery is hidden and nothing trains it now, so the move is made once
void MSSkills_Migrate(CBasePlayer *pPlayer)
{
	CStat *pArchery = pPlayer ? pPlayer->FindStat(SKILL_ARCHERY) : NULL;
	CStat *pGuns = pPlayer ? pPlayer->FindStat(SKILL_PRIMARIES) : NULL;
	if (!pArchery || !pGuns)
		return;
	bool Trained = false;
	for (int r = 0; r < pArchery->m_SubStats.size(); r++)
		Trained = Trained || (ulong)pArchery->m_SubStats[r].Exp > 0 || (int)pArchery->m_SubStats[r].Value > (r == STATPROP_POWER ? 1 : 0);
	if (!Trained)
		return;
	for (int r = 0; r < pArchery->m_SubStats.size() && r < pGuns->m_SubStats.size(); r++)
	{
		CSubStat &From = pArchery->m_SubStats[r], &To = pGuns->m_SubStats[r];
		if ((int)From.Value > (int)To.Value || ((int)From.Value == (int)To.Value && (ulong)From.Exp > (ulong)To.Exp))
		{
			To.Value = (int)From.Value;
			To.Exp = (ulong)From.Exp;
		}
		From.Value = r == STATPROP_POWER ? 1 : 0;
		From.Exp = 0;
	}
	ALERT(at_console, "msscript: %s's Archery moved into Primaries\n", STRING(pPlayer->pev->netname));
}
#endif
