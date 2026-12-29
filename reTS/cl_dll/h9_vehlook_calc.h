#pragma once
// HAVOC 9 - Strategy's vehicles: how the view of who sits in one goes with it (cl_h9_veh_follow). Plain numbers, no engine: the client
// (h9_vehicle_view.cpp) and tests/vehchase_test.cpp share it.
//
// A view in this engine is an angle of the world: in a turning vehicle it stayed where it was, and a driver had to turn the hull with the keys
// and the view with the mouse, all the time. Now the driver's and the passengers' view turns with the hull, as in a car; and while the driver
// drives and leaves the mouse alone it comes back behind the hull. A gun's view stays an angle of the world: it stays on its target.
#include <math.h>

namespace h9look
{
const float kIdle = 1.1f;    // seconds the mouse rests before the view comes back
const float kMoving = 90.0f; // units a second: slower than this it stays where he looks
const float kRate = 2.6f;    // how fast it comes back: a share a second
const float kFastest = 140.0f; // degrees a second at most
const float kBehind = 13.0f; // degrees it looks down from behind the vehicle
const float kSeat = 4.0f;    // and from the seat

inline float Diff(float to, float from)
{
	float d = fmodf(to - from, 360.0f);
	return d > 180 ? d - 360 : (d < -180 ? d + 360 : d);
}

struct State
{
	int vehicle = 0, seat = -1;
	float hull = 0;              // the hull's yaw last frame
	float view[2] = {0, 0};      // the view it left last frame
	float idle = 0;              // since the mouse moved
};

// One frame. view: pitch (down +) and yaw, changed in place. hull, tilt: the hull's yaw and pitch (nose up +). drives: he sits at the wheel;
// behind: he looks from behind the vehicle; on: his view goes with it (no gun laid by it). True when the view was changed.
inline bool Step(State& s, int vehicle, int seat, bool on, bool drives, bool behind, float hull, float tilt, float speed, float dt, float view[2])
{
	const bool fresh = s.vehicle != vehicle || s.seat != seat;
	if (fresh)
	{
		const bool same = s.vehicle == vehicle;
		s = State();
		s.vehicle = vehicle, s.seat = seat, s.hull = hull;
		s.view[0] = view[0], s.view[1] = view[1];
		s.idle = kIdle;
		if (same || !drives)
			return false;
		view[0] = behind ? kBehind : kSeat, view[1] = hull; // he takes the wheel: he looks where it goes, a tank's driver who lays the gun too
		s.view[0] = view[0], s.view[1] = view[1];
		return true;
	}
	const float turned = Diff(hull, s.hull);
	s.hull = hull;
	if (!on)
	{
		s.view[0] = view[0], s.view[1] = view[1];
		s.idle = 0;
		return false;
	}
	if (fabsf(Diff(view[1], s.view[1])) > 0.05f || fabsf(view[0] - s.view[0]) > 0.05f)
		s.idle = 0;
	else
		s.idle += dt;
	bool changed = false;
	if (fabsf(turned) > 0.0005f && fabsf(turned) < 90) // (more in a frame is a correction or another place)
		view[1] += turned, changed = true;
	if (drives && s.idle >= kIdle && fabsf(speed) > kMoving && dt > 0)
	{
		const float k = 1 - expf(-kRate * dt), most = kFastest * dt;
		const float want = behind ? kBehind - fmaxf(-20.0f, fminf(tilt, 20.0f)) * 0.5f : kSeat - fmaxf(-30.0f, fminf(tilt, 30.0f));
		const float yaw = fmaxf(-most, fminf(Diff(hull, view[1]) * k, most)), pitch = fmaxf(-most, fminf((want - view[0]) * k, most));
		if (fabsf(yaw) > 0.0005f || fabsf(pitch) > 0.0005f)
			view[1] += yaw, view[0] += pitch, changed = true;
	}
	view[1] = fmodf(view[1], 360.0f);
	s.view[0] = view[0], s.view[1] = view[1];
	return changed;
}
} // namespace h9look
