// H9 Strategy: how an army gun moves in the hands of the man who holds it, in first person (cl_h9_st_gunsway; docs/STRATEGY.txt 10.2j). TS has
// a walking bob (view.cpp V_CalcBob) and nothing else: the gun turned with the eye as if it were painted on the screen. Here it trails a turn a
// little, leans into a sidestep, and dips when he lands. Only the gun moves, never the view, and never where a round goes.
// Plain functions, no engine: tests/gunmotion_test.cpp.
#pragma once

#include <math.h>

namespace h9motion
{
const float kLag = 0.12f, kBack = 0.09f;       // the share of a turn it stays behind, and the seconds it takes to come back
const float kMaxYaw = 1.6f, kMaxPitch = 1.1f;  // degrees it can be behind
const float kLean = 1.4f, kShift = 0.18f;      // degrees and units at a full sidestep
const float kLeanTime = 0.12f, kSide = 300.0f; // seconds; the speed that is a full sidestep
const float kFallLeast = 100.0f, kFallFull = 600.0f, kDip = 26.0f; // the speeds of a fall that is not felt and of the hardest; units a second
const float kSpring = 14.0f, kDamp = 0.8f, kDipPitch = 1.5f;       // how the dip comes back; degrees the muzzle drops for each unit
const float kAimedLeft = 0.12f;                // aimed: the share of all this that is left, so that the sight stays on the target
const float kAimedBob = 0.3f;                  // and the share of the walking bob

struct State
{
	float yaw = 0, pitch = 0;      // behind the turn
	float side = 0;                // -1..1, the sidestep as it is shown
	float dip = 0, dipSpeed = 0;   // units under its place
	float fall = 0;                // how fast he fell, while he is in the air
	bool air = false;
};
struct Shown { float right = 0, up = 0, yaw = 0, pitch = 0, roll = 0; }; // units and degrees; pitch up, yaw left, roll to the right

inline float Clamp(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
inline float Soft(float x, float most) { return most * tanhf(x / most); }

// One frame. turnYaw, turnPitch: how far the eye turned in it (left, up); sideSpeed: to the right; upSpeed: his rise; aimed 0..1; share: the cvar.
inline Shown Step(State& s, float dt, float turnYaw, float turnPitch, float sideSpeed, float upSpeed, bool ground, float aimed, float share)
{
	if (dt > 0)
	{
		dt = dt > 0.1f ? 0.1f : dt;
		if (fabsf(turnYaw) > 60 || fabsf(turnPitch) > 60)
			turnYaw = turnPitch = 0; // put somewhere else, not turned
		// a steady turn is spread over the frame, so that a slow frame shows what two quick ones would
		const float keep = expf(-dt / kBack), in = kBack / dt * (1 - keep);
		s.yaw = Clamp(s.yaw * keep - turnYaw * kLag * in, -2 * kMaxYaw, 2 * kMaxYaw);
		s.pitch = Clamp(s.pitch * keep - turnPitch * kLag * in, -2 * kMaxPitch, 2 * kMaxPitch);
		s.side += (Clamp(ground ? sideSpeed / kSide : 0, -1, 1) - s.side) * (1 - expf(-dt / kLeanTime));
		if (!ground)
		{
			s.fall = -upSpeed > 0 ? -upSpeed : 0;
			s.air = true;
		}
		else if (s.air)
		{
			s.dipSpeed += kDip * Clamp((s.fall - kFallLeast) / (kFallFull - kFallLeast), 0, 1);
			s.air = false, s.fall = 0;
		}
		for (float left = dt; left > 0; left -= 0.004f)
		{
			const float h = left < 0.004f ? left : 0.004f;
			s.dipSpeed += (-kSpring * kSpring * s.dip - 2 * kDamp * kSpring * s.dipSpeed) * h;
			s.dip += s.dipSpeed * h;
		}
	}
	const float k = Clamp(share, 0, 1) * (1 + (kAimedLeft - 1) * Clamp(aimed, 0, 1));
	Shown o;
	o.yaw = k * Soft(s.yaw, kMaxYaw);
	o.pitch = k * (Soft(s.pitch, kMaxPitch) - s.dip * kDipPitch);
	o.roll = k * s.side * kLean;
	o.right = -k * s.side * kShift;
	o.up = -k * s.dip;
	return o;
}

// The share of the walking bob that is shown.
inline float Bob(float aimed, float share) { return 1 + (kAimedBob - 1) * Clamp(aimed, 0, 1) * Clamp(share, 0, 1); }
}
