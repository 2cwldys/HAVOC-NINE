/*
h9_flashlightpose.cpp -- H9: another player holding the ARP Flashlight (weapon 46)

No player model has an animation for the flashlight and none is written into the models: the server plays the one-handed
animations, and here, drawing a player whose weapon model is p_flashlight.mdl, his right arm is turned into the overhand
police hold and his other arm hangs by his side (h9_flashlightpose_calc.h, which finds the arms by their shape on any model,
solves them in the world and keeps the wrists within their limits), and the torch is put in his fist:
p_flashlight.mdl has one bone, set from his right hand's bone as he was drawn (the torch kept in the hand's own frame: Hold,
Place), so whatever moved the arm after the hold takes the torch with it, and its attachments (the lens) are where the torch is. The
smack's event starts the swing (H9FlashPose_Swing). A model with no right arm found (a Mech, a gun turret) keeps its pose and
holds the torch at its gun attachment.
*/

#include "hud.h"
#include "cl_util.h"

#include <string.h>

#include "h9_flashlightpose.h"
#include "h9_flashlightpose_calc.h"

using namespace h9fl;

namespace
{
const int kSlots = 65;

// What is read of each model's file, kept by its header (and its name: another map's model may lie at the same place).
struct Entry
{
	const void* hdr;
	int length;
	char name[64];
	Rig rig;
};
Entry s_arms[32];
int s_next;

const Rig& RigOf(const void* studiohdr)
{
	const unsigned char* p = (const unsigned char*)studiohdr;
	int length;
	memcpy(&length, p + 72, 4);
	for (Entry& e : s_arms)
		if (e.hdr == studiohdr && e.length == length && 0 == memcmp(e.name, p + 8, 64))
			return e.rig;
	Entry& e = s_arms[s_next];
	s_next = (s_next + 1) % 32;
	e.hdr = studiohdr;
	e.length = length;
	memcpy(e.name, p + 8, 64);
	const File f = {p, length};
	e.rig.Read(f);
	return e.rig;
}

float s_swing[kSlots];  // client time each player's swing began
Held s_held[kSlots];    // his torch in his posed hand this frame
float s_heldAt[kSlots]; // and when
Bone s_torchBone[kSlots]; // the weapon model's bone, from his hand as drawn (H9FlashPose_Grip)
float s_gripAt[kSlots];   // and when
} // namespace

bool H9FlashPose_IsTorch(const char* modelName)
{
	if (modelName == nullptr)
		return false;
	const char* slash = strrchr(modelName, '/');
	return 0 == strcmp(slash != nullptr ? slash + 1 : modelName, "p_flashlight.mdl");
}

void H9FlashPose_Swing(int entindex)
{
	if (entindex > 0 && entindex < kSlots)
		s_swing[entindex] = (float)gEngfuncs.GetClientTime();
}

bool H9FlashPose_Player(int entindex, const void* studiohdr, float (*bones)[3][4], float (*light)[3][4], float yaw, float lookUp)
{
	if (entindex <= 0 || entindex >= kSlots || studiohdr == nullptr)
		return false;
	const Rig& rig = RigOf(studiohdr);
	const float now = (float)gEngfuncs.GetClientTime();
	const float t = s_swing[entindex] > 0.0f ? now - s_swing[entindex] : -1.0f;
	Torch torch;
	if (!Apply(rig, yaw, lookUp, t, (Bone*)bones, torch))
		return false;
	if (light != nullptr && light != bones)
		for (int i = 0; i < rig.n; i++)
			if (rig.right.subUpper[i] != 0 || (rig.leftOk && rig.left.subUpper[i] != 0))
				memcpy(light[i], bones[i], sizeof(light[i]));
	s_held[entindex] = Hold(rig, (const Bone*)bones, torch);
	s_heldAt[entindex] = now;
	return true;
}

void H9FlashPose_Grip(int entindex, const float (*bones)[3][4], int numBones)
{
	const float now = (float)gEngfuncs.GetClientTime();
	if (entindex <= 0 || entindex >= kSlots || s_heldAt[entindex] != now)
		return;
	if (Place(s_held[entindex], (const Bone*)bones, numBones, s_torchBone[entindex]))
		s_gripAt[entindex] = now;
}

void H9FlashPose_Torch(int entindex, const float* fallbackAt, float yaw, float lookUp, float (*bone)[4])
{
	const float now = (float)gEngfuncs.GetClientTime();
	if (entindex > 0 && entindex < kSlots && s_gripAt[entindex] == now)
	{
		memcpy(bone, s_torchBone[entindex], sizeof(Bone));
		return;
	}
	Torch torch;
	const float y = yaw * kDeg, p = fmaxf(-kPitchMost, fminf(kPitchMost, lookUp)) * kDeg;
	torch.at = V(fallbackAt);
	torch.lens = V(cosf(y) * cosf(p), sinf(y) * cosf(p), sinf(p));
	torch.back = V(0, 0, 1);
	TorchBone(torch, *(Bone*)bone);
}
