// msscript: Classic's titles (the name a character's skills earn it) and skill average, copied whole by tools/extract.mjs.
#include "inc_weapondefs.h"
#include "Stats/Stats.h"
#include "Stats/statdefs.h"
#include "Titles.h"

mslist<title_t> CTitleManager::Titles;
title_t CTitleManager::DefaultTitle;
// From Classic's server/Player/playershared.cpp:44
const char *GetPlayerTitle(int Title)
{
	return CTitleManager::Titles[Title].Name;
}

// From Classic's server/Player/playershared.cpp:48
int GetPlayerTitleIdx(const char *pszTitle)
{
	for (int i = 0; i < CTitleManager::Titles.size(); i++)
		if (FStrEq(CTitleManager::Titles[i].Name, pszTitle))
			return i;
	return 0;
}

// From Classic's server/Player/playershared.cpp:59
void CTitleManager::AddTitle(title_t &Title)
{
	if (!Title.SkillsReq.size()) //Setting the default title
		DefaultTitle = Title;
	else
		Titles.add(Title); //Setting a normal title
}

// From Classic's server/Player/playershared.cpp:66
void CTitleManager::DeleteAllTitles()
{
	Titles.clear();
}

// From Classic's server/Player/playershared.cpp:71
title_t *CTitleManager::GetPlayerTitle(CBasePlayer *pPlayer)
{
	//if( !pPlayer->m_SkillStats.size() ) return NULL;

	//Cache player skills, sorted by value
	skillcache_t SortedSkills[SKILL_MAX_STATS];
	skillcache_t Skills[SKILL_MAX_STATS];
	skillcache_t Temp;
	skillcache_t SwapTemp;

	for (int i = 0; i < SKILL_MAX_STATS; i++)
	{
		Temp.Skill = i;
		Temp.Value = SkillIsShown(SKILL_FIRSTSKILL + i) ? pPlayer->GetSkillStat(SKILL_FIRSTSKILL + i) : -1; //only what a TS player trains makes a title
		Skills[i] = Temp;

		for (int n = 0; n < i; n++)
		{
			if (Temp.Value > SortedSkills[n].Value)
			{
				SwapTemp = SortedSkills[n];
				SortedSkills[n] = Temp;
				Temp = SwapTemp;
			}
		}
		SortedSkills[i] = Temp;
	}

	/*#ifndef VALVE_DLL
	 for (int i = 0; i < SKILL_MAX_STATS; i++) 
		Print( "Skill %i, [%i]%s (%i)\n", i, SortedSkills[i].Skill, SkillStatList[SortedSkills[i].Skill].Name, GetSkillName( SKILL_FIRSTSKILL + SortedSkills[i].Skill ) );
#endif*/

	//Find a title
	title_t *pBestTitle = &DefaultTitle;

	for (int i = 0; i < Titles.size(); i++)
	{
		title_t &Title = Titles[i];
		bool SkillsAreValid = true;
		for (int s = 0; s < Title.SkillsReq.size(); s++)
		{
			int Skill = Title.SkillsReq[s] - SKILL_FIRSTSKILL;

			//Is this skill high enough to match this title?
			if (Skills[Skill].Value < Title.MinLevel)
			{
				SkillsAreValid = false;
				break;
			} //Skill not high enough

			/*#ifndef VALVE_DLL
		Print( "Title: %s Skill #%i, [%i]%s (%i/%i)\n", STRING(Title.Name), s, Title.SkillsReq[s], GetSkillName( SKILL_FIRSTSKILL + Skills[Skill].Skill ), Skills[Skill].Value, Title.MinLevel );
#endif*/

			//Is this skill the highest skill? (If x skills are required, then is it one of the top x skills?)
			bool IsHighestSkill = false;
			for (int h = 0; h < Title.SkillsReq.size(); h++)
				if (SortedSkills[h].Skill == Skill)
				{
					IsHighestSkill = true;
					break;
				}

			if (!IsHighestSkill)
			{
				SkillsAreValid = false;
				break;
			} //Wasn't a top skill
		}

		if (!SkillsAreValid)
			continue; //At lesat one skill required by this title wasn't a top skill

		//Is this the first valid title, or is this title better than the previous best title?
		if (!pBestTitle ||												 //First valid title
			(pBestTitle &&												 //Previous title exists
			 ((Title.SkillsReq.size() > pBestTitle->SkillsReq.size()) || //This title is better because it requires more skills
			  (Title.MinLevel > pBestTitle->MinLevel))					 //This title is better because it requires a higher level
			 ))
			pBestTitle = &Title;
	}

	return pBestTitle;
}

// From Classic's server/Player/playershared.cpp:157
const char *CBasePlayer::GetTitle()
{
	//Future way
	/*
	if( !CustomTitle.contains(" NONESET ") ) return CustomTitle; 
	else return "Trainee";
	*/

	//Old Way
	title_t *pTitle = CTitleManager::GetPlayerTitle(this);
	if (pTitle)
		return pTitle->Name;
	return "Unknown";
}

// From Classic's server/Player/playershared.cpp:1114
int CBasePlayer::SkillAvg()
{
	//Get the average of all skills
	//Only the skills a TS player trains (SkillIsShown): the hidden ones (Spell Casting, Archery, Parry...) would hold
	//the level down for ever, as nothing in TS raises them
	int iTemp = 0, iCounted = 0;
	for (int i = 0; i < SKILL_MAX_STATS; i++)
		if (SkillIsShown(SKILL_FIRSTSKILL + i))
		{
			iTemp += GetSkillStat(SKILL_FIRSTSKILL + i); //skills come after the natural stats
			iCounted++;
		}
	iTemp /= iCounted;

	iTemp = max(iTemp, 0);

	return iTemp;
}
