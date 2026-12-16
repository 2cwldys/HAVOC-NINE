// H9: another player holding the ARP Flashlight (weapon 46): his right arm in the overhand hold, the torch in his fist
// (h9_flashlightpose.cpp; the pose itself is h9_flashlightpose_calc.h).
#pragma once

// Whether a weapon model's name is the held flashlight's (models/.../p_flashlight.mdl).
bool H9FlashPose_IsTorch(const char* modelName);
// The smack (its event): the arm of player entindex swings from now.
void H9FlashPose_Swing(int entindex);
// StudioDrawPlayer, the bones just set up for player entindex, who holds the flashlight: the right arm posed. yaw is the model's,
// lookUp how far he looks up (degrees, below 0 down). False when his model has no right arm to pose (the torch then goes to his
// gun's attachment, H9FlashPose_Torch).
bool H9FlashPose_Player(int entindex, const void* studiohdr, float (*bones)[3][4], float (*light)[3][4], float yaw, float lookUp);
// After the player is drawn, before the weapon model is set up (his bones still those he was drawn with): the torch put in his
// right hand as it was drawn, whatever moved the arm after H9FlashPose_Player.
void H9FlashPose_Grip(int entindex, const float (*bones)[3][4], int numBones);
// The weapon model's one bone for player entindex, after H9FlashPose_Grip: in his fist, or with no arm posed this frame at the
// place given (his model's gun attachment) along his look.
void H9FlashPose_Torch(int entindex, const float* fallbackAt, float yaw, float lookUp, float (*bone)[4]);
