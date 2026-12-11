// msscript: the look of a character on the character screen (charwindow.cpp), the rules that need no engine: when the player model a
// player wears in the world is kept as his character's look (MSChar_SetLook, saved with the character and, for a central one, in its
// summary on havoc9.org), and which model a slot's figure wears. Checked by selftest.h (msharness --selftest, msscript_crit test).
//
// The model he wears is what Apollo RP and msscript have dressed him in: his faction's forced model (ARP_ForceModel), a uniform or custom
// clothing (ARP_Uniforms), the model his player-made faction's leader chose (ARP_H9Factions), a central admin's, or the adventure's own
// look (classplay.cpp). It is taken once a second, only once he has been in the world with his character, alive, for MSLOOK_SETTLE
// seconds (a map change or a join gives him his game's own model until Apollo RP has dressed him again), never while he pilots a mech
// (ARP_H9Mech: the mech is not his clothes), and never while Apollo RP keeps a uniform for him that is not on him yet. So what is kept as
// he leaves is the model he wore in the world, whatever is done to his model as he goes.
#pragma once

#include <string.h>
#include <ctype.h>
#include <stdio.h>

#define MSLOOK_SETTLE 10.0f

// A player model's name, as models/player/<name>/<name>.mdl takes it: 1 to 31 letters, digits, - and _
static inline bool MSLook_Name(const char *psz)
{
	if (!psz || !psz[0] || strlen(psz) > 31)
		return false;
	for (; *psz; psz++)
		if (!isalnum((unsigned char)*psz) && *psz != '-' && *psz != '_')
			return false;
	return true;
}

// A mech's pilot: while he pilots ARP_H9Mech sets his pev->model to models/player/mech_msr_bot/mech_msr_bot.mdl or mech_ins_bot, and his
// model key to the mech's (arp_h9_mech_model_msr, _ins, _free: mech_msr_bot, mech_ins_bot, mech_bm_bot)
static inline bool MSLook_Vehicle(const char *pszPevModel, const char *pszLive)
{
	if (pszLive && !strnicmp(pszLive, "mech_", 5))
		return true;
	if (!pszPevModel)
		return false;
	for (const char *p = pszPevModel; *p; p++)
		if (*p == '/' && !strnicmp(p + 1, "mech_", 5))
			return true;
	return false;
}

// How long a player has been in the world with his character: Since is when it began, -1 while he is not
struct mslook_t
{
	float Since;
};
static inline void MSLook_Reset(mslook_t &L) { L.Since = -1; }

// Called once a second; true once it has held MSLOOK_SETTLE seconds. A clock behind Since is an earlier map's: it begins again
static inline bool MSLook_Settled(mslook_t &L, bool InWorld, float Now)
{
	if (!InWorld)
	{
		L.Since = -1;
		return false;
	}
	if (L.Since < 0 || L.Since > Now)
		L.Since = Now;
	return Now - L.Since >= MSLOOK_SETTLE;
}
// The same, read without a change
static inline bool MSLook_Held(const mslook_t &L, float Now) { return L.Since >= 0 && L.Since <= Now && Now - L.Since >= MSLOOK_SETTLE; }

// The model he wears now may be kept: a model's name, and no uniform of Apollo RP (ARP_Uniforms: worn, or kept to put on again; "" for
// none) other than it: one kept that is not on him yet is waited for
static inline bool MSLook_Take(const char *pszLive, const char *pszUniform)
{
	if (!MSLook_Name(pszLive))
		return false;
	return !pszUniform || !pszUniform[0] || !stricmp(pszLive, pszUniform);
}

// Once a second for a player whose character is loaded: true when the model he wears now (pszLive) is to be kept as its look in place
// of pszKept. InWorld: alive, drawn, not watching, and Apollo RP has his character's record. Uniform asks Apollo RP for the uniform he
// wears or keeps (a server command): only when the model differs from the one kept
typedef const char *(*mslookuniform_t)(void *pCtx);
static inline bool MSLook_Step(mslook_t &L, bool InWorld, bool Vehicle, float Now, const char *pszLive, const char *pszKept, mslookuniform_t Uniform, void *pCtx)
{
	if (!MSLook_Settled(L, InWorld && !Vehicle, Now) || !MSLook_Name(pszLive) || (pszKept && !strcmp(pszLive, pszKept)))
		return false;
	return MSLook_Take(pszLive, Uniform ? Uniform(pCtx) : "");
}

// The model a slot's figure wears. The character being played: the uniform Apollo RP has him wear or keep, then the model he wears
// once settled (not a mech's), then his kept look, then the model he wears now (not a mech's). Any other character: its kept look.
// pszPlain, the class's or the gender's look, when none of these names a model
static inline const char *MSLook_Shown(bool Playing, const char *pszUniform, const char *pszLive, bool Vehicle, bool Settled, const char *pszKept, const char *pszPlain)
{
	if (Playing && MSLook_Name(pszUniform))
		return pszUniform;
	if (Playing && Settled && !Vehicle && MSLook_Name(pszLive))
		return pszLive;
	if (MSLook_Name(pszKept))
		return pszKept;
	if (Playing && !Vehicle && MSLook_Name(pszLive))
		return pszLive;
	return pszPlain;
}

// The self-test: a session played second by second
struct mslooktest_t
{
	const char *Uniform; // what Apollo RP answers
	int Asked;
};
static const char *MSLook_TestUniform(void *pCtx)
{
	mslooktest_t *T = (mslooktest_t *)pCtx;
	T->Asked++;
	return T->Uniform;
}

static inline void MSLook_SelfTest(void (*Check)(bool Ok, const char *pszWhat))
{
	Check(MSLook_Name("RepuHeavyW") && MSLook_Name("XCCPSoldier-wartorn") && MSLook_Name("prole_fem"), "looks: a player model's name is taken");
	Check(!MSLook_Name("") && !MSLook_Name(NULL) && !MSLook_Name("../x") && !MSLook_Name("a b") && !MSLook_Name("a/b") && !MSLook_Name("x;quit"),
		  "looks: an empty name, a path or a command is not a model");
	Check(MSLook_Name("abcdefghijklmnopqrstuvwxyz01234") && !MSLook_Name("abcdefghijklmnopqrstuvwxyz012345"), "looks: 31 characters at most");
	Check(MSLook_Vehicle("models/player/mech_msr_bot/mech_msr_bot.mdl", "RepuTenguW") && MSLook_Vehicle("models/player/MECH_ins_bot/mech_ins_bot.mdl", ""),
		  "looks: a mech's pilot is told by pev model");
	Check(MSLook_Vehicle("models/player.mdl", "mech_bm_bot") && MSLook_Vehicle(NULL, "Mech_msr_bot"), "looks: and by the mech's model he wears");
	Check(!MSLook_Vehicle("models/player.mdl", "RepuTengu") && !MSLook_Vehicle("models/player/RepuTengu/RepuTengu.mdl", "mechanic") && !MSLook_Vehicle(NULL, NULL),
		  "looks: a player's own models are no mech");
	Check(MSLook_Take("proletarian", "") && MSLook_Take("proletarian", NULL), "looks: without a uniform the model worn is kept");
	Check(MSLook_Take("RepuTenguW", "reputenguw"), "looks: the uniform he wears is kept");
	Check(!MSLook_Take("proletarian", "RepuTenguW"), "looks: a uniform kept and not yet on him is waited for");
	Check(!MSLook_Take("", "") && !MSLook_Take("a b", ""), "looks: no model's name, nothing kept");

	mslook_t L;
	MSLook_Reset(L);
	Check(!MSLook_Settled(L, true, 100) && !MSLook_Settled(L, true, 109.5f) && !MSLook_Held(L, 109.5f) && MSLook_Settled(L, true, 110) && MSLook_Held(L, 110),
		  "looks: settled after 10 s in the world");
	Check(!MSLook_Settled(L, false, 111) && !MSLook_Settled(L, true, 112) && MSLook_Settled(L, true, 122), "looks: out of the world (dead, watching, a mech), the wait begins again");
	L.Since = 500;
	Check(!MSLook_Settled(L, true, 3) && MSLook_Settled(L, true, 13), "looks: an earlier map's clock begins the wait again");

	// A session: he comes in wearing his game's own model; Apollo RP forces his faction's model at 2 s; his kept uniform goes on at 4 s; he
	// climbs into a mech at 30 s and out at 40 s; he leaves at 45 s, his model put back to his game's own as he goes
	mslooktest_t T = {"", 0};
	MSLook_Reset(L);
	char Kept[32] = "";
	const char *Live = "gordon";
	bool Vehicle = false;
	for (int t = 0; t <= 45; t++)
	{
		if (t == 1)
			T.Uniform = "RepuTenguW"; // the kept uniform, read from the table
		if (t == 2)
			Live = "RepuTengu";
		if (t == 4)
			Live = "RepuTenguW";
		if (t == 30)
		{
			Live = "mech_msr_bot";
			Vehicle = true;
		}
		if (t == 40)
		{
			Live = "RepuTenguW";
			Vehicle = false;
		}
		if (t == 45)
			Live = "gordon";
		bool InWorld = t < 45; // leaving: out of the world
		if (MSLook_Step(L, InWorld, Vehicle, (float)t, Live, Kept, MSLook_TestUniform, &T))
			snprintf(Kept, sizeof(Kept), "%s", Live);
		if (t == 9)
			Check(!Kept[0], "looks: nothing is kept in the first 10 s");
		if (t == 10)
			Check(!strcmp(Kept, "RepuTenguW") && T.Asked == 1, "looks: the uniform worn is kept, Apollo RP asked once");
		if (t == 35)
			Check(!strcmp(Kept, "RepuTenguW"), "looks: a mech's pilot keeps the look he had");
	}
	Check(!strcmp(Kept, "RepuTenguW") && T.Asked == 1, "looks: he leaves in the uniform he wore, and Apollo RP was asked only when the model changed");

	// Disguised in a uniform kept and not yet on him: the faction's model he wears meanwhile is not kept
	mslooktest_t P = {"XCCPsgts", 0};
	MSLook_Reset(L);
	char Was[32] = "ins_medic";
	for (int t = 0; t <= 20; t++)
		if (MSLook_Step(L, true, false, (float)t, "proletarian", Was, MSLook_TestUniform, &P))
			snprintf(Was, sizeof(Was), "%s", "proletarian");
	Check(!strcmp(Was, "ins_medic"), "looks: while a uniform waits to go on, the look kept stays");

	// The screen
	Check(!strcmp(MSLook_Shown(false, "", "", false, false, "RepuHeavyW", "proletarian_healthy"), "RepuHeavyW"), "looks: a character not in play wears its kept look");
	Check(!strcmp(MSLook_Shown(false, "", "", false, false, "", "prole_fem"), "prole_fem"), "looks: a character with no kept look wears the plain one");
	Check(!strcmp(MSLook_Shown(false, "", "", false, false, "../evil", "prole_fem"), "prole_fem"), "looks: a kept look that is no model's name is not sent");
	Check(!strcmp(MSLook_Shown(true, "RepuTenguW", "proletarian", false, true, "", "x"), "RepuTenguW"), "looks: the character in play wears the uniform he keeps");
	Check(!strcmp(MSLook_Shown(true, "", "custom_suit", false, true, "old", "x"), "custom_suit"), "looks: the character in play wears what he wears now");
	Check(!strcmp(MSLook_Shown(true, "", "mech_ins_bot", true, true, "ins_medic", "x"), "ins_medic"), "looks: a mech's pilot is shown in his kept look");
	Check(!strcmp(MSLook_Shown(true, "", "gordon", false, false, "XCCPsgts", "x"), "XCCPsgts"), "looks: just come in, the kept look before his game's own model");
	Check(!strcmp(MSLook_Shown(true, "", "gordon", false, false, "", "x"), "gordon"), "looks: just come in with no kept look, the model he wears");
}
