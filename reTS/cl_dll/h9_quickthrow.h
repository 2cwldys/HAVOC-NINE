// H9: the quick throw's view (h9_quickthrow.cpp): the key J's grenade tossed by the left arm in first person, and the key J given once
// where it is free
#pragma once

void H9QuickThrow_Init(); // from CHud::Init: cl_h9_quickthrow_view, _h9qt, the message H9QThrow

// V_CalcRefdef, every frame in the player's own eyes: the key J given once where it is free
void H9QuickThrow_Frame();

// h9_ctxanim.cpp: whether the left arm is wanted up with a grenade now (H9CA_THROW), in this player's own view only
bool H9QuickThrow_ArmUp();
