// ---- H9 "Press E to use" beside the crosshair: the rules -------------------------------------------------------------------------------
// Pure: no engine in it (tests\usehint_test.cpp).
#pragma once

#include <initializer_list>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

namespace h9usehint
{
constexpr int WORDS = 48;
constexpr float RISE = 0.10f, FALL = 0.16f; // seconds it takes to come and to go

enum
{
	FROM_GAME,   // the game library: buttons, chargers, what lies on the ground
	FROM_PLUGIN, // Apollo RP's core: doors of properties, NPCs, packs, terminals; it comes first
	FROM_TEXT,   // a notice that names the key in its own words ("Press use (default e) to drink"): the last
	SOURCES
};
enum
{
	NOTHING,
	USABLE,
	LOCKED
};

struct Said
{
	int state = NOTHING;
	char words[WORDS] = "";
	float till = -1; // FROM_TEXT: until then; under 0: until something else is said
};

inline void Set(Said& s, int state, const char* words, float till = -1)
{
	s.state = state == USABLE || state == LOCKED ? state : NOTHING;
	int o = 0;
	for (const char* p = words ? words : ""; *p && o + 1 < WORDS; p++)
		if ((unsigned char)*p >= 32 && *p != '%')
			s.words[o++] = *p;
	s.words[o] = 0;
	s.till = till;
	if (!s.words[0])
		s.state = NOTHING;
}

// Which of the three is shown, nullptr for none
inline const Said* Pick(const Said* s, float now)
{
	for (int i : {(int)FROM_PLUGIN, (int)FROM_GAME, (int)FROM_TEXT})
		if (s[i].state != NOTHING && (s[i].till < 0 || now < s[i].till))
			return &s[i];
	return nullptr;
}

// The line of a text that names the use key, taken out of it: "Press use (default e) to drink" or "Press E to travel". rest gets what comes after the
// key. False, and nothing changed, when there is none.
inline bool Take(char* text, char* rest, int size)
{
	static const char* const heads[] = {"Press use (default e) ", "Press E "};
	for (char* line = text; line && *line;)
	{
		char* end = strchr(line, '\n');
		for (const char* head : heads)
		{
			const size_t n = strlen(head);
			if (strncmp(line, head, n) != 0)
				continue;
			const char* from = line + n;
			const int len = (int)(end ? end - from : (int)strlen(from));
			if (len < 1 || len >= size)
				return false;
			memcpy(rest, from, len);
			rest[len] = 0;
			if (end)
				memmove(line, end + 1, strlen(end + 1) + 1);
			else if (line > text)
				line[-1] = 0; // the line break before it goes too
			else
				line[0] = 0;
			return true;
		}
		line = end ? end + 1 : nullptr;
	}
	return false;
}

// What Apollo RP's core says by the message as well: its line in the notice is not needed twice
inline bool CoreSays(const char* rest)
{
	for (const char* w : {"to use", "to talk", "to search", "to pick up", "to give orders"})
		if (!strcmp(rest, w))
			return true;
	return false;
}

// The engine's name of a key as it is shown: in capitals; "" for none
inline void KeyName(const char* bound, char* out, int size)
{
	out[0] = 0;
	if (!bound || !bound[0] || !strcmp(bound, "<NOT BOUND>"))
		return;
	int i = 0;
	for (; bound[i] && i + 1 < size; i++)
		out[i] = (char)toupper((unsigned char)bound[i]);
	out[i] = 0;
}

inline float Ease(float a, bool up, float dt)
{
	a += up ? dt / RISE : -dt / FALL;
	return a < 0 ? 0 : (a > 1 ? 1 : a);
}
} // namespace h9usehint
