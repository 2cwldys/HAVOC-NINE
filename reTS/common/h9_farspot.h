// H9: a place past 4096 units from the map's middle, in a message of the game's own. Plain functions, tested by
// cl_dll/tests/farspot_test.cpp.
//
// WRITE_COORD is sixteen bits, eighths of a unit: it holds +/-4096. The engine's own messages go over to whole units on a larger map
// (engine-h9-bigworld.patch), the game's do not, so on Rustwater (30720 each way) an explosion, blood and dust were drawn thousands of
// units from where they were. A message now ends in three more bytes for such a place, how many times 4096 it is out on each axis.
// A place within 4096 has none, and its message is the one it always was.
#pragma once

#include <math.h>

namespace h9far4k
{
// what READ_COORD gives for a coordinate written with WRITE_COORD: the engine keeps the sign and the low fifteen bits
inline float Wire(float v)
{
	const int data = (int)(v * 8.0f);
	return (float)(data < 0 ? (data & 32767) - 32768 : (data & 32767)) / 8.0f;
}

// the byte that goes with it
inline int Out(float v)
{
	return (int)floorf(((float)(int)(v * 8.0f) / 8.0f - Wire(v)) / 4096.0f + 0.5f);
}

inline float Back(float wire, int out)
{
	return wire + 4096.0f * (float)out;
}

// a second place in the same message, known to be near the first: the one of its possible places nearest to it
inline float Near(float wire, float first)
{
	const float far4k = floorf((first - wire) / 4096.0f + 0.5f);
	return wire + 4096.0f * far4k;
}

// client: a message of `size` bytes that is `plain` long without the three: the place's coordinates put right (`last` places after it
// in the message have three of their own)
inline void Fix(float* at, const void* buf, int size, int plain, int nth = 0)
{
	const int from = plain + 3 * nth;
	if (size < from + 3)
		return;
	for (int k = 0; k < 3; k++)
		at[k] = Back(at[k], ((const signed char*)buf)[from + k]);
}
} // namespace h9far4k

// server: at the end of the message, after all else
#ifdef WRITE_CHAR
template <class V>
inline void H9FarSpot_Write(const V& at)
{
	if (h9far4k::Out(at.x) == 0 && h9far4k::Out(at.y) == 0 && h9far4k::Out(at.z) == 0)
		return;
	WRITE_CHAR(h9far4k::Out(at.x));
	WRITE_CHAR(h9far4k::Out(at.y));
	WRITE_CHAR(h9far4k::Out(at.z));
}
#endif
