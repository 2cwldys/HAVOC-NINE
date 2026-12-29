// H9 Strategy: what the ground and walls of the Strategy maps' own texture set (st_*, h9rustwater.wad) are made of, for footsteps, bullets' marks
// and their sounds. sound/materials.txt has more lines than the game reads and is not ours to reorder, so the names speak for themselves; asked
// only for a texture that file does not know. No engine in here: cl_dll/tests/stimpact_test.cpp, tools/strategy/st_material.test.mjs.
#pragma once

#include <string.h>

// The letter as in materials.txt (D dirt, M metal, W wood, Y glass, C concrete), 0 for a name that is not of the set.
inline char H9St_Material(const char* name)
{
	if (!name)
		return 0;
	if (*name == '!' || *name == '{')
		name++;
	if ((name[0] | 32) != 's' || (name[1] | 32) != 't' || name[2] != '_')
		return 0;
	char n[16];
	int k = 0;
	for (name += 3; *name && k < 15; name++)
		n[k++] = (char)((*name >= 'A' && *name <= 'Z') ? *name + 32 : *name);
	n[k] = 0;
	static const struct { const char* word; char is; } kWords[] = {
		{"dust", 'D'}, {"sand", 'D'}, {"grav", 'D'}, {"mud", 'D'}, {"silt", 'D'}, {"ash", 'D'}, {"cinder", 'D'}, {"slag", 'D'}, {"tailing", 'D'},
		{"ballast", 'D'}, {"scorch", 'D'}, {"track", 'D'}, {"channel", 'D'}, {"bed", 'D'}, {"sludge", 'D'},
		{"iron", 'M'}, {"steel", 'M'}, {"rust", 'M'}, {"corr", 'M'}, {"hazard", 'M'},
		{"sleeper", 'W'},
		{"lamp", 'Y'}, {"glow", 'Y'},
		{"rock", 'C'}, {"conc", 'C'}, {"brick", 'C'}, {"pad", 'C'}, {"oil", 'C'}, {"toxic", 'C'},
	};
	for (const auto& w : kWords)
		if (strstr(n, w.word))
			return w.is;
	return 0;
}
