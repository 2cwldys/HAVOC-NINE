#pragma once
// H9 Strategy: key names in the server's notices. "{key:st_nearby|say .ai}" becomes the key of the first of these commands that has one
// ("F4"); with none it becomes the last one as the player can type it (".ai"). A game that expands it says _h9stn 3.
#include <string.h>

namespace h9keys
{
// look(command, user): the key's name, or null or "" when no key runs it
typedef const char* (*Look)(const char* command, void* user);

inline void Expand(const char* in, char* out, int cap, Look look, void* user)
{
	int o = 0;
	auto put = [&](const char* s, int n, bool up) {
		for (int i = 0; i < n && o < cap - 1; i++)
			out[o++] = up && s[i] >= 'a' && s[i] <= 'z' ? (char)(s[i] - 32) : s[i];
	};
	while (*in)
	{
		const char* end = 0 == strncmp(in, "{key:", 5) ? strchr(in, '}') : nullptr;
		if (!end)
		{
			put(in++, 1, false);
			continue;
		}
		bool found = false;
		const char *last = in + 5, *lastEnd = last;
		for (const char* p = in + 5; p < end && !found;)
		{
			const char* q = p;
			while (q < end && *q != '|')
				q++;
			char cmd[48];
			const int n = (int)(q - p) < 47 ? (int)(q - p) : 47;
			memcpy(cmd, p, n);
			cmd[n] = 0;
			last = p;
			lastEnd = q;
			const char* k = look(cmd, user);
			if (k && k[0])
			{
				put(k, (int)strlen(k), true);
				found = true;
			}
			p = q + 1;
		}
		if (!found)
		{
			if (lastEnd - last > 4 && 0 == strncmp(last, "say ", 4))
				last += 4;
			put(last, (int)(lastEnd - last), false);
		}
		in = end + 1;
	}
	if (cap > 0)
		out[o] = 0;
}

// The commands that have a key of their own on a Strategy map, for as long as the player has bound neither that key nor the command: F4 gives
// orders to nearby AI, F3 puts a target designator's mark down.
struct Own
{
	int f; // F1 is 1
	const char *name, *cmd;
};
inline const Own* Owns(int& count)
{
	static const Own k[] = {{4, "F4", "st_nearby"}, {3, "F3", "st_designate"}};
	count = 2;
	return k;
}
inline bool IsDefault(const char* keyBinding, const char* cmdKey) { return !(keyBinding && keyBinding[0]) && !(cmdKey && cmdKey[0]); }
} // namespace h9keys

bool H9StKeys_Event(bool down, int keynum, const char* binding); // h9_stnote.cpp: true when the key was taken
