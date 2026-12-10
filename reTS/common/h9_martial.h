// H9: the bare hands' moves a player has not learned yet, as the game library and the client's prediction both read them. On an
// adventure or roleplay map the Martial Arts level of the character unlocks the moves; msscript (src/plugin/martial.cpp) has the levels and
// writes the moves that are still locked into the player's physinfo under this key, which the engine sends to his own game.
// No key, or 0: every move, as on every other map. The values are the same in msscript.
#pragma once

#define H9MARTIAL_KEY "h9mv"

enum
{
	H9MARTIAL_UPPERCUT = 1,
	H9MARTIAL_SPIN = 2,
	H9MARTIAL_BACK = 4,
	H9MARTIAL_AIR = 8,
	H9MARTIAL_SIDE = 16 // the flying side kick
};

inline int H9Martial_Parse(const char* value)
{
	int n = 0;
	for (int i = 0; value != nullptr && i < 2 && value[i] >= '0' && value[i] <= '9'; i++)
		n = n * 10 + (value[i] - '0');
	return n;
}

#ifdef CLIENT_DLL
int H9Martial_Own(); // cl_dll/h9_martial.cpp: the player's own
#endif
