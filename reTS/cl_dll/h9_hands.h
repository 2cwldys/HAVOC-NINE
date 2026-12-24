// H9: the generated first-person hands, sleeves and kick legs, in each player model's own colours (h9_hands.cpp)
#pragma once

struct model_s;

// StudioDrawModel, the view model, around its draw: Begin puts the generated arms picture (and v_melee's body picture) in
// place of the view model's own for this draw, End puts the view model's own back (always called, whatever Begin says). Begin is
// false while the generated picture is still on its way and there is none to show: the view model is not to be drawn then.
bool H9Hands_Begin(struct model_s* model, void* studiohdr);
void H9Hands_End(void* studiohdr);

// The weapon bar: whether the player has this weapon (tsweapon_t); its picture is made ahead of its first draw.
void H9Hands_Carry(int type, bool owned);
