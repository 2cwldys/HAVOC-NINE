// H9: what h9_travel.cpp decides without the engine: which address or ship is one, whether havoc9.org authenticates the address,
// and which server of its list "Return to the hive" goes to.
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

// "hive" or "hive 3": the gate's "Return to the hive" found no server in the server's own list, and this game looks for one in havoc9.org's
// (ARP_H9Gate). The number is how many go: the player and those who go with him (1 when it is not said, 1 to 64). false when it is no such word
inline bool HiveParse(const char* s, int* room)
{
	if (!s || !room || strncmp(s, "hive", 4) != 0)
		return false;
	*room = 1;
	if (!s[4])
		return true;
	if (s[4] != ' ' || !s[5])
		return false;
	int digits = 0, value = 0;
	for (s += 5; *s; s++)
	{
		if (*s < '0' || *s > '9' || ++digits > 2)
			return false;
		value = value * 10 + *s - '0';
	}
	if (value < 1 || value > 64)
		return false;
	*room = value;
	return true;
}

const int ADDRESS_SIZE = 24; // "255.255.255.255:65535" and its end

// The addresses of _h9srv (Authenticated) that havoc9.org authenticates (o and r), in its order: at most `most`. How many
inline int ListAuthenticated(const char* list, char (*out)[ADDRESS_SIZE], int most)
{
	int n = 0;
	if (!list || !out)
		return 0;
	while (n < most && *list)
	{
		while (*list == ' ')
			list++;
		const char* eq = strchr(list, '=');
		if (!*list || !eq)
			break;
		const char* end = strchr(eq, ' ');
		const size_t len = (size_t)(eq - list);
		if (len < ADDRESS_SIZE && (eq[1] == 'o' || eq[1] == 'r') && (eq[2] == ' ' || !eq[2]))
		{
			memcpy(out[n], list, len);
			out[n][len] = 0;
			int i = 0;
			for (; i < n && strcmp(out[i], out[n]); i++)
				;
			if (AddressOk(out[n]) && i == n)
				n++;
		}
		if (!end)
			break;
		list = end;
	}
	return n;
}

// The value of a key in an info string "\key\value\key\value" (a server's details, as the engine's NetAPI gives them). "" and false without it
inline bool InfoValue(const char* info, const char* key, char* out, size_t size)
{
	if (!out || !size)
		return false;
	out[0] = 0;
	if (!info || !key)
		return false;
	const size_t klen = strlen(key);
	while (*info == '\\')
	{
		const char* k = info + 1;
		const char* v = strchr(k, '\\');
		if (!v)
			return false;
		const char* end = strchr(v + 1, '\\');
		const size_t vlen = end ? (size_t)(end - v - 1) : strlen(v + 1);
		if ((size_t)(v - k) == klen && !strncmp(k, key, klen))
		{
			const size_t n = vlen < size - 1 ? vlen : size - 1;
			memcpy(out, v + 1, n);
			out[n] = 0;
			return true;
		}
		if (!end)
			return false;
		info = end;
	}
	return false;
}

inline bool SameNoCase(const char* a, const char* b, size_t n)
{
	for (size_t i = 0; i < n; i++)
	{
		char x = a[i], y = b[i];
		if (x >= 'A' && x <= 'Z')
			x += 'a' - 'A';
		if (y >= 'A' && y <= 'Z')
			y += 'a' - 'A';
		if (x != y)
			return false;
		if (!x)
			return true;
	}
	return true;
}

// the hive, where "Return to the hive" goes first
inline bool HiveMap(const char* map)
{
	return map && strlen(map) == 12 && SameNoCase(map, "h9_tsrp_hive", 12);
}

// another city of the roleplay: h9_tsrp_ and a name, not open space (ships only) and never a test map
inline bool CityMap(const char* map)
{
	if (!map || strlen(map) <= 8 || !SameNoCase(map, "h9_tsrp_", 8) || (strlen(map) == 13 && SameNoCase(map, "h9_tsrp_space", 13)))
		return false;
	for (const char* p = map; *p; p++)
		if (SameNoCase(p, "test", 4))
			return false;
	return true;
}

// A server of havoc9.org's list, as it answered: its map, its players and its slots. up: it answered
struct Srv
{
	char address[ADDRESS_SIZE];
	char name[64];
	char map[40];
	int players;
	int max;
	bool up;
};

enum
{
	PICK_NONE = -1,
	PICK_HIVE = 0, // a server on the hive
	PICK_CITY = 1  // no hive: another city
};

// Where "Return to the hive" goes, in the owner's order: the hive server with the most players that has room for `room`; else any other
// city (CityMap) with room, the one with the most players; else none (the hive in the player's own game, or nothing). Of two as full,
// the first in the list. *which: the index, -1 for none
inline int PickReturn(const Srv* s, int n, int room, int* which)
{
	int best[2] = {-1, -1};
	if (which)
		*which = -1;
	if (!s)
		return PICK_NONE;
	for (int i = 0; i < n; i++)
	{
		if (!s[i].up || (s[i].max > 0 && s[i].max - s[i].players < room))
			continue;
		const int kind = HiveMap(s[i].map) ? PICK_HIVE : CityMap(s[i].map) ? PICK_CITY : PICK_NONE;
		if (kind != PICK_NONE && (best[kind] < 0 || s[i].players > s[best[kind]].players))
			best[kind] = i;
	}
	for (int kind = PICK_HIVE; kind <= PICK_CITY; kind++)
		if (best[kind] >= 0)
		{
			if (which)
				*which = best[kind];
			return kind;
		}
	return PICK_NONE;
}
}
