#pragma once
// HAVOC 9 - Strategy's chase camera: where it stands when there is no room behind the vehicle. Plain numbers, no engine: the client
// (h9_vehicle_view.cpp) and tests/vehchase_test.cpp share it.
//
// The camera looks from a point over the hull's middle, back along the view. A wall behind it brings it nearer; once it would come inside the
// hull (or a man standing in a hatch) it climbs round the vehicle, as far as it must, up to straight over it. When there is no room there
// either, the view goes to the seat until there is.
#include <math.h>

namespace h9chase
{
const float kMargin = 12.0f;   // it stays this far outside the box
const float kBack = 14.0f;     // so much more room before it comes down again
const float kHold = 0.35f;     //   and for this long
const float kStep = 7.5f;      // degrees between two tries
const float kRate = 300.0f;    // degrees a second it climbs or comes down
const float kSkin = 6.0f;      // off the wall

struct Box
{
	float half[2], low, high; // half length, half width, from the origin down and up
};

struct State
{
	int vehicle = 0;
	float lift = 0;      // degrees over the view's own height, as shown
	float goal = 0;      //   as wanted
	float since = 0;     // since when there has been room for less
	bool seat = false;   // no room at all: from the seat
	float last = 0;
};

// How far along d (a unit vector in the vehicle's own frame) from c the box ends.
inline float Exit(const Box& b, const float c[3], const float d[3])
{
	float out = 1e9f;
	const float lo[3] = {-b.half[0], -b.half[1], b.low}, hi[3] = {b.half[0], b.half[1], b.high};
	for (int i = 0; i < 3; i++)
		if (fabsf(d[i]) > 1e-5f)
			out = fminf(out, ((d[i] > 0 ? hi[i] : lo[i]) - c[i]) / d[i]);
	return fmaxf(out, 0.0f);
}

// How far along the unit vector `way` from `at` the ray enters a box of the map's axes, `far` when it does not; one it starts in counts for nothing.
inline float RayBox(const float at[3], const float way[3], const float lo[3], const float hi[3], float far_)
{
	float in = -1e9f, out = 1e9f;
	for (int i = 0; i < 3; i++)
	{
		if (fabsf(way[i]) < 1e-6f)
		{
			if (at[i] <= lo[i] || at[i] >= hi[i])
				return far_;
			continue;
		}
		const float a = (lo[i] - at[i]) / way[i], b = (hi[i] - at[i]) / way[i];
		in = fmaxf(in, fminf(a, b)), out = fminf(out, fmaxf(a, b));
	}
	return in > 0 && in < out && in < far_ ? in : far_;
}

// The way back from the look point for a view of `pitch` (down is +) and `yaw`, lifted by `lift` degrees.
inline void Way(float pitch, float yaw, float lift, float out[3])
{
	const float k = 0.01745329252f;
	const float up = fminf(pitch + lift, fmaxf(pitch, 88.0f)) * k, y = yaw * k;
	out[0] = -cosf(up) * cosf(y);
	out[1] = -cosf(up) * sinf(y);
	out[2] = sinf(up);
}

// One frame. free(way, far) = how far it is free from the look point along `way`, at most `far`; exit(way) = where the hull ends on it.
// Gives the camera's distance and, in `way`, its direction; false = no room, look from the seat.
template <class Free, class Exits>
bool Step(State& s, int vehicle, float now, float pitch, float yaw, float want, Free&& free, Exits&& exits, float way[3], float& at)
{
	const float dt = now - s.last;
	const bool fresh = s.vehicle != vehicle || dt < 0 || dt > 0.5f;
	if (fresh)
		s = State(), s.vehicle = vehicle, s.since = now - kHold; // no way there to see: at once where it belongs
	s.last = now;
	const auto room = [&](float lift, float more) {
		float w[3];
		Way(pitch, yaw, lift, w);
		const float need = exits(w) + kMargin + more;
		return free(w, fmaxf(want, need) + kSkin) - kSkin >= need - 0.01f;
	};
	const float most = fmaxf(0.0f, 88.0f - pitch);
	float found = -1;
	for (float l = 0; found < 0; l += kStep)
	{
		const float lift = fminf(l, most);
		// less than now only with room to spare: at the edge it would come and go
		if (room(lift, fresh || (!s.seat && lift >= s.goal - 0.01f) ? 0.0f : kBack))
			found = lift;
		if (l >= most)
			break;
	}
	const bool was = s.seat;
	if (found < 0)
	{
		if (s.seat || !room(fminf(s.goal, most), 0))
			s.seat = true, s.since = now;
	}
	else if (!s.seat && found >= s.goal - 0.01f)
		s.goal = found, s.since = now;
	else if (now - s.since >= kHold)
		s.goal = found, s.seat = false, s.since = now;
	if (s.seat)
		return false;
	if (s.goal > most)
		s.goal = most;
	if (fresh || was)
		s.lift = s.goal;
	else
	{
		const float go = kRate * dt;
		s.lift = s.lift < s.goal ? fminf(s.goal, s.lift + go) : fmaxf(s.goal, s.lift - go);
		if (!room(s.lift, 0)) // on its way it would be inside: straight there
			s.lift = s.goal;
	}
	Way(pitch, yaw, s.lift, way);
	const float need = exits(way) + kMargin;
	at = fmaxf(fminf(free(way, want + kSkin) - kSkin, want), 1.0f);
	if (want < need)
		at = need;
	return true;
}
} // namespace h9chase
