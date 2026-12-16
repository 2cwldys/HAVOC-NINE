// msscript: what a strike's monster carries in its body (the key "carry" of info_ms_wave, info_ms_spawn, info_ms_monster and
// info_ms_boss) and what a strike chest gives each player besides its rolls (the key "items" of info_ms_strike_chest), strike.cpp.
// A list of items separated by commas or semicolons, each:
//     item [count | least-most] [chance%]          crystal_verdite 1-2 40%, spice 3-5, crystal_quartz
// item is an item script's name (items/<item>.script, with or without items/); the count is 1 and the chance 100% when not given.
// Host-free: the plugin and the harness's --selftest (selftest.h) share it.
#pragma once

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MSCARRY_MAX 6	   // entries in one list
#define MSCARRY_ITEM 48	   // an item's name
#define MSCARRY_MOST 99	   // the most of one entry

struct mscarry_t
{
	char Item[MSCARRY_ITEM];
	int Least, Most; // the count, Least to Most
	float Chance;	 // in 100
};

// The list in Text: how many entries it has (at most Max); a part with no item is left out
static inline int MSCarry_Parse(const char *pszText, mscarry_t *pOut, int Max)
{
	int n = 0;
	const char *p = pszText ? pszText : "";
	while (*p && n < Max)
	{
		char Part[128];
		int k = 0;
		while (*p && *p != ',' && *p != ';')
		{
			if (k < (int)sizeof(Part) - 1)
				Part[k++] = *p;
			p++;
		}
		Part[k] = 0;
		if (*p)
			p++;
		mscarry_t C;
		memset(&C, 0, sizeof(C));
		C.Least = C.Most = 1;
		C.Chance = 100;
		bool HaveItem = false;
		for (char *Tok = strtok(Part, " \t"); Tok; Tok = strtok(NULL, " \t"))
		{
			size_t Len = strlen(Tok);
			if (!HaveItem)
			{
				const char *pszName = !strncmp(Tok, "items/", 6) ? Tok + 6 : Tok;
				snprintf(C.Item, sizeof(C.Item), "%s", pszName);
				HaveItem = C.Item[0] != 0;
			}
			else if (Len && Tok[Len - 1] == '%')
				C.Chance = (float)atof(Tok);
			else if (isdigit((unsigned char)Tok[0]))
			{
				const char *pDash = strchr(Tok, '-');
				C.Least = atoi(Tok);
				C.Most = pDash ? atoi(pDash + 1) : C.Least;
			}
		}
		if (!HaveItem)
			continue;
		C.Least = C.Least < 0 ? 0 : (C.Least > MSCARRY_MOST ? MSCARRY_MOST : C.Least);
		C.Most = C.Most < C.Least ? C.Least : (C.Most > MSCARRY_MOST ? MSCARRY_MOST : C.Most);
		C.Chance = C.Chance < 0 ? 0 : (C.Chance > 100 ? 100 : C.Chance);
		pOut[n++] = C;
	}
	return n;
}

// How many of an entry come: Pick100 a roll from 0 to 100 against its chance, Pick01 one from 0 to 1 for the count
static inline int MSCarry_Count(const mscarry_t &C, float Pick100, float Pick01)
{
	if (Pick100 >= C.Chance)
		return 0;
	int Span = C.Most - C.Least + 1, Add = (int)(Pick01 * Span);
	return C.Least + (Add >= Span ? Span - 1 : (Add < 0 ? 0 : Add));
}

// The checks (selftest.h runs them): Check(verdict, what was checked)
static void MSCarry_SelfTest(void (*Check)(bool Ok, const char *pszWhat))
{
	mscarry_t L[MSCARRY_MAX];
	int n = MSCarry_Parse("crystal_verdite 1-2 40%, items/spice 3-5; crystal_quartz", L, MSCARRY_MAX);
	Check(n == 3, "carry: three entries, by commas and semicolons");
	Check(n == 3 && !strcmp(L[0].Item, "crystal_verdite") && L[0].Least == 1 && L[0].Most == 2 && L[0].Chance == 40, "carry: item, range and chance");
	Check(n == 3 && !strcmp(L[1].Item, "spice") && L[1].Least == 3 && L[1].Most == 5 && L[1].Chance == 100, "carry: items/ is left off, no chance is 100%");
	Check(n == 3 && L[2].Least == 1 && L[2].Most == 1 && L[2].Chance == 100, "carry: an item alone is one, always");
	Check(MSCarry_Parse("", L, MSCARRY_MAX) == 0 && MSCarry_Parse(" , ;", L, MSCARRY_MAX) == 0, "carry: nothing in an empty list");
	Check(MSCarry_Parse("a, b, c, d, e, f, g, h", L, MSCARRY_MAX) == MSCARRY_MAX, "carry: at most MSCARRY_MAX entries");
	n = MSCarry_Parse("spice 7-3 250%", L, MSCARRY_MAX);
	Check(n == 1 && L[0].Least == 7 && L[0].Most == 7 && L[0].Chance == 100, "carry: a range the wrong way and a chance over 100 are held");
	n = MSCarry_Parse("crystal_aurite 2-4 50%", L, MSCARRY_MAX);
	Check(n == 1 && MSCarry_Count(L[0], 49.9f, 0) == 2 && MSCarry_Count(L[0], 50, 0) == 0, "carry: under the chance it comes, at it not");
	Check(n == 1 && MSCarry_Count(L[0], 0, 0.999f) == 4 && MSCarry_Count(L[0], 0, 1.0f) == 4 && MSCarry_Count(L[0], 0, 0.5f) == 3, "carry: the count spans least to most");
}
