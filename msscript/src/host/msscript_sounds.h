// msscript: what kind of sound a script plays on a monster, from the script's event and the file's name (sounds.cpp).
// No engine in here: the harness tests it (test/sounds.mjs).
#pragma once
#include <ctype.h>
#include <string.h>

enum soundkind_t
{
	SOUNDKIND_IDLE, // the voices, the weakest first
	SOUNDKIND_PAIN,
	SOUNDKIND_CRY, // a war cry, an attack, a word
	SOUNDKIND_DEATH,
	SOUNDKIND_STEP,
	SOUNDKIND_HIT,	 // claws, and blows on its body
	SOUNDKIND_EFFECT // no sound of a throat: a spell, steam, an explosion
};

inline bool SoundHas(const char *pszText, const char *pszPart)
{
	for (size_t n = strlen(pszPart); *pszText; pszText++)
	{
		size_t i = 0;
		while (i < n && tolower((unsigned char)pszText[i]) == pszPart[i])
			i++;
		if (i == n)
			return true;
	}
	return false;
}

inline bool SoundStarts(const char *pszText, const char *pszPart)
{
	for (; *pszPart; pszText++, pszPart++)
		if (tolower((unsigned char)*pszText) != *pszPart)
			return false;
	return true;
}

// pszEvent: the script event that plays it, empty for one that repeats by itself (repeatdelay)
inline soundkind_t SoundKind(const char *pszEvent, const char *pszSample)
{
	if (SoundHas(pszSample, "step"))
		return SOUNDKIND_STEP;
	// a step whose file is not named so (the Great Shambler's debris/flesh, the boss mech's joints): its event is, as its walk calls it
	if (SoundHas(pszEvent, "step") && !SoundHas(pszSample, "struck"))
		return SOUNDKIND_STEP;
	if (SoundStarts(pszSample, "zombie/claw") || SoundStarts(pszSample, "weapons/cbar") || SoundStarts(pszSample, "debris/") || SoundHas(pszSample, "/struck"))
		return SOUNDKIND_HIT;
	static const char *const EFFECTS[] = {"weapons/", "ambience/", "magic/", "h9/", "items/", "buttons/", "common/", "doors/", "plats/"};
	for (size_t i = 0; i < sizeof(EFFECTS) / sizeof(EFFECTS[0]); i++)
		if (SoundStarts(pszSample, EFFECTS[i]))
			return SOUNDKIND_EFFECT;
	if (!strcmp(pszEvent, "game_death") || !strcmp(pszEvent, "npc_death"))
		return SOUNDKIND_DEATH;
	if (SoundHas(pszEvent, "struck") || SoundHas(pszEvent, "flinch") || SoundHas(pszEvent, "pain") || !strcmp(pszEvent, "game_damaged"))
		return SOUNDKIND_PAIN;
	// npcatk_hunt and npcatk_lost_sight run again and again while a monster looks for somebody
	if (!*pszEvent || SoundHas(pszSample, "idle") || SoundHas(pszEvent, "idle") || !strcmp(pszEvent, "npcatk_hunt") || !strcmp(pszEvent, "npcatk_lost_sight"))
		return SOUNDKIND_IDLE;
	return SOUNDKIND_CRY;
}

// Whether a step's file is the footfall itself, so that the next one takes its place
inline bool StepFile(const char *pszSample) { return SoundHas(pszSample, "step") || SoundStarts(pszSample, "debris/"); }

// A script's fourth word after playsound: an attenuation, or (Classic's stealth mutant) one more file, meant for playrandomsound
inline bool SoundNumber(const char *pszText)
{
	if (*pszText == '-')
		pszText++;
	if (*pszText == '.')
		pszText++;
	return *pszText >= '0' && *pszText <= '9' && !SoundHas(pszText, ".wav") && !strchr(pszText, '/');
}

// Whether a voice may begin: in silence any, over another one a stronger one, and a cry over a cry (a speaker's next words)
inline bool VoiceMayStart(soundkind_t Kind, int Playing, bool IsPlaying)
{
	return !IsPlaying || Kind > Playing || (Kind == SOUNDKIND_CRY && Playing == SOUNDKIND_CRY);
}
