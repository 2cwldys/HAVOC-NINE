// ---- H9 Strategy: the parachute (docs\STRATEGY.txt 8.24) --------------------------------------------------------------------------------
// Everybody on a Strategy map has one. Falling, high enough over the ground, space held: it opens; space let go, the ground, water, a
// ladder or a vehicle: it closes. The server decides whether it may be open (Chute, once a command, dlls/h9_parachute.cpp) and tells
// both sides' movement by the physinfo key "para": the speed it falls at, 0 not allowed, less than 0 open without a key (a bot's). The
// movement (ParaMove, pm_shared.cpp) is the same on both sides, so his own game predicts it. No engine here: tests/parachute_test.cpp.
#pragma once

#include <math.h>

namespace h9para
{
const char* const kKey = "para";
const float kGrace = 0.4f;    // seconds after leaving a vehicle before it can open
const float kAgain = 1.0f;    // ... and after it closed
const float kFalling = 60.0f; // units a second down: less is a jump's top, not a fall
const float kBrake = 0.13f;   // seconds of the braking's time constant: about 0.4 until it is over
const float kSteer = 250.0f;  // units a second with the movement keys
const float kSway = 0.5f;     // the time constant of the steering
const float kSpread = 1.8f;   // a gun's spread under it

struct Now // a player's state this command, as the server sees it
{
	bool can;     // a Strategy map, st_parachute on, alive, on foot, not frozen
	bool seated;  // in a vehicle's seat
	bool air;     // not on the ground, not in water, on no ladder
	bool high;    // at least st_parachute_height over the ground
	float down;   // how fast he falls
	bool space;   // the key is held
	bool bot;     // nobody holds a key for him
	float time;
};

struct Chute
{
	bool open = false;
	bool armed = false;     // space was up since he left the vehicle, or since he jumped
	float outAt = -100.0f;  // when he last sat in a vehicle
	float shutAt = -100.0f;

	// What the movement may do: 0 nothing, 1 open while space is held, -1 open.
	int Step(const Now& n)
	{
		if (n.time < outAt || n.time < shutAt) // a new map
			outAt = shutAt = -100.0f;
		if (n.seated)
			outAt = n.time;
		if (!n.can || n.seated || !n.air)
		{
			if (open)
				shutAt = n.time;
			open = false;
			armed = !n.seated && !n.space;
			return 0;
		}
		if (!n.space)
			armed = true;
		if (open)
		{
			if (n.space || n.bot)
				return n.bot ? -1 : 1;
			open = false;
			shutAt = n.time;
			return 0;
		}
		if (!n.high || n.down < kFalling || (!armed && !n.bot) || n.time - outAt < kGrace || n.time - shutAt < kAgain)
			return 0;
		open = n.space || n.bot;
		return n.bot ? -1 : 1;
	}
};

// The key's value: how fast it falls, less than 0 when it is open whatever he holds.
inline int KeyValue(int may, float speed) { return may == 0 ? 0 : (int)(fmaxf(20.0f, fminf(speed, 1000.0f)) * (float)may); }
inline bool IsOpen(int key, bool space) { return key < 0 || (key > 0 && space); }

// One step of the movement: vel in and out; wish the keys' way on the ground, 0 to 1 long.
inline void ParaMove(float vel[3], const float wish[2], float speed, float gravity, float dt)
{
	speed = fabsf(speed);
	if (vel[2] > -speed)
		vel[2] = fmaxf(vel[2] - gravity * dt, -speed);
	else
		vel[2] = -speed + (vel[2] + speed) * expf(-dt / kBrake);
	const float k = 1.0f - expf(-dt / kSway);
	for (int i = 0; i < 2; i++)
		vel[i] += (wish[i] * kSteer - vel[i]) * k;
}
} // namespace h9para

// client.dll: his own, as the movement last ran it: whether it may open, whether it is.
extern bool g_h9ParaMay, g_h9ParaOpen;
