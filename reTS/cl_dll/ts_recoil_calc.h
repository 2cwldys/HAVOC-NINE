/***
*  ts_recoil_calc.h — the aim's way back after a kick, H9's addition (s_weapon_info flKickReturn). No engine: tests/recoil_test.cpp.
*
*  TS's kick moves the real aim and leaves it there: the player pulls it down, always. A gun with flKickReturn gives that part of each
*  kick back by itself once the trigger has rested, as Battlefield's do: a burst still climbs, the next one starts near where the last did.
*
*  What the player does himself counts first. Pulling down during the burst pays off what is owed, so the aim never sinks below where
*  he holds it; moving any other way leaves the rest owed.
***/
#ifndef TS_RECOIL_CALC_H
#define TS_RECOIL_CALC_H

#include <math.h>

struct TSKickReturn
{
	static constexpr float WAIT = 0.12f;  // seconds after a shot before the aim comes back: longer than between two shots of a burst
	static constexpr float RATE = 9.0f;   // of what is owed, a second
	static constexpr float LEAST = 1.5f;  // and at least so many degrees a second, so that it ends
	static constexpr float JUMP = 25.0f;  // a turn this large in one frame is the game's (a spawn, a teleport), not a hand's

	float owed[2] = {0.0f, 0.0f}; // pitch and yaw still to give back, as they will be added to the view
	float left[2] = {0.0f, 0.0f}; // the view as the last frame left it
	float wait = 0.0f;
	bool known = false; // left is set

	void Clear()
	{
		owed[0] = owed[1] = wait = 0.0f;
		known = false;
	}

	bool Owes() const { return owed[0] != 0.0f || owed[1] != 0.0f; }

	// A shot kicked the view by these degrees; part of it, 0 to 1, comes back.
	void Kick(float pitch, float yaw, float part)
	{
		if (part <= 0.0f)
			return;
		if (part > 1.0f)
			part = 1.0f;
		owed[0] -= pitch * part;
		owed[1] -= yaw * part;
		wait = WAIT;
	}

	// The gun, not the player, moved the view by so much since the last frame.
	void Climbed(float pitch, float yaw)
	{
		left[0] += pitch;
		left[1] += yaw;
	}

	// The view as this frame leaves it.
	void Left(float pitch, float yaw)
	{
		left[0] = pitch;
		left[1] = yaw;
		known = Owes();
	}

	static float Turn(float a)
	{
		a = fmodf(a, 360.0f);
		return a > 180.0f ? a - 360.0f : a < -180.0f ? a + 360.0f : a;
	}

	// One frame: true when back[] is to be added to the view.
	bool Frame(float dt, float pitch, float yaw, float back[2])
	{
		back[0] = back[1] = 0.0f;
		if (known)
		{
			const float hand[2] = {Turn(pitch - left[0]), Turn(yaw - left[1])};
			if (fabsf(hand[0]) > JUMP || fabsf(hand[1]) > 3.0f * JUMP)
			{
				Clear();
				return false;
			}
			for (int i = 0; i < 2; i++)
			{
				if (hand[i] * owed[i] > 0.0f) // he went the way it owes: that much is paid
					owed[i] = fabsf(hand[i]) >= fabsf(owed[i]) ? 0.0f : owed[i] - hand[i];
			}
		}
		if (dt <= 0.0f)
			return false;
		if (wait > 0.0f)
		{
			wait -= dt;
			return false;
		}
		const float size = sqrtf(owed[0] * owed[0] + owed[1] * owed[1]);
		if (size <= 0.0f)
			return false;
		float step = size * RATE * dt;
		if (step < LEAST * dt)
			step = LEAST * dt;
		const float part = step >= size ? 1.0f : step / size;
		for (int i = 0; i < 2; i++)
		{
			back[i] = owed[i] * part;
			owed[i] = part >= 1.0f ? 0.0f : owed[i] - back[i];
		}
		return true;
	}
};

#endif // TS_RECOIL_CALC_H
