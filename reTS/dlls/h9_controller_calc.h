/***
*  h9_controller_calc.h -- a bone controller's angle as the byte the entity carries (the server's SetController, animation.cpp, and the
*  client's own crew controllers, StudioModelRenderer.cpp StudioCalcBoneAdj, both call it, so the two always agree).
*
*  The SDK wrapped a full-circle controller (one whose range is 360 degrees or more) into 0..360 WHATEVER ITS START. A controller that
*  runs -180..180, as every Strategy vehicle's turret does, then took every angle below 0 as 180 to 359 and clamped it to its end: a
*  turret turned to the right was drawn pointing straight back, while the server fired from where it really pointed (the artillery's
*  smoke and flash over its cab, the first in-game video, 2026-12-19). Here a full-circle controller is wrapped into start .. start + 360;
*  a 0..360 controller (the SDK's own case) gives exactly what it gave before.
***/
#pragma once

namespace h9ctl
{
// The rotation types' bits (studio.h STUDIO_XR | STUDIO_YR | STUDIO_ZR), so this header needs no engine header.
const int ROTATIONAL = 0x0008 | 0x0010 | 0x0020;

// The angle (or value) as the controller's setting, 0 .. 255 unrounded and clamped. start and end are the controller's; type its
// STUDIO_* bits.
inline float Setting(float value, float start, float end, int type)
{
	if ((type & ROTATIONAL) != 0)
	{
		// ugly hack, invert value if end < start (the SDK's): a controller written backwards turns the sign
		if (end < start)
			value = -value;
		if (start + 359.0f >= end)
		{
			// a controller that does not wrap: the angle brought within half a turn of its middle
			if (value > (start + end) / 2.0f + 180.0f)
				value -= 360.0f;
			if (value < (start + end) / 2.0f - 180.0f)
				value += 360.0f;
		}
		else
		{
			// a full circle: into start .. start + 360 (the SDK used 0 .. 360 for every start)
			if (value > start + 360.0f)
				value -= (float)(int)((value - start) / 360.0f) * 360.0f;
			else if (value < start)
				value += (float)(int)((start - value) / 360.0f + 1.0f) * 360.0f;
		}
	}
	if (end == start)
		return 0.0f;
	const float setting = 255.0f * (value - start) / (end - start);
	return setting < 0.0f ? 0.0f : (setting > 255.0f ? 255.0f : setting);
}
} // namespace h9ctl
