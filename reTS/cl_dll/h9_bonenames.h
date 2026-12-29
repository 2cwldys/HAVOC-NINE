// H9: the bones of a man have Italian names in TS's own player and weapon models ("Bip01 DX Mano") and English ones in models made with an
// English 3ds Max ("Bip01 R Hand"). They are the same biped's. No engine in here; tests/gunmotion_test.cpp checks it.
#pragma once

#include <string.h>
#include <stdio.h>

namespace h9bones
{
// The English name of an Italian one, false when it is none of the biped's.
inline bool English(const char* name, char* out, size_t cap)
{
	static const char* const part[][2] = {{"Mano", "Hand"}, {"Avambraccio", "Forearm"}, {"Braccio superiore", "UpperArm"}, {"Clavicola", "Clavicle"},
		{"Coscia", "Thigh"}, {"Polpaccio", "Calf"}, {"Piede", "Foot"}, {"Bacino", "Pelvis"}, {"Collo", "Neck"}, {"Testa", "Head"},
		{"Dorso", "Spine"}, {"Dorso1", "Spine1"}, {"Dorso2", "Spine2"}, {"Dorso3", "Spine3"}};
	if (0 != strncmp(name, "Bip01 ", 6))
		return false;
	const char* p = name + 6;
	const char* side = "";
	if (0 == strncmp(p, "DX ", 3))
		side = "R ", p += 3;
	else if (0 == strncmp(p, "SX ", 3))
		side = "L ", p += 3;
	for (const auto& t : part)
		if (0 == strcmp(p, t[0]))
		{
			snprintf(out, cap, "Bip01 %s%s", side, t[1]);
			return true;
		}
	return false;
}
}
