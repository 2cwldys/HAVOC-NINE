// H9: the generated first-person hands, sleeves and kick legs, in each player model's own colours (h9_hands.cpp)
#pragma once

struct model_s;

// StudioDrawModel, the view model, around its draw: Begin puts the generated arms picture (and v_melee's body picture) in
// place of the view model's own for this draw, End puts the view model's own back.
void H9Hands_Begin(struct model_s* model, void* studiohdr);
void H9Hands_End(void* studiohdr);
