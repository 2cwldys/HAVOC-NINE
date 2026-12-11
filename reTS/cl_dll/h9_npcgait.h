// H9: armed walkers (h9_npcgait.cpp, cl_h9_npc_gait). A creature of the server's that wears a TS player model (msscript's soldiers) is
// played one sequence for its whole body: walk2 or run2 while it goes, the arms hanging at its sides. When it holds a weapon (a p_
// model that follows it), its legs keep the walk and its upper body is the weapon's aim pose, as TS splits a player's body: the bones
// before the spine from the walk, the spine and every bone after it from the aim pose (StudioModelRenderer.cpp, StudioSetupBones).
// What is here needs no engine; tests/npcgait_test.cpp tests it.
#pragma once

#include <string.h>

namespace h9npcgait
{
enum Kind
{
	K_NONE = 0,
	K_ONE,    // a pistol, a small gun held in one hand
	K_TWO,    // a rifle, a shotgun, a gun held in two hands
	K_AKIMBO, // two guns
	K_KNIFE,  // a knife (and what TS draws as one)
	K_KATANA,
	K_N
};

// The grip of a TS weapon (ts_weapon_info.h): its anim extension ("onehanded", "twohanded", "akimbo"; none for a blade) and its fire
// type (10: the katana's)
inline int KindOf(const char* ext, int fireType)
{
	if (ext != nullptr && ext[0] != 0)
	{
		if (0 == strcmp(ext, "onehanded"))
			return K_ONE;
		if (0 == strcmp(ext, "twohanded"))
			return K_TWO;
		if (0 == strcmp(ext, "akimbo"))
			return K_AKIMBO;
		return K_NONE;
	}
	return fireType == 10 ? K_KATANA : K_KNIFE;
}

// The sequence a TS player model holds such a weapon in, its upper body while it walks
inline const char* AimOf(int kind)
{
	static const char* const names[K_N] = {nullptr, "aim_onehanded", "aim_twohanded", "aim_akimbo", "knife_idle", "katana_idle"};
	return kind > K_NONE && kind < K_N ? names[kind] : nullptr;
}

// Whether a sequence is one of walking (the legs then keep it)
inline bool Walking(const char* label) { return label != nullptr && (0 == strcmp(label, "walk2") || 0 == strcmp(label, "run2")); }

// Whether a bone is where a TS skeleton's upper body begins ("Bip01 Spine", "Bip01 Dorso" on the Italian-boned models)
inline bool SpineBone(const char* name) { return name != nullptr && (0 == strcmp(name, "Bip01 Spine") || 0 == strcmp(name, "Bip01 Dorso")); }

// The split, as TS splits a player's body (StudioSetupBones' gait): pos and q hold the walk's pose of n bones, pos2 and q2 the aim's.
// Every bone from spine on takes the aim's pose; the spine's own roll gets the aim pose's root yaw less the walk's, so the upper body
// faces as the aim pose has it on legs that face as the walk has them. toAngles(q, angles) and toQuat(angles, q): the engine's
// QuaternionAngles and AngleQuaternion (studio_util.cpp: angles[0] roll, [2] yaw, radians)
template <typename ToAngles, typename ToQuat>
inline void Split(int n, int spine, float (*pos)[3], float (*q)[4], float (*pos2)[3], float (*q2)[4], ToAngles toAngles, ToQuat toQuat)
{
	if (spine <= 0 || spine >= n)
		return;
	float upper[4], root[3], legs[3], bone[3];
	memcpy(upper, q2[0], sizeof(upper));
	toAngles(upper, root);
	toAngles(q[0], legs);
	for (int i = spine; i < n; i++)
	{
		memcpy(pos[i], pos2[i], sizeof(pos[i]));
		memcpy(q[i], q2[i], sizeof(q[i]));
	}
	toAngles(q[spine], bone);
	bone[0] += root[2] - legs[2];
	toQuat(bone, q[spine]);
}
} // namespace h9npcgait

struct cl_entity_s;
struct model_s;

void H9NpcGait_Init();                                      // CHud::Init: cl_h9_npc_gait
void H9NpcGait_NoteEntity(const struct cl_entity_s* ent); // HUD_AddEntity: a p_ model that follows somebody this frame

// StudioDrawModel, before the bones are set up: the sequence the upper body of this entity is drawn in while it walks, and its spine
// bone (the split); -1: none (not a creature in a TS player model, not walking, holding nothing, or cl_h9_npc_gait 0)
int H9NpcGait_Upper(const struct cl_entity_s* ent, struct model_s* model, const void* header, int* spine);
