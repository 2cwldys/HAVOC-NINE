// H9: does a model walk on feet that leave prints? No engine in it (h9_weather_ground.inl asks, for its own prints and for the bloody ones of h9_gore.cpp;
// tests/weather_ground_test.cpp runs it, also on a folder of models). Two rules, either is enough to leave none:
//   the name   a vehicle somebody wears as his player model: cm_ anywhere (fcm_ too), or v_ or veh_ at the start of the name or after what is no letter.
//   the shape  nothing of the mesh hangs on a foot, a lower leg or a hand: a car, a gunship, a turret. Of the 424 player models in ts/models/player two
//              are so, MCPDgunship and sentry; each of the others has mesh on its feet. Read from the .mdl as it is in memory.
#pragma once

#include <string.h>

namespace h9feet
{
inline char Low(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }

// `s` begins with `word` (lower case), any case
inline bool Begins(const char* s, const char* word)
{
	for (; *word != 0; s++, word++)
		if (Low(*s) != *word)
			return false;
	return true;
}

// The model's own name, without its folders, is a vehicle's. "adv_guard" and "dev_x" are none.
inline bool VehicleName(const char* path)
{
	if (path == nullptr)
		return false;
	const char* base = path;
	for (const char* p = path; *p != 0; p++)
		if (*p == '/' || *p == '\\')
			base = p + 1;
	for (const char* p = base; *p != 0; p++)
	{
		if (Begins(p, "cm_"))
			return true;
		const char before = p == base ? '_' : Low(p[-1]);
		if ((before < 'a' || before > 'z') && (Begins(p, "v_") || Begins(p, "veh_")))
			return true;
	}
	return false;
}

// A foot, a lower leg or a hand, in the English and the Italian bone names (h9_bonenames.h). The hand is for a man whose legs have names of their own;
// a motorcycle's handlebar is none.
inline bool LimbBone(const char* name)
{
	for (const char* p = name; *p != 0; p++)
		for (const char* word : {"foot", "feet", "toe", "ankle", "calf", "shin", "leg", "hand", "piede", "polpaccio", "mano"})
			if (Begins(p, word) && !Begins(p, "handle"))
				return true;
	return false;
}

// Some of the mesh of this studio model (`size` bytes) hangs on a limb. True as well when it cannot be told: no model, or one with no mesh.
inline bool MeshOnLimbs(const unsigned char* d, int size)
{
	// studiohdr_t, mstudiobone_t, mstudiobodyparts_t and mstudiomodel_t (engine/studio.h)
	const int HEADER = 244, BONE = 112, PART = 76, MODEL = 112, MOST_BONES = 128;
	const auto Int = [&](int at) { int v; memcpy(&v, d + at, sizeof(v)); return v; };
	const auto Fits = [&](int at, int n, int each) { return at >= 0 && n >= 0 && at <= size && n <= (size - at) / each; };
	if (d == nullptr || size < HEADER || memcmp(d, "IDST", 4) != 0)
		return true;
	const int bones = Int(140), boneAt = Int(144), parts = Int(204), partAt = Int(208);
	if (bones <= 0 || bones > MOST_BONES || !Fits(boneAt, bones, BONE) || !Fits(partAt, parts, PART))
		return true;
	bool limb[MOST_BONES];
	for (int i = 0; i < bones; i++)
	{
		char name[33];
		memcpy(name, d + boneAt + i * BONE, 32);
		name[32] = 0;
		limb[i] = LimbBone(name);
	}
	bool mesh = false;
	for (int i = 0; i < parts; i++)
	{
		const int models = Int(partAt + i * PART + 64), modelAt = Int(partAt + i * PART + 72);
		if (!Fits(modelAt, models, MODEL))
			return true;
		for (int k = 0; k < models; k++)
		{
			const int verts = Int(modelAt + k * MODEL + 80), boneOf = Int(modelAt + k * MODEL + 84);
			if (!Fits(boneOf, verts, 1))
				return true;
			for (int v = 0; v < verts; v++)
			{
				const int b = d[boneOf + v];
				if (b < bones && limb[b])
					return true;
			}
			mesh = mesh || verts > 0;
		}
	}
	return !mesh;
}

// The whole rule. The shape is asked of players alone: a monster's bones may have any names.
inline bool LeavesPrints(const char* path, const unsigned char* model, int size, bool player)
{
	return !VehicleName(path) && (!player || MeshOnLimbs(model, size));
}
}
