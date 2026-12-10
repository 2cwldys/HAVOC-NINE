// H9: what h9_travel.cpp decides without the engine: which address or ship is one, and whether havoc9.org authenticates the address.
#pragma once

#include <stdio.h>
#include <string.h>

namespace h9go
{
// "203.0.113.10:27015" and nothing else: it becomes part of a console command
inline bool AddressOk(const char* s)
{
	int dots = 0, digits = 0, value = 0;
	if (!s)
		return false;
	for (; *s && *s != ':'; s++)
	{
		if (*s == '.')
		{
			if (!digits || ++dots > 3)
				return false;
			digits = value = 0;
			continue;
		}
		if (*s < '0' || *s > '9' || ++digits > 3)
			return false;
		value = value * 10 + *s - '0';
		if (value > 255)
			return false;
	}
	if (dots != 3 || !digits || *s != ':')
		return false;
	for (digits = value = 0, s++; *s; s++)
	{
		if (*s < '0' || *s > '9' || ++digits > 5)
			return false;
		value = value * 10 + *s - '0';
	}
	return value > 0 && value < 65536;
}

// "h9_tsrp_space 12" and nothing else: the number of the ship in havoc9.org's books that goes to open space. 0: it is no such target
inline int ShipOf(const char* s)
{
	static const char map[] = "h9_tsrp_space ";
	int digits = 0, value = 0;
	if (!s || strncmp(s, map, sizeof(map) - 1) != 0)
		return 0;
	for (s += sizeof(map) - 1; *s; s++)
	{
		if (*s < '0' || *s > '9' || ++digits > 9)
			return 0;
		value = value * 10 + *s - '0';
	}
	return value;
}

// "adv adv_somemap" or "adv adv_somemap 3": a map of the player's own game, for the gate on a city map, and the slot of the character that goes
// (0: none, he is asked). false when it is no such word. The map is copied: it becomes part of a console command
inline bool AdvParse(const char* s, char* map, size_t size, int* slot)
{
	static const char word[] = "adv adv_";
	size_t n = 0;
	if (!s || !map || !slot || size < 8 || strncmp(s, word, sizeof(word) - 1) != 0)
		return false;
	s += 4; // the map starts with its own adv_
	for (; (s[n] >= 'a' && s[n] <= 'z') || (s[n] >= '0' && s[n] <= '9') || s[n] == '_'; n++)
		if (n > 40 || n + 1 >= size)
			return false;
	if (n <= 4)
		return false;
	memcpy(map, s, n);
	map[n] = 0;
	*slot = 0;
	if (!s[n])
		return true;
	if (s[n] != ' ' || !s[n + 1])
		return false;
	int digits = 0;
	for (s += n + 1; *s; s++)
	{
		if (*s < '0' || *s > '9' || ++digits > 2)
			return false;
		*slot = *slot * 10 + *s - '0';
	}
	return true;
}

// "follow" and nothing else: a gate took the leader this player is tagged to into the leader's own game, and he follows if havoc9.org
// lets him in (ARP_H9Gate, h9_follow_join). The server names no game and no address
inline bool IsFollow(const char* s)
{
	return s && !strcmp(s, "follow");
}

// list: the engine's _h9srv, " <address>=<c> <address>=<c> " (cl_h9auth.c). o and r are authenticated, m is not
inline bool Authenticated(const char* list, const char* address)
{
	char key[80];
	if (!list || !AddressOk(address))
		return false;
	snprintf(key, sizeof(key), " %s=", address);
	const char* hit = strstr(list, key);
	return hit && (hit[strlen(key)] == 'o' || hit[strlen(key)] == 'r');
}

// A name that came over the network, for the console and the screen: printable, and no % that a print would read
inline void CleanName(char* out, size_t size, const char* in)
{
	size_t n = 0;
	for (; in && *in && n + 1 < size; in++)
		if (*in >= 32 && *in < 127 && *in != '%' && *in != '"' && *in != ';' && *in != '\\')
			out[n++] = *in;
	out[n] = 0;
}
}
