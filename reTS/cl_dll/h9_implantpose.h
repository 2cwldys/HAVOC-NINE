// H9: the left hand's gesture when an implant is used (h9_implantpose.cpp): two fingers to the temple, the palm out, a fist, the
// hand to the chest, by the implant's body slot, about half a second, on the view model's left arm in first person and on the
// player model's in third person, through the contextual animations (h9_ctxanim.cpp). cl_h9_implantpose 0 turns them off.
#pragma once

// From H9CtxAnim_Init: cl_h9_implantpose, cl_h9_implantpose_test, the listeners of ms/implanthud.cpp's MSImp.
void H9ImplantPose_Init();
// From H9CtxAnim_VidInit: no gesture carries over to the next map.
void H9ImplantPose_VidInit();

// h9_ctxanim.cpp, every frame for each player: the contextual animation's kind of the gesture wanted up now (above the network's
// kinds, h9_implantpose_table.h), 0 for none.
int H9ImplantPose_Want(int entindex);

// h9_implantfx.cpp's MSImpGhost: player ent's effect on or off (others' Sandevistan: the gesture they make, seen in third person).
void H9ImplantPose_Ghost(int ent, int effect, bool on);
