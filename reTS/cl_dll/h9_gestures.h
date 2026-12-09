// H9: arm gestures drawn on players' models in third person (h9_gestures.cpp, cl_h9_gestures)
#pragma once

void H9Gestures_Init(); // from CHud::Init: cl_h9_gestures

enum
{
	H9GESTURE_NONE = 0,
	H9GESTURE_MG42_RELOAD, // the left hand to the drum and back, then up to the cover and back
	H9GESTURE_MG42_FOLD,   // the left hand forward under the barrel and back (the bipod unfolded or folded)
};

// EV_TSReload: player entindex starts a gesture that lasts duration seconds (a second start of the same gesture
// within a quarter of a second is the same event again and changes nothing)
void H9Gestures_Note(int entindex, int kind, float duration);

// Whether one is on for a player now.
bool H9Gestures_On(int entindex);

// StudioDrawPlayer, the bones just set up for player entindex (bones and light: the renderer's two transforms, in world
// space): the gesture on, if any, added on top of the pose; yaw is the model's yaw in degrees
void H9Gestures_Apply(int entindex, const void* studiohdr, float (*bones)[3][4], float (*light)[3][4], float yaw);
