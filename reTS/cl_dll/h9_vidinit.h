#pragma once
// H9: the engine calls HUD_VidInit at a new map and at every new size of the window. At a new map everything the last server said is
// forgotten; at a new size the same server goes on and will not say it again: the career levels, pictures and account signs of the
// scoreboard, teams and class, the seat in a vehicle, combat shielding, implants, objectives. Those are kept then; what the engine
// gave (sprite handles) is asked for again either way.
#include <string.h>

namespace h9vid
{
// A new size: the same map as in the last frame, its clock running on. A new map or server starts at 0.
inline bool IsResize(const char* level, float now, const char* lastLevel, float last)
{
	return level && level[0] && lastLevel && 0 == strcmp(level, lastLevel) && last > 0.0f && now >= last && now < last + 15.0f;
}
} // namespace h9vid

bool H9VidInit_Resize(); // while HUD_VidInit runs: it is for a new size of the window
